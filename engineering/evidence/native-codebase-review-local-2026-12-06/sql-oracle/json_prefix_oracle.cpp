// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/json_predicate.hpp"

#include <array>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

int main() {
    using namespace glifistore::detail;
    std::vector<std::string> documents{
        "",
        "0",
        "true",
        "null",
        "[]",
        "{}",
        "  []\n ",
        "{\"a\":1}",
        "{\"a\":1} [2]",
        "{\"a\":true,}",
        "{\"a\":tru}",
        "[1,]",
        "01",
        "1e",
        "-0.31E-15",
        R"({"prefix":0,"p":1,"\u0070":2,"late":false})",
        R"({"a":{"b":[7]},"\u0061":{"b":[7,{"hit":null}]},"late":[true,null]})",
        R"({"a":{"b":[7,{"hit":null}]},"late":"\uD800\u0041"})",
        R"({"a":{"b":[7,{"hit":null}]},"\uDC00":true})",
        R"([{}, {"hit":0}])",
        R"([{"hit":0}, {}])",
        R"([{"hit":0}, {"k":tru}])",
        R"({"":0,"😀":1,"\uD83D\uDE00":2})",
        R"({"n":"\n\r\b\u0000"})",
        std::string("\"a\0b\"", 5),
        std::string("\"\xf0\x80\x80\x80\""),
        std::string("\"\xed\xa0\x80\""),
        std::string("\"\xc2\""),
        "\"\xe2\x82"};
    const auto nested = [](std::size_t depth) { return std::string(depth, '[') + std::string(depth, ']'); };
    for (const auto depth : {63U, 64U, 65U}) {
        documents.push_back(nested(depth));
        documents.push_back(std::string(R"({"hit":true,"late":)") + nested(depth) + '}');
    }
    constexpr std::array paths{"strict $",        "strict $.a",          "strict $.a.b",
                               "strict $.a.b[0]", "strict $.a.b[1].hit", "strict $[0].hit",
                               "strict $[1].hit", "strict $[99]",        "strict $[18446744073709551615]",
                               "strict $.prefix", "strict $.p",          "strict $.n",
                               R"(strict $."")",  R"(strict $."😀")",    R"(strict $."\uD83D\uDE00")",
                               "strict $.hit"};
    std::vector<JsonPath> bound;
    for (const auto path : paths) {
        auto parsed = bind_json_path(path);
        if (!parsed) {
            return 1;
        }
        bound.push_back(std::move(*parsed));
    }
    for (const auto& document : documents) {
        for (std::size_t size = 0; size <= document.size(); ++size) {
            for (const auto& path : bound) {
                const auto inspected = inspect_json(std::string_view(document).substr(0, size), path);
                if (inspected) {
                    std::cout << std::to_underlying(inspected->shape) << ' ' << inspected->exists << '\n';
                } else {
                    std::cout << std::to_underlying(inspected.error().code) << ' ' << inspected.error().offset
                              << ' ' << inspected.error().message << '\n';
                }
            }
        }
    }
}
