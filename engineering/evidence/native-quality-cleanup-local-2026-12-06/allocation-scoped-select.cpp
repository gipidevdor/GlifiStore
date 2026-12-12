// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "core/state.hpp"
#include "glifistore/sql/parser.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {
struct Allocations {
    std::size_t count = 0;
    std::size_t bytes = 0;
};

thread_local Allocations* tracking = nullptr;

class AllocationScope {
  public:
    explicit AllocationScope(Allocations& counters) noexcept {
        tracking = &counters;
    }

    AllocationScope(const AllocationScope&) = delete;
    AllocationScope& operator=(const AllocationScope&) = delete;

    ~AllocationScope() {
        tracking = nullptr;
    }
};

void* allocate(std::size_t size) {
    if (void* memory = std::malloc(size == 0 ? 1 : size)) {
        if (tracking) {
            ++tracking->count;
            tracking->bytes += size;
        }
        return memory;
    }
    throw std::bad_alloc{};
}

template <typename T> T take(glifistore::Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(*result);
}

void probe(const glifistore::detail::CatalogState& catalog, std::size_t columns) {
    std::string input = "SELECT ";
    std::vector<std::string> expected;
    expected.reserve(columns);
    for (std::size_t column = 0; column < columns; ++column) {
        if (column != 0) {
            input += ',';
        }
        auto& label = expected.emplace_back("projection_alias_with_enough_bytes_to_require_its_own_string_");
        label += std::to_string(column);
        input += "a.id AS " + label;
    }
    input += " FROM a CROSS JOIN b ORDER BY a.id FETCH FIRST 0 ROWS ONLY";
    const auto statement = take(glifistore::sql::parse(input));
    const auto& select = std::get<glifistore::sql::Select>(statement);
    const auto run = [&] { return take(glifistore::detail::run_select(catalog, select, {})); };
    const auto check = run();
    if (!check.rows.empty() || check.columns != expected) {
        throw std::runtime_error("unexpected query result");
    }
    Allocations allocations;
    const auto counted = [&] {
        AllocationScope scope{allocations};
        return run();
    }();
    if (!counted.rows.empty() || counted.columns != expected) {
        throw std::runtime_error("unexpected counted query result");
    }
    std::printf("%zu %zu %zu\n", columns, allocations.count, allocations.bytes);
}
} // namespace

void* operator new(std::size_t size) {
    return allocate(size);
}

void* operator new[](std::size_t size) {
    return allocate(size);
}

void operator delete(void* address) noexcept {
    std::free(address);
}

void operator delete[](void* address) noexcept {
    std::free(address);
}

int main() {
    glifistore::detail::CatalogState catalog;
    for (std::string_view input :
         {"CREATE TABLE a(id BIGINT PRIMARY KEY)", "CREATE TABLE b(id BIGINT PRIMARY KEY)"}) {
        take(glifistore::detail::run_statement(catalog, take(glifistore::sql::parse(input)), {}));
    }
    probe(catalog, 2);
    probe(catalog, 1'024);
}
