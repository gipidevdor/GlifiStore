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

} // namespace

int main() {
    try {
        check_protocol();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "V3 abstract protocol: " << error.what() << '\n';
        return 1;
    }
}
