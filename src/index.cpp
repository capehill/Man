// Man - AutoDoc viewer for AmigaOS 4
// Copyright (C) 2026 Juha Niemimaki
// SPDX-License-Identifier: Zlib

#include "index.hpp"

#include <charconv>
#include <unordered_map>

namespace man {

namespace {

// Version 2: duplicate entries are dropped (bsdsocket.doc).
const char* const kHeader = "#MANINDEX 2";

// Splits at tabs; the last field takes the rest of the line.
std::vector<std::string_view> splitFields(std::string_view line, size_t count)
{
    std::vector<std::string_view> fields;
    while (fields.size() + 1 < count) {
        const size_t tab = line.find('\t');
        if (tab == std::string_view::npos) {
            break;
        }
        fields.push_back(line.substr(0, tab));
        line = line.substr(tab + 1);
    }
    fields.push_back(line);
    return fields;
}

template <typename T>
bool parseNumber(std::string_view s, T& out)
{
    const char* end = s.data() + s.size();
    const std::from_chars_result r = std::from_chars(s.data(), end, out);
    return r.ec == std::errc() && r.ptr == end && !s.empty();
}

} // namespace

bool isDocFileName(std::string_view name)
{
    return name.size() > 4 && autodoc::equalsNoCase(name.substr(name.size() - 4), ".doc");
}

std::string Index::serialize() const
{
    std::string out;
    out.reserve(entries.size() * 64 + files.size() * 64);
    out += kHeader;
    out += '\n';
    for (const std::string& d : dirs) {
        out += "D\t" + d + "\n";
    }
    for (size_t i = 0; i < files.size(); i++) {
        const FileInfo& f = files[i];
        out += "F\t" + std::to_string(i) + "\t" + std::to_string(f.size) + "\t" + std::to_string(f.stamp) + "\t" +
            f.path + "\n";
    }
    for (const autodoc::Entry& e : entries) {
        out += "E\t" + std::to_string(e.file) + "\t" + std::to_string(e.offset) + "\t" + std::to_string(e.length) +
            "\t" + e.fullName + "\n";
    }
    return out;
}

std::optional<Index> Index::parse(std::string_view text)
{
    Index index;
    bool first = true;
    size_t pos = 0;

    while (pos < text.size()) {
        size_t eol = text.find('\n', pos);
        if (eol == std::string_view::npos) {
            eol = text.size();
        }
        std::string_view line = text.substr(pos, eol - pos);
        pos = eol + 1;

        if (first) {
            if (line != kHeader) {
                return std::nullopt;
            }
            first = false;
            continue;
        }
        if (line.empty()) {
            continue;
        }
        if (line.size() < 2 || line[1] != '\t') {
            return std::nullopt;
        }

        const std::string_view rest = line.substr(2);
        switch (line[0]) {
        case 'D':
            index.dirs.emplace_back(rest);
            break;
        case 'F': {
            const std::vector<std::string_view> f = splitFields(rest, 4);
            size_t id = 0;
            FileInfo info;
            if (f.size() != 4 || !parseNumber(f[0], id) || id != index.files.size() || !parseNumber(f[1], info.size) ||
                !parseNumber(f[2], info.stamp) || f[3].empty()) {
                return std::nullopt;
            }
            info.path = std::string(f[3]);
            index.files.push_back(std::move(info));
            break;
        }
        case 'E': {
            const std::vector<std::string_view> f = splitFields(rest, 4);
            autodoc::Entry e;
            if (f.size() != 4 || !parseNumber(f[0], e.file) || e.file >= index.files.size() ||
                !parseNumber(f[1], e.offset) || !parseNumber(f[2], e.length) || f[3].empty()) {
                return std::nullopt;
            }
            // The index is not trusted: the range must lie inside the file.
            if (e.length == 0 || uint64_t(e.offset) + e.length > index.files[e.file].size) {
                return std::nullopt;
            }
            e.fullName = std::string(f[3]);
            autodoc::setNameFields(e);
            index.entries.push_back(std::move(e));
            break;
        }
        default:
            return std::nullopt;
        }
    }
    if (first) {
        return std::nullopt; // empty text
    }
    return index;
}

size_t countStaleFiles(const Index& index, const std::vector<FileInfo>& current)
{
    std::unordered_map<std::string, const FileInfo*> old;
    for (const FileInfo& f : index.files) {
        old.emplace(f.path, &f);
    }
    size_t stale = 0;
    for (const FileInfo& f : current) {
        const auto it = old.find(f.path);
        if (it == old.end() || it->second->size != f.size || it->second->stamp != f.stamp) {
            stale++;
        }
    }
    return stale;
}

UpdateResult updateIndex(Index& index, const std::vector<std::string>& dirs, const std::vector<FileInfo>& current,
                         const FileReader& reader)
{
    UpdateResult result;

    std::unordered_map<std::string, size_t> oldFiles;
    for (size_t i = 0; i < index.files.size(); i++) {
        oldFiles.emplace(index.files[i].path, i);
    }
    std::vector<std::vector<const autodoc::Entry*>> oldEntries(index.files.size());
    for (const autodoc::Entry& e : index.entries) {
        oldEntries[e.file].push_back(&e);
    }

    Index updated;
    updated.dirs = dirs;
    size_t present = 0; // old files still listed

    for (const FileInfo& info : current) {
        const uint32_t fileId = uint32_t(updated.files.size());
        const auto old = oldFiles.find(info.path);
        if (old != oldFiles.end()) {
            present++;
        }

        if (old != oldFiles.end() && index.files[old->second].size == info.size &&
            index.files[old->second].stamp == info.stamp) {
            for (const autodoc::Entry* e : oldEntries[old->second]) {
                autodoc::Entry copy = *e;
                copy.file = fileId;
                updated.entries.push_back(std::move(copy));
            }
            updated.files.push_back(info);
            continue;
        }

        const std::optional<std::string> text = reader(info.path);
        if (!text) {
            result.errors.push_back(info.path);
            continue;
        }
        for (autodoc::Entry& e : autodoc::scanEntries(*text)) {
            e.file = fileId;
            updated.entries.push_back(std::move(e));
        }
        updated.files.push_back(info);
        result.scanned++;
    }

    result.removed = index.files.size() > present ? index.files.size() - present : 0;
    result.changed = result.scanned > 0 || result.removed > 0 || updated.dirs != index.dirs;
    index = std::move(updated);
    return result;
}

} // namespace man
