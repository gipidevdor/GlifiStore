// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <array>
#include <cstddef>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

#include "terminal-render.inc"

class CountingStreambuf : public std::stringbuf {
  public:
    [[nodiscard]] std::size_t writes() const noexcept {
        return writes_;
    }

  protected:
    std::streamsize xsputn(const char* data, std::streamsize size) override {
        if (size > 0) {
            ++writes_;
        }
        return std::stringbuf::xsputn(data, size);
    }

  private:
    std::size_t writes_ = 0;
};

void check(std::string_view name, std::string_view text, std::string_view expected, bool terminal) {
    CountingStreambuf buffer;
    std::ostream output{&buffer};
    write_text(output, text, terminal);
    if (!output || buffer.view() != expected) {
        throw std::runtime_error("terminal rendering differed from the byte oracle");
    }
    std::cout << name << ' ' << text.size() << ' ' << expected.size() << ' ' << buffer.writes() << '\n';
}

} // namespace

int main() {
    check("printable", "caffè", "caffè", true);
    std::string alternating;
    std::string escaped;
    for (std::size_t index = 0; index < 4096; ++index) {
        alternating += "q\t";
        escaped += "q\\x09";
    }
    check("redirected", alternating, alternating, false);
    check("alternating", alternating, escaped, true);
    const std::string printable(4096, 'z');
    check("long-run",
          "\t" + printable +
              "\xC2\x9B"
              "fine",
          "\\x09" + printable + "\\xC2\\x9Bfine", true);
    check("malformed", "\xF0\x80\xC2\t\xFF", "\\xF0\\x80\\xC2\\x09\\xFF", true);
}
