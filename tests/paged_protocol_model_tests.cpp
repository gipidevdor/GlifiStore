// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr std::size_t kAddresses = 4;
constexpr std::size_t kReaders = 2;
constexpr std::uint8_t kLastGeneration = 5;

enum class Role : std::uint8_t { unused, content, reserve };
enum class Phase : std::uint8_t {
    idle,
    prepared,
    wal_written,
    wal_synced,
    home_written,
    home_synced,
    retiring
};

struct Ref {
    std::uint8_t id = 0;
    std::uint8_t birth = 0;
    auto operator<=>(const Ref&) const = default;
};

struct Cell {
    Role role = Role::unused;
    std::uint8_t birth = 0;
    std::uint8_t value = 0;
    auto operator<=>(const Cell&) const = default;
};

struct Root {
    std::uint8_t generation = 0;
    Ref content;
    std::uint8_t value = 0;
    Ref credit;
    auto operator<=>(const Root&) const = default;
};

struct Pending {
    Root target;
    Ref destination;
    Cell image;
    bool fresh_tail = false;
    auto operator<=>(const Pending&) const = default;
};

struct State {
    std::array<Cell, kAddresses> cells;
    Root published;
    Root durable;
    Root peer;
    std::array<Root, kReaders> readers;
    Pending pending;
    Phase phase = Phase::idle;
    std::uint8_t acknowledged = 0;
    auto operator<=>(const State&) const = default;
};

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

const Cell& cell(const State& state, Ref ref) {
    require(ref.id > 0 && ref.id <= state.cells.size(), "reference outside modeled extent");
    return state.cells.at(static_cast<std::size_t>(ref.id - 1));
}

/// A registered root always resolves its exact immutable incarnation.
void verify_content(const State& state, const Root& root) {
    if (root.generation == 0) {
        return;
    }
    const auto& content = cell(state, root.content);
    require(content.role == Role::content && content.birth == root.content.birth &&
                content.birth <= root.generation && content.value == root.value,
            "published or retained content changed");
}

void verify_credit(const State& state, const Root& root) {
    if (root.credit.id == 0) {
        return;
    }
    const auto& credit = cell(state, root.credit);
    require(root.credit.id != root.content.id && credit.role == Role::reserve &&
                credit.birth == root.credit.birth && credit.birth <= root.generation,
            "credit is not an independent Reserve incarnation");
}

void verify(const State& state) {
    require(state.acknowledged <= state.published.generation &&
                state.published.generation <= state.durable.generation,
            "recovered or durable generation regressed");
    require(state.peer.generation == state.durable.generation ||
                state.peer.generation + 1 == state.durable.generation,
            "anchor pair is neither mirrored nor adjacent");
    verify_content(state, state.published);
    verify_content(state, state.durable);
    for (const auto& reader : state.readers) {
        require(reader.generation <= state.published.generation, "reader acquired unpublished target");
        verify_content(state, reader);
    }
    if (state.phase == Phase::idle) {
        require(state.published == state.durable && state.pending == Pending{}, "idle authority is split");
        verify_credit(state, state.published);
        return;
    }
    const auto& pending = state.pending;
    require(pending.target.generation == state.published.generation + 1 &&
                pending.target.generation == pending.destination.birth &&
                pending.image.birth == pending.destination.birth,
            "redo is not the unique current successor");
    require(pending.destination.id != state.published.content.id, "redo overwrites active content");
    for (const auto& reader : state.readers) {
        require(reader.generation == 0 || reader.content.id != pending.destination.id,
                "redo overwrites a retained reader's content");
    }
    if (state.phase < Phase::home_written) {
        verify_credit(state, state.published);
    } else {
        require(cell(state, pending.destination) == pending.image, "installed after-image differs from redo");
        verify_content(state, pending.target);
        verify_credit(state, pending.target);
    }
    if (state.phase >= Phase::home_synced) {
        require(state.durable == pending.target && state.peer == state.published,
                "synchronized target has a different anchor");
    } else {
        require(state.durable == state.published, "main anchor advanced before its synchronization");
    }
}

void install_image(State& state) {
    const auto& pending = state.pending;
    state.cells.at(static_cast<std::size_t>(pending.destination.id - 1)) = pending.image;
}

