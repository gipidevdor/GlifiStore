#include "storage/v3/allocation.hpp"
#include "storage/v3/catalog_tree.hpp"
#include "storage/v3/overflow.hpp"
#include "storage/v3/primary_index.hpp"
#include "storage/v3/row_values.hpp"
#include "storage/v3/rows.hpp"
#include "storage/v3/schema.hpp"
#include "storage/v3/table_descriptor.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace v3 = glifistore::storage::v3;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *data,
                                      std::size_t size) {
  if (size == 0 || size - 1 > v3::kPagePayloadBytes) {
    return 0;
  }
  const auto body = std::as_bytes(std::span{data + 1, size - 1});
  constexpr std::array kinds{v3::PageKind::reusable,
                             v3::PageKind::retirement,
                             v3::PageKind::row,
                             v3::PageKind::row_directory,
                             v3::PageKind::overflow_index,
                             v3::PageKind::overflow_chunk,
                             v3::PageKind::catalog,
                             v3::PageKind::catalog,
                             v3::PageKind::catalog,
                             v3::PageKind::index,
                             v3::PageKind::row};
  const auto selector = data[0] % kinds.size();
  constexpr v3::Identity identity{17, 31};
  constexpr v3::PageRef ref{7, 9};
  constexpr v3::Anchor anchor{9, 64, identity, {64, 9}};
  constexpr v3::OverflowOwner owner{1, 1, 0, 1};
  if (selector == 10) {
    const std::array<glifistore::Column, 3> schema{
        {{"n", glifistore::SqlType::bigint},
         {"s", glifistore::SqlType::text},
         {"b", glifistore::SqlType::boolean}}};
    static_cast<void>(
        v3::decode_row_values(body, schema, ref, 1, 1, 512 * 1024, {}));
    return 0;
  }
  const auto page = v3::encode_page(kinds[selector], ref, identity, body);
  if (!page) {
    return 0;
  }
  switch (kinds[selector]) {
  case v3::PageKind::reusable:
    static_cast<void>(v3::decode_reusable_leaf(anchor, ref, *page));
    break;
  case v3::PageKind::retirement:
    static_cast<void>(v3::decode_retirement_leaf(anchor, ref, *page));
    break;
  case v3::PageKind::row:
    if (const auto view = v3::RowPageView::open(*page, ref, identity, 1, 1)) {
      static_cast<void>(view->record(1));
    }
    break;
  case v3::PageKind::row_directory:
    if (const auto view = v3::RowDirectoryView::open(*page, ref, identity, 1)) {
      static_cast<void>(view->find(1));
      static_cast<void>(view->route(1));
    }
    break;
  case v3::PageKind::overflow_index:
    if (const auto view =
            v3::OverflowIndexView::open(*page, ref, identity, owner)) {
      static_cast<void>(view->chunk(0));
    }
    break;
  case v3::PageKind::overflow_chunk:
    static_cast<void>(
        v3::decode_overflow_chunk(*page, ref, identity, owner, 0));
    break;
  case v3::PageKind::catalog:
    if (selector == 6) {
      static_cast<void>(v3::decode_table_descriptor(*page, ref, identity, 1));
    } else if (selector == 7) {
      if (const auto view = v3::CatalogNameView::open(*page, ref, anchor)) {
        static_cast<void>(view->find("key"));
        static_cast<void>(view->route("key"));
      }
    } else {
      static_cast<void>(v3::decode_schema_chunk(*page, ref, identity, {1, 1}));
    }
    break;
  case v3::PageKind::index:
    if (const auto view = v3::PrimaryIndexView::open(
            *page, ref, identity, {1, 1, glifistore::SqlType::bigint})) {
      static_cast<void>(view->row_id(0));
      static_cast<void>(view->child(0));
      static_cast<void>(view->locate(view->key(0)));
    }
    break;
  default:
    break;
  }
  return 0;
}
