// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "catalog/catalog_validation.hpp"

#include "core/bounded_borrowed_keys.hpp"
#include "core/composite_primary_key.hpp"
#include "core/memory_primary_key.hpp"
#include "core/state.hpp"
#include "storage/scalar_codec.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

namespace glifistore::detail {
namespace {

struct CatalogFailure {
    Error error;
};

[[noreturn]] void fail(std::string message, ErrorCode code = ErrorCode::corruption) {
    throw CatalogFailure{Error{code, std::move(message)}};
}

/// Account for resident catalog data before publication without creating a wire image.
class CatalogExtent {
  public:
    explicit CatalogExtent(std::size_t existing = 0) noexcept : size_(existing) {}

    void account(std::size_t bytes) {
        if (bytes > kMaxCatalogBytes - size_) {
            fail("catalog resident data exceeds 320 MiB limit", ErrorCode::limit);
        }
        size_ += bytes;
    }

    void text(std::string_view value) {
        if (value.size() > kMaxTextBytes) {
            fail("catalog text exceeds 1 MiB limit", ErrorCode::limit);
        }
        account(sizeof(std::uint32_t));
        account(value.size());
    }

    void bigint(std::int64_t) {
        account(kCatalogBigintCellBytes);
    }

    void account_native_bigints(std::size_t cells) {
        static_assert(kMaxCells <= std::numeric_limits<std::size_t>::max() / kCatalogBigintCellBytes);
        account(cells * kCatalogBigintCellBytes);
    }

    [[nodiscard]] bool fits_native_bigints(std::size_t cells) const noexcept {
        return cells <= (kMaxCatalogBytes - size_) / kCatalogBigintCellBytes;
    }

    void value(const Value& value) {
        if (value.valueless_by_exception()) {
            fail("invalid catalog value");
        }
        account(kCatalogValueTagBytes);
        if (const auto* string = std::get_if<std::string>(&value)) {
            text(*string);
        } else if (std::holds_alternative<bool>(value)) {
            account(1);
        } else if (std::holds_alternative<Date>(value)) {
            account(sizeof(std::uint32_t));
        } else if (std::holds_alternative<Decimal>(value)) {
            account(sizeof(std::uint64_t));
            account(1);
        } else if (!std::holds_alternative<std::monostate>(value)) {
            account(sizeof(std::uint64_t));
        }
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return size_;
    }