/// Reopening discards process-local pins and resolves either a lost pre-sync redo or a complete redo.
State reopen(State state, bool complete_redo) {
    if (complete_redo) {
        require(state.phase != Phase::idle && state.phase != Phase::prepared,
                "unwritten redo cannot authorize recovery");
        install_image(state);
        state.durable = state.pending.target;
        state.peer = state.durable;
    }
    state.published = state.durable;
    state.readers = {};
    state.pending = {};
    state.phase = Phase::idle;
    return state;
}

/// Choose the existing Reserve first, or the next unused address for a new immutable row.
void prepare_mutation(const State& state, std::vector<State>& next) {
    auto destination = state.published.credit;
    const bool fresh = destination.id == 0;
    if (fresh) {
        const auto unused = std::ranges::find(state.cells, Role::unused, &Cell::role);
        if (unused == state.cells.end()) {
            return;
        }
        destination.id = static_cast<std::uint8_t>(unused - state.cells.begin() + 1);
    }
    destination.birth = static_cast<std::uint8_t>(state.published.generation + 1);
    auto target = state.published;
    target.generation = destination.birth;
    target.content = destination;
    target.value = static_cast<std::uint8_t>(target.value + 1);
    target.credit = {};
    auto candidate = state;
    candidate.pending = {target, destination, {Role::content, target.generation, target.value}, fresh};
    candidate.phase = Phase::prepared;
    next.push_back(candidate);
}

/// The one-credit reclamation profile selects only checked dead content when the older-reader floor clears.
void prepare_reclamation(const State& state, std::vector<State>& next) {
    const auto older = std::ranges::any_of(state.readers, [&](const Root& reader) {
        return reader.generation != 0 && reader.generation < state.published.generation;
    });
    if (older || state.published.credit.id != 0) {
        return;
    }
    for (std::size_t index = 0; index < state.cells.size(); ++index) {
        const auto id = static_cast<std::uint8_t>(index + 1);
        if (id == state.published.content.id || state.cells[index].role != Role::content) {
            continue;
        }
        auto target = state.published;
        target.generation = static_cast<std::uint8_t>(target.generation + 1);
        target.credit = {id, target.generation};
        auto candidate = state;
        candidate.pending = {target, target.credit, {Role::reserve, target.generation, 0}, false};
        candidate.phase = Phase::prepared;
        next.push_back(candidate);
        return;
    }
}

void advance_transport(const State& state, std::vector<State>& next) {
    auto candidate = state;
    switch (state.phase) {
    case Phase::idle:
        if (state.published.generation < kLastGeneration) {
            prepare_mutation(state, next);
            prepare_reclamation(state, next);
        }
        return;
    case Phase::prepared:
        candidate.phase = Phase::wal_written;
        // A pre-arm rejection has no durable or publication effects and keeps reader ownership.
        next.push_back(state);
        next.back().phase = Phase::idle;
        next.back().pending = {};
        break;
    case Phase::wal_written:
        candidate.phase = Phase::wal_synced;
        break;
    case Phase::wal_synced:
        install_image(candidate);
        candidate.phase = Phase::home_written;
        break;
    case Phase::home_written:
        candidate.peer = candidate.durable;
        candidate.durable = candidate.pending.target;
        candidate.phase = Phase::home_synced;
        break;
    case Phase::home_synced:
        candidate.phase = Phase::retiring;
        break;
    case Phase::retiring:
        candidate.published = candidate.durable;
        candidate.acknowledged = candidate.published.generation;
        candidate.pending = {};
        candidate.phase = Phase::idle;
        break;
    }
    next.push_back(candidate);
}

std::vector<State> successors(const State& state) {
    std::vector<State> next;
    const bool admit_reader =
        state.phase == Phase::idle || (state.pending.fresh_tail && state.phase >= Phase::wal_written);
    for (std::size_t index = 0; index < state.readers.size(); ++index) {
        auto changed = state;
        if (state.readers[index].generation != 0) {
            changed.readers[index] = {};
            next.push_back(changed);
        } else if (admit_reader) {
            changed.readers[index] = state.published;
            next.push_back(changed);
        }
    }
    if (state.phase <= Phase::wal_written || state.phase >= Phase::home_synced) {
        next.push_back(reopen(state, false));
    }
    if (state.phase >= Phase::wal_written) {
        next.push_back(reopen(state, true));
    }
    advance_transport(state, next);
    return next;
}

