// Man - AutoDoc viewer for AmigaOS 4
// Copyright (C) 2026 Juha Niemimaki
// SPDX-License-Identifier: Zlib

#include "lookup.hpp"

#include <algorithm>
#include <tuple>

namespace man {

using autodoc::Entry;
using autodoc::equalsNoCase;
using autodoc::toLower;

namespace {

bool isUpper(char c)
{
    return c >= 'A' && c <= 'Z';
}

bool startsWithNoCase(std::string_view s, std::string_view prefix)
{
    return s.size() >= prefix.size() && equalsNoCase(s.substr(0, prefix.size()), prefix);
}

} // namespace

bool isPatternString(std::string_view s)
{
    return s.find_first_of("#?*()[]|~") != std::string_view::npos;
}

bool isSearchPattern(std::string_view term)
{
    return term.find("#?") != std::string_view::npos;
}

std::string searchLinePattern(std::string_view term)
{
    return "#?(" + std::string(term) + ")#?";
}

Query parseQuery(std::string_view input)
{
    Query q;
    std::string_view rest = input;
    if (rest.size() > 2 && rest.substr(rest.size() - 2) == "()") {
        rest.remove_suffix(2); // "AllocVec()" as written in SEE ALSO
    }

    const size_t arrow = rest.find("->");
    if (arrow != std::string_view::npos) {
        std::string_view iface = rest.substr(0, arrow);
        // "IExec" -> "Exec", "IDebug" -> "Debug"
        if (iface.size() >= 2 && iface[0] == 'I' && isUpper(iface[1])) {
            iface.remove_prefix(1);
        }
        if (!iface.empty()) {
            q.qualifiers.emplace_back(iface);
        }
        rest = rest.substr(arrow + 2);
    }

    size_t slash;
    while ((slash = rest.find('/')) != std::string_view::npos) {
        if (slash > 0) {
            q.qualifiers.emplace_back(rest.substr(0, slash));
        }
        rest = rest.substr(slash + 1);
    }
    q.name = std::string(rest);
    q.pattern = isPatternString(q.name);
    return q;
}

std::string_view libraryBase(std::string_view library)
{
    const size_t dot = library.find('.');
    return dot == std::string_view::npos ? library : library.substr(0, dot);
}

bool qualifiersMatch(const Entry& entry, const Query& query)
{
    for (const std::string& q : query.qualifiers) {
        if (!equalsNoCase(q, entry.library) && !equalsNoCase(q, libraryBase(entry.library)) &&
            !(!entry.interface.empty() && equalsNoCase(q, entry.interface))) {
            return false;
        }
    }
    return true;
}

EntryList findExact(const std::vector<Entry>& entries, const Query& query)
{
    EntryList out;
    for (const Entry& e : entries) {
        if (equalsNoCase(e.name, query.name) && qualifiersMatch(e, query)) {
            out.push_back(&e);
        }
    }
    return out;
}

EntryList findPattern(const std::vector<Entry>& entries, const Query& query, const Matcher& matcher)
{
    EntryList out;
    if (!matcher) {
        return out;
    }
    for (const Entry& e : entries) {
        if (qualifiersMatch(e, query) && matcher(e.name)) {
            out.push_back(&e);
        }
    }
    return out;
}

EntryList findLibrary(const std::vector<Entry>& entries, std::string_view name)
{
    EntryList out;
    for (const Entry& e : entries) {
        if (equalsNoCase(name, e.library) || equalsNoCase(name, libraryBase(e.library))) {
            out.push_back(&e);
        }
    }
    return out;
}

size_t editDistanceNoCase(std::string_view a, std::string_view b)
{
    const std::string x = toLower(a);
    const std::string y = toLower(b);
    std::vector<size_t> prev(y.size() + 1);
    std::vector<size_t> cur(y.size() + 1);
    for (size_t j = 0; j <= y.size(); j++) {
        prev[j] = j;
    }
    for (size_t i = 1; i <= x.size(); i++) {
        cur[0] = i;
        for (size_t j = 1; j <= y.size(); j++) {
            const size_t cost = x[i - 1] == y[j - 1] ? 0 : 1;
            cur[j] = std::min({prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + cost});
        }
        std::swap(prev, cur);
    }
    return prev[y.size()];
}

size_t findNoCase(std::string_view haystack, std::string_view needle)
{
    if (needle.empty()) {
        return 0;
    }
    for (size_t i = 0; i + needle.size() <= haystack.size(); i++) {
        if (equalsNoCase(haystack.substr(i, needle.size()), needle)) {
            return i;
        }
    }
    return std::string_view::npos;
}

std::optional<std::string_view> findLine(std::string_view entryText, const Matcher& matches)
{
    size_t pos = entryText.find('\n'); // skip the header line
    while (pos != std::string_view::npos && pos < entryText.size()) {
        pos++;
        size_t eol = entryText.find('\n', pos);
        if (eol == std::string_view::npos) {
            eol = entryText.size();
        }
        std::string_view line = entryText.substr(pos, eol - pos);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        if (matches(line)) {
            return line;
        }
        pos = eol;
    }
    return std::nullopt;
}

std::vector<ReferenceToken> tokenizeReferences(std::string_view line)
{
    std::vector<ReferenceToken> tokens;
    size_t pos = 0;
    while (pos < line.size()) {
        while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t' || line[pos] == ',')) {
            pos++;
        }
        const size_t begin = pos;
        while (pos < line.size() && line[pos] != ' ' && line[pos] != '\t' && line[pos] != ',') {
            pos++;
        }
        if (begin == pos) {
            continue;
        }

        std::string_view t = line.substr(begin, pos - begin);
        size_t end = pos;
        // "Foo().", "Foo();" -> "Foo"
        while (!t.empty() && (t.back() == '.' || t.back() == ';' || t.back() == ':')) {
            t.remove_suffix(1);
            end--;
        }
        if (t.size() > 2 && t.substr(t.size() - 2) == "()") {
            t.remove_suffix(2);
        }
        std::string plain(t); // "IDOS->Close" is fine, "<dos/dos.h>" is not
        for (size_t arrow; (arrow = plain.find("->")) != std::string::npos;) {
            plain.erase(arrow, 2);
        }
        if (t.empty() || plain.find_first_of("<>\"'()[]#*=") != std::string::npos) {
            continue;
        }
        const size_t dot = t.rfind('.');
        if (dot != std::string_view::npos && t.find('/') != std::string_view::npos && dot > t.rfind('/')) {
            continue; // "exec/io.h", "devices/a1serial.h"
        }
        const char c = t[0];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '-')) {
            continue;
        }
        tokens.push_back({begin, end, std::string(t)});
    }
    return tokens;
}

