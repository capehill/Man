// Man - AutoDoc viewer for AmigaOS 4
// Copyright (C) 2026 Juha Niemimaki
// SPDX-License-Identifier: Zlib

#pragma once

// Name lookup over parsed entries. Pure C++, no OS dependencies.

#include "autodoc.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace man {

using Matcher = std::function<bool(std::string_view)>;

// User input split into qualifiers and a name:
//   "AllocVec"                      -> {}, "AllocVec"
//   "exec.library/AllocVec"         -> {"exec.library"}, "AllocVec"
//   "exec/debug/StackTrace"         -> {"exec", "debug"}, "StackTrace"
//   "IExec->AllocVec"               -> {"Exec"}, "AllocVec"
//   "AllocVec()"                    -> {}, "AllocVec"
struct Query {
    std::vector<std::string> qualifiers;
    std::string name;
    bool pattern = false; // name contains AmigaDOS wildcards
};

Query parseQuery(std::string_view input);

bool isPatternString(std::string_view s);

// SEARCH terms are plain text unless they contain "#?"; C code is full of
// other pattern characters (#include, Foo(), a|b, *ptr).
bool isSearchPattern(std::string_view term);

// AmigaDOS pattern that finds 'term' anywhere in a line.
std::string searchLinePattern(std::string_view term);

// "exec.library" -> "exec"
std::string_view libraryBase(std::string_view library);

// Every qualifier must name the entry's library (with or without suffix) or interface.
bool qualifiersMatch(const autodoc::Entry& entry, const Query& query);

using EntryList = std::vector<const autodoc::Entry*>;

EntryList findExact(const std::vector<autodoc::Entry>& entries, const Query& query);
EntryList findPattern(const std::vector<autodoc::Entry>& entries, const Query& query, const Matcher& matcher);

// Entries whose library is 'name', e.g. "exec" or "exec.library".
EntryList findLibrary(const std::vector<autodoc::Entry>& entries, std::string_view name);

// Close names for "did you mean"; prefix matches first, then by edit distance.
std::vector<std::string> suggest(const std::vector<autodoc::Entry>& entries, std::string_view name,
                                 size_t maxCount = 5);

size_t editDistanceNoCase(std::string_view a, std::string_view b);

// Case-insensitive substring search; npos if not found.
size_t findNoCase(std::string_view haystack, std::string_view needle);

// First line after the header line of 'entryText' that 'matches' accepts ('\r' stripped).
std::optional<std::string_view> findLine(std::string_view entryText, const Matcher& matches);

// A possible entry reference in a SEE ALSO line, e.g. "AllocVec()" or
// "dos.library/Open()". begin/end are byte positions in the line.
struct ReferenceToken {
    size_t begin = 0;
    size_t end = 0;
    std::string name; // "AllocVec", "dos.library/Open"; "()" and punctuation removed
};

// Splits a line at commas and whitespace; skips include files ("exec/io.h", "<...>")
// and quoted text.
std::vector<ReferenceToken> tokenizeReferences(std::string_view line);

// Resolves a reference made in entry 'from'. Unqualified names prefer the same
// library and interface, then a unique match, then a unique ".library" match.
// Returns nullptr if nothing fits or the choice is ambiguous.
const autodoc::Entry* resolveReference(const std::vector<autodoc::Entry>& entries, const autodoc::Entry& from,
                                       std::string_view reference);

// True if the "See also" line should list 'target' by its full name: it is in
// another library than 'from', or its name alone is ambiguous in the index.
bool referenceNeedsFullName(const std::vector<autodoc::Entry>& entries, const autodoc::Entry& from,
                            const autodoc::Entry& target);

} // namespace man