/// Exhaustively visit distinct full states until the bounded transition system reaches closure.
void check_protocol() {
    State initial;
    initial.cells.front() = {Role::content, 1, 1};
    initial.published = initial.durable = initial.peer = Root{1, {1, 1}, 1, {}};
    initial.acknowledged = 1;
    std::set<State> visited{initial};
    std::vector<State> work{initial};
    std::size_t edges = 0;
    bool observed_reuse = false;
    bool observed_pinned_overlap = false;
    bool observed_recovered_unacknowledged = false;
    for (std::size_t cursor = 0; cursor < work.size(); ++cursor) {
        const auto state = work[cursor];
        verify(state);
        observed_reuse |= state.phase != Phase::idle && state.pending.image.role == Role::content &&
                          !state.pending.fresh_tail;
        observed_pinned_overlap |=
            state.phase == Phase::home_written && state.pending.fresh_tail &&
            std::ranges::any_of(state.readers, [](const Root& root) { return root.generation != 0; });
        observed_recovered_unacknowledged |=
            state.phase == Phase::idle && state.published.generation > state.acknowledged;
        for (const auto& successor : successors(state)) {
            ++edges;
            if (visited.insert(successor).second) {
                work.push_back(successor);
            }
        }
    }
    require(observed_reuse && observed_pinned_overlap && observed_recovered_unacknowledged,
            "finite exploration missed reclamation, pinned transport or crash recovery");
    std::cout << "V3 abstract protocol: " << visited.size() << " states, " << edges << " transitions\n";
}

enum class RedoPhase : std::uint8_t {
    idle,
    prepared,
    incomplete_append,
    complete_append,
    synchronized_append,
    synchronized_home,
    retiring,
    retirement_pending_sync
};

struct RedoState {
    std::uint8_t home = 1;
    std::uint8_t acknowledged = 1;
    std::uint8_t first = 0;
    std::uint8_t installed = 0;
    RedoPhase phase = RedoPhase::idle;
    auto operator<=>(const RedoState&) const = default;
};

constexpr std::uint8_t kModeledPrefix = 3;
constexpr std::uint8_t kModeledRedoGeneration = 6;

void verify_redo(const RedoState& state) {
    require(state.acknowledged <= state.home && state.home <= kModeledRedoGeneration,
            "retained redo acknowledgement escaped durable home");
    require(state.installed <= kModeledPrefix && (state.first == 0) == (state.installed == 0),
            "retained redo prefix escaped its bound");
    if (state.installed != 0) {
        require(state.first + state.installed - 1 == state.home,
                "installed redo prefix is not consecutive through home");
    }
    if (state.phase >= RedoPhase::prepared && state.phase <= RedoPhase::synchronized_append) {
        require(state.home < kModeledRedoGeneration && state.installed < kModeledPrefix,
                "uninstalled append exceeded the prefix admission");
    }
    if (state.phase == RedoPhase::synchronized_home) {
        require(state.installed != 0 && state.acknowledged < state.home,
                "home sync did not establish the next acknowledgement");
    }
    if (state.phase == RedoPhase::retiring || state.phase == RedoPhase::retirement_pending_sync) {
        require(state.installed != 0, "retirement lost its exact installed prefix witness");
    }
}

RedoState recover_redo(RedoState state, bool complete_successor) {
    if (complete_successor) {
        require(state.phase == RedoPhase::complete_append || state.phase == RedoPhase::synchronized_append,
                "an incomplete append cannot authorize recovery");
        ++state.home;
    }
    state.first = 0;
    state.installed = 0;
    state.phase = RedoPhase::idle;
    return state;
}

