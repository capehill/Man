#pragma once

// Turns a parsed entry into output lines. Pure C++, no OS dependencies.

#include "autodoc.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace man {

struct FormatOptions {
    bool color = false;                // console escape codes for bold text
    std::vector<std::string> sections; // empty = all
};

struct FormatResult {
    std::vector<std::string> lines;
    std::vector<std::string> missingSections; // requested but not in the entry
};

FormatResult formatEntry(const autodoc::Entry& entry, std::string_view entryText, const FormatOptions& options);

// "SYNOPSIS,RESULT" -> {"SYNOPSIS", "RESULT"}
std::vector<std::string> splitList(std::string_view s, char separator);

std::string bold(std::string_view s, bool color);

} // namespace man
