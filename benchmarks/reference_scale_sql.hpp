// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "glifistore/types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <span>
#include <sqlite3.h>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace glifistore::bench {

struct ReferenceSettings {
    std::string journal_mode;
    std::array<std::pair<std::string_view, std::int64_t>, 7> pragmas{};
    int variable_limit = 0;
};

/// One reference connection with a fresh native statement per measured call.
class Reference {
    struct CloseDatabase {
        void operator()(sqlite3* database) const noexcept {
            static_cast<void>(sqlite3_close_v2(database));
        }
    };

    struct CloseStatement {
        void operator()(sqlite3_stmt* statement) const noexcept {
            static_cast<void>(sqlite3_finalize(statement));
        }
    };

    using DatabaseOwner = std::unique_ptr<sqlite3, CloseDatabase>;
    using StatementOwner = std::unique_ptr<sqlite3_stmt, CloseStatement>;

  public:
    Reference(Reference&&) noexcept = default;
    Reference& operator=(Reference&&) noexcept = default;

    [[nodiscard]] static Result<Reference> open(std::string_view path, bool durable) try {
        if (path.empty() || path.contains('\0') || durable == (path == ":memory:")) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "reference path does not match mode"});
        }
        sqlite3* handle = nullptr;
        const std::string filename(path);
        const int status =
            sqlite3_open_v2(filename.c_str(), &handle,
                            SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, nullptr);
        Reference result{DatabaseOwner(handle)};
        if (status != SQLITE_OK || !handle) {
            return result.failure(status, "reference open");
        }
        if (auto configured = result.configure(durable); !configured) {
            return std::unexpected(std::move(configured.error()));
        }
        return result;
    } catch (const std::bad_alloc&) {

        return std::unexpected(Error{ErrorCode::limit, {}});
    }

    [[nodiscard]] Result<void> execute(std::string_view sql, std::span<const Value> args = {}) const try {
        auto statement = prepare(sql, args);
        if (!statement) {
            return std::unexpected(std::move(statement.error()));
        }
        if (sqlite3_column_count(statement->get()) != 0) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "reference execute requires no result columns"});
        }
        const int status = sqlite3_step(statement->get());
        if (status != SQLITE_DONE) {
            return failure(status, "reference execute");
        }
        return finish(*statement);
    } catch (const std::bad_alloc&) {

        return std::unexpected(Error{ErrorCode::limit, {}});
    }

    [[nodiscard]] Result<QueryResult> query(std::string_view sql, std::span<const Value> args = {}) const
        try {
        auto statement = prepare(sql, args);
        if (!statement) {
            return std::unexpected(std::move(statement.error()));
        }
        auto* handle = statement->get();
        const int width = sqlite3_column_count(handle);
        if (width <= 0 || !sqlite3_stmt_readonly(handle)) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "reference query requires a read-only result"});
        }
        QueryResult result;
        result.columns.reserve(static_cast<std::size_t>(width));
        for (int column = 0; column < width; ++column) {
            const auto* name = sqlite3_column_name(handle, column);
            if (!name) {
                return failure(SQLITE_NOMEM, "reference column label");
            }
            result.columns.emplace_back(name);
        }
        int status = sqlite3_step(handle);
        while (status == SQLITE_ROW) {
            Row row;
            row.values.reserve(static_cast<std::size_t>(width));
            for (int column = 0; column < width; ++column) {
                const int type = sqlite3_column_type(handle, column);
                if (type == SQLITE_INTEGER) {
                    row.values.emplace_back(static_cast<std::int64_t>(sqlite3_column_int64(handle, column)));
                } else if (type == SQLITE_NULL) {
                    row.values.emplace_back();
                } else if (type == SQLITE_TEXT) {
                    const auto* text = sqlite3_column_text(handle, column);
                    const auto bytes = sqlite3_column_bytes(handle, column);
                    if (!text || bytes < 0) {
                        return failure(SQLITE_NOMEM, "reference text result");
                    }
                    row.values.emplace_back(
                        std::string(reinterpret_cast<const char*>(text), static_cast<std::size_t>(bytes)));
                } else {
                    return std::unexpected(
                        Error{ErrorCode::execution, "reference query emitted an unsupported cell"});
                }
            }
            result.rows.push_back(std::move(row));
            status = sqlite3_step(handle);
        }
        if (status != SQLITE_DONE) {
            return failure(status, "reference query completion");
        }
        if (auto completed = finish(*statement); !completed) {
            return std::unexpected(std::move(completed.error()));
        }
        return result;
    } catch (const std::bad_alloc&) {

        return std::unexpected(Error{ErrorCode::limit, {}});
    }

    [[nodiscard]] Result<void> checkpoint() const {
        int log_frames = -1;
        int checkpointed_frames = -1;
        const int status = sqlite3_wal_checkpoint_v2(database_.get(), "main", SQLITE_CHECKPOINT_TRUNCATE,
                                                     &log_frames, &checkpointed_frames);
        if (status != SQLITE_OK) {
            return failure(status, "reference truncate checkpoint");
        }
        if (log_frames != 0 || checkpointed_frames != 0) {
            return failure(SQLITE_ERROR, "reference checkpoint left WAL frames");
        }
        return {};
    }

    [[nodiscard]] int changes() const noexcept {
        return sqlite3_changes(database_.get());
    }

    [[nodiscard]] const ReferenceSettings& settings() const noexcept {
        return settings_;
    }

    [[nodiscard]] static std::string_view version() noexcept {
        return sqlite3_libversion();
    }

    [[nodiscard]] static std::string_view source_id() noexcept {
        return sqlite3_sourceid();
    }

    [[nodiscard]] static std::vector<std::string_view> compile_options() {
        std::vector<std::string_view> result;
        for (int index = 0; const auto* option = sqlite3_compileoption_get(index); ++index) {
            result.emplace_back(option);
        }
        return result;
    }

  private:
    explicit Reference(DatabaseOwner database) : database_(std::move(database)) {}

    [[nodiscard]] std::unexpected<Error> failure(int status, std::string_view operation) const noexcept {
        auto code = ErrorCode::execution;
        switch (status & 0xff) {
        case SQLITE_NOMEM:
        case SQLITE_FULL:
        case SQLITE_TOOBIG:
            code = ErrorCode::limit;
            break;
        case SQLITE_BUSY:
        case SQLITE_LOCKED:
            code = ErrorCode::busy;
            break;
        case SQLITE_IOERR:
        case SQLITE_CANTOPEN:
        case SQLITE_READONLY:
            code = ErrorCode::io;
            break;
        case SQLITE_CORRUPT:
        case SQLITE_NOTADB:
            code = ErrorCode::corruption;
            break;
        case SQLITE_CONSTRAINT:
            code = ErrorCode::constraint;
            break;
        default:
            break;
        }
        try {
            const char* message = database_ ? sqlite3_errmsg(database_.get()) : sqlite3_errstr(status);
            return std::unexpected(
                Error{code, std::string(operation) + " (" + std::to_string(status) + "): " + message});
        } catch (const std::bad_alloc&) {
            return std::unexpected(Error{code, {}});
        }
    }

    [[nodiscard]] Result<StatementOwner> prepare(std::string_view sql,
                                                 std::span<const Value> args = {}) const {
        if (!std::in_range<int>(sql.size())) {
            return std::unexpected(Error{ErrorCode::limit, "reference SQL exceeds API length"});
        }
        if (sql.empty() || sql.contains('\0')) {
            return std::unexpected(Error{ErrorCode::invalid_argument, "reference SQL extent"});
        }
        sqlite3_stmt* raw = nullptr;
        const char* tail = nullptr;
        const int status =
            sqlite3_prepare_v2(database_.get(), sql.data(), static_cast<int>(sql.size()), &raw, &tail);
        StatementOwner statement(raw);
        if (status != SQLITE_OK) {
            return failure(status, "reference prepare");
        }
        if (!statement || !tail ||
            std::string_view(tail, sql.data() + sql.size()).find_first_not_of(" \t\r\n") !=
                std::string_view::npos ||
            !std::cmp_equal(sqlite3_bind_parameter_count(raw), args.size())) {
            return std::unexpected(
                Error{ErrorCode::invalid_argument, "reference expects one SQL statement and all binds"});
        }
        for (std::size_t index = 0; index < args.size(); ++index) {
            // The checked API bind count proves the one-based index fits an int.
            const auto position = static_cast<int>(index + 1);
            int bound;
            if (const auto* integer = std::get_if<std::int64_t>(&args[index])) {
                bound = sqlite3_bind_int64(raw, position, *integer);
            } else if (std::holds_alternative<std::monostate>(args[index])) {
                bound = sqlite3_bind_null(raw, position);
            } else if (const auto* text = std::get_if<std::string>(&args[index]);
                       text && std::in_range<int>(text->size())) {
                // This statement owner is finalized before the synchronous execute/query returns.
                // The caller's argument span therefore outlives every read of the borrowed text.
                bound = sqlite3_bind_text(raw, position, text->data(), static_cast<int>(text->size()),
                                          SQLITE_STATIC);
            } else {
                return std::unexpected(Error{ErrorCode::invalid_argument,
                                             "reference benchmark binds bounded integer, text or NULL"});
            }
            if (bound != SQLITE_OK) {
                return failure(bound, "reference bind");
            }
        }
        return statement;
    }

    [[nodiscard]] Result<void> finish(StatementOwner& statement) const {
        const int status = sqlite3_finalize(statement.release());
        if (status != SQLITE_OK) {
            return failure(status, "reference finalize");
        }
        return {};
    }

    [[nodiscard]] Result<Value> read_setting(std::string_view sql) const {
        auto statement = prepare(sql);
        if (!statement) {
            return std::unexpected(std::move(statement.error()));
        }
        auto* handle = statement->get();
        int status = sqlite3_step(handle);
        if (status != SQLITE_ROW || sqlite3_column_count(handle) != 1) {
            return failure(status, "reference setting did not produce a scalar");
        }
        Value value;
        switch (sqlite3_column_type(handle, 0)) {
        case SQLITE_INTEGER:
            value = static_cast<std::int64_t>(sqlite3_column_int64(handle, 0));
            break;
        case SQLITE_TEXT: {
            const auto* text = sqlite3_column_text(handle, 0);
            if (!text) {
                return failure(SQLITE_NOMEM, "reference text setting");
            }
            value = std::string(reinterpret_cast<const char*>(text));
            break;
        }
        default:
            return std::unexpected(Error{ErrorCode::execution, "reference setting has unexpected type"});
        }
        status = sqlite3_step(handle);
        if (status != SQLITE_DONE) {
            return failure(status, "reference setting completion");
        }
        if (auto completed = finish(*statement); !completed) {
            return std::unexpected(std::move(completed.error()));
        }
        return value;
    }

    [[nodiscard]] Result<void> configure(bool durable) {
        const auto journal = read_setting(durable ? "PRAGMA journal_mode=WAL" : "PRAGMA journal_mode=MEMORY");
        if (!journal) {
            return std::unexpected(journal.error());
        }
        const auto* journal_mode = std::get_if<std::string>(&*journal);
        if (!journal_mode || *journal_mode != (durable ? "wal" : "memory")) {
            return std::unexpected(
                Error{ErrorCode::unsupported, "reference rejected requested journal mode"});
        }
        settings_.journal_mode = *journal_mode;
        const std::array<std::string_view, 3> assignments{
            durable ? "PRAGMA synchronous=FULL" : "PRAGMA synchronous=OFF",
            durable ? "PRAGMA fullfsync=ON" : "PRAGMA fullfsync=OFF",
            durable ? "PRAGMA checkpoint_fullfsync=ON" : "PRAGMA checkpoint_fullfsync=OFF",
        };
        for (const auto assignment : assignments) {
            if (auto result = execute(assignment); !result) {
                return std::unexpected(std::move(result.error()));
            }
        }
        if (auto automatic = read_setting("PRAGMA wal_autocheckpoint=0"); !automatic) {
            return std::unexpected(std::move(automatic.error()));
        }
        const std::array<std::int64_t, 4> required{durable ? 2 : 0, durable ? 1 : 0, durable ? 1 : 0, 0};
        constexpr std::array<std::string_view, 7> names{
            "synchronous", "fullfsync",  "checkpoint_fullfsync", "wal_autocheckpoint",
            "page_size",   "cache_size", "max_page_count"};
        for (std::size_t index = 0; index < names.size(); ++index) {
            auto result = read_setting("PRAGMA " + std::string(names[index]));
            if (!result) {
                return std::unexpected(std::move(result.error()));
            }
            const auto* value = std::get_if<std::int64_t>(&*result);
            if (!value || (index < required.size() && *value != required[index])) {
                return std::unexpected(
                    Error{ErrorCode::unsupported, "reference did not retain requested settings"});
            }
            settings_.pragmas[index] = {names[index], *value};
        }
        settings_.variable_limit = sqlite3_limit(database_.get(), SQLITE_LIMIT_VARIABLE_NUMBER, -1);
        if (settings_.variable_limit < 960) {
            return std::unexpected(
                Error{ErrorCode::unsupported, "reference bind limit is below 960 markers"});
        }
        return {};
    }

    DatabaseOwner database_;
    ReferenceSettings settings_;
};

} // namespace glifistore::bench
