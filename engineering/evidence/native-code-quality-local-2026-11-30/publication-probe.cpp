#include "glifistore/concurrency/immutable_publication.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
#include <utility>

int main() {
    glifistore::concurrency::ImmutablePublication<std::uint64_t> publication;
    constexpr std::uint64_t cycles = 400000;
    const auto start = std::chrono::steady_clock::now();
    for (std::uint64_t generation = 0; generation < cycles; ++generation) {
        auto prepared = publication.prepare(std::make_shared<const std::uint64_t>(generation));
        if (!prepared) {
            return 1;
        }
        publication.publish(std::move(*prepared));
    }
    const auto done = std::chrono::steady_clock::now();
    const auto value = publication.snapshot();
    if (!value || **value != cycles - 1 || publication.retired_count_for_writer() != 0) {
        return 2;
    }
    std::cout << std::chrono::duration<double, std::nano>(done - start).count() / cycles << '\n';
}
