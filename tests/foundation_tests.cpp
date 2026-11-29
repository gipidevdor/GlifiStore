#include "glifistore/core/codec.hpp"
#include "glifistore/memory/arena.hpp"
#include "glifistore/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory_resource>
#include <new>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}
} // namespace

int main() {
    try {
        using namespace glifistore;
        std::array<std::byte, 8> bytes{};
        require(core::write_le<std::uint64_t>(bytes, 0, 0x0102030405060708ULL).has_value(), "write LE");
        require(bytes[0] == std::byte{8} && bytes[7] == std::byte{1}, "LE exact bytes");
        require(core::read_le<std::uint64_t>(bytes, 0) == 0x0102030405060708ULL, "LE roundtrip");
        require(!core::read_le<std::uint64_t>(bytes, 1), "truncated LE input");
        require(!core::write_le<std::uint64_t>(bytes, std::numeric_limits<std::size_t>::max(), 0),
                "offset overflow");
        require(core::checked_add(std::uint64_t{0}, std::numeric_limits<std::uint64_t>::max()).has_value(),
                "max sum");
        require(!core::checked_add(std::numeric_limits<std::uint64_t>::max(), std::uint64_t{1}),
                "sum overflow");
        require(core::checked_multiply(std::uint64_t{0}, std::numeric_limits<std::uint64_t>::max()) == 0,
                "zero product");
        require(!core::checked_multiply(std::numeric_limits<std::uint64_t>::max(), std::uint64_t{2}),
                "product overflow");
        constexpr std::string_view check = "123456789";
        require(core::crc32c(std::as_bytes(std::span(check))) == 0xe3069283U, "CRC32C standard vector");

        memory::Arena arena(512);
        void* aligned = arena.allocate(64, 64);
        require(reinterpret_cast<std::uintptr_t>(aligned) % 64 == 0, "arena alignment");
        const auto used = arena.used_bytes();
        try {
            static_cast<void>(arena.allocate(1024, 1));
            require(false, "arena must exhaust");
        } catch (const std::bad_alloc&) {
            require(arena.used_bytes() == used, "failed allocation preserves position");
        }
        arena.reset();
        {
            std::pmr::vector<std::uint64_t> values(&arena);
            values.resize(8, 42);
            require(values[7] == 42, "PMR integration");
        }
        require(arena.high_water_bytes() >= arena.used_bytes(), "high water accounting");
        arena.reset();
        memory::Arena empty(0);
        try {
            static_cast<void>(empty.allocate(0, 1));
            require(false, "zero-capacity arena must exhaust");
        } catch (const std::bad_alloc&) {
        }

        std::array<int, 65> values{};
        const std::array<std::uint64_t, 2> validity{1, 1};
        ColumnVector<int> vector{values, validity};
        require(vector.valid(0) == true && vector.valid(1) == false && vector.valid(64) == true,
                "bitmap boundaries");
        require(!vector.valid(65), "vector index limit");
        vector.validity = std::span(validity).first(1);
        require(!vector.valid(64), "truncated validity");
        const std::array<std::uint32_t, 2> selected{0, 64};
        require(SelectionVector{selected}.validate(65).has_value(), "valid selection");
        require(!SelectionVector{selected}.validate(64), "selection bound");
        std::cout << "foundation tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
