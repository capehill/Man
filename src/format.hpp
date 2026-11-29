// Man - AutoDoc viewer for AmigaOS 4
// Copyright (C) 2026 Juha Niemimaki
// SPDX-License-Identifier: Zlib

#pragma once

// Turns a parsed entry into output lines. Pure C++, no OS dependencies.

#include "autodoc.hpp"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace man {

struct FormatOptions {
    bool color = false;                // console escape codes for bold text
    std::vector<std::string> sections; // empty = all

    // Resolves a SEE ALSO reference to an entry, or returns nullptr.
    std::function<const autodoc::Entry*(const autodoc::Entry& from, std::string_view reference)> resolveReference;
};

struct FormatResult {
    std::vector<std::string> lines;
    std::vector<std::string> missingSections; // requested but not in the entry
    std::vector<const autodoc::Entry*> references; // resolved SEE ALSO entries, in order, no duplicates
};

// "See also: a b c" wrapped to 'width' columns; empty if there are no references.
std::vector<std::string> formatReferences(const std::vector<const autodoc::Entry*>& references, size_t width = 76);

FormatResult formatEntry(const autodoc::Entry& entry, std::string_view entryText, const FormatOptions& options);

// "SYNOPSIS,RESULT" -> {"SYNOPSIS", "RESULT"}
std::vector<std::string> splitList(std::string_view s, char separator);

std::string bold(std::string_view s, bool color);

} // namespace man
