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

Query parseQuery(std::string_view input)
{
    Query q;
    std::string_view rest = input;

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
