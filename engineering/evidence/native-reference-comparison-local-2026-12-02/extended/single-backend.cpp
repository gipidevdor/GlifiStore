// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#define main paired_comparison_main
#include "sqlite_comparison.cpp"
#undef main

int main(int argc, char** argv) try {
    if (argc < 2 || argc > 12) {
        return 2;
    }
    const std::string_view backend = argv[1];
    if (backend != "glifistore" && backend != "sqlite") {
        return 2;
    }
    std::array<std::string_view, 10> arguments;
    std::size_t count = 0;
    for (int index = 2; index < argc; ++index) {
        arguments[count++] = argv[index];
    }
    const auto options = parse_arguments(std::span(arguments).first(count));
    if (!options || options->help || options->samples != 1) {
        return 2;
    }
    const auto inputs = batches(options->rows);
    const auto oracle = expected(options->rows);
    std::unique_ptr<Scratch> scratch;
    std::filesystem::path database = ":memory:";
    if (options->mode == Mode::file) {
        auto created = Scratch::create(options->directory);
        if (!created) {
            std::cerr << created.error().message << '\n';
            return 1;
        }
        scratch = std::move(*created);
        database = scratch->directory() / (backend == "sqlite" ? "isolated.sqlite" : "isolated.gsdb");
    }
    auto sample = backend == "sqlite" ? run_sqlite(database, *options, inputs, oracle)
                                      : run_glifistore(database, *options, inputs, oracle);
    if (!sample) {
        std::cerr << sample.error().message << '\n';
        return 1;
    }
    if (scratch) {
        if (auto removed = inspect_and_remove(database, backend == "sqlite", *sample); !removed) {
            std::cerr << removed.error().message << '\n';
            return 1;
        }
        if (auto cleaned = scratch->cleanup(); !cleaned) {
            std::cerr << cleaned.error().message << '\n';
            return 1;
        }
    }
    if (backend == "sqlite") {
        if (!sample->sqlite_settings) {
            std::cerr << "missing effective reference settings\n";
            return 1;
        }
        if (const auto config = print_configuration(*options, *sample->sqlite_settings); !config) {
            std::cerr << config.error().message << '\n';
            return 1;
        }
    } else {
        std::cout << "{\"record\":\"configuration\",\"glifistore_workers\":1,\"configure_revision\":"
                  << json_string(GLIFISTORE_SQLCMP_REVISION)
                  << ",\"build_configuration\":" << json_string(GLIFISTORE_SQLCMP_CONFIG) << "}\n";
    }
    print_sample(backend, 0, *sample);
    std::cout.flush();
    return std::cout ? 0 : 1;
} catch (const std::exception& error) {

    std::cerr << error.what() << '\n';
    return 1;
}