  private:
    std::size_t size_;
};

/// Count the shared schema prefix. The resident route charges the two counts in encounter order.
void account_catalog_schema(CatalogExtent& writer, std::string_view name, std::span<const Column> columns,
                            std::span<const std::size_t> composite) {
    writer.text(name);
    writer.account(1 + sizeof(std::uint32_t));
    for (const auto& column : columns) {
        writer.text(column.name);
        writer.account(2 + sizeof(std::uint32_t));
    }
    if (!composite.empty()) {
        writer.account((composite.size() + 1U) * sizeof(std::uint16_t));
    }
}

/// Checks a decoded value against the bound column type and constraints.
void check_value(const Value& value, const Column& column) {
    if (std::holds_alternative<std::monostate>(value)) {
        if (!column.nullable || column.primary_key) {
            fail("persisted NULL violates schema");
        }
        return;
    }
    const auto expected = static_cast<std::size_t>(column.type) + 1;
    if (value.index() != expected) {
        fail("persisted value type does not match schema");
    }
    if (const auto* real = std::get_if<double>(&value); real && !std::isfinite(*real)) {
        fail("non-finite persisted DOUBLE");
    }
    if (const auto* text = std::get_if<std::string>(&value);
        text &&
        (text->size() > kMaxTextBytes || (column.max_length != 0 && text->size() > column.max_length))) {
        fail("persisted text violates size limit");
    }
    if (const auto* decimal = std::get_if<Decimal>(&value);
        decimal && !storage::detail::decimal_matches_column(*decimal, column)) {
        fail("persisted DECIMAL violates column precision or scale");
    }
    if (!matches_temporal_column_modifiers(value, column)) {
        fail("persisted temporal or interval value violates column modifiers");
    }
}

/// Validates column definitions and returns the primary column when present.
std::optional<std::size_t> check_schema(const Table& table) {
    if (table.columns.empty() || table.columns.size() > kMaxColumns ||
        static_cast<std::uint8_t>(table.storage) > static_cast<std::uint8_t>(StorageMode::hybrid)) {
        fail("invalid catalog schema or storage mode");
    }
    std::set<std::string_view> names;
    std::optional<std::size_t> primary;
    for (std::size_t index = 0; index < table.columns.size(); ++index) {
        const auto& column = table.columns[index];
        if (column.name.empty() || column.name.size() > kMaxTextBytes || !names.insert(column.name).second ||
            !storage::detail::valid_column_attribute(column)) {
            fail("invalid persisted column definition");
        }
        if (column.primary_key) {
            if (primary || column.nullable) {
                fail("invalid persisted PRIMARY KEY");
            }
            primary = index;
        }
    }
    return primary;
}

/// A durable tuple occupies one ordered list of distinct non-null ordinals.
void check_composite_schema(const Table& table, std::optional<std::size_t> unary_primary) {
    if (!table.primary_key_columns.empty() &&
        (unary_primary || !valid_composite_primary_key(table.columns, table.primary_key_columns))) {
        fail("invalid persisted composite PRIMARY KEY");
    }
}

void account_cells(std::size_t rows, std::size_t columns, std::size_t& total_cells,
                   ErrorCode excess = ErrorCode::corruption) {
    if (rows > kMaxRows || columns == 0 || rows > (kMaxCells - total_cells) / columns) {
        fail("catalog row or cell limit exceeded", excess);
    }
    total_cells += rows * columns;
}

class PrimaryKeys {
  public:
    /// Selects ordered integer or scalar admission for the bound key column.
    PrimaryKeys(const Table& table, std::optional<std::size_t> primary)
        : bigint_column_(primary && table.columns[*primary].type == SqlType::bigint ? primary : std::nullopt),
          ordered_scalar_column_(bigint_column_ ? std::nullopt : primary),
          text_comparison_(primary && table.columns[*primary].type == SqlType::text) {}

    // The current cell has passed schema admission. All admitted cells retain stable owners.
    void check(const Value& value, const Table& table) {
        if (bigint_column_) {
            check_bigint(std::get<std::int64_t>(value), table);
            return;
        }
        if (ordered_scalar_column_) {
            auto order = std::partial_ordering::less;
            if (last_scalar_) {
                if (text_comparison_) {
                    // The schema check established that both stable slots contain TEXT.
                    order = std::string_view{std::get<std::string>(*last_scalar_)} <=>
                            std::string_view{std::get<std::string>(value)};
                } else {
                    order = *last_scalar_ <=> value;
                }
            }
            if (order < 0) {
                last_scalar_ = std::addressof(value);
                ++prefix_size_;
                return;
            }
            if (order == 0) {
                fail("duplicate persisted PRIMARY KEY");
            }
            replay(table, *ordered_scalar_column_, scalar_keys_);
            ordered_scalar_column_.reset();
        }
        if (!scalar_keys_.insert(value)) {
            fail("duplicate persisted PRIMARY KEY");
        }
    }

    /// Check a BIGINT in its stable native slot or boxed cell.
    void check_bigint(const std::int64_t& key, const Table& table) {
        assert(bigint_column_.has_value());
        if (bigint_ordered_) {
            if (!last_integer_ || key > *last_integer_) {
                last_integer_ = key;
                ++prefix_size_;
                return;
            }
            if (key == *last_integer_) {
                fail("duplicate persisted PRIMARY KEY");
            }
            replay(table, *bigint_column_, bigint_keys_);
            bigint_ordered_ = false;
        }
        if (!bigint_keys_.insert(key)) {
            fail("duplicate persisted PRIMARY KEY");
        }
    }

