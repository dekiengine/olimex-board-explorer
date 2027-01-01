#pragma once

#include <cstddef>
#include <string_view>

/// How many lines a text takes where `length` characters fit in one: broken as
/// the text component does, at the last space that fits.
int LinesOf(std::string_view text, size_t length);