const Entry* resolveReference(const std::vector<Entry>& entries, const Entry& from, std::string_view reference)
{
    Query query = parseQuery(reference);
    if (query.name.empty() || query.pattern) {
        return nullptr;
    }

    EntryList matches = findExact(entries, query);
    if (matches.empty() && query.qualifiers.size() > 1) {
        // "console.device/function/OpenDevice": keep only the library part
        query.qualifiers.resize(1);
        matches = findExact(entries, query);
    }
    if (matches.empty()) {
        return nullptr;
    }
    if (matches.size() == 1) {
        return matches[0];
    }

    auto pick = [&](auto predicate) -> const Entry* {
        const Entry* found = nullptr;
        for (const Entry* e : matches) {
            if (predicate(*e)) {
                if (found) {
                    return nullptr; // still ambiguous
                }
                found = e;
            }
        }
        return found;
    };

    if (const Entry* e = pick([&](const Entry& e) { return e.library == from.library && e.interface == from.interface; })) {
        return e;
    }
    if (const Entry* e = pick([&](const Entry& e) { return e.library == from.library; })) {
        return e;
    }
    const std::string_view suffix = ".library";
    return pick([&](const Entry& e) {
        return e.library.size() > suffix.size() && e.library.compare(e.library.size() - suffix.size(), suffix.size(), suffix) == 0;
    });
}

bool referenceNeedsFullName(const std::vector<Entry>& entries, const Entry& from, const Entry& target)
{
    if (target.library != from.library) {
        return true;
    }
    Query plain;
    plain.name = target.name;
    return findExact(entries, plain).size() > 1;
}

std::vector<std::string> suggest(const std::vector<Entry>& entries, std::string_view name, size_t maxCount)
{
    if (name.empty()) {
        return {};
    }
    const size_t maxDistance = std::max<size_t>(2, name.size() / 4);

    // (prefix match first, distance, name)
    std::vector<std::tuple<int, size_t, std::string>> candidates;
    for (const Entry& e : entries) {
        if (e.special) {
            continue;
        }
        const bool prefix = startsWithNoCase(e.name, name);
        const size_t distance = editDistanceNoCase(e.name, name);
        if (prefix || distance <= maxDistance) {
            candidates.emplace_back(prefix ? 0 : 1, distance, e.name);
        }
    }
    std::sort(candidates.begin(), candidates.end());

    std::vector<std::string> out;
    for (const auto& c : candidates) {
        const std::string& n = std::get<2>(c);
        if (std::find(out.begin(), out.end(), n) == out.end()) {
            out.push_back(n);
            if (out.size() == maxCount) {
                break;
            }
        }
    }
    return out;
}

} // namespace man