/// Enumerate append, installation, failed retirement and recovery as separate guarded transitions.
std::vector<RedoState> redo_successors(const RedoState& state) {
    std::vector<RedoState> next;
    auto candidate = state;
    switch (state.phase) {
    case RedoPhase::idle:
        if (state.installed < kModeledPrefix && state.home < kModeledRedoGeneration) {
            candidate.phase = RedoPhase::prepared;
            next.push_back(candidate);
        }
        if (state.installed != 0) {
            candidate.phase = RedoPhase::retiring;
            next.push_back(candidate);
            next.push_back(recover_redo(state, false));
        }
        break;
    case RedoPhase::prepared:
        candidate.phase = RedoPhase::incomplete_append;
        next.push_back(candidate);
        candidate.phase = RedoPhase::idle;
        next.push_back(candidate);
        break;
    case RedoPhase::incomplete_append:
        candidate.phase = RedoPhase::complete_append;
        next.push_back(candidate);
        next.push_back(recover_redo(state, false));
        break;
    case RedoPhase::complete_append:
        candidate.phase = RedoPhase::synchronized_append;
        next.push_back(candidate);
        next.push_back(recover_redo(state, false));
        next.push_back(recover_redo(state, true));
        break;
    case RedoPhase::synchronized_append:
        candidate.phase = RedoPhase::synchronized_home;
        ++candidate.home;
        if (candidate.installed == 0) {
            candidate.first = candidate.home;
        }
        ++candidate.installed;
        next.push_back(candidate);
        next.push_back(recover_redo(state, true));
        break;
    case RedoPhase::synchronized_home:
        candidate.acknowledged = candidate.home;
        candidate.phase = RedoPhase::idle;
        next.push_back(candidate);
        next.push_back(recover_redo(state, false));
        break;
    case RedoPhase::retiring:
        candidate.phase = RedoPhase::retirement_pending_sync;
        next.push_back(candidate);
        next.push_back(recover_redo(state, false));
        break;
    case RedoPhase::retirement_pending_sync:
        next.push_back(state); // A definite sync failure can leave the pending obligation intact.
        next.push_back(recover_redo(state, false));
        candidate.first = 0;
        candidate.installed = 0;
        candidate.phase = RedoPhase::idle;
        next.push_back(candidate);
        break;
    }
    return next;
}

void check_retained_redo() {
    std::set<RedoState> visited{RedoState{}};
    std::vector<RedoState> work{RedoState{}};
    std::size_t edges = 0;
    bool full = false;
    bool recovered = false;
    bool retry = false;
    for (std::size_t cursor = 0; cursor < work.size(); ++cursor) {
        const auto state = work[cursor];
        verify_redo(state);
        full |= state.phase == RedoPhase::retiring && state.installed == kModeledPrefix;
        recovered |= state.phase == RedoPhase::idle && state.home > state.acknowledged;
        retry |= state.phase == RedoPhase::retirement_pending_sync;
        for (const auto& successor : redo_successors(state)) {
            require(successor.home >= state.home && successor.acknowledged >= state.acknowledged,
                    "retained redo transition regressed durable state");
            ++edges;
            if (visited.insert(successor).second) {
                work.push_back(successor);
            }
        }
    }
    require(full && recovered && retry, "retained redo exploration missed a required boundary");
    std::cout << "V3 retained redo abstraction: " << visited.size() << " states, " << edges
              << " transitions\n";
}

enum class IntentPhase : std::uint8_t {
    idle,
    partial_intent,
    complete_intent,
    durable_intent,
    partial_tail,
    complete_tail,
    durable_tail,
    partial_seal,
    complete_seal,
    durable_seal,
    target_anchor_written,
    target_anchor_synced,
    retiring
};

struct IntentState {
    std::uint8_t published = 1;
    std::uint8_t home = 1;
    std::uint8_t acknowledged = 1;
    IntentPhase phase = IntentPhase::idle;
    bool data_synced = false;
    bool seal_synced = false;
    bool anchor_synced = false;
    auto operator<=>(const IntentState&) const = default;
};

void verify_intent(const IntentState& state) {
    require(state.acknowledged <= state.published && state.published <= state.home &&
                state.home <= kModeledRedoGeneration,
            "intent acknowledged a provisional home generation");
    require(state.data_synced == (state.phase >= IntentPhase::durable_tail) &&
                state.seal_synced == (state.phase >= IntentPhase::durable_seal) &&
                state.anchor_synced == (state.phase >= IntentPhase::target_anchor_synced),
            "intent synchronization order differs");
    if (state.phase == IntentPhase::idle) {
        require(state.published == state.home, "idle intent publication is not synchronized");
    } else {
        require(state.home == state.published + (state.anchor_synced ? 1 : 0),
                "provisional tail changed the selected durable base");
    }
}

