// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "glifistore/storage/buffer_pool.hpp"
#include "scratch_directory.hpp"
#include "storage/record/row_record_page.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using glifistore::ErrorCode;
using glifistore::Result;
using glifistore::storage::BufferPool;
using glifistore::storage::PageFile;
using glifistore::storage::detail::erase_row_record;
using glifistore::storage::detail::initialize_row_record_page;
using glifistore::storage::detail::insert_row_record;
using glifistore::storage::detail::RecordSlotId;
using glifistore::storage::detail::replace_row_record;
using glifistore::storage::detail::RowRecordPageBuilder;
using glifistore::storage::detail::RowRecordPageView;

/// Raises the test diagnostic when the checked invariant fails.
void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string{message});
    }
}

/// Unwraps a successful result and preserves the engine diagnostic on failure.
template <typename T> T take(Result<T> result) {
    if (!result) {
        throw std::runtime_error(result.error().message);
    }
    return std::move(result).value();
}

/// Checks that header, slots, zero gap and descending suffix match the byte golden.
void golden_bytes_and_corruption() {
    constexpr std::array first{std::byte{0x10}, std::byte{0x20}, std::byte{0x30}};
    constexpr std::array second{std::byte{0x80}, std::byte{0x00}};
    std::array<std::byte, 4096> page;
    page.fill(std::byte{0x5a});

    take(initialize_row_record_page(page));
    require(take(insert_row_record(page, first)) == 1 && take(insert_row_record(page, second)) == 2,
            "append issues positive increasing slot ids");
    std::array<std::byte, 4096> expected{};
    constexpr std::array prefix{std::byte{'G'},  std::byte{'S'},  std::byte{'R'},  std::byte{'1'},
                                std::byte{2},    std::byte{0},    std::byte{0xfb}, std::byte{0x0f},
                                std::byte{0xfd}, std::byte{0x0f}, std::byte{3},    std::byte{0},
                                std::byte{0xfb}, std::byte{0x0f}, std::byte{2},    std::byte{0}};
    std::ranges::copy(prefix, expected.begin());
    std::ranges::copy(second, expected.end() - 5);
    std::ranges::copy(first, expected.end() - 3);
    require(page == expected, "header, slots, zero gap and descending suffix match the byte golden");

    {
        const auto view = take(RowRecordPageView::open(page));
        const auto first_in_page = view.find(1);
        const auto second_in_page = view.find(2);
        require(view.slot_count() == 2 && !view.find(0) && !view.find(3) && first_in_page && second_in_page &&
                    first_in_page->data() == page.data() + 4093 &&
                    std::ranges::equal(*second_in_page, second),
                "an appended record leaves the old payload at its original address");
    }

    for (const auto offset : {0U, 5U, 7U, 8U, 10U, 12U, 14U, 16U, 31U, 32U, 79U, 80U, 4090U}) {
        auto damaged = expected;
        damaged[offset] = std::byte{0xff};
        const auto rejected_bytes = damaged;
        auto opened = RowRecordPageView::open(damaged);
        require(!opened && opened.error().code == ErrorCode::corruption, "malformed input is corruption");
        auto mutation = erase_row_record(damaged, 1);
        require(!mutation && mutation.error().code == ErrorCode::corruption && damaged == rejected_bytes,
                "malformed input remains unchanged after mutation rejection");
    }
    auto partial_tombstone = expected;
    partial_tombstone[14] = std::byte{0};
    require(!RowRecordPageView::open(partial_tombstone), "one zero extent field is not a tombstone");
    const auto short_page = std::span{page}.first(4095);
    auto geometry = initialize_row_record_page(short_page);
    require(!geometry && geometry.error().code == ErrorCode::invalid_argument && page == expected,
            "unsupported geometry is rejected before initialization changes bytes");
    auto short_view = RowRecordPageView::open(short_page);
    require(!short_view && short_view.error().code == ErrorCode::invalid_argument,
            "unsupported geometry is rejected when opening a view");

    require(take(erase_row_record(page, 1)), "erase existing record");
    expected[6] = std::byte{0xfe};
    std::ranges::fill(std::span{expected}.subspan(8, 4), std::byte{});
    expected[12] = std::byte{0xfe};
    std::ranges::fill(std::span{expected}.last(5), std::byte{});
    std::ranges::copy(second, expected.end() - 2);
    require(page == expected, "erase zeroes both the tombstone slot and newly free bytes");
    require(!take(erase_row_record(page, 1)) && !take(replace_row_record(page, 1, first)) && page == expected,
            "tombstoned slot operations return absence and preserve every byte");
    require(take(insert_row_record(page, first)) == 3, "insertion never reissues a tombstone");
}

