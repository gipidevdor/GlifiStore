// SPDX-FileCopyrightText: 2026 GlifiStore contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "execution/fulltext_word.hpp"

#include <CoreFoundation/CFCharacterSet.h>

namespace glifistore::detail {

bool fulltext_unicode_word(std::uint32_t scalar) noexcept {
    // The predefined immutable set is borrowed from Core Foundation for the process lifetime.
    static const auto letters_marks_numbers = CFCharacterSetGetPredefined(kCFCharacterSetAlphaNumeric);
    return CFCharacterSetIsLongCharacterMember(letters_marks_numbers, scalar);
}

} // namespace glifistore::detail
