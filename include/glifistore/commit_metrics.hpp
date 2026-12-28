// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

/// @file
/// @brief Volatile observations of acknowledged native V3 commits.

#pragma once

#include <cstdint>

namespace glifistore {

/// Physical publication actually used by the writer, independently of SQL statement count.
enum class CommitProtocol { ordinary_redo, retained_redo, deferred_home, cow_intent, sealed_tail };

/// First reason the commit did not select deferred home or a metadata-only intent.
enum class CommitFallback {
    none,
    no_preference,
    anchor_mode,
    non_fresh_tail,
    predecessor_credits,
    frame_threshold,
    page_roles
};

/// First obligation forcing earlier acknowledged records to be retired in this commit.
enum class CommitRetirement {
    none,
    pending_retirement,
    incompatible_successor,
    record_capacity,
    profile_change,
    physical_capacity,
    logical_capacity
};

/// Successful native transfers to one named owner. Excludes reads, resizing and private scratch.
struct CommitIo {
    /// Bytes accepted by successful write calls.
    std::uint64_t write_bytes{};
    /// Successful positional or vectored write calls.
    std::uint64_t writes{};
    /// Successful file synchronization calls.
    std::uint64_t syncs{};
    /// Elapsed time in successful synchronization calls, in nanoseconds.
    std::uint64_t sync_wait_ns{};
};

/// Scheduling of one SQL publication on the measured owner.
struct CommitSchedule {
    /// Physical SQL participants. Zero for storage-only publications.
    std::uint32_t participants{};
    /// Requests captured together, including any later delegated individually. Zero on bypass.
    std::uint32_t captured{};
    /// Owner-local queue capture shared across fallback generations. Zero on bypass or exhaustion.
    std::uint64_t capture_id{};
    /// Nanoseconds from first enqueue to capture, shared by every member of that capture.
    std::uint64_t queue_ns{};
    /// Common declined group attempt before individual fallback, including any speculative waits.
    std::uint64_t declined_group_ns{};
    /// Nanoseconds waiting for the writer mutex on the successful publication path.
    std::uint64_t writer_wait_ns{};
    /// Nanoseconds acquiring exclusive file access before transport, included in preparation_ns.
    std::uint64_t initial_gate_wait_ns{};
    /// Nanoseconds under the final writer from acquisition to entry into the catalog publisher.
    std::uint64_t preparation_ns{};
};

/// One acknowledged physical publication. Counts are diagnostic, never recovery authority.
struct CommitMetrics {
    /// Acknowledged physical anchor generation.
    std::uint64_t generation{};
    /// Logical page images before transport encoding.
    std::uint64_t frames{};
    /// Transport selected for this publication.
    CommitProtocol protocol{};
    /// First exclusion from automatic fresh-tail transport.
    CommitFallback fallback{};
    /// Reason for settling prior work before arming this record.
    CommitRetirement retirement{};
    /// Whether this installed record still needs WAL retirement at acknowledgment.
    bool deferred_retirement{};
    /// Whether the writer opened the reader gate during publication.
    bool read_overlap{};
    /// Retained prefix records at entry, excluding standalone retirement.
    std::uint64_t prior_records{};
    /// Stored retained prefix bytes at entry, including alignment.
    std::uint64_t prior_wal_bytes{};
    /// Main file transfers, including predecessor installation.
    CommitIo main;
    /// Log transfers, including any initial binding synchronization.
    CommitIo wal;
    /// Elapsed nanoseconds reacquiring the exclusive file gate.
    std::uint64_t read_gate_wait_ns{};
    /// Elapsed nanoseconds from predecessor settlement through adoption.
    std::uint64_t publication_ns{};
    /// Time spent retiring prior acknowledged work, already included in publication_ns.
    std::uint64_t retirement_ns{};
    /// Writer-side scheduling shared by this physical generation.
    CommitSchedule schedule{};
};

} // namespace glifistore
