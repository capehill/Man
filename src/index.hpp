// Man - AutoDoc viewer for AmigaOS 4
// Copyright (C) 2026 Juha Niemimaki
// SPDX-License-Identifier: Zlib

#pragma once

// Index of all entries in all AutoDoc files. Pure C++, no OS dependencies.
// File format: docs/FORMAT.md, "Index".

#include "autodoc.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace man {

// A file as seen in a directory listing; stamp is an opaque modification time.
struct FileInfo {
    std::string path;
    uint64_t size = 0;
    uint64_t stamp = 0;
};

struct Index {
    std::vector<std::string> dirs;      // AutoDoc directories the index was built from
    std::vector<FileInfo> files;        // indexed files
    std::vector<autodoc::Entry> entries; // Entry::file refers to 'files'

    std::string serialize() const;

    // Returns nothing if the text is not a valid index of this version.
    static std::optional<Index> parse(std::string_view text);
};

struct UpdateResult {
    size_t scanned = 0;              // files read and parsed
    size_t removed = 0;              // files no longer present
    bool changed = false;            // index differs from before
    std::vector<std::string> errors; // files that could not be read
};

using FileReader = std::function<std::optional<std::string>(const std::string& path)>;

// Brings 'index' up to date with 'current' (the .doc files now in 'dirs').
// Files with the same size and stamp keep their entries, others are re-read.
UpdateResult updateIndex(Index& index, const std::vector<std::string>& dirs, const std::vector<FileInfo>& current,
                         const FileReader& reader);

// Number of files in 'current' that updateIndex() would have to read.
size_t countStaleFiles(const Index& index, const std::vector<FileInfo>& current);

// True for names ending in ".doc", any case.
bool isDocFileName(std::string_view name);

} // namespace man