  private:
    /// Replays the validated base and delta prefix into the bounded membership check.
    template <typename Hash, typename Key>
    void replay(const Table& table, std::size_t column, BoundedBorrowedKeys<Hash, Key>& keys) {
        const auto base_prefix = std::min(table.base ? table.base->row_count : 0, prefix_size_);
        keys.start(prefix_size_ + 1);
        // The admitted prefix is strictly increasing across both segments.
        if constexpr (std::is_same_v<Key, std::int64_t>) {
            for (std::size_t row = 0; row < base_prefix; ++row) {
                static_cast<void>(keys.insert(table.base->bigint_cell_at(row, column)));
            }
            for (std::size_t row = 0; row < prefix_size_ - base_prefix; ++row) {
                static_cast<void>(keys.insert(table.delta.bigint_cell_at(row, column)));
            }
        } else {
            for (std::size_t row = 0; row < base_prefix; ++row) {
                static_cast<void>(keys.insert(table.base->columns[column][row]));
            }
            for (std::size_t row = 0; row < prefix_size_ - base_prefix; ++row) {
                static_cast<void>(keys.insert(table.delta[row][column]));
            }
        }
    }

    BoundedBorrowedKeys<> scalar_keys_;
    BoundedBorrowedKeys<std::hash<std::int64_t>, std::int64_t> bigint_keys_;
    std::optional<std::size_t> bigint_column_;
    bool bigint_ordered_ = true;
    std::optional<std::size_t> ordered_scalar_column_;
    bool text_comparison_;
    std::optional<std::int64_t> last_integer_;
    const Value* last_scalar_ = nullptr;
    std::size_t prefix_size_ = 0;
};

/// Borrow complete, admitted rows when checking their tuple identities.
void check_composite_row(auto& keys, std::size_t row) {
    if (!keys.insert(row)) {
        fail("duplicate persisted PRIMARY KEY");
    }
}

/// Keep an exact delta lookup only after checking the whole table in encounter order.
[[nodiscard]] std::optional<MemoryKeyOrder> finish_composite_key_order(const Table& table, const auto& keys) {
    if (table.base || table.primary_key_columns.empty()) {
        return std::nullopt;
    }
    if (!keys.ordered()) {
        if (const auto* retained = checked_composite_key_order(table);
            retained && retained->order && keys.matches_permutation(*retained)) {
            return *retained;
        }
    }
    return keys.take_order();
}

struct MemoryKeyValidation {
    const Table* table;
    std::optional<MemoryPrimaryKeyLookup> successor{};
    std::optional<MemoryKeyOrder> composite_key_order{};
};

/// Traverse logical tables in catalog order, preparing a lookup for the selected table.
[[nodiscard]] Result<void> traverse_catalog(const CatalogState& state, CatalogExtent& writer,
                                            MemoryKeyValidation* memory_keys = nullptr,
                                            CatalogState* checked_recovery = nullptr) {
    try {
        if (state.tables.size() > kMaxTables) {
            fail("catalog table limit exceeded", ErrorCode::limit);
        }
        writer.account(kCatalogEnvelopeBytes);
        std::size_t total_cells = 0;
        for (const auto& [name, table] : state.tables) {
            if (name.empty()) {
                fail("empty table name");
            }
            const auto declared_primary = check_schema(table);
            const bool composite = !table.primary_key_columns.empty();
            if (composite) {
                check_composite_schema(table, declared_primary);
            }
            // The native index walk has already checked exact unary equality and cardinality.
            const auto primary = checked_recovery ? std::nullopt : declared_primary;
            const bool stores_bigints = table.delta.stores_bigints();
            if (stores_bigints && DeltaRows::format_for_schema(table.columns) != DeltaRows::Format::bigints) {
                fail("invalid schema for BIGINT delta");
            }
            const auto base_rows = table.base ? table.base->row_count : 0;
            if (base_rows > kMaxRows || table.delta.size() > kMaxRows - base_rows ||
                (table.base &&
                 (table.base->columns.size() != table.columns.size() || table.storage == StorageMode::row ||
                  (table.base->bigint_column_slots() != 0 &&
                   table.base->bigint_column_slots() != table.columns.size())))) {
                fail("invalid column segment dimensions");
            }
            account_cells(base_rows + table.delta.size(), table.columns.size(), total_cells,
                          ErrorCode::limit);
            account_catalog_schema(writer, name, table.columns, table.primary_key_columns);
            // Any fallback membership borrows from the stable catalog for this traversal.
            PrimaryKeys keys(table, primary);
            CompositePrimaryKeys composite_keys{[&table](std::size_t left, std::size_t right) {
                return compare_composite_table_keys(table, left, right);
            }};
            const auto prepare_memory = memory_keys && memory_keys->table == std::addressof(table);
            const auto checked_memory = prepare_memory && primary.has_value() && !table.base;
            const Value* previous_key = nullptr;
            bool ordered_memory_keys = true;
            writer.account(sizeof(std::uint64_t));
            if (table.base) {
                for (std::size_t column_index = 0; column_index < table.columns.size(); ++column_index) {
                    const auto& column = table.base->columns[column_index];
                    const auto& descriptor = table.columns[column_index];
                    const bool key_column = primary == column_index;
                    if (table.base->bigint_column_slots() != 0) {
                        const auto dense = table.base->bigint_cells(column_index);
                        // Keep the checked boxed key route for boxed in-memory keys.
                        if (ColumnSegment::stores_dense_bigints(descriptor) &&
                            (!key_column || !dense.empty())) {
                            if (!column.empty() || dense.size() != base_rows) {
                                fail("invalid dense BIGINT column segment");
                            }
                            if (key_column) {
                                if (!writer.fits_native_bigints(dense.size())) {
                                    // Keep the original key/byte admission order at the first failing cell.
                                    for (const auto& key : dense) {
                                        keys.check_bigint(key, table);
                                        writer.bigint(key);
                                    }
                                    continue;
                                }
                                for (const auto& key : dense) {
                                    keys.check_bigint(key, table);
                                }
                            }
                            writer.account_native_bigints(dense.size());
                            continue;
                        }
                        if (!dense.empty()) {
                            fail("invalid dense BIGINT column segment");
                        }
                    }
                    if (column.size() != base_rows) {
                        fail("ragged column segment");
                    }
                    for (const auto& value : column) {
                        check_value(value, descriptor);
                        if (key_column) {
                            keys.check(value, table);
                        }
                        writer.value(value);
                    }
                }
                if (composite) {
                    for (std::size_t row = 0; row < base_rows; ++row) {
                        check_composite_row(composite_keys, row);
                    }
                }
            }
            writer.account(sizeof(std::uint64_t));
            if (stores_bigints) {
                const auto width = table.columns.size();
                if (!table.delta.empty() && table.delta.bigints_at(0).size() != width) {
                    fail("invalid delta record dimensions");
                }
                if (!primary && !composite) {
                    writer.account_native_bigints(table.delta.size() * width);
                } else {
                    const std::int64_t* previous_native_key = nullptr;
                    const auto admit_key = [&](const std::int64_t& key) {
                        if (!checked_memory) {
                            keys.check_bigint(key, table);
                        } else if (ordered_memory_keys) {
                            if (previous_native_key) {
                                if (key == *previous_native_key) {
                                    fail("duplicate persisted PRIMARY KEY");
                                }
                                ordered_memory_keys = *previous_native_key < key;
                            }
                            previous_native_key = std::addressof(key);
                        }
                    };
                    for (std::size_t ordinal = 0; ordinal < table.delta.size();) {
                        const auto first_row = base_rows + ordinal;
                        const auto block = table.delta.bigint_block_at(ordinal);
                        ordinal += block.size() / width;
                        if ((primary || composite) && !writer.fits_native_bigints(block.size())) {
                            // Preserve the key versus byte-bound order on the first nonfitting cell.
                            for (std::size_t column = 0; column < block.size(); ++column) {
                                if (primary == column % width) {
                                    admit_key(block[column]);
                                }
                                writer.bigint(block[column]);
                                if (composite && column % width + 1 == width) {
                                    check_composite_row(composite_keys, first_row + column / width);
                                }
                            }
                            continue;
                        }
                        if (primary) {
                            for (auto cell = *primary; cell < block.size(); cell += width) {
                                admit_key(block[cell]);
                            }
                        } else if (composite) {
                            for (std::size_t row = first_row; row < base_rows + ordinal; ++row) {
                                check_composite_row(composite_keys, row);
                            }
                        }
                        writer.account_native_bigints(block.size());
                    }
                }
            } else {
                auto ordinal = base_rows;
                for (const auto row : table.delta.view()) {
                    if (row.size() != table.columns.size()) {
                        fail("invalid delta record dimensions");
                    }
                    for (std::size_t index = 0; index < row.size(); ++index) {
                        check_value(row[index], table.columns[index]);
                        if (primary && *primary == index) {
                            if (!checked_memory) {
                                keys.check(row[index], table);
                            } else if (ordered_memory_keys) {
                                const auto& key = row[index];
                                if (previous_key) {
                                    if (key == *previous_key) {
                                        fail("duplicate persisted PRIMARY KEY");
                                    }
                                    ordered_memory_keys = *previous_key < key;
                                }
                                previous_key = std::addressof(key);
                            }
                        }
                        writer.value(row[index]);
                    }
                    if (composite) {
                        check_composite_row(composite_keys, ordinal++);
                    }
                }
            }
            if (checked_memory) {
                auto lookup = build_memory_primary_key(table, *primary, ordered_memory_keys);
                if (!lookup) {
                    return std::unexpected(std::move(lookup.error()));
                }
                memory_keys->successor = std::move(*lookup);
            }
            if (prepare_memory) {
                memory_keys->composite_key_order = finish_composite_key_order(table, composite_keys);
            } else if (checked_recovery && composite) {
                checked_recovery->tables.at(name).composite_key_order =
                    finish_composite_key_order(table, composite_keys);
            }
        }
        return {};
    } catch (CatalogFailure& failure) {
        return std::unexpected(std::move(failure.error));
    }
}

} // namespace

Result<std::size_t> measure_catalog_table_header(std::string_view name, std::span<const Column> columns,
                                                 std::span<const std::size_t> composite) try {
    if (name.empty() || columns.empty() || columns.size() > kMaxColumns ||
        composite.size() > columns.size()) {
        fail("invalid catalog schema or storage mode");
    }
    CatalogExtent writer;
    account_catalog_schema(writer, name, columns, composite);
    writer.account(2 * sizeof(std::uint64_t));
    return writer.size();
} catch (CatalogFailure& failure) {

    return std::unexpected(std::move(failure.error));
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Checks catalog shape and counts bytes without producing a payload.
[[nodiscard]] Result<std::size_t> validate_catalog(const CatalogState& state) try {
    CatalogExtent writer;
    if (auto validated = traverse_catalog(state, writer); !validated) {
        return std::unexpected(std::move(validated.error()));
    }
    return writer.size();
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

Result<std::size_t> validate_recovered_catalog(CatalogState& state) try {
    CatalogExtent writer;
    if (auto validated = traverse_catalog(state, writer, nullptr, &state); !validated) {
        return std::unexpected(std::move(validated.error()));
    }
    return writer.size();
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Checks a private catalog and installs the changed table's key witness.
[[nodiscard]] Result<std::size_t> validate_memory_catalog(CatalogState& state,
                                                          std::string_view changed_table) try {
    const auto changed = std::ranges::find(state.tables, changed_table,
                                           [](const auto& entry) { return std::string_view(entry.first); });
    if (changed == state.tables.end()) {
        return std::unexpected(Error{ErrorCode::invalid_argument, "missing memory validation table"});
    }
    CatalogExtent writer;
    auto& table = changed->second;
    MemoryKeyValidation keys{std::addressof(table)};
    if (auto validated = traverse_catalog(state, writer, &keys); !validated) {
        return std::unexpected(std::move(validated.error()));
    }
    table.memory_primary_key = std::move(keys.successor);
    table.composite_key_order = std::move(keys.composite_key_order);
    return writer.size();
} catch (const std::bad_alloc&) {

    return std::unexpected(Error{ErrorCode::limit, {}});
}

/// Counts only appended rows starting from the previous validated extent.
[[nodiscard]] Result<std::size_t> measure_catalog_append(std::span<const Row> rows, std::size_t prior_bytes) {
    try {
        if (prior_bytes > kMaxCatalogBytes) {
            fail("catalog resident data exceeds 320 MiB limit", ErrorCode::limit);
        }
        CatalogExtent writer(prior_bytes);
        for (const auto& row : rows) {
            for (const auto& value : row.values) {
                writer.value(value);
            }
        }
        return writer.size();
    } catch (CatalogFailure& failure) {
        return std::unexpected(std::move(failure.error));
    } catch (const std::bad_alloc&) {
        return std::unexpected(Error{ErrorCode::limit, {}});
    }
}

} // namespace glifistore::detail
