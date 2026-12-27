#include "core/delta_rows.hpp"

#include <array>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <string>
#include <vector>

constexpr auto unlimited = std::numeric_limits<std::size_t>::max();
std::size_t remaining = unlimited;

void* operator new(std::size_t bytes) {
    if (remaining != unlimited && remaining-- == 0) {
        remaining = unlimited;
        throw std::bad_alloc{};
    }
    if (void* data = std::malloc(bytes == 0 ? 1 : bytes)) {
        return data;
    }
    throw std::bad_alloc{};
}

void operator delete(void* data) noexcept {
    std::free(data);
}

void operator delete(void* data, std::size_t) noexcept {
    std::free(data);
}

namespace {
using glifistore::Row;
using glifistore::Value;
using glifistore::detail::DeltaRows;
constexpr std::size_t width = 129;
constexpr std::size_t count = 511;

void require(bool ok) {
    if (!ok) {
        std::abort();
    }
}

DeltaRows make_fixture() {
    DeltaRows rows;
    rows.reserve(count, width);
    for (std::size_t i = 0; i < count; ++i) {
        auto row = rows.append_empty_row(width);
        row.front() = static_cast<std::int64_t>(i);
    }
    rows.mutable_at(count - 1).back() = std::string(113, 'x');
    return rows;
}

std::size_t check_edit(const DeltaRows& pinned) {
    const auto* old = pinned[count - 1].data();
    for (std::size_t fail_after = 0; fail_after < 32; ++fail_after) {
        DeltaRows edit = pinned;
        remaining = fail_after;
        try {
            edit.mutable_at(count - 1).front() = std::int64_t{-1};
            remaining = unlimited;
            require(std::get<std::int64_t>(edit[count - 1].front()) == -1 && pinned[count - 1].data() == old);
            return fail_after;
        } catch (const std::bad_alloc&) {
            remaining = unlimited;
            require(edit.size() == count && edit[count - 1].data() == old && pinned[count - 1].data() == old);
        }
    }
    std::abort();
}

std::size_t check_append(const DeltaRows& pinned, bool shared) {
    for (std::size_t fail_after = 0; fail_after < 32; ++fail_after) {
        DeltaRows edit = shared ? DeltaRows(pinned) : make_fixture();
        const auto* old = edit[count - 1].data();
        std::array<Row, 3> input;
        for (auto& row : input) {
            row.values.resize(width);
            row.values.front() = std::int64_t{777};
        }
        remaining = fail_after;
        try {
            edit.append(input);
            remaining = unlimited;
            require(edit.size() == count + input.size());
            require(std::get<std::int64_t>(edit[count].front()) == 777 && input.front().values.empty());
            return fail_after;
        } catch (const std::bad_alloc&) {
            remaining = unlimited;
            require(edit.size() == count && edit[count - 1].data() == old &&
                    std::get<std::string>(edit[count - 1].back()).size() == 113);
            for (const auto& row : input) {
                require(row.values.size() == width && std::get<std::int64_t>(row.values.front()) == 777);
            }
        }
    }
    std::abort();
}
} // namespace

int main() {
    const auto pinned = make_fixture();
    std::cout << "shared_edit=" << check_edit(pinned) << " shared_append=" << check_append(pinned, true)
              << " private_append=" << check_append(pinned, false) << '\n';
}