/// Compare fresh-page appends to checked ordinary insertion, including rejected prefixes.
void private_builder_matches_ordinary() {
    std::array<std::byte, 513> payload;
    payload.fill(std::byte{0x71});
    for (const std::size_t extent : {4096U, 8192U, 16384U, 32768U}) {
        std::vector<std::byte> page(extent, std::byte{0xe7});
        std::vector<std::byte> expected(extent);
        take(initialize_row_record_page(expected));
        {
            auto source = take(RowRecordPageBuilder::start(page));
            auto builder = std::move(source);
            const auto inactive = source.append(std::span(payload).first(1));
            require(!inactive && inactive.error().code == ErrorCode::invalid_argument && page == expected,
                    "moving a builder retires its source without changing the page");
            const auto alias = builder.append(std::span(page).first(1));
            require(!alias && alias.error().code == ErrorCode::invalid_argument && page == expected,
                    "a private builder rejects an aliased source before writing");
            for (std::size_t slot = 1;; ++slot) {
                const auto record = std::span(payload).first(17 + (slot * 83) % 491);
                const auto inserted = insert_row_record(expected, record);
                const auto appended = builder.append(record);
                require(page == expected, "private builder writes the identical canonical image");
                if (!inserted) {
                    require(!appended && appended.error().code == inserted.error().code &&
                                appended.error().message == inserted.error().message,
                            "the next nonfitting record produces the same capacity error");
                    break;
                }
                require(appended && *appended == *inserted && *appended == slot,
                        "private builder issues the same slot in encounter order");
            }
        }
        require(take(RowRecordPageView::open(page)).slot_count() > 0,
                "the finished page passes ordinary validation");
    }
}

/// Checks that full-page insertion rejection preserves the original bytes.
void capacity_and_alias_rejection() {
    const std::array one{std::byte{0x83}};
    for (const std::size_t size : {4096U, 8192U, 16384U, 32768U}) {
        std::vector<std::byte> page(size);
        std::vector<std::byte> full_record(size - 12, std::byte{0x88});
        take(initialize_row_record_page(page));
        require(take(insert_row_record(page, full_record)) == 1, "exactly full record is admitted");
        const auto full_page = page;
        const auto overflow = insert_row_record(page, one);
        require(!overflow && overflow.error().code == ErrorCode::limit && page == full_page,
                "full-page insertion rejection preserves the original bytes");

        const auto oversized = std::vector<std::byte>(size - 11, std::byte{0xff});
        const auto growth = replace_row_record(page, 1, oversized);
        require(!growth && growth.error().code == ErrorCode::limit && page == full_page,
                "oversized replacement leaves a full page unchanged");
        auto alias = replace_row_record(page, 1, std::span{page}.last(1));
        auto insert_alias = insert_row_record(page, std::span{page}.first(1));
        auto empty = insert_row_record(page, {});
        require(!alias && alias.error().code == ErrorCode::invalid_argument && !insert_alias &&
                    insert_alias.error().code == ErrorCode::invalid_argument && !empty &&
                    empty.error().code == ErrorCode::invalid_argument && page == full_page,
                "aliased and empty inputs preserve every byte");

        require(take(erase_row_record(page, 1)), "erase frees the existing payload extent");
        require(take(insert_row_record(page, std::span{full_record}.first(full_record.size() - 4))) == 2,
                "new record accounts for its slot and the retained tombstone");
    }

    std::array<std::byte, 4096> exhausted{};
    take(initialize_row_record_page(exhausted));
    for (RecordSlotId slot = 1; slot <= 1021; ++slot) {
        require(take(insert_row_record(exhausted, one)) == slot && take(erase_row_record(exhausted, slot)),
                "slot history grows under erase and insert churn");
    }
    const auto before = exhausted;
    const auto view = take(RowRecordPageView::open(before));
    require(view.slot_count() == 1021 && !view.find(1) && !view.find(1021),
            "all issued slots are tombstones");
    const auto insertion = insert_row_record(exhausted, one);
    require(!insertion && insertion.error().code == ErrorCode::limit && exhausted == before,
            "tombstone-exhausted page cannot issue a slot without a whole record");
}

