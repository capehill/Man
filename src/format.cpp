// Man - AutoDoc viewer for AmigaOS 4
// Copyright (C) 2026 Juha Niemimaki
// SPDX-License-Identifier: Zlib

#include "format.hpp"

#include "lookup.hpp"

#include <algorithm>

namespace man {

using autodoc::expandTabs;

namespace {

const char* const kBoldOn = "\x1b[1m";
const char* const kBoldOff = "\x1b[0m";
const char* const kUnderlineOn = "\x1b[4m";
const char* const kUnderlineOff = "\x1b[24m";

std::string_view trimView(std::string_view s)
{
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) {
        s.remove_suffix(1);
    }
    return s;
}

bool wanted(const std::string& title, const FormatOptions& options)
{
    if (options.sections.empty()) {
        return true;
    }
    if (title.empty()) {
        return false;
    }
    for (const std::string& w : options.sections) {
        if (autodoc::sectionTitleMatches(title, w)) {
            return true;
        }
    }
    return false;
}

// Resolves the references of one SEE ALSO line, collects them and underlines them.
std::string markReferences(const std::string& line, const autodoc::Entry& entry, const FormatOptions& options,
                           std::vector<const autodoc::Entry*>& references)
{
    std::string out;
    size_t copied = 0;
    for (const ReferenceToken& token : tokenizeReferences(line)) {
        const autodoc::Entry* target = options.resolveReference(entry, token.name);
        if (!target || target == &entry) {
            continue;
        }
        if (std::find(references.begin(), references.end(), target) == references.end()) {
            references.push_back(target);
        }
        if (options.color) {
            out.append(line, copied, token.begin - copied);
            out += kUnderlineOn;
            out.append(line, token.begin, token.end - token.begin);
            out += kUnderlineOff;
            copied = token.end;
        }
    }
    out.append(line, copied, std::string::npos);
    return out;
}

} // namespace

std::vector<std::string> formatReferences(const std::vector<const autodoc::Entry*>& references, size_t width)
{
    std::vector<std::string> lines;
    if (references.empty()) {
        return lines;
    }
    const std::string prefix = "See also: ";
    std::string line = prefix;
    for (const autodoc::Entry* e : references) {
        if (line.size() > prefix.size() && line.size() + 1 + e->fullName.size() > width) {
            lines.push_back(line);
            line = std::string(prefix.size(), ' ');
        } else if (line.size() > prefix.size()) {
            line += ' ';
        }
        line += e->fullName;
    }
    lines.push_back(line);
    return lines;
}

std::string bold(std::string_view s, bool color)
{
    if (!color) {
        return std::string(s);
    }
    return kBoldOn + std::string(s) + kBoldOff;
}

std::vector<std::string> splitList(std::string_view s, char separator)
{
    std::vector<std::string> out;
    size_t pos = 0;
    while (pos <= s.size()) {
        size_t end = s.find(separator, pos);
        if (end == std::string_view::npos) {
            end = s.size();
        }
        std::string_view item = trimView(s.substr(pos, end - pos));
        if (!item.empty()) {
            out.emplace_back(item);
        }
        pos = end + 1;
    }
    return out;
}

FormatResult formatEntry(const autodoc::Entry& entry, std::string_view entryText, const FormatOptions& options)
{
    FormatResult result;
    const autodoc::ParsedEntry parsed = autodoc::parseEntry(entryText);

    result.lines.push_back(bold(entry.fullName, options.color));

    for (const autodoc::Section& section : parsed.sections) {
        if (!wanted(section.title, options)) {
            continue;
        }
        result.lines.emplace_back();
        if (!section.title.empty()) {
            // Keep the original indentation, embolden only the title text.
            const std::string heading = expandTabs(section.headingLine);
            const size_t start = heading.find_first_not_of(' ');
            result.lines.push_back(heading.substr(0, start) + bold(section.title, options.color));
        }
        const bool seeAlso = options.resolveReference && autodoc::sectionTitleMatches(section.title, "SEE ALSO");
        for (std::string_view line : section.lines) {
            std::string expanded = expandTabs(line);
            while (!expanded.empty() && expanded.back() == ' ') {
                expanded.pop_back();
            }
            if (seeAlso) {
                expanded = markReferences(expanded, entry, options, result.references);
            }
            result.lines.push_back(std::move(expanded));
        }
    }

    for (const std::string& w : options.sections) {
        bool found = false;
        for (const autodoc::Section& section : parsed.sections) {
            if (!section.title.empty() && autodoc::sectionTitleMatches(section.title, w)) {
                found = true;
                break;
            }
        }
        if (!found) {
            result.missingSections.push_back(w);
        }
    }
    return result;
}

} // namespace man
