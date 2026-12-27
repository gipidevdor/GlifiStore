// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "storage/paged/wire.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace glifistore::storage::paged {

inline constexpr std::size_t kMaxRootEpochs = 4096;

class RootEpoch {
    friend class EpochRegistry;

    struct Scope {};

    class ConstructionToken {
        friend class EpochRegistry;
        ConstructionToken() = default;
    };

  public:
    RootEpoch(ConstructionToken, const Anchor& anchor, const RootSet& roots,
              std::shared_ptr<const Scope> scope) noexcept;
    RootEpoch(const RootEpoch&) = delete;
    RootEpoch& operator=(const RootEpoch&) = delete;

    [[nodiscard]] const Anchor& anchor() const noexcept;
    [[nodiscard]] const RootSet& roots() const noexcept;

  private:
    const Anchor anchor_;
    const RootSet roots_;
    const std::shared_ptr<const Scope> scope_;
};

/// Local registry for one serialized writer. Retained roots can outlive it and
/// independent strong owners can release on other threads.
class EpochRegistry {
    class ConstructionToken {
        friend class EpochRegistry;
        ConstructionToken() = default;
    };

  public:
    EpochRegistry(ConstructionToken, Identity identity, std::size_t capacity);
    EpochRegistry(const EpochRegistry&) = delete;
    EpochRegistry& operator=(const EpochRegistry&) = delete;

    [[nodiscard]] static Result<std::unique_ptr<EpochRegistry>> create(Identity identity,
                                                                       std::size_t capacity);
    /// The caller checks the full descriptors through the storage or planning authority.
    /// Register the resulting strong owner before preparing it for publication.
    [[nodiscard]] Result<std::shared_ptr<const RootEpoch>> register_epoch(const Anchor& anchor,
                                                                          const RootSet& roots);
    /// Check that this exact registry minted the supplied epoch.
    [[nodiscard]] bool owns(const RootEpoch& epoch) const noexcept;
    /// Check that the supplied control block owns the registered epoch.
    [[nodiscard]] bool owns_epoch_owner(const std::shared_ptr<const RootEpoch>& epoch) const noexcept;
    [[nodiscard]] std::optional<std::uint64_t> oldest_live_generation() const noexcept;

  private:
    struct Entry {
        std::uint64_t generation;
        std::weak_ptr<const RootEpoch> owner;
    };

    Identity identity_;
    std::size_t capacity_;
    const std::shared_ptr<const RootEpoch::Scope> scope_;
    std::vector<Entry> entries_;
};

} // namespace glifistore::storage::paged
