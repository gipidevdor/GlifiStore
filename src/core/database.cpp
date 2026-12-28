// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/database.hpp"

#include "catalog/catalog_validation.hpp"
#include "catalog/paged_catalog_reader.hpp"
#include "catalog/paged_catalog_writer.hpp"
#include "concurrency/work_ranges.hpp"
#include "core/memory_primary_key.hpp"
#include "core/paged_transaction.hpp"
#include "core/state.hpp"
#include "execution/memory_point_update.hpp"
#include "execution/paged_create.hpp"
#include "execution/paged_insert.hpp"
#include "glifistore/core/codec.hpp"
#include "glifistore/sql/parser.hpp"
#include "storage/paged/epochs.hpp"

#ifdef GLIFISTORE_VFS_FAULT_TESTING
#include "core/consolidation_test_hook.hpp"
#include "core/group_commit_test_hook.hpp"
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cassert>
#include <chrono>
#include <concepts>
#include <condition_variable>
#include <expected>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <shared_mutex>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace glifistore {

struct detail::PreparedSyntax {
    sql::Statement statement;
    std::size_t markers;
};

/// One invocation owns an explicit program or borrows SQL bytes through the parse boundary.
struct detail::StatementInput {
    explicit StatementInput(std::string_view text) noexcept : value(text) {}

    explicit StatementInput(const PreparedStatement& program) noexcept : value(program.syntax_) {}

    std::variant<std::string_view, std::shared_ptr<const PreparedSyntax>> value;
};