IntentState recover_intent(IntentState state, bool complete_seal) {
    if (complete_seal) {
        require(state.phase >= IntentPhase::complete_seal && state.data_synced,
                "intent recovery acquired a seal before the complete data synchronization");
        state.home = static_cast<std::uint8_t>(state.published + 1);
    } else {
        require(!state.seal_synced || state.anchor_synced,
                "intent recovery discarded a synchronized seal without a durable target");
    }
    state.published = state.home;
    state.phase = IntentPhase::idle;
    state.data_synced = false;
    state.seal_synced = false;
    state.anchor_synced = false;
    return state;
}

std::vector<IntentState> intent_successors(const IntentState& state) {
    std::vector<IntentState> next;
    if (state.phase == IntentPhase::idle) {
        if (state.home < kModeledRedoGeneration) {
            auto prepared = state;
            prepared.phase = IntentPhase::partial_intent;
            next.push_back(prepared);
        }
        return next;
    }
    // A provisional tail can be removed only before a complete synchronized
    // seal, or after the final anchor is already synchronized.
    if (!state.seal_synced || state.anchor_synced) {
        next.push_back(recover_intent(state, false));
    }
    if (state.phase >= IntentPhase::complete_seal) {
        next.push_back(recover_intent(state, true));
    }
    auto candidate = state;
    if (state.phase == IntentPhase::retiring) {
        candidate.published = candidate.home;
        candidate.acknowledged = candidate.home;
        candidate.phase = IntentPhase::idle;
        candidate.data_synced = false;
        candidate.seal_synced = false;
        candidate.anchor_synced = false;
    } else {
        candidate.phase = static_cast<IntentPhase>(static_cast<std::uint8_t>(state.phase) + 1);
        if (candidate.phase == IntentPhase::durable_tail) {
            candidate.data_synced = true;
        } else if (candidate.phase == IntentPhase::durable_seal) {
            candidate.seal_synced = true;
        } else if (candidate.phase == IntentPhase::target_anchor_synced) {
            candidate.anchor_synced = true;
            candidate.home = static_cast<std::uint8_t>(candidate.published + 1);
        }
    }
    next.push_back(candidate);
    return next;
}

void check_tail_intent() {
    std::set<IntentState> visited{IntentState{}};
    std::vector<IntentState> work{IntentState{}};
    std::size_t edges = 0;
    bool partial_rollback = false;
    bool complete_seal_rollforward = false;
    bool retired_ack = false;
    for (std::size_t cursor = 0; cursor < work.size(); ++cursor) {
        const auto state = work[cursor];
        verify_intent(state);
        for (const auto& successor : intent_successors(state)) {
            require(successor.home >= state.home && successor.acknowledged >= state.acknowledged,
                    "tail intent transition regressed acknowledged data");
            partial_rollback |= state.phase == IntentPhase::partial_tail &&
                                successor.phase == IntentPhase::idle && successor.home == state.home;
            complete_seal_rollforward |= state.phase == IntentPhase::complete_seal &&
                                         successor.phase == IntentPhase::idle && successor.home > state.home;
            retired_ack |=
                state.phase == IntentPhase::retiring && successor.acknowledged > state.acknowledged;
            ++edges;
            if (visited.insert(successor).second) {
                work.push_back(successor);
            }
        }
    }
    require(partial_rollback && complete_seal_rollforward && retired_ack,
            "tail intent exploration omitted a publication or recovery witness");
    std::cout << "V3 sealed tail intent abstraction: " << visited.size() << " states, " << edges
              << " transitions\n";
}

enum class CowPhase : std::uint8_t {
    idle,
    partial_marker,
    complete_marker,
    synchronized_marker,
    partial_tail,
    complete_tail,
    anchor_written,
    home_synced,
    retiring,
    recovery_pending,
    recovery_synced
};

