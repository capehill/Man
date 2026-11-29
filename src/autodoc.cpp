// Man - AutoDoc viewer for AmigaOS 4
// Copyright (C) 2026 Juha Niemimaki
// SPDX-License-Identifier: Zlib

#include "autodoc.hpp"

#include <algorithm>
#include <cstddef>
#include <unordered_map>
#include <unordered_set>

namespace autodoc {

namespace {

bool isBlank(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v';
}

std::string_view trim(std::string_view s)
{
    size_t b = 0;
    while (b < s.size() && isBlank(s[b])) {
        b++;
    }
    size_t e = s.size();
    while (e > b && isBlank(s[e - 1])) {
        e--;
    }
    return s.substr(b, e - b);
}

std::string_view stripCr(std::string_view line)
{
    if (!line.empty() && line.back() == '\r') {
        line.remove_suffix(1);
    }
    return line;
}

std::string_view firstToken(std::string_view s)
{
    size_t e = 0;
    while (e < s.size() && !isBlank(s[e])) {
        e++;
    }
    return s.substr(0, e);
}

bool hasSecondToken(std::string_view s)
{
    return !trim(s.substr(firstToken(s).size())).empty();
}

// Calls f(line, offset) for each line; line excludes '\n'.
template <typename F>
void forEachLine(std::string_view text, F f)
{
    size_t pos = 0;
    while (pos < text.size()) {
        size_t eol = text.find('\n', pos);
        if (eol == std::string_view::npos) {
            eol = text.size();
        }
        if (!f(text.substr(pos, eol - pos), pos)) {
            return;
        }
        pos = eol + 1;
    }
}

int indentWidth(std::string_view line, int tabWidth = 8)
{
    int col = 0;
    for (char c : line) {
        if (c == ' ') {
            col++;
        } else if (c == '\t') {
            col = (col / tabWidth + 1) * tabWidth;
        } else {
            break;
        }
    }
    return col;
}

bool isHeadingText(std::string_view s)
{
    if (s.empty() || s[0] < 'A' || s[0] > 'Z') {
        return false;
    }
    int letters = 0;
    for (char c : s) {
        if (c >= 'A' && c <= 'Z') {
            letters++;
        } else if (!((c >= '0' && c <= '9') || c == ' ' || c == '/' || c == '(' || c == ')')) {
            return false;
        }
    }
    return letters >= 3;
}

std::string normalizeTitle(std::string_view s)
{
    std::string out;
    for (char c : s) {
        if (c == ' ' || c == '\t') {
            continue;
        }
        out += (c >= 'a' && c <= 'z') ? char(c - 'a' + 'A') : c;
    }
    if (out.size() > 3 && out.back() == 'S') {
        out.pop_back();
    }
    return out;
}

} // namespace

std::string toLower(std::string_view s)
{
    std::string out(s);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') {
            c = char(c - 'A' + 'a');
        }
    }
    return out;
}

bool equalsNoCase(std::string_view a, std::string_view b)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); i++) {
        char x = a[i];
        char y = b[i];
        if (x >= 'A' && x <= 'Z') {
            x = char(x - 'A' + 'a');
        }
        if (y >= 'A' && y <= 'Z') {
            y = char(y - 'A' + 'a');
        }
        if (x != y) {
            return false;
        }
    }
    return true;
}

bool lessNoCase(std::string_view a, std::string_view b)
{
    const auto lower = [](char c) { return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c; };
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                        [&](char x, char y) { return lower(x) < lower(y); });
}

std::string expandTabs(std::string_view line, int tabWidth)
{
    std::string out;
    out.reserve(line.size() + 16);
    for (char c : line) {
        if (c == '\t') {
            out.append(size_t(tabWidth - int(out.size()) % tabWidth), ' ');
        } else {
            out += c;
        }
    }
    return out;
}

std::string unglueHeaderToken(std::string_view token)
{
    for (size_t i = (token.size() + 1) / 2; i < token.size(); i++) {
        std::string_view head = token.substr(0, i);
        std::string_view tail = token.substr(i);
        if (tail.find('/') != std::string_view::npos && head.size() >= tail.size() &&
            head.substr(head.size() - tail.size()) == tail) {
            return std::string(head);
        }
    }
    return std::string(token);
}

NameParts splitName(std::string_view fullName)
{
    NameParts parts;
    size_t first = fullName.find('/');
    if (first == std::string_view::npos) {
        parts.library = std::string(fullName);
        parts.name = std::string(fullName);
        return parts;
    }
    size_t last = fullName.rfind('/');
    parts.library = std::string(fullName.substr(0, first));
    parts.name = std::string(fullName.substr(last + 1));
    if (last > first) {
        parts.interface = std::string(fullName.substr(first + 1, last - first - 1));
    }
    return parts;
}

void setNameFields(Entry& entry)
{
    NameParts parts = splitName(entry.fullName);
    entry.library = std::move(parts.library);
    entry.interface = std::move(parts.interface);
    entry.name = std::move(parts.name);
    entry.special = isSpecialName(entry.name);
}

bool isSpecialName(std::string_view name)
{
    return name.size() >= 3 && name.front() == '-' && name.back() == '-';
}

