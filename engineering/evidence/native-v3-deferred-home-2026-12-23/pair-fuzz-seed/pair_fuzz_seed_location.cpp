// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause
#include "fuzzing/paged_file.cpp"
#include <iostream>

int main() {
    glifistore::test::ScratchDirectory scratch;
    auto limits = kLimits;
    limits.enable_deferred_checkpoint = true;
    const auto path = scratch.path() / "pair.gsdb";
    auto file = take(paged::File::create(path, kFixtureIdentity, limits));
    const auto catalog = pair_fixture();
    const auto plan = take(glifistore::detail::plan_catalog_publication(*file, catalog, {"pair"}));
    success(glifistore::detail::publish_paged_catalog(*file, plan));
    const auto metadata = take(glifistore::detail::read_paged_catalog_metadata(*file));
    const auto ref = metadata.tables.front().table.primary_index;
    std::cout << ref.id << '\n';
    return ref.id == 4 ? 0 : 1;
}