/// Checks that oracle matches every live byte range and tombstone.
void matches_independent_slot_oracle() {
    std::minstd_rand random(310221);
    for (const std::size_t size : {4096U, 8192U, 16384U, 32768U}) {
        std::vector<std::byte> page(size);
        take(initialize_row_record_page(page));
        std::vector<std::optional<std::vector<std::byte>>> records;
        std::size_t bytes_used = 8;
        for (std::size_t step = 0; step < 300; ++step) {
            const auto action = random() % 3;
            const auto length = 1 + random() % 701;
            const auto value = static_cast<std::byte>(random() % 256);
            const std::vector payload(length, value);
            const auto previous_page = page;
            if (records.empty() || action == 0) {
                const auto result = insert_row_record(page, payload);
                if (bytes_used + 4 + payload.size() > size) {
                    require(!result && result.error().code == ErrorCode::limit && page == previous_page,
                            "oracle insertion capacity and unchanged-byte rejection");
                } else {
                    require(take(result) == records.size() + 1, "oracle insertion allocates the next slot");
                    bytes_used += 4 + payload.size();
                    records.emplace_back(payload);
                }
            } else {
                const auto ordinal = random() % records.size();
                const auto slot = static_cast<RecordSlotId>(ordinal + 1);
                auto& record = records[ordinal];
                if (action == 1) {
                    const auto result = replace_row_record(page, slot, payload);
                    if (!record) {
                        require(!take(result) && page == previous_page, "oracle replacement of dead slot");
                    } else if (bytes_used - record->size() + payload.size() > size) {
                        require(!result && result.error().code == ErrorCode::limit && page == previous_page,
                                "oracle replacement capacity and unchanged-byte rejection");
                    } else {
                        require(take(result), "oracle replacement keeps the slot");
                        bytes_used = bytes_used - record->size() + payload.size();
                        record = payload;
                    }
                } else {
                    require(take(erase_row_record(page, slot)) == record.has_value(),
                            "oracle erase agrees with slot presence");
                    if (record) {
                        bytes_used -= record->size();
                        record.reset();
                    } else {
                        require(page == previous_page, "oracle erase preserves an absent slot");
                    }
                }
            }
            const auto opened = take(RowRecordPageView::open(page));
            require(opened.slot_count() == records.size(), "oracle issued count matches directory");
            for (std::size_t ordinal = 0; ordinal < records.size(); ++ordinal) {
                const auto span = opened.find(static_cast<RecordSlotId>(ordinal + 1));
                const auto& record = records[ordinal];
                require(span.has_value() == record.has_value() &&
                            (!span || std::ranges::equal(*span, *record)),
                        "oracle matches every live byte range and tombstone");
            }
        }
    }
}

using Scratch = glifistore::test::ScratchDirectory;

/// Checks that reopening a flushed pager preserves live bytes and tombstones.
void persists_with_pin_and_reopen() {
    const Scratch scratch;
    const auto path = scratch.path() / "records.pages";
    constexpr std::array discarded{std::byte{0x10}, std::byte{0x22}};
    constexpr std::array retained{std::byte{0x99}, std::byte{0x00}, std::byte{0x84}};
    auto file = take(PageFile::open(path, 4096, 2));
    const auto page_id = take(file->allocate());
    auto pool = take(BufferPool::create(file, 1));
    RecordSlotId erased = 0;
    RecordSlotId live = 0;
    {
        auto pin = take(pool->pin(page_id));
        auto page = pin.mutable_bytes();
        take(initialize_row_record_page(page));
        erased = take(insert_row_record(page, discarded));
        live = take(insert_row_record(page, discarded));
        require(take(replace_row_record(page, live, retained)) && take(erase_row_record(page, erased)),
                "persist replacement and tombstone under stable slot ids");
    }
    take(pool->flush());
    pool.reset();
    file.reset();

    file = take(PageFile::open(path, 4096, 2));
    pool = take(BufferPool::create(file, 1));
    auto pin = take(pool->pin(page_id));
    const auto view = take(RowRecordPageView::open(pin.bytes()));
    const auto record = view.find(live);
    require(view.slot_count() == 2 && !view.find(erased) && record && std::ranges::equal(*record, retained),
            "reopening a flushed pager preserves live bytes and tombstones");
}

} // namespace

/// Runs slot insertion, replacement and removal against a row oracle.
int main() {
    try {
        golden_bytes_and_corruption();
        private_builder_matches_ordinary();
        capacity_and_alias_rejection();
        matches_independent_slot_oracle();
        persists_with_pin_and_reopen();
        std::cout << "Row-record golden, stable slots, compaction, 1200 oracle operations and pager reopen "
                     "passed\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << exception.what() << '\n';
        return 1;
    }
}