Toc readToc(std::string_view text)
{
    Toc toc;
    bool seenTitle = false;
    bool done = false;

    forEachLine(text, [&](std::string_view rawLine, size_t offset) {
        std::string_view line = stripCr(rawLine);
        std::string_view t = trim(line);
        if (!seenTitle) {
            if (t.empty()) {
                return true;
            }
            if (t != "TABLE OF CONTENTS") {
                done = true; // no TOC
                return false;
            }
            seenTitle = true;
            toc.end = offset + rawLine.size() + 1;
            return true;
        }
        if (t.empty()) {
            return true;
        }
        // Entry header (form feed, repeat at the right margin, or a name already
        // listed), or indented entry text after a header without a repeat.
        if (line[0] == '\f' || isBlank(line[0]) || hasSecondToken(t) ||
            std::find(toc.names.begin(), toc.names.end(), t) != toc.names.end()) {
            toc.end = offset;
            done = true;
            return false;
        }
        if (t != "TABLE OF CONTENTS") { // narrator.doc repeats the title
            toc.names.emplace_back(t);
        }
        toc.end = offset + rawLine.size() + 1;
        return true;
    });

    if (!seenTitle) {
        return Toc{};
    }
    if (!done || toc.end > text.size()) {
        toc.end = text.size();
    }
    return toc;
}

std::vector<Entry> scanEntries(std::string_view text)
{
    const Toc toc = readToc(text);
    const std::unordered_set<std::string> tocNames(toc.names.begin(), toc.names.end());
    // docky.doc has no form feeds: entries start at TOC names in column 0.
    const bool useTocFallback = text.find('\f', toc.end) == std::string_view::npos;

    struct Start {
        size_t offset;
        std::string fullName;
    };
    std::vector<Start> starts;
    bool pendingFormFeed = false; // form feed on a line of its own

    forEachLine(text.substr(toc.end), [&](std::string_view rawLine, size_t relOffset) {
        const size_t offset = toc.end + relOffset;
        std::string_view line = stripCr(rawLine);
        size_t skip = 0;
        while (skip < line.size() && line[skip] == '\f') {
            skip++;
        }
        const bool formFeed = skip > 0;
        std::string_view rest = line.substr(skip);

        if (formFeed && trim(rest).empty()) {
            pendingFormFeed = true;
            return true;
        }
        if (rest.empty() || isBlank(rest[0])) {
            if (!trim(rest).empty()) {
                pendingFormFeed = false;
            }
            return true;
        }

        std::string name = unglueHeaderToken(firstToken(rest));
        const bool isHeader = formFeed || pendingFormFeed ||
            (useTocFallback && name.find('/') != std::string::npos && tocNames.count(name) != 0);
        pendingFormFeed = false;
        if (isHeader) {
            starts.push_back({offset + skip, std::move(name)});
        }
        return true;
    });

    std::vector<Entry> entries;
    entries.reserve(starts.size());
    // bsdsocket.doc contains every entry twice; keep the first of identical copies.
    std::unordered_map<std::string, std::vector<std::string_view>> seen;
    for (size_t i = 0; i < starts.size(); i++) {
        size_t begin = starts[i].offset;
        size_t end = (i + 1 < starts.size()) ? starts[i + 1].offset : text.size();
        while (end > begin && (isBlank(text[end - 1]) || text[end - 1] == '\n')) {
            end--;
        }
        const std::string_view body = text.substr(begin, end - begin);
        std::vector<std::string_view>& copies = seen[starts[i].fullName];
        if (std::find(copies.begin(), copies.end(), body) != copies.end()) {
            continue;
        }
        copies.push_back(body);

        Entry e;
        e.fullName = starts[i].fullName;
        setNameFields(e);
        e.offset = uint32_t(begin);
        e.length = uint32_t(end - begin);
        entries.push_back(std::move(e));
    }
    return entries;
}

ParsedEntry parseEntry(std::string_view entryText)
{
    ParsedEntry result;

    struct Line {
        std::string_view text;
        bool heading;
        int indent;
    };
    std::vector<Line> lines;
    bool first = true;

    forEachLine(entryText, [&](std::string_view rawLine, size_t) {
        std::string_view line = stripCr(rawLine);
        if (first) {
            while (!line.empty() && line[0] == '\f') {
                line.remove_prefix(1);
            }
            result.headerLine = line;
            first = false;
            return true;
        }
        const bool heading = !line.empty() && isBlank(line[0]) && isHeadingText(trim(line));
        lines.push_back({line, heading, indentWidth(line)});
        return true;
    });

    // Headings share the indentation of NAME; capitalized words elsewhere
    // (ENDIF, NULL in examples) are body text.
    int refIndent = -1;
    for (const Line& l : lines) {
        if (l.heading && trim(l.text) == "NAME") {
            refIndent = l.indent;
            break;
        }
    }
    if (refIndent < 0) {
        for (const Line& l : lines) {
            if (l.heading) {
                refIndent = l.indent;
                break;
            }
        }
    }

    Section current; // starts with the text before the first heading
    auto flush = [&]() {
        while (!current.lines.empty() && trim(current.lines.back()).empty()) {
            current.lines.pop_back();
        }
        size_t lead = 0;
        while (lead < current.lines.size() && trim(current.lines[lead]).empty()) {
            lead++;
        }
        current.lines.erase(current.lines.begin(), current.lines.begin() + static_cast<std::ptrdiff_t>(lead));
        if (!current.title.empty() || !current.lines.empty()) {
            result.sections.push_back(std::move(current));
        }
        current = Section{};
    };

    for (const Line& l : lines) {
        if (l.heading && l.indent == refIndent) {
            flush();
            current.title = std::string(trim(l.text));
            current.headingLine = l.text;
        } else {
            current.lines.push_back(l.text);
        }
    }
    flush();
    return result;
}

bool sectionTitleMatches(std::string_view title, std::string_view wanted)
{
    return normalizeTitle(title) == normalizeTitle(wanted);
}

} // namespace autodoc