namespace {

/// Admit the owning handle before either acquiring a snapshot or faulting in a page.
[[nodiscard]] Result<void> require_healthy_database(const detail::DatabaseState* state) {
    if (!state) {
        return detail::failure_with_optional_text(ErrorCode::closed, "database was moved");
    }
    if (state->poisoned.load(std::memory_order_acquire)) {
        return detail::failure_with_optional_text(ErrorCode::indeterminate,
                                                  "database requires close and reopen");
    }
    return {};
}

/// Acquires a catalog snapshot and rechecks poison after pinning its owner.
[[nodiscard]] Result<std::shared_ptr<const detail::CatalogState>> pin_catalog(detail::DatabaseState* state) {
    if (auto healthy = require_healthy_database(state); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    auto snapshot = state->current.snapshot();
    if (!snapshot) {
        return snapshot;
    }
    if (state->poisoned.load(std::memory_order_acquire)) {
        return detail::failure_with_optional_text(ErrorCode::indeterminate,
                                                  "database requires close and reopen");
    }
    return snapshot;
}

using TableNames = std::set<std::string, std::less<>>;

/// Records the first use of a table within the dependency cap.
[[nodiscard]] Result<void> observe(TableNames& observed, const std::string& table) {
    const auto position = observed.lower_bound(table);
    if (position != observed.end() && *position == table) {
        return {};
    }
    if (observed.size() >= detail::kMaxObservedTables) {
        return std::unexpected(Error{ErrorCode::limit, "transaction table observation limit exceeded"});
    }
    observed.emplace_hint(position, table);
    return {};
}

[[nodiscard]] Result<void> observe_select(TableNames& observed, const sql::Select& select);

/// Visits the underlying catalog names in FROM order, descending into derived query blocks.
[[nodiscard]] Result<void> observe_source(TableNames& observed, const sql::TableReference& source) {
    switch (source.kind) {
    case sql::TableReference::Kind::named:
        return observe(observed, source.table);
    case sql::TableReference::Kind::derived:
        return observe_select(observed, *source.query);
    case sql::TableReference::Kind::joined:
        if (auto left = observe_source(observed, *source.left); !left) {
            return left;
        }
        return observe_source(observed, *source.right);
    }
    return std::unexpected(Error{ErrorCode::execution, "invalid table reference"});
}

/// Records sources in the pinned query tree before binding can observe catalog state.
[[nodiscard]] Result<void> observe_select(TableNames& observed, const sql::Select& select) {
    auto from = select.from ? observe_source(observed, *select.from) : observe(observed, select.table);
    if (!from) {
        return from;
    }
    for (const auto& nested : select.subqueries) {
        if (auto result = observe_select(observed, *nested); !result) {
            return result;
        }
    }
    if (select.union_all) {
        return observe_select(observed, *select.union_all);
    }
    return {};
}

/// Compares observed table existence and revisions with the current generation.
[[nodiscard]] bool dependencies_match(const detail::TransactionState& transaction,
                                      const detail::CatalogState& current) {
    for (const auto& name : transaction.observed_tables) {
        const auto before = transaction.snapshot->tables.find(name);
        const auto now = current.tables.find(name);
        if ((before == transaction.snapshot->tables.end()) != (now == current.tables.end())) {
            return false;
        }
        if (before != transaction.snapshot->tables.end() && before->second.revision != now->second.revision) {
            return false;
        }
    }
    return true;
}

struct CommitMetadataGuard {
    /// Saves the generation before commit metadata changes.
    explicit CommitMetadataGuard(detail::CatalogState& candidate)
        : catalog(candidate), generation(catalog.generation) {}

    /// Restores the original generation and changed revisions on failure.
    ~CommitMetadataGuard() noexcept {
        if (armed) {
            catalog.generation = generation;
            for (std::size_t index = 0; index < count; ++index) {
                revisions[index].first->revision = revisions[index].second;
            }
        }
    }

    CommitMetadataGuard(const CommitMetadataGuard&) = delete;
    CommitMetadataGuard& operator=(const CommitMetadataGuard&) = delete;

    // The local merged owner outlives the guard even if the transaction terminates.
    detail::CatalogState& catalog;
    std::uint64_t generation;
    std::array<std::pair<detail::Table*, std::uint64_t>, detail::kMaxTables> revisions{};
    std::size_t count = 0;
    bool armed = true;
};

/// Checks the new catalog extent after removing and adding encoded bytes.
[[nodiscard]] constexpr Result<std::size_t> replace_catalog_bytes(std::size_t extent, std::size_t removed,
                                                                  std::size_t added) {
    if (extent > detail::kMaxCatalogBytes || removed > extent) {
        return std::unexpected(Error{ErrorCode::execution, "invalid memory catalog extent proof"});
    }
    const auto retained = extent - removed;
    if (added > detail::kMaxCatalogBytes - retained) {
        return std::unexpected(Error{ErrorCode::limit, "SQL catalog exceeds 320 MiB limit"});
    }
    return retained + added;
}

/// Applies the private extent difference to a catalog whose disjoint merge has been admitted.
[[nodiscard]] constexpr Result<std::size_t> rebase_catalog_bytes(std::size_t latest, std::size_t base,
                                                                 std::size_t target) {
    const auto shared = std::min(base, target);
    return replace_catalog_bytes(latest, base - shared, target - shared);
}

/// Checks the identity, inversion and admissible rebase on both sides of the byte cap.
consteval bool catalog_extent_laws() {
    constexpr auto capacity = detail::kMaxCatalogBytes;
    constexpr std::array<std::size_t, 6> extents{0, 1, 2, capacity - 2, capacity - 1, capacity};
    for (const auto base : extents) {
        if (replace_catalog_bytes(base, 0, 0) != base) {
            return false;
        }
        for (const auto target : extents) {
            if (rebase_catalog_bytes(base, base, target) != target) {
                return false;
            }
            for (const auto latest : extents) {
                const auto expected = static_cast<std::int64_t>(latest) + static_cast<std::int64_t>(target) -
                                      static_cast<std::int64_t>(base);
                const auto rebased = rebase_catalog_bytes(latest, base, target);
                if (expected < 0) {
                    if (rebased || rebased.error().code != ErrorCode::execution) {
                        return false;
                    }
                } else if (expected > static_cast<std::int64_t>(capacity)) {
                    if (rebased || rebased.error().code != ErrorCode::limit) {
                        return false;
                    }
                } else if (rebased != static_cast<std::size_t>(expected) ||
                           rebase_catalog_bytes(*rebased, target, base) != latest) {
                    return false;
                }
            }
        }
    }
    const auto invalid_extent = replace_catalog_bytes(capacity + 1, 0, capacity);
    const auto invalid_removal = replace_catalog_bytes(0, 1, capacity + 1);
    return !invalid_extent && invalid_extent.error().code == ErrorCode::execution && !invalid_removal &&
           invalid_removal.error().code == ErrorCode::execution;
}

static_assert(catalog_extent_laws());

using PagedPublication = concurrency::ImmutablePublication<detail::PagedSqlGeneration>;

/// The writer mutex excludes another advertiser. Shared readers sample only a scheduling
/// request, never state published by the writer. Clear on every exit, including lock failure.
class PagedWriterDemand {
  public:
    explicit PagedWriterDemand(std::atomic<bool>& waiting) noexcept : waiting_(waiting) {
        waiting_.store(true, std::memory_order_relaxed);
    }

    ~PagedWriterDemand() noexcept {
        waiting_.store(false, std::memory_order_relaxed);
    }

    PagedWriterDemand(const PagedWriterDemand&) = delete;
    PagedWriterDemand& operator=(const PagedWriterDemand&) = delete;

  private:
    std::atomic<bool>& waiting_;
};

/// Keep one durable writer across preparation, optional shared-read transport and publication.
class PagedWriteAccess {
  public:
    using Clock = std::chrono::steady_clock;

    explicit PagedWriteAccess(detail::DatabaseState& database) : PagedWriteAccess(database, std::defer_lock) {
        lock();
    }

    /// Retain the sole mutator while a checked private plan reads immutable pages.
    PagedWriteAccess(detail::DatabaseState& database, std::defer_lock_t)
        : observe_(database.collect_commit_metrics), requested_(sample_time()),
          writer_(database.writer_mutex), acquired_(sample_time()), waiting_(database.writer_waiting),
          gate_(database.commit_mutex, std::defer_lock) {}

    /// Maintenance can decline immediately without advertising demand to readers.
    PagedWriteAccess(detail::DatabaseState& database, std::try_to_lock_t)
        : observe_(false), requested_(), writer_(database.writer_mutex, std::try_to_lock), acquired_(),
          waiting_(database.writer_waiting), gate_(database.commit_mutex, std::defer_lock) {}

    [[nodiscard]] bool owns_writer() const noexcept {
        return writer_.owns_lock();
    }

    /// Keep uninterrupted readers on their current grant during private writer planning.
    void lock() {
        const auto started = sample_time();
        const PagedWriterDemand demand(waiting_);
        gate_.lock();
        if (observe_) {
            gate_wait_ += Clock::now() - started;
        }
    }

    /// The file may borrow this gate only through its synchronous checked transport.
    [[nodiscard]] std::unique_lock<std::shared_mutex>& gate() noexcept {
        return gate_;
    }

    /// Called once before the physical publisher can release this writer's exclusive gate.
    [[nodiscard]] CommitSchedule schedule(CommitSchedule batch) const noexcept {
        if (observe_) {
            if (batch.participants == 0) {
                batch.participants = 1;
            }
            batch.writer_wait_ns = nanoseconds(acquired_ - requested_);
            batch.initial_gate_wait_ns = nanoseconds(gate_wait_);
            batch.preparation_ns = nanoseconds(Clock::now() - acquired_);
        }
        return batch;
    }

    [[nodiscard]] static std::uint64_t nanoseconds(Clock::duration elapsed) noexcept {
        // Monotonic, disjoint intervals within one live request on the native nanosecond clock.
        return static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
    }

  private:
    [[nodiscard]] Clock::time_point sample_time() const noexcept {
        return observe_ ? Clock::now() : Clock::time_point{};
    }

    const bool observe_;
    const Clock::time_point requested_;
    const std::unique_lock<std::mutex> writer_;
    const Clock::time_point acquired_;
    Clock::duration gate_wait_{};
    std::atomic<bool>& waiting_;
    std::unique_lock<std::shared_mutex> gate_;
};

struct PreparedPagedGeneration {
    std::shared_ptr<detail::PagedSqlGeneration> owner;
    PagedPublication::Prepared node;

    /// Attach the file's staged successor after acknowledgement under commit_mutex.
    void publish(detail::DatabaseState& database) && noexcept {
        owner->epoch = database.file->published_epoch_for_writer();
        database.paged_current.publish(std::move(node));
    }
};

[[nodiscard]] Result<PreparedPagedGeneration> prepare_paged_generation() try {
    auto owner = std::make_shared<detail::PagedSqlGeneration>();
    auto node = PagedPublication::prepare(owner);
    if (!node) {
        return std::unexpected(std::move(node.error()));
    }
    return PreparedPagedGeneration{std::move(owner), std::move(*node)};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Publish compatible writes and release the context only after a terminal outcome.
[[nodiscard]] Result<void> publish_paged_mutation(detail::DatabaseState& database,
                                                  detail::PagedCatalogCommitPlan& plan,
                                                  PagedWriteAccess& access, CommitSchedule batch = {});

[[nodiscard]] Result<void> publish_single(std::unique_ptr<detail::TransactionState>& context,
                                          std::optional<CommitMetrics>* receipt, CommitSchedule batch = {}) {
    assert(context);
    auto& transaction = *context;
    // The local owner keeps the authority alive through the writer lock after context release.
    const auto owner = transaction.database;
    auto& database = *owner;
    if (transaction.paged_working && !transaction.paged_working->empty()) {
        PagedWriteAccess access(database, std::defer_lock);
        if (auto healthy = require_healthy_database(&database); !healthy) {
            return healthy;
        }
        const auto& latest = database.file->published_epoch_for_writer();
        // The writer mutex excludes every file mutation. Exact-owner bounded planning
        // needs only positional reads and private images, never a shared checkpoint cache.
        const bool private_plan =
            transaction.bounded_primary_writes_only && latest == transaction.paged_snapshot;
        if (!private_plan) {
            access.lock();
        }
        const auto* extent = database.paged_catalog_extent ? &*database.paged_catalog_extent : nullptr;
        auto plan = transaction.paged_working->plan_commit(
            *latest, transaction.observed_tables, extent, private_plan ? nullptr : &database.paged_checkpoint,
            transaction.bounded_primary_writes_only);
        if (!plan) {
            if (plan.error().code == ErrorCode::conflict) {
                context.reset();
            }
            return std::unexpected(std::move(plan.error()));
        }
        if (private_plan) {
            access.lock();
        }
        if (auto committed = publish_paged_mutation(database, plan->plan, access, batch); !committed) {
            if (committed.error().code == ErrorCode::indeterminate) {
                context.reset();
            }
            return committed;
        }
        static_assert(std::is_nothrow_move_constructible_v<detail::PagedCatalogExtent>);
        database.paged_catalog_extent.emplace(std::move(plan->extent));
        if (receipt) {
            static_assert(std::is_nothrow_copy_assignable_v<std::optional<CommitMetrics>>);
            *receipt = database.publication_receipt();
        }
        context.reset();
        return {};
    }
    if (!transaction.working) {
        if (database.poisoned.load(std::memory_order_acquire)) {
            return detail::failure_with_optional_text(ErrorCode::indeterminate,
                                                      "database requires close and reopen after I/O failure");
        }
        context.reset();
        return {};
    }
    const std::lock_guard lock(database.commit_mutex);
    if (database.poisoned.load(std::memory_order_acquire)) {
        return detail::failure_with_optional_text(ErrorCode::indeterminate,
                                                  "database requires close and reopen after I/O failure");
    }
    const auto& current = database.current.current_for_writer();
    const bool unchanged = current == transaction.snapshot;
    if (!unchanged && !dependencies_match(transaction, *current)) {
        context.reset();
        return detail::failure_with_optional_text(ErrorCode::conflict,
                                                  "observed table changed; transaction rolled back");
    }
    if (current->generation == std::numeric_limits<std::uint64_t>::max()) {
        return std::unexpected(Error{ErrorCode::limit, "generation exhausted"});
    }
    auto& working = *transaction.working;
    auto validated_extent = unchanged ? working.validated_extent : std::nullopt;
    if (!unchanged && working.memory_point_only) {
        const auto base = transaction.snapshot->canonical_catalog_extent;
        const auto target = working.validated_extent;
        const auto latest = current->canonical_catalog_extent;
        if (!base || !target || !latest) {
            return std::unexpected(Error{ErrorCode::execution, "missing memory catalog extent proof"});
        }
        // These point mutations preserve the schema and cannot grow row or cell counts.
        auto rebased = rebase_catalog_bytes(*latest, *base, *target);
        if (!rebased) {
            return std::unexpected(std::move(rebased.error()));
        }
        validated_extent = *rebased;
    }
    std::shared_ptr<detail::CatalogState> merged;
    if (unchanged) {
        merged = working.catalog;
    } else {
        try {
            merged = std::make_shared<detail::CatalogState>(*current);
            for (const auto& name : transaction.written_tables) {
                const auto source = working.catalog->tables.find(name);
                if (source == working.catalog->tables.end()) {
                    return std::unexpected(Error{ErrorCode::execution, "missing private written table"});
                }
                merged->tables.insert_or_assign(name, source->second);
            }
        } catch (const std::bad_alloc&) {
            return std::unexpected(Error{ErrorCode::limit, {}});
        }
    }
    // Populate bounded restoration metadata before mutating the reused private catalog.
    CommitMetadataGuard metadata(*merged);
    for (const auto& name : transaction.written_tables) {
        const auto table = merged->tables.find(name);
        if (table == merged->tables.end() || metadata.count == metadata.revisions.size()) {
            return std::unexpected(Error{ErrorCode::execution, "invalid private written table set"});
        }
        metadata.revisions[metadata.count] = {&table->second, table->second.revision};
        ++metadata.count;
    }
    merged->generation = current->generation + 1;
    for (std::size_t index = 0; index < metadata.count; ++index) {
        metadata.revisions[index].first->revision = merged->generation;
    }
    if (!validated_extent) {
        auto valid = detail::validate_catalog(*merged);
        if (!valid) {
            return std::unexpected(std::move(valid.error()));
        }
        validated_extent = *valid;
        if (unchanged) {
            working.validated_extent = *valid;
        }
    }
    // Prepare all publication storage before crossing the persistence boundary. The merged
    // catalog has one mutable local owner; after publication it is only accessed as const.
    auto prepared = concurrency::ImmutablePublication<detail::CatalogState>::prepare(merged);
    if (!prepared) {
        return std::unexpected(std::move(prepared.error()));
    }
    merged->canonical_catalog_extent = validated_extent;
    metadata.armed = false;
    database.current.publish(std::move(*prepared));
    context.reset();
    return {};
}

/// Admit only histories for which the existing narrower row dependency proof is complete.
[[nodiscard]] bool may_group_commit(const detail::TransactionState& transaction) noexcept {
    return transaction.requests_group_preparation() && transaction.paged_working &&
           !transaction.paged_working->empty() && transaction.bounded_primary_writes_only &&
           !transaction.observed_tables.empty() &&
           transaction.observed_tables.size() <= detail::kMaxSparseUpdateBatch;
}

/// No file mutation occurs on a declined group. The existing writer owns the union's durable boundary.
[[nodiscard]] Result<bool> try_publish_group(detail::DatabaseState& database,
                                             std::span<detail::GroupCommitRequest* const> members,
                                             CommitSchedule batch) {
    if (members.size() < 2) {
        return false;
    }
    PagedWriteAccess access(database, std::defer_lock);
    if (auto healthy = require_healthy_database(&database); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    const auto& latest = database.file->published_epoch_for_writer();
    const auto* extent = database.paged_catalog_extent ? &*database.paged_catalog_extent : nullptr;
    bool private_plan = true;
    std::array<const detail::PagedWorkingCatalog*, detail::kMaxGroupCommitParticipants> working{};
    for (std::size_t index = 0; index < members.size(); ++index) {
        const auto& context = members[index]->context;
        assert(context && context->database.get() == &database && may_group_commit(*context));
        working[index] = context->paged_working.get();
        private_plan = private_plan && context->paged_snapshot == latest &&
                       working[index]->allows_private_group(*database.file, latest, context->observed_tables,
                                                            *working.front());
    }
    if (private_plan) {
        // Release the slot before any gate wait. The first participant pins the immutable hit.
        const std::unique_lock slot(database.paged_checkpoint_mutex, std::try_to_lock);
        private_plan =
            slot.owns_lock() && working.front()->matches_group_checkpoint(database.paged_checkpoint, extent);
    }
    if (!private_plan) {
        access.lock();
    }
    auto plan = detail::PagedWorkingCatalog::plan_group(*database.file, *latest,
                                                        std::span{working}.first(members.size()), extent,
                                                        private_plan ? nullptr : &database.paged_checkpoint);
    if (!plan) {
        return std::unexpected(std::move(plan.error()));
    }
    if (!*plan) {
        return false;
    }
    // The writer is still the sole mutator. Close reader admission to file state before arm.
    if (private_plan) {
        access.lock();
    }
    batch.participants = batch.captured;
    if (auto committed = publish_paged_mutation(database, (**plan).plan, access, batch); !committed) {
        if (committed.error().code == ErrorCode::indeterminate) {
            for (auto* member : members) {
                member->context.reset();
            }
        }
        return std::unexpected(std::move(committed.error()));
    }
    database.paged_catalog_extent.emplace(std::move((**plan).extent));
    for (auto* member : members) {
        if (member->receipt) {
            *member->receipt = database.publication_receipt();
        }
        member->context.reset();
    }
    return true;
}

/// Complete every captured borrowed request before releasing it to its owning caller.
void settle_group(detail::DatabaseState& database, std::span<detail::GroupCommitRequest* const> members,
                  CommitSchedule batch) {
    using Clock = PagedWriteAccess::Clock;
    const bool speculative = database.collect_commit_metrics && members.size() > 1;
    const auto started = speculative ? Clock::now() : Clock::time_point{};
    auto group = [&]() -> Result<bool> {
        try {
            return try_publish_group(database, members, batch);
        } catch (const std::bad_alloc&) {
            // Checked durable publication performs no allocation after the armed boundary.
            return std::unexpected(Error{ErrorCode::limit, {}});
        }
    }();
    if (group && *group) {
        return;
    }
    if (!group && group.error().code != ErrorCode::limit && group.error().code != ErrorCode::busy &&
        group.error().code != ErrorCode::unsupported && group.error().code != ErrorCode::conflict) {
        for (auto* member : members) {
            const auto& error = group.error();
            auto outcome = detail::failure_with_optional_text(error.code, error.message);
            outcome.error().offset = error.offset;
            member->result = std::move(outcome);
        }
        return;
    }
    if (speculative) {
        batch.declined_group_ns = PagedWriteAccess::nanoseconds(Clock::now() - started);
    }
    for (auto* member : members) {
        // Bounded speculative admission declined before arm. Preserve each ordinary predecessor.
        try {
            member->result = publish_single(member->context, member->receipt, batch);
        } catch (const std::bad_alloc&) {
            member->result = std::unexpected(Error{ErrorCode::limit, {}});
        }
    }
}

/// Borrow the caller's context only while that caller waits for the leader's acknowledgement.
[[nodiscard]] Result<void> publish(std::unique_ptr<detail::TransactionState>& context,
                                   std::optional<CommitMetrics>* receipt = nullptr) {
    if (!may_group_commit(*context)) {
        return publish_single(context, receipt);
    }
    const auto owner = context->database;
    auto& database = *owner;
    auto& queue = database.group_commits;
    detail::GroupCommitRequest request{context, receipt};
    std::unique_lock lock(queue.mutex);
    if (queue.count == queue.waiting.size()) {
        lock.unlock();
        return publish_single(context, receipt);
    }
    if (database.collect_commit_metrics && queue.count == 0) {
        queue.first_enqueue = PagedWriteAccess::Clock::now();
    }
    queue.waiting[queue.count++] = &request;
#ifdef GLIFISTORE_VFS_FAULT_TESTING
    detail::group_commit_testing::observe_queued();
#endif
    using Phase = detail::GroupCommitQueue::Phase;
    const auto ready = [&] {
        if (queue.count == queue.waiting.size()) {
            return true;
        }
        return !database.enable_group_commit &&
               queue.count >= database.group_registrations.load(std::memory_order_relaxed);
    };
    if (queue.phase == Phase::collecting && ready()) {
        queue.waiting.front()->changed.notify_one();
    }
    request.changed.wait(lock, [&] {
        return request.complete || (queue.phase == Phase::idle && queue.waiting.front() == &request);
    });
    if (!request.complete) {
        queue.phase = Phase::collecting;
#ifdef GLIFISTORE_VFS_FAULT_TESTING
        lock.unlock();
        detail::group_commit_testing::observe_collect();
        lock.lock();
#endif
        request.changed.wait_for(lock, std::chrono::microseconds{200}, ready);
        const auto batch = queue.waiting;
        const auto members = std::span{batch}.first(queue.count);
        CommitSchedule capture{};
        if (database.collect_commit_metrics) {
            assert(members.size() <= detail::kMaxGroupCommitParticipants);
            capture.captured = static_cast<std::uint32_t>(members.size());
            capture.queue_ns =
                PagedWriteAccess::nanoseconds(PagedWriteAccess::Clock::now() - queue.first_enqueue);
            if (queue.last_capture_id < std::numeric_limits<std::uint64_t>::max()) {
                ++queue.last_capture_id;
                capture.capture_id = queue.last_capture_id;
            }
        }
        queue.waiting.fill(nullptr);
        queue.count = 0;
        queue.phase = Phase::publishing;
        lock.unlock();
        settle_group(database, members, capture);
        lock.lock();
        // A caller can destroy its stack request immediately after reacquiring this mutex.
        for (auto* member : members) {
            member->complete = true;
            if (member != &request) {
                member->changed.notify_one();
            }
        }
        queue.phase = Phase::idle;
        if (queue.count != 0) {
            queue.waiting.front()->changed.notify_one();
        }
    }
    return std::move(request.result);
}

using WorkingCatalog = detail::TransactionState::WorkingCatalog;

/// Keeps the hint only for a successfully retained bounded predicate history.
class GroupCandidateEvaluation {
  public:
    GroupCandidateEvaluation(detail::TransactionState& transaction, bool prospective) noexcept
        : transaction_(transaction) {
        if (prospective) {
            transaction_.register_group_candidate();
        } else {
            transaction_.release_group_registration();
        }
    }

    GroupCandidateEvaluation(const GroupCandidateEvaluation&) = delete;
    GroupCandidateEvaluation& operator=(const GroupCandidateEvaluation&) = delete;
    GroupCandidateEvaluation(GroupCandidateEvaluation&&) = delete;
    GroupCandidateEvaluation& operator=(GroupCandidateEvaluation&&) = delete;

    ~GroupCandidateEvaluation() noexcept {
        if (!transaction_.bounded_primary_writes_only) {
            transaction_.release_group_registration();
        }
    }

  private:
    detail::TransactionState& transaction_;
};

/// Owns a provisional written-table entry until the caller installs its candidate.
class WriteRegistration {
  public:
    WriteRegistration(detail::TransactionState& transaction, const std::string& table) {
        const auto [entry, inserted] = transaction.written_tables.insert(table);
        if (inserted) {
            pending_ = &transaction.written_tables;
            entry_ = entry;
        }
    }

    WriteRegistration(const WriteRegistration&) = delete;
    WriteRegistration& operator=(const WriteRegistration&) = delete;

    ~WriteRegistration() {
        if (pending_) [[unlikely]] {
            pending_->erase(entry_);
        }
    }

    void finish() noexcept {
        pending_ = nullptr;
    }

  private:
    decltype(detail::TransactionState::written_tables)* pending_ = nullptr;
    decltype(detail::TransactionState::written_tables)::iterator entry_{};
};

static_assert(std::is_nothrow_move_constructible_v<WorkingCatalog>);

/// Stages an append against the owning catalog before acquiring its writable rows.
[[nodiscard]] Result<std::optional<QueryResult>>
stage_append(detail::TransactionState& transaction, const detail::CatalogState& visible,
             const sql::Insert& insert, std::span<const Value> parameters, const QueryResult* selected) {
    const auto& working = transaction.working;
    const auto prior_extent = working ? working->validated_extent : visible.canonical_catalog_extent;
    if (!prior_extent) {
        return std::nullopt;
    }
    // A private lookup already identifies the writable table if this append is admitted.
    const auto editable =
        working ? working->catalog->tables.find(insert.table) : decltype(working->catalog->tables.begin()){};
    const auto found = working ? editable : visible.tables.find(insert.table);
    if (found == visible.tables.end()) {
        return std::nullopt;
    }
    const auto& table = found->second;
    const bool composite = !table.primary_key_columns.empty();
    const auto* composite_order = detail::checked_composite_key_order(table);
    const bool ordered_prefix =
        table.delta.empty() || (composite ? (composite_order && composite_order->ordered())
                                          : ((working && working->append_order_table == &table) ||
                                             detail::checked_ordered_memory_primary_key(table)));
    // An unchecked published prefix might need two scans if speculation fails.
    if (!working && !ordered_prefix &&
        (composite ? composite_order == nullptr : std::ranges::any_of(table.columns, &Column::primary_key))) {
        return std::nullopt;
    }
    auto* write_workers = transaction.database->enable_parallel_writes ? transaction.database.get() : nullptr;
    auto staged =
        detail::prepare_catalog_append(table, insert, parameters, ordered_prefix, write_workers, selected);
    if (!staged) {
        return std::unexpected(std::move(staged.error()));
    }
    if (!*staged) {
        return std::nullopt;
    }
    auto& batch = **staged;
    const auto row_count = detail::insert_row_count(insert, selected);
    const auto* borrowed = std::get_if<detail::AppendBatch::BorrowedCells>(&batch.rows);

    const auto remaining_cells = [&] {
        if (working && working->append_remaining_cells) {
            return *working->append_remaining_cells;
        }
        // Prior validation bounds all logical dimensions and their sum.
        std::size_t occupied = 0;
        for (const auto& [name, existing] : visible.tables) {
            const auto base_rows = existing.base ? existing.base->row_count : 0;
            occupied += (base_rows + existing.delta.size()) * existing.columns.size();
        }
        return detail::kMaxCells - occupied;
    }();
    const auto width = table.columns.size();
    if (row_count > remaining_cells / width) {
        return std::nullopt;
    }
    const auto extent =
        borrowed ? replace_catalog_bytes(*prior_extent, 0, borrowed->encoded_bytes)
                 : detail::measure_catalog_append(std::get<std::vector<Row>>(batch.rows), *prior_extent);
    if (!extent) {
        return std::nullopt;
    }

    auto candidate = working ? working->catalog : std::make_shared<detail::CatalogState>(visible);
    auto& target = working ? editable->second : candidate->tables.find(found->first)->second;
    auto identities = target.row_ids;
    if (auto appended = identities.append(row_count); !appended) {
        return std::unexpected(std::move(appended.error()));
    }
    WriteRegistration write{transaction, found->first};
    if (borrowed && borrowed->boxed) {
        // Own every cell before any destination row can change on an allocation failure.
        std::vector<Value> owned_cells(borrowed->cells.begin(), borrowed->cells.end());
        target.delta.append_checked_values(owned_cells, width);
    } else if (borrowed) {
        target.delta.append_checked_bigints(borrowed->cells, width);
    } else {
        target.delta.append(std::get<std::vector<Row>>(batch.rows));
    }
    target.row_ids = std::move(identities);
    detail::record_ordered_memory_primary_key(target);
    if (composite) {
        target.composite_key_order = std::move(batch.composite_key_order);
    }
    transaction.working.emplace(
        WorkingCatalog{.catalog = std::move(candidate),
                       .validated_extent = *extent,
                       .append_order_table = composite ? nullptr : &target,
                       .append_remaining_cells = remaining_cells - row_count * width});
    write.finish();
    QueryResult result;
    result.affected_rows = row_count;
    return result;
}

/// Stages a keyed edit and updates the catalog byte extent from the changed cells.
[[nodiscard]] Result<std::optional<QueryResult>> stage_logical_point(detail::TransactionState& transaction,
                                                                     const detail::CatalogState& visible,
                                                                     const sql::Update& update,
                                                                     std::span<const Value> parameters) try {
    const auto extent =
        transaction.working ? transaction.working->validated_extent : visible.canonical_catalog_extent;
    const auto found = visible.tables.find(update.table);
    if (!extent || found == visible.tables.end()) {
        return std::nullopt;
    }
    auto prepared = detail::prepare_memory_point(found->second, update, parameters);
    if (!prepared) {
        return std::unexpected(std::move(prepared.error()));
    }
    if (!*prepared) {
        return std::nullopt;
    }
    auto& edit = **prepared;
    auto next_extent = replace_catalog_bytes(*extent, edit.replaced_bytes, edit.replacement_bytes);
    if (!next_extent) {
        return std::unexpected(std::move(next_extent.error()));
    }

    const bool point_only = !transaction.working || transaction.working->memory_point_only;
    auto candidate =
        transaction.working ? transaction.working->catalog : std::make_shared<detail::CatalogState>(visible);
    WriteRegistration write{transaction, found->first};
    if (edit.row) {
        auto& target = candidate->tables.find(found->first)->second;
        if (target.base) {
            auto next = std::make_shared<detail::ColumnSegment>(*target.base);
            for (const auto& replacement : edit.edits()) {
                next->replace_bigint_cell(*edit.row, replacement.column,
                                          std::get<std::int64_t>(replacement.value));
            }
            target.base = std::move(next);
        } else if (target.delta.stores_bigints()) {
            const auto cells = target.delta.mutable_bigints_at(*edit.row);
            for (const auto& replacement : edit.edits()) {
                cells[replacement.column] = std::get<std::int64_t>(replacement.value);
            }
        } else {
            const auto replacements = edit.edits();
            target.delta.update_boxed_row(
                *edit.row, replacements.size(),
                [replacements](std::size_t i) noexcept { return replacements[i].column; },
                [replacements](std::size_t i) noexcept -> Value& { return replacements[i].value; });
        }
    }
    transaction.working.emplace(WorkingCatalog{
        .catalog = std::move(candidate), .validated_extent = *next_extent, .memory_point_only = point_only});
    write.finish();
    QueryResult result;
    result.affected_rows = edit.row.has_value() ? 1 : 0;
    return result;
} catch (const std::bad_alloc&) {

    return detail::failure_with_optional_text(ErrorCode::limit, "insufficient memory to stage point update");
}

/// Stages one ordered removal or a checked miss without traversing the survivors.
[[nodiscard]] Result<std::optional<QueryResult>> stage_logical_delete(detail::TransactionState& transaction,
                                                                      const detail::CatalogState& visible,
                                                                      const sql::Delete& statement,
                                                                      std::span<const Value> parameters) try {
    const auto& working = transaction.working;
    const auto extent = working ? working->validated_extent : visible.canonical_catalog_extent;
    const auto found = visible.tables.find(statement.table);
    if (!extent || found == visible.tables.end()) {
        return std::nullopt;
    }
    auto prepared = detail::prepare_memory_delete(found->second, statement, parameters);
    if (!prepared) {
        return std::unexpected(std::move(prepared.error()));
    }
    if (!*prepared) {
        return std::nullopt;
    }
    const auto& deletion = **prepared;
    const auto row = deletion.row;
    std::optional<detail::MemoryPrimaryKeyLookup> successor;
    std::optional<detail::MemoryKeyOrder> composite_successor;
    if (row) {
        if (!found->second.delta.can_erase_one()) {
            return std::nullopt;
        }
        if (found->second.primary_key_columns.empty()) {
            auto lookup = detail::prepare_primary_key_after_delete(found->second, *row);
            if (!lookup) {
                return std::unexpected(std::move(lookup.error()));
            }
            successor.emplace(std::move(*lookup));
        } else {
            if (!deletion.composite_rank) {
                return std::nullopt;
            }
            auto lookup =
                detail::prepare_composite_key_after_delete(found->second, *row, *deletion.composite_rank);
            if (!lookup) {
                return std::unexpected(std::move(lookup.error()));
            }
            composite_successor.emplace(std::move(*lookup));
        }
    }
    const auto next_extent = replace_catalog_bytes(*extent, deletion.removed_bytes, 0);
    if (!next_extent) {
        return std::unexpected(std::move(next_extent.error()));
    }

    const bool point_only = !working || working->memory_point_only;
    auto candidate = working ? working->catalog : std::make_shared<detail::CatalogState>(visible);
    WriteRegistration write{transaction, found->first};
    if (row) {
        auto& table = candidate->tables.find(found->first)->second;
        auto identities = table.row_ids;
        if (auto erased = identities.erase_one(*row); !erased) {
            return std::unexpected(std::move(erased.error()));
        }
        // The delta prepares its gap map and private block before installing either edit.
        if (!table.delta.erase_one(*row)) {
            return std::nullopt;
        }
        table.row_ids = std::move(identities);
        table.memory_primary_key = std::move(successor);
        table.composite_key_order = std::move(composite_successor);
    }
    transaction.working.emplace(WorkingCatalog{
        .catalog = std::move(candidate), .validated_extent = *next_extent, .memory_point_only = point_only});
    write.finish();
    QueryResult result;
    result.affected_rows = row.has_value() ? 1 : 0;
    return result;
} catch (const std::bad_alloc&) {

    return detail::failure_with_optional_text(ErrorCode::limit, "insufficient memory to stage point DELETE");
}

struct CachedStatement {
    std::string text;
    sql::Statement statement;
};

struct SyntaxLease {
    std::reference_wrapper<const sql::Statement> statement;
    std::shared_ptr<const CachedStatement> retained;

    /// Borrows the prepared syntax while its local or cached owner remains live.
    [[nodiscard]] const sql::Statement& get() const noexcept {
        return statement.get();
    }
};

struct StatementCache {
    std::shared_ptr<const CachedStatement> entry;
    std::optional<std::size_t> last_parse;
};

/// Bounds the retained INSERT syntax independently of the schema and bound values.
[[nodiscard]] bool bounded_positional_insert(const sql::Statement& statement) noexcept {
    constexpr std::size_t kMaxRetainedParameters = 512;
    const auto* insert = std::get_if<sql::Insert>(&statement);
    if (!insert || !insert->columns.empty() || insert->rows.empty()) {
        return false;
    }
    const auto width = insert->rows.front().size();
    if (width == 0 || insert->rows.size() > kMaxRetainedParameters / width) {
        return false;
    }
    std::size_t parameter = 0;
    for (const auto& row : insert->rows) {
        if (row.size() != width) {
            return false;
        }
        for (const auto& expression : row) {
            if (!expression || expression->kind != sql::Expression::Kind::parameter ||
                expression->parameter_index != parameter) {
                return false;
            }
            ++parameter;
        }
    }
    return true;
}

/// Reuses an exact SQL cache hit or parses syntax for local or cached ownership.
[[nodiscard]] Result<SyntaxLease> prepare_statement(const detail::DatabaseState& database,
                                                    const detail::StatementInput& source, bool read_only,
                                                    std::optional<sql::Statement>& local_owner) {
    if (database.poisoned.load(std::memory_order_acquire)) {
        return detail::failure_with_optional_text(ErrorCode::indeterminate,
                                                  "database requires close and reopen");
    }
    if (const auto* handle = std::get_if<std::shared_ptr<const detail::PreparedSyntax>>(&source.value)) {
        if (!*handle) {
            return detail::failure_with_optional_text(ErrorCode::closed, "prepared statement was moved");
        }
        const auto& syntax = (*handle)->statement;
        if (read_only && !std::holds_alternative<sql::Select>(syntax)) {
            return detail::failure_with_optional_text(ErrorCode::invalid_argument, "query requires SELECT");
        }
        return SyntaxLease{syntax, {}};
    }
    const auto input = std::get<std::string_view>(source.value);
    constexpr std::size_t kMaxRetainedSqlBytes = 1024;
    constexpr std::size_t kMaxRetainedPositionalBytes = 2048;
    StatementCache* cache = nullptr;
    if (input.size() <= kMaxRetainedPositionalBytes) {
        thread_local StatementCache local;
        cache = &local;
        if (cache->entry && cache->entry->text == input) {
            if (read_only && !std::holds_alternative<sql::Select>(cache->entry->statement)) {
                return detail::failure_with_optional_text(ErrorCode::invalid_argument,
                                                          "query requires SELECT");
            }
            return SyntaxLease{cache->entry->statement, cache->entry};
        }
    }
    auto statement = sql::parse(input);
    if (!statement) {
        return std::unexpected(std::move(statement.error()));
    }
    if (read_only && !std::holds_alternative<sql::Select>(*statement)) {
        return detail::failure_with_optional_text(ErrorCode::invalid_argument, "query requires SELECT");
    }
    if (cache && (input.size() <= kMaxRetainedSqlBytes || bounded_positional_insert(*statement))) {
        const auto fingerprint = std::hash<std::string_view>{}(input);
        if (std::exchange(cache->last_parse, fingerprint) == fingerprint &&
            std::ranges::all_of(input, [](char byte) { return static_cast<unsigned char>(byte) <= 0x7f; })) {
            // Non-ASCII whitespace classification can change with the calling thread's C locale.
            static_assert(std::is_nothrow_move_constructible_v<sql::Statement>);
            try {
                auto text = std::string(input);
                // Forward the statement after allocation so a failed promotion leaves it available.
                cache->entry =
                    std::make_shared<const CachedStatement>(std::move(text), std::move(*statement));
                return SyntaxLease{cache->entry->statement, cache->entry};
            } catch (const std::bad_alloc&) {
                // Optional retention does not change statement admission.
            }
        }
    }
    return SyntaxLease{local_owner.emplace(std::move(*statement)), {}};
}

/// Selects the available scan and pager paths for the borrowed catalog.
[[nodiscard]] Result<QueryResult>
read_catalog(detail::DatabaseState& database, const detail::CatalogState& visible, const sql::Select& select,
             std::span<const Value> parameters, bool published, detail::QueryPageState* page_state = nullptr,
             detail::SelectPurpose purpose = detail::SelectPurpose::execute) {
    auto* materialization_workers = database.enable_parallel_queries ? &database : nullptr;
    auto* scan_workers = database.enable_parallel_select_scans ? &database : nullptr;
    return detail::run_select(visible, select, parameters, materialization_workers, scan_workers,
                              published && static_cast<bool>(database.file), page_state, purpose,
                              database.enable_join_window_pruning);
}

using detail::read_withdrawal;

/// The queue mutex stays held from linking through every change of neighbor identity.
void unlink_reader(detail::PagedReadQueue& queue, detail::PagedReadWaiter& waiter) noexcept {
    assert(queue.waiting > 0 && !waiter.assigned);
    if (waiter.previous) {
        waiter.previous->next = waiter.next;
    } else {
        queue.head = waiter.next;
    }
    if (waiter.next) {
        waiter.next->previous = waiter.previous;
    } else {
        queue.tail = waiter.previous;
    }
    --queue.waiting;
    waiter.previous = nullptr;
    waiter.next = nullptr;
}

/// Transfer an actual grant under the queue mutex before acknowledging its next synchronous owner.
void handoff_reader(detail::PagedReadQueue& queue, std::size_t index) noexcept {
    if (!queue.head) {
        queue.available |= std::uint32_t{1} << index;
        return;
    }
    auto& next = *queue.head;
    unlink_reader(queue, next);
    next.assigned = index;
    if (next.interruptible) {
        next.interruptible->notify_one();
    } else {
        next.changed.notify_one();
    }
}

/// Claim a free lane or wait for the next release, never holding the file gate.
[[nodiscard]] std::expected<std::size_t, ErrorCode> acquire_read_lane(detail::PagedReadQueue& queue,
                                                                      const ReadAdmission* admission) try {
    std::unique_lock lock(queue.mutex);
    if (auto stop = read_withdrawal(admission)) {
        return std::unexpected(*stop);
    }
    if (queue.available != 0) {
        assert(!queue.head);
        const auto lane = static_cast<std::size_t>(std::countr_zero(queue.available));
        queue.available &= queue.available - 1;
        return lane;
    }

    if (queue.waiting >= queue.capacity) {
        return std::unexpected(ErrorCode::busy);
    }
    // Construct the private condition before linking. The owner remains here until the
    // releasing thread has unlinked, assigned and notified under the same mutex.
    detail::PagedReadWaiter waiter;
    if (admission && admission->stop.stop_possible()) {
        waiter.interruptible.emplace();
    }
    waiter.previous = queue.tail;
    if (queue.tail) {
        queue.tail->next = &waiter;
    } else {
        queue.head = &waiter;
    }
    queue.tail = &waiter;
    ++queue.waiting;
#ifdef GLIFISTORE_VFS_FAULT_TESTING
    detail::group_commit_testing::observe_queued();
#endif
    const auto granted = [&]() noexcept { return waiter.assigned.has_value(); };
    try {
        if (waiter.interruptible) {
            if (admission->deadline == std::chrono::steady_clock::time_point::max()) {
                waiter.interruptible->wait(lock, admission->stop, granted);
            } else {
                waiter.interruptible->wait_until(lock, admission->stop, admission->deadline, granted);
            }
        } else if (admission && admission->deadline != std::chrono::steady_clock::time_point::max()) {
            waiter.changed.wait_until(lock, admission->deadline, granted);
        } else {
            waiter.changed.wait(lock, granted);
        }
    } catch (...) {
        // The native wait has restored the queue mutex. Do not leave a stack link or lose a grant.
        if (waiter.assigned) {
            handoff_reader(queue, *waiter.assigned);
        } else {
            unlink_reader(queue, waiter);
        }
        throw;
    }
    if (waiter.assigned) {
        return *waiter.assigned;
    }
    unlink_reader(queue, waiter);
    return std::unexpected(admission->stop.stop_requested() ? ErrorCode::cancelled : ErrorCode::timed_out);
} catch (const std::bad_alloc&) {

    return std::unexpected(ErrorCode::limit);
} catch (const std::system_error&) {
    return std::unexpected(ErrorCode::busy);
}

/// Return an admitted lane only after shared file ownership and all cache borrows end.
class PagedReadLease {
  public:
    PagedReadLease(detail::PagedReadQueue& queue, std::size_t index) noexcept
        : queue_(queue), index_(index) {}

    PagedReadLease(const PagedReadLease&) = delete;
    PagedReadLease& operator=(const PagedReadLease&) = delete;

    ~PagedReadLease() noexcept {
        const std::lock_guard lock(queue_.mutex);
        handoff_reader(queue_, index_);
    }

    [[nodiscard]] std::size_t index() const noexcept {
        return index_;
    }

  private:
    detail::PagedReadQueue& queue_;
    std::size_t index_;
};

/// The native shared gate has no stop-aware wait. Only a contended guarded first borrow
/// needs a private sleeper. No file or queue lock is held during the bounded backoff.
[[nodiscard]] Result<void> await_initial_gate(const detail::DatabaseState& database,
                                              std::shared_lock<std::shared_mutex>& gate,
                                              const ReadAdmission& admission) try {
    if (gate.try_lock()) {
        return {};
    }
#ifdef GLIFISTORE_VFS_FAULT_TESTING
    detail::group_commit_testing::observe_gate_wait();
#endif
    if (auto reason = read_withdrawal(&admission)) {
        return std::unexpected(Error{*reason, {}});
    }
    using Clock = std::chrono::steady_clock;
    constexpr auto ceiling = std::chrono::microseconds{1024};
    auto pause = std::chrono::microseconds{32};
    std::mutex private_mutex;
    std::condition_variable_any interruptible;
    std::unique_lock lock(private_mutex);
    for (;;) {
        const auto now = Clock::now();
        const auto next = now > Clock::time_point::max() - pause ? Clock::time_point::max() : now + pause;
        const auto wake = std::min(admission.deadline, next);
        // Only a stop can notify this private wait. A timeout authorizes another probe, not a read.
        static_cast<void>(interruptible.wait_until(lock, admission.stop, wake, [] { return false; }));
        if (auto healthy = require_healthy_database(&database); !healthy) {
            return healthy;
        }
        if (auto reason = read_withdrawal(&admission)) {
            return std::unexpected(Error{*reason, {}});
        }
        if (gate.try_lock()) {
            return {};
        }
        pause = std::min(pause * 2, ceiling);
    }
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
} catch (const std::system_error&) {
    return detail::failure_with_optional_text(ErrorCode::busy, "durable read admission unavailable");
}

/// Admit one independent cache owner before acquiring shared access to the file authority.
template <typename T, typename Read>
    requires std::same_as<
        std::invoke_result_t<Read&, detail::PagedReadLane&, std::shared_lock<std::shared_mutex>&>, Result<T>>
[[nodiscard]] Result<T> with_paged_read(detail::DatabaseState& database, Read&& read,
                                        const ReadAdmission* admission = nullptr) {
    assert(database.paged_reads && database.max_workers != 0);
    const auto lanes = std::span{database.paged_reads.get(), database.max_workers};
    const auto index = acquire_read_lane(database.read_queue, admission);
    if (!index) {
        if (auto healthy = require_healthy_database(&database); !healthy) {
            return std::unexpected(std::move(healthy.error()));
        }
        if (index.error() == ErrorCode::busy) {
            return detail::failure_with_optional_text(ErrorCode::busy, "durable read admission unavailable");
        }
        return std::unexpected(Error{index.error(), {}});
    }
    const PagedReadLease lease(database.read_queue, *index);
    assert(lease.index() < lanes.size());
    if (admission) {
        if (auto healthy = require_healthy_database(&database); !healthy) {
            return std::unexpected(std::move(healthy.error()));
        }
        if (auto reason = read_withdrawal(admission)) {
            return std::unexpected(Error{*reason, {}});
        }
    }
#ifdef GLIFISTORE_VFS_FAULT_TESTING
    // A reserved lane holds neither admission nor file locks. Permit a deterministic publication here.
    detail::group_commit_testing::observe_lane_granted();
#endif
    std::shared_lock file_lock(database.commit_mutex, std::defer_lock);
    if (admission && admission->check_execution &&
        (admission->stop.stop_possible() ||
         admission->deadline != std::chrono::steady_clock::time_point::max())) {
        if (auto acquired = await_initial_gate(database, file_lock, *admission); !acquired) {
            if (auto healthy = require_healthy_database(&database); !healthy) {
                return std::unexpected(std::move(healthy.error()));
            }
            return std::unexpected(std::move(acquired.error()));
        }
    } else {
        file_lock.lock();
    }
    auto& lane = lanes[lease.index()];
    if (lease.index() != 0) {
        lane.scalar.bindings.inherit_constructions(lanes.front().scalar.bindings);
    }
    return std::invoke(read, lane, file_lock);
}

/// A null retained root requests one fresh autocommit snapshot after lane and file admission.
[[nodiscard]] Result<QueryResult>
read_paged_select(detail::DatabaseState& database, std::shared_ptr<const storage::paged::RootEpoch> retained,
                  const sql::Select& select, std::span<const Value> parameters,
                  detail::QueryPageState* page_state, const detail::PagedSelectOverlay* overlay = nullptr,
                  const ReadAdmission* admission = nullptr,
                  detail::SelectPurpose purpose = detail::SelectPurpose::execute) {
    assert(!overlay || retained);
    return with_paged_read<QueryResult>(
        database,
        [&](detail::PagedReadLane& lane,
            std::shared_lock<std::shared_mutex>& file_gate) -> Result<QueryResult> {
            assert(database.file);
            if (auto healthy = require_healthy_database(&database); !healthy) {
                return std::unexpected(std::move(healthy.error()));
            }
            if (auto reason = read_withdrawal(admission)) {
                return std::unexpected(Error{*reason, {}});
            }
            auto snapshot = std::move(retained);
            if (!snapshot) {
                auto current = database.paged_current.snapshot();
                if (!current) {
                    return std::unexpected(std::move(current.error()));
                }
                snapshot = (*current)->epoch;
            }
            if (auto admitted = detail::validate_select_parameters(parameters); !admitted) {
                return std::unexpected(std::move(admitted.error()));
            }
            detail::PagedSelectGate gate{file_gate, database.poisoned, database.writer_waiting, 0,
                                         admission && admission->check_execution ? admission : nullptr};
            if (overlay || !detail::supports_paged_select(select)) {
                return detail::run_paged_query(
                    *database.file, std::move(snapshot), select, parameters, lane.joins, lane.scalar.ranges,
                    lane.scalar.bindings, database.relational_rows, page_state, overlay,
                    overlay ? nullptr : &gate, purpose, database.enable_join_window_pruning);
            }
            constexpr auto request_limit = std::uint64_t{1} << 22;
            auto cursor = detail::PagedTableCursor::open(
                snapshot, select.table, *database.file,
                {.max_page_reads = request_limit, .max_row_visits = request_limit}, &lane.scalar.bindings);
            if (!cursor) {
                return std::unexpected(std::move(cursor.error()));
            }
            return detail::run_paged_select(*cursor, select, parameters, *snapshot, lane.scalar, page_state,
                                            &gate, purpose);
        },
        admission);
}

/// Evaluate an autocommit query from a committed generation.
[[nodiscard]] Result<QueryResult>
read_autocommit(detail::DatabaseState& database, const sql::Select& select, std::span<const Value> parameters,
                detail::QueryPageState* page_state, const ReadAdmission* admission = nullptr,
                detail::SelectPurpose purpose = detail::SelectPurpose::execute) {
    if (database.paged_sql) {
        return read_paged_select(database, nullptr, select, parameters, page_state, nullptr, admission,
                                 purpose);
    }
    auto snapshot = pin_catalog(&database);
    if (!snapshot) {
        return std::unexpected(std::move(snapshot.error()));
    }
    return read_catalog(database, **snapshot, select, parameters, true, nullptr, purpose);
}

/// Acquire a private write owner under the retained root and shared file access.
[[nodiscard]] Result<void> prepare_paged_working(detail::TransactionState& transaction) {
    auto& database = *transaction.database;
    if (auto healthy = require_healthy_database(&database); !healthy) {
        return healthy;
    }
    if (!transaction.paged_working) {
        const std::lock_guard checkpoint_lock(database.paged_checkpoint_mutex);
        const auto* extent = database.paged_catalog_extent ? &*database.paged_catalog_extent : nullptr;
        auto working = detail::PagedWorkingCatalog::open(*database.file, transaction.paged_snapshot, extent,
                                                         &database.paged_checkpoint);
        if (!working) {
            return std::unexpected(std::move(working.error()));
        }
        transaction.paged_working = std::move(*working);
    }
    return {};
}

/// Acknowledge one prepared mutation and publish only its checked durable generation.
[[nodiscard]] Result<void> publish_paged_mutation(detail::DatabaseState& database,
                                                  detail::PagedCatalogCommitPlan& plan,
                                                  PagedWriteAccess& access, CommitSchedule batch) {
    auto prepared = prepare_paged_generation();
    if (!prepared) {
        return std::unexpected(std::move(prepared.error()));
    }
    // The physical owner can drop and reacquire this borrowed gate during checked transfer.
    const auto schedule = access.schedule(batch);
    const auto generation = plan.target().generation;
    prepared->owner->complete_placement = plan.complete_placement();
    prepared->owner->placed_columns = plan.placed_columns();
    if (const auto changed = plan.placement_changes(); changed.any()) {
        // Qualified writers preserve requested layouts and every unlisted descriptor.
        // Borrow the prior SQL owner only until transfer starts, without pinning its epoch.
        const auto& prior = database.paged_current.current_for_writer();
        if (prior->epoch && prior->epoch == database.file->published_epoch_for_writer() &&
            database.file->owns_epoch_owner(prior->epoch) && prior->epoch->anchor() == plan.base() &&
            plan.target().identity == plan.base().identity && generation > plan.base().generation &&
            generation - plan.base().generation == 1) {
            prepared->owner->placed_columns = prior->placed_columns & ~changed;
            if (prior->complete_placement && (changed & *prior->complete_placement) == changed) {
                prepared->owner->complete_placement = prior->complete_placement;
            }
        }
    }
    const PagedWriterDemand returning(database.writer_waiting);
    auto committed = detail::publish_paged_catalog(*database.file, std::move(plan),
                                                   &database.paged_reads[0].scalar.bindings, &access.gate());
    assert(access.gate().owns_lock());
    if (!committed) {
        if (committed.error().code == ErrorCode::indeterminate) {
            database.poisoned.store(true, std::memory_order_release);
        }
        return committed;
    }
    std::move(*prepared).publish(database);
    if (database.collect_commit_metrics) {
        database.schedule_generation = generation;
        database.schedule = schedule;
    }
    return {};
}

/// Acquire exact accounting under the writer lock without extending the published root's lifetime.
[[nodiscard]] Result<detail::PagedCatalogExtent*>
current_paged_catalog_extent(detail::DatabaseState& database, const storage::paged::Anchor& anchor) {
    auto& cached = database.paged_catalog_extent;
    if (!cached || cached->anchor != anchor) {
        // Exclusive file access excludes private checkpoint replacement. Borrow only for this copy.
        if (const auto* measured = detail::current_measured_extent(*database.file, database.paged_checkpoint);
            measured && measured->anchor == anchor) {
            auto owned = *measured;
            cached.emplace(std::move(owned));
            return &*cached;
        }
        auto extent = detail::measure_paged_catalog(*database.file);
        if (!extent) {
            return std::unexpected(std::move(extent.error()));
        }
        if (extent->anchor != anchor) {
            return detail::failure_with_optional_text(ErrorCode::corruption, "paged catalog proof differs");
        }
        cached.emplace(std::move(*extent));
    }
    return &*cached;
}

/// Delegate an unavailable logical proof while retaining definite file transfer failures.
[[nodiscard]] bool needs_ordinary_catalog_proof(ErrorCode code) noexcept {
    return code == ErrorCode::unsupported || code == ErrorCode::limit || code == ErrorCode::corruption;
}

/// Evaluate, admit and publish a keyless append from the exact current V3 owner.
[[nodiscard]] Result<std::optional<QueryResult>> try_paged_insert(detail::TransactionState& transaction,
                                                                  const sql::Insert& statement,
                                                                  std::span<const Value> parameters) {
    auto& database = *transaction.database;
    PagedWriteAccess access(database);
    if (auto healthy = require_healthy_database(&database); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    const auto anchor = database.file->anchor();
    if (!anchor) {
        return std::unexpected(anchor.error());
    }
    if (*anchor != transaction.paged_snapshot->anchor()) {
        return std::nullopt;
    }
    const auto cursor =
        detail::PagedTableCursor::open(transaction.paged_snapshot, statement.table, *database.file);
    if (!cursor) {
        // Ordinary recovery resolves a missing table or a failed old-catalog proof in its own order.
        if (cursor.error().code == ErrorCode::invalid_argument ||
            needs_ordinary_catalog_proof(cursor.error().code)) {
            return std::nullopt;
        }
        return std::unexpected(cursor.error());
    }
    const auto& schema = cursor->schema();
    if (!schema.primary_key_columns.empty() || std::ranges::any_of(schema.columns, &Column::primary_key)) {
        return std::nullopt;
    }
    auto proof = current_paged_catalog_extent(database, *anchor);
    if (!proof) {
        // The complete catalog recovery path orders failures in an unproved old generation.
        if (needs_ordinary_catalog_proof(proof.error().code)) {
            return std::nullopt;
        }
        return std::unexpected(std::move(proof.error()));
    }
    auto& cached = **proof;
    const auto found =
        std::ranges::find(cached.tables, cursor->table_id(), &detail::PagedCatalogTableExtent::table_id);
    if (found == cached.tables.end()) {
        return detail::failure_with_optional_text(ErrorCode::corruption,
                                                  "paged INSERT catalog proof differs");
    }
    if (auto admitted = detail::validate_select_parameters(parameters); !admitted) {
        return std::unexpected(std::move(admitted.error()));
    }
    // The writer still owns the exact base and accounting proof. Input evaluation
    // uses only the retained schema, arguments and private scratch; no active-file
    // or reader-cache mutation occurs until exclusive access is reacquired.
    access.gate().unlock();
    auto rows = detail::prepare_paged_insert(schema, found->rows, statement, parameters);
    if (!rows) {
        return std::unexpected(std::move(rows.error()));
    }
    const auto added_rows = statement.rows.size();
    if (added_rows > std::numeric_limits<std::uint64_t>::max() - cursor->row_id_high_water()) {
        return detail::failure_with_optional_text(ErrorCode::limit, "SQL row identity exhausted");
    }
    // The evaluator has admitted the entire table's width and row count under the cell cap.
    const auto cells = added_rows * schema.columns.size();
    const auto bytes = rows->encoded_bytes();
    const auto suffix =
        std::span{cached.tables}.subspan(static_cast<std::size_t>(found - cached.tables.begin()));
    for (const auto& table : suffix) {
        if (cells > detail::kMaxCells - table.cumulative_cells) {
            return detail::failure_with_optional_text(ErrorCode::limit, "catalog row or cell limit exceeded");
        }
        if (bytes > detail::kMaxCatalogBytes - table.cumulative_bytes) {
            return detail::failure_with_optional_text(ErrorCode::limit,
                                                      "catalog resident data exceeds 320 MiB limit");
        }
    }
    if (auto failure = rows->take_staging_error()) {
        return std::unexpected(std::move(*failure));
    }
    auto plan = detail::plan_catalog_paged_insert(*database.file, transaction.paged_snapshot, statement.table,
                                                  found->rows, added_rows, [&rows] { return rows->next(); });
    if (!plan) {
        return std::unexpected(plan.error());
    }
    // The checked locator walk and private images need no reader binding or checkpoint cache.
    access.lock();
    if (auto published = publish_paged_mutation(database, *plan, access); !published) {
        return std::unexpected(std::move(published.error()));
    }
    cached.anchor = plan->target();
    cached.cells += cells;
    cached.bytes += bytes;
    found->rows += added_rows;
    for (auto& table : suffix) {
        table.cumulative_cells += cells;
        table.cumulative_bytes += bytes;
    }
    QueryResult result;
    result.affected_rows = added_rows;
    return std::optional<QueryResult>(std::in_place, std::move(result));
}

/// Publish one checked schema and keep the accounting of the unchanged tables.
[[nodiscard]] Result<std::optional<QueryResult>> try_paged_create(detail::TransactionState& transaction,
                                                                  const sql::CreateTable& statement,
                                                                  std::span<const Value> parameters) {
    auto& database = *transaction.database;
    PagedWriteAccess access(database);
    if (auto healthy = require_healthy_database(&database); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    const auto anchor = database.file->anchor();
    if (!anchor) {
        return std::unexpected(anchor.error());
    }
    if (*anchor != transaction.paged_snapshot->anchor()) {
        return std::nullopt;
    }
    auto proof = current_paged_catalog_extent(database, *anchor);
    if (!proof) {
        if (needs_ordinary_catalog_proof(proof.error().code)) {
            return std::nullopt;
        }
        return std::unexpected(std::move(proof.error()));
    }
    auto& cached = **proof;
    const auto metadata = detail::read_paged_catalog_metadata(
        *database.file, {.schema_bytes = detail::kMaxCatalogBytes + 4 * detail::kMaxColumns});
    if (!metadata) {
        return std::unexpected(metadata.error());
    }
    if (!std::ranges::equal(cached.tables, metadata->tables, {}, &detail::PagedCatalogTableExtent::table_id,
                            &detail::PagedCatalogTableReference::table_id)) {
        return detail::failure_with_optional_text(ErrorCode::corruption,
                                                  "paged CREATE catalog proof differs");
    }
    const auto position = std::ranges::lower_bound(metadata->tables, statement.table, {},
                                                   &detail::PagedCatalogTableReference::name);
    const bool exists = position != metadata->tables.end() && position->name == statement.table;
    const auto prepared = detail::prepare_paged_create(statement, parameters, cached.tables.size(), exists);
    if (!prepared) {
        return std::unexpected(prepared.error());
    }
    if (!prepared->canonical_catalog_extent ||
        *prepared->canonical_catalog_extent < detail::kCatalogEnvelopeBytes) {
        return detail::failure_with_optional_text(ErrorCode::corruption, "paged CREATE schema proof differs");
    }
    const auto header = *prepared->canonical_catalog_extent - detail::kCatalogEnvelopeBytes;
    if (header > detail::kMaxCatalogBytes - cached.bytes) {
        return detail::failure_with_optional_text(ErrorCode::limit,
                                                  "catalog resident data exceeds 320 MiB limit");
    }
    const auto index = static_cast<std::size_t>(position - metadata->tables.begin());
    const auto prefix_cells = index == 0 ? 0 : cached.tables[index - 1].cumulative_cells;
    const auto prefix_bytes =
        index == 0 ? detail::kCatalogEnvelopeBytes : cached.tables[index - 1].cumulative_bytes;
    cached.tables.reserve(cached.tables.size() + 1);
    std::uint64_t issued = 0;
    auto plan =
        detail::plan_catalog_paged_create(*database.file, *transaction.paged_snapshot, *prepared, issued);
    if (!plan) {
        return std::unexpected(plan.error());
    }
    if (auto published = publish_paged_mutation(database, *plan, access); !published) {
        return std::unexpected(std::move(published.error()));
    }
    cached.tables.insert(cached.tables.begin() + static_cast<std::ptrdiff_t>(index),
                         {issued, 0, prefix_cells, prefix_bytes + header});
    for (auto& table : std::span{cached.tables}.subspan(index + 1)) {
        table.cumulative_bytes += header;
    }
    cached.anchor = plan->target();
    cached.bytes += header;
    return std::optional<QueryResult>(std::in_place);
}

/// Borrow no checkpoint owner past this copy. The exclusive file gate serializes cache replacement.
[[nodiscard]] std::optional<detail::PagedCatalogExtent>
copy_current_measurement(detail::DatabaseState& database, const storage::paged::Anchor& base) noexcept try {
    const auto* measured = detail::current_measured_extent(*database.file, database.paged_checkpoint);
    if (measured && measured->anchor == base) {
        return *measured;
    }
    return std::nullopt;
} catch (const std::bad_alloc&) {

    // Optional reuse cannot replace an ordinary statement or maintenance outcome.
    return std::nullopt;
}

/// Retain numeric accounting only. Never transfer an ordinal proof to a rewritten directory.
void account_direct_rewrite(detail::PagedCatalogExtent& extent,
                            const detail::PagedCatalogCommitPlan::DirectMutation& change,
                            const storage::paged::Anchor& target) noexcept {
    const auto table =
        std::ranges::find(extent.tables, change.table_id, &detail::PagedCatalogTableExtent::table_id);
    if (table == extent.tables.end() || table->rows != change.visited || change.removed > table->rows ||
        change.width == 0 || change.width > detail::kMaxColumns ||
        change.removed_bytes > detail::kMaxCatalogBytes) {
        return;
    }
    if (change.removed > detail::kMaxCells / change.width) {
        return;
    }
    const auto cells = change.removed * change.width;
    const auto bytes = change.removed_bytes;
    const auto suffix =
        std::span{extent.tables}.subspan(static_cast<std::size_t>(table - extent.tables.begin()));
    if (bytes < cells || (cells == 0 && bytes != 0) || cells > extent.cells || bytes > extent.bytes ||
        cells > table->cumulative_cells || bytes > table->cumulative_bytes) {
        return;
    }
    // In a checked extent all later prefixes are at least the reached prefix.
    for (auto& entry : suffix) {
        entry.cumulative_cells -= cells;
        entry.cumulative_bytes -= bytes;
    }
    extent.cells -= cells;
    extent.bytes -= bytes;
    table->rows -= change.removed;
    table->ranked_directory = {};
    extent.anchor = target;
}

/// Run one admitted durable mutation without installing a resident SQL catalog.
template <typename Mutation>
    requires(std::same_as<Mutation, sql::Delete> || std::same_as<Mutation, sql::Update>)
[[nodiscard]] Result<std::optional<QueryResult>> try_paged_mutation(detail::TransactionState& transaction,
                                                                    const Mutation& statement,
                                                                    std::span<const Value> parameters) {
    auto& database = *transaction.database;
    // The direct planners check their retained root under the sole writer. Source scans and
    // successor construction use checked positional reads and private scratch only.
    PagedWriteAccess access(database, std::defer_lock);
    if (auto healthy = require_healthy_database(&database); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    QueryResult result;
    auto plan = [&] {
        if constexpr (std::same_as<Mutation, sql::Delete>) {
            return detail::plan_catalog_paged_delete(*database.file, transaction.paged_snapshot, statement,
                                                     parameters, result.affected_rows);
        } else {
            return detail::plan_catalog_paged_update(*database.file, transaction.paged_snapshot, statement,
                                                     parameters, result.affected_rows);
        }
    }();
    if (!plan) {
        return std::unexpected(std::move(plan.error()));
    }
    if (!*plan) {
        return std::nullopt;
    }
    // The optional census below can borrow mutable checkpoint state. Close the read window first.
    access.lock();
    // Do not pay for a missing census here. The optional copy and all allocation precede arm.
    const auto change = (**plan).direct_mutation();
    auto& extent = database.paged_catalog_extent;
    const bool exact = extent && extent->anchor == (**plan).base();
    auto candidate = change && !exact ? copy_current_measurement(database, (**plan).base()) : std::nullopt;
    if (auto published = publish_paged_mutation(database, **plan, access); !published) {
        return std::unexpected(std::move(published.error()));
    }
    if (change && (exact || candidate)) {
        if (candidate) {
            static_assert(std::is_nothrow_move_constructible_v<detail::PagedCatalogExtent>);
            extent.emplace(std::move(*candidate));
        }
        account_direct_rewrite(*extent, *change, (**plan).target());
    }
    static_assert(std::is_nothrow_move_constructible_v<QueryResult>);
    return std::optional<QueryResult>(std::in_place, std::move(result));
}

/// Evaluate borrowed syntax whose local or shared owner outlives this call.
[[nodiscard]] Result<QueryResult> evaluate_prepared(detail::TransactionState* transaction,
                                                    const sql::Statement& parsed,
                                                    std::span<const Value> parameters,
                                                    bool* autocommit_published,
                                                    detail::QueryPageState* page_state) {
    const auto bounded_primary_writes_only = transaction->bounded_primary_writes_only;
    // Any database-dependent attempt closes the finer validation route until its bounded predicate is proven.
    transaction->bounded_primary_writes_only = false;
    const auto read_source = [&](const sql::Select& select,
                                 detail::QueryPageState* pages) -> Result<QueryResult> {
        transaction->release_group_registration();
        if (auto observed = observe_select(transaction->observed_tables, select); !observed) {
            return std::unexpected(std::move(observed.error()));
        }
        if (transaction->paged_working && !transaction->paged_working->empty()) {
            const detail::PagedSelectOverlay overlay =
                [working = transaction->paged_working.get()](std::string_view name) {
                    return working->select_table(name);
                };
            return read_paged_select(*transaction->database, transaction->paged_snapshot, select, parameters,
                                     pages, &overlay);
        }
        if (transaction->paged_snapshot) {
            return read_paged_select(*transaction->database, transaction->paged_snapshot, select, parameters,
                                     pages);
        }
        const auto& visible = transaction->working ? *transaction->working->catalog : *transaction->snapshot;
        return read_catalog(*transaction->database, visible, select, parameters, !transaction->working,
                            pages);
    };
    if (const auto* select = std::get_if<sql::Select>(&parsed)) {
        return read_source(*select, page_state);
    }
    // Drain the pinned read (including private replacements) before acquiring the target lane.
    // The result owns every cell through append admission and any ordinary fallback.
    const auto* insert = std::get_if<sql::Insert>(&parsed);
    std::optional<QueryResult> source;
    if (insert && insert->query) {
        auto answer = read_source(*insert->query, nullptr);
        if (!answer) {
            return std::unexpected(std::move(answer.error()));
        }
        source.emplace(std::move(*answer));
        parameters = {};
    }
    const auto* selected = source ? &*source : nullptr;
    const auto* prospective_update = std::get_if<sql::Update>(&parsed);
    const auto* prospective_erase = std::get_if<sql::Delete>(&parsed);
    const GroupCandidateEvaluation group_candidate(
        *transaction, transaction->paged_snapshot && bounded_primary_writes_only &&
                          ((prospective_update && prospective_update->where) ||
                           (prospective_erase && prospective_erase->where)));
    if (autocommit_published && !selected && transaction->paged_snapshot) {
        auto result = std::visit(
            [&](const auto& mutation) -> Result<std::optional<QueryResult>> {
                using Mutation = std::remove_cvref_t<decltype(mutation)>;
                if constexpr (std::same_as<Mutation, sql::CreateTable>) {
                    return try_paged_create(*transaction, mutation, parameters);
                } else if constexpr (std::same_as<Mutation, sql::Insert>) {
                    return try_paged_insert(*transaction, mutation, parameters);
                } else if constexpr (std::same_as<Mutation, sql::Update> ||
                                     std::same_as<Mutation, sql::Delete>) {
                    if (transaction->requests_group_preparation() && mutation.where &&
                        mutation.where->kind == sql::Expression::Kind::binary &&
                        mutation.where->name == "=") {
                        if constexpr (std::same_as<Mutation, sql::Update>) {
                            return std::nullopt;
                        } else if (mutation.where->children.size() == 2) {
                            // Retain the direct pair and general DELETE paths.
                            const auto& left = mutation.where->children.front();
                            const auto& right = mutation.where->children.back();
                            const auto column_argument = [](const sql::Expr& column,
                                                            const sql::Expr& argument) {
                                return column && argument && column->kind == sql::Expression::Kind::column &&
                                       (argument->kind == sql::Expression::Kind::literal ||
                                        argument->kind == sql::Expression::Kind::parameter);
                            };
                            if (column_argument(left, right) || column_argument(right, left)) {
                                return std::nullopt;
                            }
                        }
                    }
                    return try_paged_mutation(*transaction, mutation, parameters);
                }
                return std::nullopt;
            },
            parsed);
        if (!result) {
            return std::unexpected(std::move(result.error()));
        }
        if (*result) {
            *autocommit_published = true;
            return std::move(**result);
        }
    }
    const auto& table = std::visit([](const auto& ast) -> const std::string& { return ast.table; }, parsed);
    if (transaction->paged_snapshot) {
        return with_paged_read<QueryResult>(
            *transaction->database,
            [&](detail::PagedReadLane& lane, std::shared_lock<std::shared_mutex>&) -> Result<QueryResult> {
                if (auto ready = prepare_paged_working(*transaction); !ready) {
                    return std::unexpected(std::move(ready.error()));
                }
                if (auto observed = observe(transaction->observed_tables, table); !observed) {
                    return std::unexpected(std::move(observed.error()));
                }
                bool bounded_primary = false;
                auto result = transaction->paged_working->stage(parsed, parameters, lane.scalar.bindings,
                                                                &bounded_primary, selected);
                if (result && !selected && bounded_primary && bounded_primary_writes_only) {
                    transaction->bounded_primary_writes_only = true;
                }
                return result;
            });
    }
    const auto& visible = transaction->working ? *transaction->working->catalog : *transaction->snapshot;
    if (auto observed = observe(transaction->observed_tables, table); !observed) {
        return std::unexpected(std::move(observed.error()));
    }
    if (insert) {
        if (selected && selected->rows.empty()) {
            const auto target = visible.tables.find(table);
            if (target == visible.tables.end()) {
                return std::unexpected(Error{ErrorCode::invalid_argument, "unknown table: " + table});
            }
            if (auto bound =
                    detail::validate_empty_insert(*insert, target->second.columns, selected->columns.size());
                !bound) {
                return std::unexpected(std::move(bound.error()));
            }
            return QueryResult{};
        }
        auto appended = stage_append(*transaction, visible, *insert, parameters, selected);
        if (!appended) {
            return std::unexpected(std::move(appended.error()));
        }
        if (*appended) {
            return std::move(**appended);
        }
    }
    if (const auto* update = std::get_if<sql::Update>(&parsed)) {
        auto staged = stage_logical_point(*transaction, visible, *update, parameters);
        if (!staged) {
            return std::unexpected(std::move(staged.error()));
        }
        if (*staged) {
            return std::move(**staged);
        }
    }
    if (const auto* deletion = std::get_if<sql::Delete>(&parsed)) {
        auto staged = stage_logical_delete(*transaction, visible, *deletion, parameters);
        if (!staged) {
            return std::unexpected(std::move(staged.error()));
        }
        if (*staged) {
            return std::move(**staged);
        }
    }

    // A failed statement leaves both the snapshot and earlier successful statements untouched.
    auto candidate = std::make_shared<detail::CatalogState>(visible);
    auto* write_workers =
        transaction->database->enable_parallel_writes ? transaction->database.get() : nullptr;
    auto result = detail::run_statement(*candidate, parsed, parameters, write_workers, selected);
    if (!result) {
        return result;
    }
    auto valid = detail::validate_memory_catalog(*candidate, table);
    if (!valid) {
        return std::unexpected(std::move(valid.error()));
    }
    // Allocate the write-set entry before installing the successful candidate.
    WriteRegistration write{*transaction, table};
    transaction->working.emplace(WorkingCatalog{std::move(candidate), *valid});
    write.finish();
    return result;
}

/// Binds the statement to a transaction view and stages only validated mutations.
[[nodiscard]] Result<QueryResult> evaluate(detail::TransactionState* transaction,
                                           const detail::StatementInput& input,
                                           std::span<const Value> parameters, bool read_only,
                                           bool* autocommit_published = nullptr,
                                           detail::QueryPageState* page_state = nullptr) try {
    if (!transaction) {
        return detail::failure_with_optional_text(ErrorCode::closed, "transaction is inactive");
    }
    std::optional<sql::Statement> local_owner;
    auto statement = prepare_statement(*transaction->database, input, read_only, local_owner);
    if (!statement) {
        return std::unexpected(std::move(statement.error()));
    }
    return evaluate_prepared(transaction, statement->get(), parameters, autocommit_published, page_state);
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Visits the requested column range in base-then-delta order.
template <typename Visit>
    requires std::invocable<Visit&, std::size_t, const Value&>
void visit_consolidation_cells(const detail::Table& table, std::size_t column, detail::WorkRange range,
                               Visit visit) {
    const auto base_rows = table.base ? table.base->row_count : 0;
    const auto base_end = std::min(range.end, base_rows);
    Value scratch;
    for (auto index = range.begin; index < base_end; ++index) {
        visit(index, table.base->read_cell(index, column, scratch));
    }
    for (auto index = std::max(range.begin, base_rows); index < range.end; ++index) {
        visit(index, table.delta.read_cell(index - base_rows, column, scratch));
    }
}

/// Visits a checked NOT NULL BIGINT without boxing an already dense source cell.
template <typename Visit>
    requires std::invocable<Visit&, std::size_t, std::int64_t>
void visit_consolidation_bigints(const detail::Table& table, std::size_t column, detail::WorkRange range,
                                 Visit visit) {
    const auto base_rows = table.base ? table.base->row_count : 0;
    const auto base_end = std::min(range.end, base_rows);
    if (range.begin < base_end) {
        const auto integers = table.base->bigint_cells(column);
        if (integers.empty()) {
            const auto& cells = table.base->columns[column];
            for (auto index = range.begin; index < base_end; ++index) {
                visit(index, std::get<std::int64_t>(cells[index]));
            }
        } else {
            for (auto index = range.begin; index < base_end; ++index) {
                visit(index, integers[index]);
            }
        }
    }
    const auto delta_begin = std::max(range.begin, base_rows);
    if (table.delta.stores_bigints()) {
        const auto width = table.columns.size();
        for (auto index = delta_begin; index < range.end;) {
            // Resolve one visible run per block or gap, then consume only this job's slice.
            const auto cells = table.delta.bigint_block_at(index - base_rows);
            const auto end = index + std::min(cells.size() / width, range.end - index);
            for (auto offset = column; index < end; offset += width) {
                visit(index++, cells[offset]);
            }
        }
    } else {
        for (auto index = delta_begin; index < range.end; ++index) {
            visit(index, std::get<std::int64_t>(table.delta[index - base_rows][column]));
        }
    }
}

/// Runs read-only syntax against a pinned publication.
[[nodiscard]] Result<QueryResult>
query_database(detail::DatabaseState* database, const detail::StatementInput& input,
               std::span<const Value> parameters, detail::QueryPageState* page_state = nullptr,
               const ReadAdmission* admission = nullptr,
               detail::SelectPurpose purpose = detail::SelectPurpose::execute) try {
    if (auto healthy = require_healthy_database(database); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    if (auto reason = read_withdrawal(admission)) {
        return std::unexpected(Error{*reason, {}});
    }
    std::shared_ptr<const detail::CatalogState> snapshot;
    if (!database->paged_sql) {
        auto pinned = pin_catalog(database);
        if (!pinned) {
            return std::unexpected(std::move(pinned.error()));
        }
        snapshot = std::move(*pinned);
    }
    std::optional<sql::Statement> local_owner;
    auto statement = prepare_statement(*database, input, true, local_owner);
    if (!statement) {
        return std::unexpected(std::move(statement.error()));
    }
    const auto& select = std::get<sql::Select>(statement->get());
    if (auto reason = read_withdrawal(admission)) {
        return std::unexpected(Error{*reason, {}});
    }
    auto result = snapshot ? read_catalog(*database, *snapshot, select, parameters, true, nullptr, purpose)
                           : read_autocommit(*database, select, parameters, page_state, admission, purpose);
    if (result && admission && admission->check_execution) {
        if (auto reason = read_withdrawal(admission)) {
            return std::unexpected(Error{*reason, {}});
        }
    }
    return result;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace

bool PreparedStatement::read_only() const noexcept {
    return syntax_ && std::holds_alternative<sql::Select>(syntax_->statement);
}

std::size_t PreparedStatement::parameter_count() const noexcept {
    return syntax_ ? syntax_->markers : 0;
}

Result<PreparedStatement> Database::prepare(std::string_view input) const try {
    if (auto healthy = require_healthy_database(state_.get()); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    std::size_t markers = 0;
    auto parsed = sql::parse_with_arity(input, markers);
    if (!parsed) {
        return std::unexpected(std::move(parsed.error()));
    }
    return PreparedStatement{std::make_shared<const detail::PreparedSyntax>(std::move(*parsed), markers)};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Reuses or creates the worker pool under its owner mutex.
[[nodiscard]] Result<concurrency::ParallelExecutor*>
detail::acquire_executor(detail::DatabaseState& database) {
    const std::lock_guard lock(database.executor_mutex);
    if (!database.executor) {
        auto created = concurrency::ParallelExecutor::create(database.max_workers);
        if (!created) {
            return std::unexpected(std::move(created.error()));
        }
        database.executor = std::move(*created);
    }
    return database.executor.get();
}

/// Opens a database using the standard option set.
[[nodiscard]] Result<Database> Database::open(const std::filesystem::path& path) {
    return open(path, DatabaseOptions{});
}

/// Validates options and admits either the cold durable epoch or a resident initial catalog.
[[nodiscard]] Result<Database> Database::open(const std::filesystem::path& path,
                                              DatabaseOptions options) try {
    if (path.empty()) {
        return detail::failure_with_optional_text(ErrorCode::invalid_argument, "database path is empty");
    }
    if (options.max_workers > 16) {
        return detail::failure_with_optional_text(ErrorCode::invalid_argument,
                                                  "max_workers must be between 0 and 16");
    }
    if (options.max_waiting_readers > 65'536) {
        return detail::failure_with_optional_text(ErrorCode::invalid_argument,
                                                  "max_waiting_readers must be between 0 and 65536");
    }
    const auto& thresholds = options.parallel_thresholds;
    if (thresholds.select_materialization_min_rows == 0 || thresholds.select_materialization_min_cells == 0 ||
        thresholds.select_scan_min_rows == 0 || thresholds.consolidation_min_rows == 0 ||
        thresholds.catalog_consolidation_min_cells == 0 || thresholds.consolidation_range_min_rows == 0 ||
        thresholds.select_projection_min_cells == 0 || thresholds.write_preparation_min_rows == 0 ||
        thresholds.append_preparation_min_key_cells == 0) {
        return detail::failure_with_optional_text(ErrorCode::invalid_argument,
                                                  "parallel thresholds must be positive");
    }
    auto state = std::make_shared<detail::DatabaseState>();
    if (!state->current.metadata_is_lock_free() || !state->paged_current.metadata_is_lock_free() ||
        !state->poisoned.is_lock_free()) {
        return detail::failure_with_optional_text(ErrorCode::unsupported,
                                                  "native lock-free snapshot metadata is required");
    }
    state->max_workers = options.max_workers == 0
                             ? std::clamp<std::size_t>(std::thread::hardware_concurrency(), 1, 8)
                             : options.max_workers;
    state->enable_parallel_queries = options.enable_parallel_queries;
    state->enable_catalog_wide_consolidation = options.enable_catalog_wide_consolidation;
    state->enable_parallel_select_scans = options.enable_parallel_select_scans;
    state->enable_parallel_consolidation_ranges = options.enable_parallel_consolidation_ranges;
    state->enable_parallel_writes = options.enable_parallel_writes;
    state->enable_join_window_pruning = options.enable_join_window_pruning;
    state->enable_paged_consolidation = options.enable_paged_consolidation;
    state->enable_group_commit = options.enable_group_commit;
    state->enable_automatic_group_commit = options.enable_automatic_group_commit;
    state->collect_commit_metrics = options.collect_commit_metrics;
    state->parallel_thresholds = thresholds;
    if (path != ":memory:") {
        auto file = storage::paged::File::open_or_create_with_limits(
            path, {.retain_small_redo = options.retain_small_redo,
                   .enable_tail_intent = options.enable_tail_intent,
                   .enable_cow_commit = options.enable_cow_commit,
                   .enable_deferred_checkpoint = options.enable_deferred_checkpoint,
                   .enable_large_cow_commit = options.enable_large_cow_commit,
                   .enable_small_deferred_commit = options.enable_small_deferred_commit,
                   .checkpoint_release_interval = options.checkpoint_release_interval,
                   .collect_commit_metrics = options.collect_commit_metrics});
        if (!file) {
            return std::unexpected(std::move(file.error()));
        }
        auto metadata = detail::read_paged_catalog_metadata(**file);
        if (!metadata) {
            return std::unexpected(std::move(metadata.error()));
        }
        auto epoch = (*file)->pin_root_epoch();
        if (!epoch) {
            return std::unexpected(std::move(epoch.error()));
        }
        state->paged_checkpoint.retain_open_inventory(*epoch, std::move(*metadata));
        auto paged = concurrency::ImmutablePublication<detail::PagedSqlGeneration>::prepare(
            std::make_shared<detail::PagedSqlGeneration>(detail::PagedSqlGeneration{std::move(*epoch)}));
        if (!paged) {
            return std::unexpected(std::move(paged.error()));
        }
        state->paged_reads = std::make_unique<detail::PagedReadLane[]>(state->max_workers);
        for (std::size_t lane = 0; lane < state->max_workers; ++lane) {
            state->paged_reads[lane].scalar.bindings.link_pair_census(state->paged_reads[0].scalar.bindings);
        }
        // Native open admits 1..16 participants, so the sentinel shift is below the word width.
        state->read_queue.capacity = options.max_waiting_readers;
        state->read_queue.available = (std::uint32_t{1} << state->max_workers) - 1;
        state->file = std::move(*file);
        state->paged_sql = true;
        state->paged_current.publish(std::move(*paged));
        return Database(std::move(state));
    }
    auto catalog = std::make_shared<detail::CatalogState>();
    auto extent = detail::validate_catalog(*catalog);
    if (!extent) {
        return std::unexpected(std::move(extent.error()));
    }
    catalog->canonical_catalog_extent = *extent;
    auto prepared = concurrency::ImmutablePublication<detail::CatalogState>::prepare(std::move(catalog));
    if (!prepared) {
        return std::unexpected(std::move(prepared.error()));
    }
    state->current.publish(std::move(*prepared));
    return Database(std::move(state));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Pins the current catalog for a new private transaction.
[[nodiscard]] Result<Transaction> Database::begin_transaction() const try {
    if (auto healthy = require_healthy_database(state_.get()); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    if (state_->paged_sql) {
        auto snapshot = state_->paged_current.snapshot();
        if (!snapshot) {
            return std::unexpected(std::move(snapshot.error()));
        }
        if (auto healthy = require_healthy_database(state_.get()); !healthy) {
            return std::unexpected(std::move(healthy.error()));
        }
        return Transaction(std::make_unique<detail::TransactionState>(state_, (*snapshot)->epoch));
    }
    auto snapshot = pin_catalog(state_.get());
    if (!snapshot) {
        return std::unexpected(std::move(snapshot.error()));
    }
    return Transaction(std::make_unique<detail::TransactionState>(state_, std::move(*snapshot)));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

[[nodiscard]] Result<QueryResult> Database::execute(std::string_view input,
                                                    std::span<const Value> parameters) const {
    return execute_statement(detail::StatementInput{input}, parameters, nullptr);
}

[[nodiscard]] Result<QueryResult> Database::execute(const PreparedStatement& input,
                                                    std::span<const Value> parameters) const {
    return execute_statement(detail::StatementInput{input}, parameters, nullptr);
}

/// Executes and commits one statement within a scoped transaction.
Result<QueryResult> Database::execute_statement(const detail::StatementInput& input,
                                                std::span<const Value> parameters,
                                                detail::QueryPageState* page_state) const try {
    std::optional<sql::Statement> local_owner;
    std::optional<SyntaxLease> prepared;
    if (state_ && state_->paged_sql) {
        auto statement = prepare_statement(*state_, input, false, local_owner);
        if (!statement) {
            return std::unexpected(std::move(statement.error()));
        }
        if (const auto* select = std::get_if<sql::Select>(&statement->get())) {
            // Preserve execute's table observation limit without registering a private writer.
            TableNames observed;
            if (auto checked = observe_select(observed, *select); !checked) {
                return std::unexpected(std::move(checked.error()));
            }
            return read_autocommit(*state_, *select, parameters, page_state);
        }
        prepared.emplace(std::move(*statement));
    }
    auto transaction = begin_transaction();
    if (!transaction) {
        return std::unexpected(std::move(transaction.error()));
    }
    bool published = false;
    auto result = prepared
                      ? evaluate_prepared(transaction->state_.get(), prepared->get(), parameters, &published,
                                          page_state)
                      : evaluate(transaction->state_.get(), input, parameters, false, &published, page_state);
    if (!result || published) {
        return result;
    }
    auto committed = transaction->commit();
    if (!committed) {
        return std::unexpected(std::move(committed.error()));
    }
    return result;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<QueryResult> Database::query(std::string_view input, std::span<const Value> parameters) const {
    return query_database(state_.get(), detail::StatementInput{input}, parameters);
}

Result<QueryResult> Database::query(const PreparedStatement& input, std::span<const Value> parameters) const {
    return query_database(state_.get(), detail::StatementInput{input}, parameters);
}

Result<QueryResult> Database::explain(std::string_view input, std::span<const Value> parameters) const {
    return query_database(state_.get(), detail::StatementInput{input}, parameters, nullptr, nullptr,
                          detail::SelectPurpose::explain);
}

Result<QueryResult> Database::explain(const PreparedStatement& input,
                                      std::span<const Value> parameters) const {
    return query_database(state_.get(), detail::StatementInput{input}, parameters, nullptr, nullptr,
                          detail::SelectPurpose::explain);
}

Result<QueryResult> Database::query_with_admission(std::string_view input, const ReadAdmission& admission,
                                                   std::span<const Value> parameters) const {
    return query_database(state_.get(), detail::StatementInput{input}, parameters, nullptr, &admission);
}

Result<QueryResult> Database::query_with_admission(const PreparedStatement& input,
                                                   const ReadAdmission& admission,
                                                   std::span<const Value> parameters) const {
    return query_database(state_.get(), detail::StatementInput{input}, parameters, nullptr, &admission);
}

Result<QueryPages> Database::query_pages(std::string_view input, std::span<const Value> parameters) const {
    return statement_pages(detail::StatementInput{input}, parameters, true);
}

Result<QueryPages> Database::query_pages(const PreparedStatement& input,
                                         std::span<const Value> parameters) const {
    return statement_pages(detail::StatementInput{input}, parameters, true);
}

Result<QueryPages> Database::execute_pages(std::string_view input, std::span<const Value> parameters) const {
    return statement_pages(detail::StatementInput{input}, parameters, false);
}

Result<QueryPages> Database::execute_pages(const PreparedStatement& input,
                                           std::span<const Value> parameters) const {
    return statement_pages(detail::StatementInput{input}, parameters, false);
}

Result<QueryPages> Database::statement_pages(const detail::StatementInput& input,
                                             std::span<const Value> parameters, bool read_only) const {
    if (auto healthy = require_healthy_database(state_.get()); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    auto pages = QueryPages::prepare(static_cast<bool>(state_->file));
    if (!pages) {
        return std::unexpected(std::move(pages.error()));
    }
    auto result = read_only ? query_database(state_.get(), input, parameters, pages->state_.get())
                            : execute_statement(input, parameters, pages->state_.get());
    if (!result) {
        return std::unexpected(std::move(result.error()));
    }
    if (auto published = pages->publish(std::move(*result)); !published) {
        return std::unexpected(std::move(published.error()));
    }
    return pages;
}

namespace {

constexpr std::size_t kMaxPackedConsolidationGroup = 4;

/// Builds eligible column segments in a private catalog before commit can begin.
[[nodiscard]] Result<void> prepare_consolidation(detail::TransactionState& context) try {
    struct Plan {
        detail::Table& table;
        std::shared_ptr<detail::ColumnSegment> segment;

        /// Checks the combined row extent and allocates the destination segment.
        [[nodiscard]] static Result<Plan> prepare(detail::Table& table) {
            const auto base_rows = table.base ? table.base->row_count : 0;
            const auto combined = core::checked_add(base_rows, table.delta.size());
            if (!combined) {
                return std::unexpected(combined.error());
            }
            auto segment = std::make_shared<detail::ColumnSegment>();
            segment->row_count = *combined;
            segment->prepare_columns(table.columns);
            return Plan{table, std::move(segment)};
        }

        /// Borrows a complete dense prefix with matching bounds when requested.
        [[nodiscard]] std::span<const std::int64_t> reusable_dense_base(std::size_t column,
                                                                        bool collect_bounds) const noexcept {
            if (!table.base) {
                return {};
            }
            const auto cells = table.base->bigint_cells(column);
            if (cells.size() != table.base->row_count || cells.empty()) {
                return {};
            }
            if (collect_bounds) {
                const auto& summaries = table.base->bigint_bounds;
                if (column >= summaries.size() || !summaries[column].has_value ||
                    summaries[column].has_null) {
                    return {};
                }
            }
            return cells;
        }

        /// Copies one complete column and accumulates its bounds in input order.
        void build_column(std::size_t column) const {
            const auto& descriptor = table.columns[column];
            auto* bounds = segment->build_bounds(column, descriptor.type);
            detail::WorkRange rows{0, segment->row_count};
            if (detail::ColumnSegment::stores_dense_bigints(descriptor)) {
                auto& output = segment->build_bigint_column(column);
                output.reserve(segment->row_count);
                const auto base = reusable_dense_base(column, bounds != nullptr);
                if (!base.empty()) {
                    output.insert(output.end(), base.begin(), base.end());
                    if (bounds) {
                        bounds->merge(table.base->bigint_bounds[column]);
                    }
                    rows.begin = base.size();
                }
                visit_consolidation_bigints(table, column, rows, [&](std::size_t, std::int64_t value) {
                    output.push_back(value);
                    if (bounds) {
                        bounds->include(value);
                    }
                });
            } else {
                auto& output = segment->columns[column];
                output.reserve(segment->row_count);
                visit_consolidation_cells(table, column, rows, [&](std::size_t, const Value& value) {
                    output.push_back(value);
                    if (bounds) {
                        bounds->include(value);
                    }
                });
            }
        }

        /// Group only checked dense delta columns, with at least one group per participant.
        [[nodiscard]] std::size_t packed_group_width(std::size_t participants) const noexcept {
            constexpr std::size_t minimum_rows = 4096;
            constexpr std::size_t maximum_columns = 32;
            const auto width = table.columns.size();
            if (table.base || !table.delta.stores_bigints() || segment->row_count < minimum_rows ||
                width > maximum_columns ||
                !std::ranges::all_of(table.columns, detail::ColumnSegment::stores_dense_bigints)) {
                return 1;
            }
            return std::clamp(width / participants, std::size_t{1}, kMaxPackedConsolidationGroup);
        }

        /// Copy each borrowed packed run while its adjacent columns are resident.
        void build_packed_group(std::size_t first, std::size_t count) const {
            const auto width = table.columns.size();
            const auto rows = segment->row_count;
            std::array<std::span<std::int64_t>, kMaxPackedConsolidationGroup> outputs;
            const auto group = std::span(outputs).first(count);
            for (std::size_t column = 0; column < count; ++column) {
                auto& output = segment->build_bigint_column(first + column);
                output.resize(rows);
                group[column] = output;
            }
            for (std::size_t row = 0; row < rows;) {
                const auto block = table.delta.bigint_block_at(row);
                const auto live = block.size() / width;
                for (std::size_t column = 0; column < count; ++column) {
                    const auto destination = group[column].subspan(row, live);
                    auto cell = first + column;
                    for (auto& value : destination) {
                        value = block[cell];
                        cell += width;
                    }
                    // Admission has allocated bounds for every dense destination column.
                    segment->bigint_bounds[first + column].merge(
                        detail::BigintColumnBounds::from_dense(destination));
                }
                row += live;
            }
        }

        /// Size the selected representation before dispatching disjoint writes.
        void resize_column(std::size_t column, std::size_t size) const {
            if (detail::ColumnSegment::stores_dense_bigints(table.columns[column])) {
                segment->build_bigint_column(column).resize(size);
            } else {
                segment->columns[column].resize(size);
            }
        }

        /// Writes a disjoint column slice and summarizes its assigned inputs.
        void build_range(std::size_t column, detail::WorkRange range,
                         detail::BigintColumnBounds& summary) const {
            const auto& descriptor = table.columns[column];
            const auto collect_bounds = segment->build_bounds(column, descriptor.type) != nullptr;
            if (detail::ColumnSegment::stores_dense_bigints(descriptor)) {
                auto& output = segment->build_bigint_column(column);
                const auto base = reusable_dense_base(column, collect_bounds);
                const auto end = std::min(base.size(), range.end);
                if (range.begin < end) {
                    const auto length = end - range.begin;
                    std::ranges::copy(base.subspan(range.begin, length),
                                      std::span(output).subspan(range.begin, length).begin());
                    // Attribute the complete predecessor summary to the first slice only.
                    if (collect_bounds && range.begin == 0) {
                        summary.merge(table.base->bigint_bounds[column]);
                    }
                    range.begin = end;
                }
                visit_consolidation_bigints(table, column, range, [&](std::size_t index, std::int64_t value) {
                    output[index] = value;
                    if (collect_bounds) {
                        summary.include(value);
                    }
                });
            } else {
                auto& output = segment->columns[column];
                visit_consolidation_cells(table, column, range, [&](std::size_t index, const Value& value) {
                    output[index] = value;
                    if (collect_bounds) {
                        summary.include(value);
                    }
                });
            }
        }

        /// Folds one range summary into its destination column bounds.
        void merge_range_bounds(std::size_t column, const detail::BigintColumnBounds& summary) const {
            if (auto* bounds = segment->build_bounds(column, table.columns[column].type)) {
                bounds->merge(summary);
            }
        }

        /// Records an ordered key witness when verified, then installs the new column base.
        void install() {
            const auto primary = std::ranges::find(table.columns, true, &Column::primary_key);
            if (primary != table.columns.end() && primary->type == SqlType::bigint) {
                const auto ordinal = static_cast<std::size_t>(primary - table.columns.begin());
                const bool ordered_delta = !table.base && detail::has_ordered_memory_primary_key(table);
                const auto keys = segment->bigint_cells(ordinal);
                if (ordered_delta || std::ranges::adjacent_find(keys, std::greater_equal<>{}) == keys.end()) {
                    segment->ordered_bigint_primary = ordinal;
                }
            }
            table.base = std::move(segment);
            table.composite_key_order.reset();
            table.delta.clear();
            table.memory_primary_key.reset();
        }
    };

    struct ColumnJob {
        std::size_t plan;
        std::size_t column;
    };

    auto& database = *context.database;
    const auto eligible = [](const auto& entry) {
        return entry.second.storage != StorageMode::row && !entry.second.delta.empty();
    };
    const auto first_eligible = std::ranges::find_if(context.snapshot->tables, eligible);
    if (first_eligible == context.snapshot->tables.end()) {
        return {};
    }
    // Consolidation preserves the catalog's canonical width: the same cells
    // move between two segments whose row counts both occupy fixed-width fields.
    auto& working = context.working.emplace(detail::TransactionState::WorkingCatalog{
        .catalog = std::make_shared<detail::CatalogState>(*context.snapshot),
        .validated_extent = context.snapshot->canonical_catalog_extent});
    auto& tables = working.catalog->tables;
    std::array<detail::Table*, detail::kMaxTables> selection;
    std::size_t selected_count = 0;
    for (auto entry = tables.find(first_eligible->first); entry != tables.end();
         entry = std::find_if(std::next(entry), tables.end(), eligible)) {
        auto& [name, table] = *entry;
        // The merge may retain a newer version of any table outside this plan.
        if (auto observed = observe(context.observed_tables, name); !observed) {
            return std::unexpected(std::move(observed.error()));
        }
        context.written_tables.insert(name);
        selection[selected_count++] = &table;
    }
    const auto selected = std::span(selection).first(selected_count);
    const auto run = [&database] [[nodiscard]] (std::size_t count, bool parallel,
                                                const auto& callback) -> Result<void> {
        if (parallel) {
            auto executor = detail::acquire_executor(database);
            if (!executor) {
                return std::unexpected(std::move(executor.error()));
            }
            auto completed = (*executor)->parallel_for(count, callback);
            if (completed || completed.error().code != ErrorCode::busy) {
                return completed;
            }
            // Batch admission reports busy before any callback runs.
        }
        for (std::size_t index = 0; index < count; ++index) {
            callback(index);
        }
        return {};
    };
    // True means the opted-in schedule completed, including an executor fallback.
    const auto run_ranges = [&database] [[nodiscard]] (std::span<Plan> plans,
                                                       std::size_t columns) -> Result<bool> {
        if (!database.enable_parallel_consolidation_ranges || columns == 0 ||
            columns >= database.max_workers) {
            return false;
        }
        const auto range_cap = 1 + (database.max_workers - 1) / columns;
        const auto range_count = [&](const Plan& plan) {
            if (plan.segment->row_count < database.parallel_thresholds.consolidation_range_min_rows) {
                return std::size_t{1};
            }
            return std::clamp(plan.segment->row_count / database.parallel_thresholds.consolidation_min_rows,
                              std::size_t{1}, range_cap);
        };
        if (std::ranges::none_of(plans, [&](const Plan& plan) { return range_count(plan) > 1; })) {
            return false;
        }

        const auto build_on_caller = [&](bool ranges_prepared) {
            for (const auto& plan : plans) {
                const bool reset = ranges_prepared && range_count(plan) > 1;
                for (std::size_t column = 0; column < plan.table.columns.size(); ++column) {
                    if (reset) {
                        plan.resize_column(column, 0);
                    }
                    plan.build_column(column);
                }
            }
        };
        struct RangeJob {
            const Plan& plan;
            std::size_t column;
            std::optional<detail::WorkRange> range{};
            detail::BigintColumnBounds summary{};
        };

        auto executor = detail::acquire_executor(database);
        if (!executor) {
            if (executor.error().code != ErrorCode::busy && executor.error().code != ErrorCode::limit) {
                return std::unexpected(std::move(executor.error()));
            }
            build_on_caller(false);
            return true;
        }
        std::vector<RangeJob> jobs;
        jobs.reserve(columns * range_cap);
        for (const auto& plan : plans) {
            const detail::WorkRanges ranges{plan.segment->row_count, range_count(plan)};
            for (std::size_t column = 0; column < plan.table.columns.size(); ++column) {
                if (ranges.count() == 1) {
                    jobs.push_back({plan, column});
                    continue;
                }
                plan.resize_column(column, plan.segment->row_count);
                for (std::size_t index = 0; index < ranges.count(); ++index) {
                    jobs.push_back({plan, column, ranges.range(index)});
                }
            }
        }
        auto completed = (*executor)->parallel_for(jobs.size(), [&](std::size_t index) {
            auto& job = jobs[index];
            if (job.range) {
                job.plan.build_range(job.column, *job.range, job.summary);
            } else {
                job.plan.build_column(job.column);
            }
        });
        if (!completed) {
            if (completed.error().code != ErrorCode::busy) {
                return std::unexpected(std::move(completed.error()));
            }
            // Admission precedes every callback. Prepared columns contain only default values.
            build_on_caller(true);
            return true;
        }
        for (const auto& job : jobs) {
            if (job.range) {
                job.plan.merge_range_bounds(job.column, job.summary);
            }
        }
        return true;
    };

    if (database.enable_catalog_wide_consolidation && database.max_workers > 1) {
        std::vector<Plan> plans;
        std::vector<ColumnJob> jobs;
        std::size_t cell_count = 0;
        for (auto* table : selected) {
            auto plan = Plan::prepare(*table);
            if (!plan) {
                return std::unexpected(std::move(plan.error()));
            }
            const auto cells = core::checked_multiply(plan->segment->row_count, table->columns.size());
            if (!cells) {
                return std::unexpected(cells.error());
            }
            const auto combined = core::checked_add(cell_count, *cells);
            if (!combined) {
                return std::unexpected(combined.error());
            }
            cell_count = *combined;
            for (std::size_t column = 0; column < table->columns.size(); ++column) {
                jobs.push_back({plans.size(), column});
            }
            plans.push_back(std::move(*plan));
        }
        const bool enough_cells = cell_count >= database.parallel_thresholds.catalog_consolidation_min_cells;
        auto ranged = enough_cells ? run_ranges(plans, jobs.size()) : Result<bool>{false};
        if (!ranged) {
            return std::unexpected(std::move(ranged.error()));
        }
        if (!*ranged) {
            auto completed = run(jobs.size(), jobs.size() > 1 && enough_cells, [&](std::size_t index) {
                const auto& job = jobs[index];
                plans[job.plan].build_column(job.column);
            });
            if (!completed) {
                return std::unexpected(std::move(completed.error()));
            }
        }
        for (auto& plan : plans) {
            plan.install();
        }
        return {};
    }

    for (auto* table : selected) {
        auto plan = Plan::prepare(*table);
        if (!plan) {
            return std::unexpected(std::move(plan.error()));
        }
        const auto columns = table->columns.size();
        auto ranged = run_ranges(std::span(&*plan, 1), columns);
        if (!ranged) {
            return std::unexpected(std::move(ranged.error()));
        }
        if (!*ranged) {
            const bool parallel =
                database.max_workers > 1 && columns > 1 &&
                plan->segment->row_count >= database.parallel_thresholds.consolidation_min_rows;
            const auto group = plan->packed_group_width(parallel ? database.max_workers : 1);
            auto completed =
                group == 1 ? run(columns, parallel, [&](std::size_t column) { plan->build_column(column); })
                           : run(1 + (columns - 1) / group, parallel, [&](std::size_t index) {
                                 const auto first = index * group;
                                 plan->build_packed_group(first, std::min(group, columns - first));
                             });
            if (!completed) {
                return std::unexpected(std::move(completed.error()));
            }
        }
        plan->install();
    }
    return {};
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

} // namespace

/// Publishes all prepared column segments through one transaction.
[[nodiscard]] Result<void> Database::consolidate() const {
    if (state_ && state_->paged_sql && state_->enable_paged_consolidation) {
        std::optional<detail::PagedConsolidationPlan> staged;
        {
            // Writer ownership stabilizes the exact root and extent. Staging uses positional
            // reads and private scratch, with no lane bindings or shared checkpoint cache.
            PagedWriteAccess access(*state_, std::defer_lock);
            if (auto healthy = require_healthy_database(state_.get()); !healthy) {
                return healthy;
            }
            const auto& current = state_->paged_current.current_for_writer();
            if (current->complete_placement) {
                const auto base = state_->file->anchor();
                if (!base) {
                    return std::unexpected(std::move(base.error()));
                }
                if (current->epoch == state_->file->published_epoch_for_writer() &&
                    state_->file->owns_epoch_owner(current->epoch) && current->epoch->anchor() == *base) {
                    return {};
                }
            }
            const auto& extent = state_->paged_catalog_extent;
            auto prepared = detail::prepare_paged_consolidation(*state_->file, current->epoch,
                                                                extent ? &*extent : nullptr, current.get());
            if (!prepared) {
                return std::unexpected(std::move(prepared.error()));
            }
            if (*prepared && (*prepared)->verified_noop()) {
                // Consume complete discovery while the selected epoch is still writer-stable.
                return {};
            }
            staged = std::move(*prepared);
        }
        if (staged) {
#ifdef GLIFISTORE_VFS_FAULT_TESTING
            detail::consolidation_testing::observe_before_commit();
#endif
            PagedWriteAccess access(*state_, std::defer_lock);
            if (auto healthy = require_healthy_database(state_.get()); !healthy) {
                return healthy;
            }
            concurrency::ParallelExecutor* workers = nullptr;
            if (state_->max_workers > 1 && staged->has_parallel_work()) {
                if (auto executor = detail::acquire_executor(*state_)) {
                    workers = *executor;
                }
            }
            auto plan = detail::plan_paged_consolidation_commit(*state_->file, *staged, workers);
            if (!plan) {
                return std::unexpected(std::move(plan.error()));
            }
            // Revalidation and encoding depend only on this writer's stable latest catalog.
            // Drain shared readers before touching publication evidence or active file state.
            access.lock();
            auto committed = publish_paged_mutation(*state_, *plan, access);
            auto& extent = state_->paged_catalog_extent;
            if (committed && extent && extent->anchor == plan->base()) {
                extent->anchor = plan->target();
            }
            return committed;
        }
    }
    auto transaction = begin_transaction();
    if (!transaction) {
        return std::unexpected(std::move(transaction.error()));
    }
    auto& context = *transaction->state_;
    context.bounded_primary_writes_only = false;
    if (context.paged_snapshot) {
        auto staged = with_paged_read<void>(
            *state_, [&](detail::PagedReadLane&, std::shared_lock<std::shared_mutex>&) -> Result<void> {
                if (auto ready = prepare_paged_working(context); !ready) {
                    return ready;
                }
                return context.paged_working->stage_consolidation(context.observed_tables,
                                                                  state_->enable_paged_consolidation);
            });
        if (!staged) {
            return staged;
        }
        if (context.paged_working->empty()) {
            return {};
        }
    } else {
        if (auto prepared = prepare_consolidation(context); !prepared) {
            return prepared;
        }
        if (!context.working) {
            return {};
        }
    }
#ifdef GLIFISTORE_VFS_FAULT_TESTING
    detail::consolidation_testing::observe_before_commit();
#endif
    return transaction->commit();
}

Result<std::optional<CommitMetrics>> Database::last_commit_metrics() const {
    if (!state_) {
        return detail::failure_with_optional_text(ErrorCode::closed, "database was moved");
    }
    const std::lock_guard writer(state_->writer_mutex);
    if (auto healthy = require_healthy_database(state_.get()); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    return state_->publication_receipt();
}

namespace {

/// Retain the same generation across the uncached storage walk and the complete logical reconstruction.
[[nodiscard]] Result<void> verify_committed_database(detail::DatabaseState& database, PagedWriteAccess& lock,
                                                     const std::filesystem::path* destination = nullptr) {
    if (auto healthy = require_healthy_database(&database); !healthy) {
        return healthy;
    }
    if (!database.paged_sql) {
        return detail::failure_with_optional_text(ErrorCode::unsupported,
                                                  "content verification needs a V3 file");
    }
    auto& file = *database.file;
    auto audit = database.paged_reads[0].scalar.bindings.begin_audit();
    if (auto checked = file.verify_reachable_content(&lock.gate()); !checked) {
        return checked;
    }
    if (auto scanned = audit.inspect(file); !scanned) {
        return scanned;
    }
    if (!lock.gate().owns_lock()) {
        lock.lock();
    }
    if (auto healthy = require_healthy_database(&database); !healthy) {
        return healthy;
    }
    auto measured = std::move(audit).publish(file);
    if (!measured) {
        return std::unexpected(std::move(measured.error()));
    }
    if (*measured) {
        database.paged_catalog_extent.emplace(std::move(**measured));
    }
    if (!destination) {
        return {};
    }
    auto copied = file.backup_to(*destination, &lock.gate());
    // Only the exclusive settlement phase can quarantine the source. Never revisit it after handoff.
    if (!copied && lock.gate().owns_lock() && !file.anchor()) {
        database.poisoned.store(true, std::memory_order_release);
    }
    return copied;
}

} // namespace

Result<void> Database::check_integrity() const try {
    if (auto healthy = require_healthy_database(state_.get()); !healthy) {
        return healthy;
    }
    PagedWriteAccess access(*state_);
    return verify_committed_database(*state_, access);
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<void> Database::backup_to(const std::filesystem::path& destination) const try {
    if (auto healthy = require_healthy_database(state_.get()); !healthy) {
        return healthy;
    }
    PagedWriteAccess access(*state_);
    return verify_committed_database(*state_, access, &destination);
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<void> Database::checkpoint() const {
    if (auto healthy = require_healthy_database(state_.get()); !healthy) {
        return healthy;
    }
    if (!state_->paged_sql) {
        return {};
    }
    PagedWriteAccess access(*state_);
    if (auto healthy = require_healthy_database(state_.get()); !healthy) {
        return healthy;
    }
    auto retired = state_->file->checkpoint();
    if (!retired && retired.error().code == ErrorCode::indeterminate) {
        state_->poisoned.store(true, std::memory_order_release);
    }
    return retired;
}

namespace {

enum class CheckpointAdmission { wait, immediate };

[[nodiscard]] Result<bool> conditional_checkpoint(detail::DatabaseState* database,
                                                  std::size_t minimum_records,
                                                  CheckpointAdmission admission) {
    if (auto healthy = require_healthy_database(database); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    if (minimum_records == 0) {
        return detail::failure_with_optional_text(ErrorCode::invalid_argument,
                                                  "checkpoint record threshold must be positive");
    }
    if (!database->paged_sql) {
        return false;
    }
    const bool wait = admission == CheckpointAdmission::wait;
    PagedWriteAccess access =
        wait ? PagedWriteAccess(*database, std::defer_lock) : PagedWriteAccess(*database, std::try_to_lock);
    if (!access.owns_writer()) {
        return detail::failure_with_optional_text(ErrorCode::busy, "checkpoint writer unavailable");
    }
    if (auto healthy = require_healthy_database(database); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    // No other mutator can change this count before settlement. A decline never requests the gate.
    if (database->file->checkpoint_records_for_writer() < minimum_records) {
        return false;
    }
    if (wait) {
        access.lock();
    } else if (!access.gate().try_lock()) {
        return detail::failure_with_optional_text(ErrorCode::busy, "checkpoint file gate unavailable");
    }
    // The writer owns the outstanding count through the WAL barrier. Once home is durable
    // the file can return reader access without changing the published epoch.
    if (auto settled = database->file->settle_checkpoint(&access.gate()); !settled) {
        if (settled.error().code == ErrorCode::indeterminate) {
            database->poisoned.store(true, std::memory_order_release);
        }
        return std::unexpected(std::move(settled.error()));
    }
    return true;
}

} // namespace

Result<bool> Database::checkpoint_if_needed(std::size_t minimum_records) const {
    return conditional_checkpoint(state_.get(), minimum_records, CheckpointAdmission::wait);
}

Result<bool> Database::try_checkpoint_if_needed(std::size_t minimum_records) const {
    return conditional_checkpoint(state_.get(), minimum_records, CheckpointAdmission::immediate);
}

Result<std::size_t> Database::release_unreachable_space() const {
    if (auto healthy = require_healthy_database(state_.get()); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    PagedWriteAccess access(*state_);
    if (auto healthy = require_healthy_database(state_.get()); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    if (!state_->paged_sql) {
        return detail::failure_with_optional_text(ErrorCode::unsupported, "space release needs a V3 file");
    }
    auto released = state_->file->release_unreachable_space();
    if (!released && released.error().code == ErrorCode::indeterminate) {
        state_->poisoned.store(true, std::memory_order_release);
    }
    return released;
}

Result<std::size_t> Database::reclaim_pages() const try {
    if (auto healthy = require_healthy_database(state_.get()); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    PagedWriteAccess access(*state_);
    if (auto healthy = require_healthy_database(state_.get()); !healthy) {
        return std::unexpected(std::move(healthy.error()));
    }
    if (!state_->paged_sql) {
        return detail::failure_with_optional_text(ErrorCode::unsupported, "page reclamation needs a V3 file");
    }
    auto successor = std::make_shared<detail::PagedSqlGeneration>();
    auto prepared = concurrency::ImmutablePublication<detail::PagedSqlGeneration>::prepare(successor);
    if (!prepared) {
        return std::unexpected(std::move(prepared.error()));
    }
    // Copy the physical identity, never pin the predecessor across the reclamation census.
    const auto& predecessor = state_->paged_current.current_for_writer()->epoch;
    auto& extent = state_->paged_catalog_extent;
    const bool current = predecessor && extent && extent->anchor == predecessor->anchor();
    auto candidate =
        predecessor && !current ? copy_current_measurement(*state_, predecessor->anchor()) : std::nullopt;
    auto reclaimed = state_->file->reclaim_pages();
    if (!reclaimed) {
        if (reclaimed.error().code == ErrorCode::indeterminate) {
            state_->poisoned.store(true, std::memory_order_release);
        }
        return std::unexpected(std::move(reclaimed.error()));
    }
    if (*reclaimed != 0) {
        successor->epoch = state_->file->published_epoch_for_writer();
        // A successful maintenance-only transition preserves the exact catalog reference.
        // Old readers and logical plans still need their own owner-qualified witnesses.
        if (candidate) {
            static_assert(std::is_nothrow_move_constructible_v<detail::PagedCatalogExtent>);
            extent.emplace(std::move(*candidate));
        }
        if (current || candidate) {
            extent->anchor = successor->epoch->anchor();
        }
        state_->paged_reads[0].scalar.bindings.transfer_reclaimed_census(predecessor, successor->epoch);
        state_->paged_current.publish(std::move(*prepared));
    }
    return *reclaimed;
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Takes ownership of the private transaction state.
Transaction::Transaction(std::unique_ptr<detail::TransactionState> state) : state_(std::move(state)) {}

Transaction::Transaction(Transaction&&) noexcept = default;
Transaction& Transaction::operator=(Transaction&&) noexcept = default;
Transaction::~Transaction() = default;

/// Executes one statement within the transaction view and write set.
[[nodiscard]] Result<QueryResult> Transaction::execute(std::string_view input,
                                                       std::span<const Value> parameters) {
    return evaluate(state_.get(), detail::StatementInput{input}, parameters, false);
}

[[nodiscard]] Result<QueryResult> Transaction::execute(const PreparedStatement& input,
                                                       std::span<const Value> parameters) {
    return evaluate(state_.get(), detail::StatementInput{input}, parameters, false);
}

/// Evaluates read-only syntax within the transaction view.
[[nodiscard]] Result<QueryResult> Transaction::query(std::string_view input,
                                                     std::span<const Value> parameters) {
    return evaluate(state_.get(), detail::StatementInput{input}, parameters, true);
}

[[nodiscard]] Result<QueryResult> Transaction::query(const PreparedStatement& input,
                                                     std::span<const Value> parameters) {
    return evaluate(state_.get(), detail::StatementInput{input}, parameters, true);
}

Result<QueryPages> Transaction::query_pages(std::string_view input, std::span<const Value> parameters) {
    return statement_pages(detail::StatementInput{input}, parameters, true);
}

Result<QueryPages> Transaction::query_pages(const PreparedStatement& input,
                                            std::span<const Value> parameters) {
    return statement_pages(detail::StatementInput{input}, parameters, true);
}

Result<QueryPages> Transaction::execute_pages(std::string_view input, std::span<const Value> parameters) {
    return statement_pages(detail::StatementInput{input}, parameters, false);
}

Result<QueryPages> Transaction::execute_pages(const PreparedStatement& input,
                                              std::span<const Value> parameters) {
    return statement_pages(detail::StatementInput{input}, parameters, false);
}

Result<QueryPages> Transaction::statement_pages(const detail::StatementInput& input,
                                                std::span<const Value> parameters, bool read_only) {
    if (!state_) {
        return detail::failure_with_optional_text(ErrorCode::closed, "transaction is inactive");
    }
    auto pages = QueryPages::prepare(static_cast<bool>(state_->database->file));
    if (!pages) {
        return std::unexpected(std::move(pages.error()));
    }
    auto result = evaluate(state_.get(), input, parameters, read_only, nullptr, pages->state_.get());
    if (!result) {
        return std::unexpected(std::move(result.error()));
    }
    if (auto published = pages->publish(std::move(*result)); !published) {
        return std::unexpected(std::move(published.error()));
    }
    return pages;
}

/// Rejects an inactive transaction and publishes its admitted working state.
[[nodiscard]] Result<void> Transaction::commit() {
    if (!state_) {
        return detail::failure_with_optional_text(ErrorCode::closed, "transaction is inactive");
    }
    return publish(state_);
}

Result<std::optional<CommitMetrics>> Transaction::commit_with_metrics() {
    if (!state_) {
        return detail::failure_with_optional_text(ErrorCode::closed, "transaction is inactive");
    }
    std::optional<CommitMetrics> receipt;
    if (auto result = publish(state_, &receipt); !result) {
        return std::unexpected(std::move(result.error()));
    }
    return receipt;
}

/// Drops the private state and releases its snapshot borrow.
void Transaction::rollback() noexcept {
    state_.reset();
}

} // namespace glifistore
