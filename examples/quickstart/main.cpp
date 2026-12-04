// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint>
#include <glifistore/database.hpp>
#include <iostream>
#include <string_view>
#include <variant>

namespace {
/// Prints the failed operation and its checked diagnostic.
int report(std::string_view operation, const glifistore::Error& error) {
    std::cerr << operation << ": " << error.message << '\n';
    return 1;
}
} // namespace

/// Commits two invoices with bound parameters and checks their aggregate result.
int main() {
    auto database = glifistore::Database::open(":memory:");
    if (!database) {
        return report("Open database", database.error());
    }
    auto transaction = database->begin_transaction();
    if (!transaction) {
        return report("Begin transaction", transaction.error());
    }
    auto created =
        transaction->execute("CREATE TABLE invoices (id BIGINT PRIMARY KEY, amount DOUBLE) STORAGE HYBRID");
    if (!created) {
        return report("Create table", created.error());
    }
    auto inserted = transaction->execute("INSERT INTO invoices VALUES (?, ?)", 1, 19.5);
    if (!inserted) {
        return report("Insert first invoice", inserted.error());
    }
    inserted = transaction->execute("INSERT INTO invoices VALUES (?, ?)", 2, 30.5);
    if (!inserted) {
        return report("Insert second invoice", inserted.error());
    }
    auto committed = transaction->commit();
    if (!committed) {
        return report("Commit transaction", committed.error());
    }

    auto result = database->query("SELECT COUNT(*), SUM(amount) FROM invoices");
    if (!result) {
        return report("Query invoices", result.error());
    }
    if (result->rows.size() != 1 || result->rows[0].values.size() != 2) {
        std::cerr << "Unexpected aggregate result shape\n";
        return 1;
    }
    const auto* count = std::get_if<std::int64_t>(&result->rows[0].values[0]);
    const auto* total = std::get_if<double>(&result->rows[0].values[1]);
    if (!count || !total || *count != 2 || *total != 50.0) {
        std::cerr << "Unexpected invoice count or total\n";
        return 1;
    }
    std::cout << "Invoices: " << *count << ", total: " << *total << '\n';
}