enum class CowPeer : std::uint8_t { stable, target, torn };

struct CowState {
    std::uint8_t base = 1;
    std::uint8_t visible = 1;
    std::uint8_t home = 1;
    std::uint8_t acknowledged = 1;
    CowPhase phase = CowPhase::idle;
    bool complete_tail = false;
    CowPeer peer = CowPeer::stable;
    auto operator<=>(const CowState&) const = default;
};

void verify_cow(const CowState& state) {
    require(state.acknowledged <= state.visible && state.base <= state.visible &&
                state.visible <= state.home && state.home <= kModeledRedoGeneration,
            "COW intent regressed acknowledged data");
    if (state.phase == CowPhase::idle) {
        require(state.home == state.base && state.home == state.visible,
                "retired COW intent must expose exact synchronized home");
    } else if (state.home > state.base) {
        require(state.complete_tail && state.peer == CowPeer::target,
                "after the common main barrier, no partial tail or torn target remains");
    }
}

/// A retired marker permits only the known synchronized home. Recovery never supplies a live acknowledgement.
CowState finish_cow(CowState state, bool acknowledge = false) {
    state.base = state.home;
    state.visible = state.home;
    if (acknowledge) {
        state.acknowledged = state.home;
    }
    state.phase = CowPhase::idle;
    state.complete_tail = false;
    state.peer = CowPeer::stable;
    return state;
}

std::vector<CowState> cow_successors(const CowState& state) {
    std::vector<CowState> next;
    auto candidate = state;
    if (state.phase == CowPhase::idle) {
        if (state.home < kModeledRedoGeneration) {
            candidate.phase = CowPhase::partial_marker;
            next.push_back(candidate);
        }
        return next;
    }
    if (state.phase == CowPhase::recovery_pending) {
        // A recovery transfer may be interrupted before its common main synchronization.
        next.push_back(state);
        if (state.home == state.base && state.complete_tail) {
            candidate.complete_tail = false;
            next.push_back(candidate);
        }
        candidate = state;
        candidate.phase = CowPhase::recovery_synced;
        if (state.complete_tail) {
            candidate.home = static_cast<std::uint8_t>(state.base + 1);
            candidate.peer = CowPeer::target;
        } else {
            candidate.peer = CowPeer::stable;
        }
        next.push_back(candidate);
        return next;
    }
    if (state.phase == CowPhase::recovery_synced) {
        next.push_back(state); // A cut during marker retirement may leave the same checked outcome.
        next.push_back(finish_cow(state));
        return next;
    }
    if (state.phase <= CowPhase::complete_marker) {
        next.push_back(finish_cow(state)); // Unsynchronized metadata cannot authorize any home transfer.
    }
    if (state.phase >= CowPhase::complete_marker) {
        // Complete persisted metadata survives independently of unsynchronized data/anchor writes.
        const auto synchronized = state.phase >= CowPhase::home_synced;
        for (const auto full : {false, true}) {
            if ((synchronized && !full) || (full && state.phase < CowPhase::complete_tail)) {
                continue;
            }
            for (const auto peer : {CowPeer::stable, CowPeer::target, CowPeer::torn}) {
                if ((synchronized && peer != CowPeer::target) ||
                    (state.phase < CowPhase::anchor_written && peer != CowPeer::stable)) {
                    continue;
                }
                auto recovered = state;
                recovered.phase = CowPhase::recovery_pending;
                recovered.complete_tail = full;
                recovered.peer = peer;
                next.push_back(recovered);
            }
        }
    }
    if (state.phase == CowPhase::home_synced) {
        // Optional retirement deferral acknowledges this already synchronized target. The original
        // marker's base remains the recovery authority until the retirement transition succeeds.
        candidate.phase = CowPhase::retiring;
        candidate.visible = state.home;
        candidate.acknowledged = state.home;
        next.push_back(candidate);
        candidate = state;
    }
    if (state.phase == CowPhase::retiring) {
        next.push_back(finish_cow(state));
        next.push_back(finish_cow(state, true));
        return next;
    }
    candidate.phase = static_cast<CowPhase>(static_cast<std::uint8_t>(state.phase) + 1);
    if (candidate.phase == CowPhase::home_synced) {
        candidate.home = static_cast<std::uint8_t>(state.base + 1);
        candidate.complete_tail = true;
        candidate.peer = CowPeer::target;
    }
    next.push_back(candidate);
    return next;
}

