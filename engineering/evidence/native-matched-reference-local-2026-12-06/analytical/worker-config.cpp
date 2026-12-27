// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

// Reuse the analytical probe's connection setup with the same linked libraries.
#define main analytical_scale_main
#include "analytical-scale.cpp"
#undef main

int main() try {
    RowReference row;
    ColumnarReference columnar;
    columnar.open();
    const auto row_setting = row.query("PRAGMA threads");
    const auto columnar_setting = columnar.query("SELECT CAST(current_setting('threads') AS BIGINT)");
    const auto row_workers = cell(row_setting.rows.at(0), 0);
    const auto columnar_workers = cell(columnar_setting.rows.at(0), 0);
    require(row_workers == 0 && columnar_workers == 1, "unexpected reference worker settings");
    std::cout << "row-reference auxiliary threads = " << row_workers << '\n'
              << "columnar-reference threads = " << columnar_workers << '\n';
    return 0;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
