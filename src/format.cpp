#include "format.hpp"

namespace man {

using autodoc::expandTabs;

namespace {

const char* const kBoldOn = "\x1b[1m";
const char* const kBoldOff = "\x1b[0m";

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

} // namespace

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
        for (std::string_view line : section.lines) {
            std::string expanded = expandTabs(line);
            while (!expanded.empty() && expanded.back() == ' ') {
                expanded.pop_back();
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