void check_cow_intent() {
    std::set<CowState> visited{CowState{}};
    std::vector<CowState> work{CowState{}};
    std::size_t edges = 0;
    bool premature_anchor_rollback = false;
    bool torn_anchor_rollforward = false;
    bool retired_ack = false;
    bool pending_ack = false;
    for (std::size_t cursor = 0; cursor < work.size(); ++cursor) {
        const auto state = work[cursor];
        verify_cow(state);
        for (const auto& successor : cow_successors(state)) {
            require(successor.home >= state.home && successor.acknowledged >= state.acknowledged,
                    "provisional COW recovery regressed synchronized or acknowledged data");
            premature_anchor_rollback |= state.phase == CowPhase::recovery_pending && !state.complete_tail &&
                                         state.peer == CowPeer::target &&
                                         successor.phase == CowPhase::recovery_synced &&
                                         successor.home == state.home;
            torn_anchor_rollforward |= state.phase == CowPhase::recovery_pending && state.complete_tail &&
                                       state.peer == CowPeer::torn &&
                                       successor.phase == CowPhase::recovery_synced &&
                                       successor.home > state.home;
            retired_ack |= state.phase == CowPhase::retiring && successor.acknowledged > state.acknowledged;
            pending_ack |= state.phase == CowPhase::home_synced && successor.phase == CowPhase::retiring &&
                           successor.acknowledged > state.acknowledged && successor.visible == successor.home;
            if (state.phase != CowPhase::idle) {
                require(successor.phase != CowPhase::partial_marker,
                        "a new COW marker cannot arm before exact retirement");
            }
            ++edges;
            if (visited.insert(successor).second) {
                work.push_back(successor);
            }
        }
    }
    require(premature_anchor_rollback && torn_anchor_rollforward && retired_ack && pending_ack,
            "COW intent exploration missed a required authority boundary");
    std::cout << "V3 COW intent abstraction: " << visited.size() << " states, " << edges << " transitions\n";
}

enum class DeferredPhase : std::uint8_t {
    idle,
    partial_append,
    complete_append,
    synced_append,
    transferred,
    first_anchor,
    first_synced,
    second_anchor,
    home_synced,
    retiring
};

struct DeferredState {
    std::uint8_t base = 1;
    std::uint8_t redo = 1;
    std::uint8_t visible = 1;
    std::uint8_t acknowledged = 1;
    std::uint8_t home = 1;
    std::array<std::uint8_t, 2> anchors{1, 1};
    std::size_t first_slot = 0;
    DeferredPhase phase = DeferredPhase::idle;
    auto operator<=>(const DeferredState&) const = default;
};

/// Zero denotes a torn slot. Recovery has the complete logical fresh-page chain through redo.
void verify_deferred(const DeferredState& state) {
    require(state.base <= state.home && state.home <= state.redo && state.redo <= kModeledRedoGeneration &&
                state.redo - state.base <= kModeledPrefix && state.acknowledged <= state.visible &&
                state.visible <= state.redo,
            "deferred publication escaped the bounded synchronized redo authority");
    require(std::ranges::any_of(
                state.anchors,
                [&](auto generation) { return generation == state.base || generation == state.redo; }),
            "deferred checkpoint lost its last recoverable anchor");
    if (state.phase >= DeferredPhase::home_synced) {
        require(state.home == state.redo && state.anchors.front() == state.redo &&
                    state.anchors.back() == state.redo,
                "deferred retirement precedes the complete home barrier");
    }
}

DeferredState recover_deferred(DeferredState state, bool complete_append) {
    verify_deferred(state);
    if (complete_append) {
        require(state.phase == DeferredPhase::complete_append,
                "incomplete suffix acquired recovery authority");
        ++state.redo;
    }
    state.base = state.redo;
    state.home = state.redo;
    state.visible = state.redo;
    state.anchors.fill(state.redo);
    state.first_slot = 0;
    state.phase = DeferredPhase::idle;
    return state;
}

