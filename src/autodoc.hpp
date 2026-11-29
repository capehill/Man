// Man - AutoDoc viewer for AmigaOS 4
// Copyright (C) 2026 Juha Niemimaki
// SPDX-License-Identifier: Zlib

#pragma once

// AutoDoc file parsing. Pure C++, no OS dependencies.
// The format rules are documented in docs/FORMAT.md.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace autodoc {

// One entry (usually a function) in an AutoDoc file.
struct Entry {
    std::string fullName;  // "exec.library/debug/StackTrace", glued repeat removed
    std::string library;   // "exec.library"
    std::string interface; // "debug", empty for the main interface
    std::string name;      // "StackTrace"
    uint32_t offset = 0;   // byte offset of the header line (after any form feed)
    uint32_t length = 0;   // entry length in bytes, trailing blank lines excluded
    bool special = false;  // "-copyright-", "--background--" etc.
    uint32_t file = 0;     // index into Index::files; set by the index, 0 otherwise
};

// Fills library, interface, name and special from fullName.
void setNameFields(Entry& entry);

struct Section {
    std::string title;                   // "SYNOPSIS"; empty for text before the first heading
    std::string_view headingLine;        // original heading line, '\r' stripped
    std::vector<std::string_view> lines; // body lines, '\r' stripped, tabs kept
};

struct ParsedEntry {
    std::string_view headerLine; // first line without form feed and '\r'
    std::vector<Section> sections;
};

struct NameParts {
    std::string library;
    std::string interface;
    std::string name;
};

struct Toc {
    std::vector<std::string> names;
    size_t end = 0; // byte offset where the table of contents ends (0 = no TOC)
};

// "ab.library/Foob.library/Foo" -> "ab.library/Foo". Long names in headers are
// repeated at the right margin, truncated from the left and glued without a space.
std::string unglueHeaderToken(std::string_view token);

// "lib/name" or "lib/interface/name"; a single word is both library and name.
NameParts splitName(std::string_view fullName);

// "-copyright-", "--background--"
bool isSpecialName(std::string_view name);

Toc readToc(std::string_view text);

// Finds all entries of a whole AutoDoc file.
std::vector<Entry> scanEntries(std::string_view text);

// Splits one entry (text from Entry::offset, Entry::length bytes) into sections.
ParsedEntry parseEntry(std::string_view entryText);

// Section title comparison: case, spaces and a plural 'S' are ignored,
// so "result" matches "RESULTS" and "seealso" matches "SEE ALSO".
bool sectionTitleMatches(std::string_view title, std::string_view wanted);

// Helpers shared with other modules.
std::string toLower(std::string_view s);
bool equalsNoCase(std::string_view a, std::string_view b);
bool lessNoCase(std::string_view a, std::string_view b);
std::string expandTabs(std::string_view line, int tabWidth = 8);

} // namespace autodoc
