#pragma once

// Name lookup over parsed entries. Pure C++, no OS dependencies.

#include "autodoc.hpp"

#include <functional>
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
struct Query {
    std::vector<std::string> qualifiers;
    std::string name;
    bool pattern = false; // name contains AmigaDOS wildcards
};

Query parseQuery(std::string_view input);

bool isPatternString(std::string_view s);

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

} // namespace man