std::vector<DeferredState> deferred_successors(const DeferredState& state) {
    std::vector<DeferredState> next;
    auto candidate = state;
    switch (state.phase) {
    case DeferredPhase::idle:
        if (state.redo < kModeledRedoGeneration && state.redo - state.base < kModeledPrefix) {
            candidate.phase = DeferredPhase::partial_append;
            next.push_back(candidate);
        }
        if (state.redo != state.base) {
            candidate = state;
            const auto base_slot = static_cast<std::size_t>(state.base % 2);
            candidate.first_slot = state.anchors[base_slot] == state.base ? 1 - base_slot
                                   : state.anchors.front() == state.redo  ? 1
                                                                          : 0;
            candidate.phase = DeferredPhase::first_anchor;
            next.push_back(candidate);
        }
        break;
    case DeferredPhase::partial_append:
        candidate.phase = DeferredPhase::complete_append;
        next.push_back(candidate);
        break;
    case DeferredPhase::complete_append:
        candidate.phase = DeferredPhase::synced_append;
        ++candidate.redo;
        next.push_back(candidate);
        next.push_back(recover_deferred(state, true));
        break;
    case DeferredPhase::synced_append:
        candidate.phase = DeferredPhase::transferred;
        candidate.visible = state.redo;
        next.push_back(candidate);
        break;
    case DeferredPhase::transferred:
        candidate.acknowledged = state.visible;
        candidate.phase = DeferredPhase::idle;
        next.push_back(candidate);
        break;
    case DeferredPhase::first_anchor:
    case DeferredPhase::second_anchor: {
        const auto first = state.phase == DeferredPhase::first_anchor;
        const auto slot = first ? state.first_slot : 1 - state.first_slot;
        // Before the barrier the reached slot can retain old bytes, tear, or completely persist.
        for (const auto reached : {state.anchors[slot], std::uint8_t{0}, state.redo}) {
            auto cut = state;
            cut.anchors[slot] = reached;
            next.push_back(recover_deferred(cut, false));
        }
        candidate.anchors[slot] = state.redo;
        candidate.home = state.redo;
        candidate.phase = first ? DeferredPhase::first_synced : DeferredPhase::home_synced;
        next.push_back(candidate);
        break;
    }
    case DeferredPhase::first_synced:
        candidate.phase = DeferredPhase::second_anchor;
        next.push_back(candidate);
        break;
    case DeferredPhase::home_synced:
        candidate.phase = DeferredPhase::retiring;
        next.push_back(candidate);
        break;
    case DeferredPhase::retiring:
        next.push_back(state); // A failed retirement sync is retryable with the home boundary durable.
        break;
    }
    next.push_back(recover_deferred(state, false));
    return next;
}

void check_deferred_home() {
    std::set<DeferredState> visited{DeferredState{}};
    std::vector<DeferredState> work{DeferredState{}};
    std::size_t edges = 0;
    bool acknowledged_before_home = false;
    bool full = false;
    bool checkpoint = false;
    for (std::size_t cursor = 0; cursor < work.size(); ++cursor) {
        const auto state = work[cursor];
        verify_deferred(state);
        acknowledged_before_home |= state.acknowledged > state.home;
        full |= state.redo - state.base == kModeledPrefix;
        checkpoint |= state.phase == DeferredPhase::retiring;
        for (const auto& successor : deferred_successors(state)) {
            require(successor.redo >= state.redo && successor.acknowledged >= state.acknowledged &&
                        successor.visible >= state.acknowledged,
                    "deferred recovery regressed an acknowledged generation");
            ++edges;
            if (visited.insert(successor).second) {
                work.push_back(successor);
            }
        }
    }
    require(acknowledged_before_home && full && checkpoint,
            "deferred home exploration omitted an acknowledgement or checkpoint boundary");
    std::cout << "V3 deferred home abstraction: " << visited.size() << " states, " << edges
              << " transitions\n";
}

} // namespace

int main() {
    try {
        check_protocol();
        check_retained_redo();
        check_tail_intent();
        check_cow_intent();
        check_deferred_home();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "V3 abstract protocol: " << error.what() << '\n';
        return 1;
    }
}
