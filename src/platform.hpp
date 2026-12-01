// Man - AutoDoc viewer for AmigaOS 4
// Copyright (C) 2026 Juha Niemimaki
// SPDX-License-Identifier: Zlib

#pragma once

// The only OS-dependent part. platform_amiga.cpp implements this on AmigaOS 4,
// platform_posix.cpp on macOS/Linux for development and tests.

#include "index.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace platform {

// Return codes, same values as RETURN_OK etc. in dos/dos.h.
constexpr int kReturnOk = 0;
constexpr int kReturnWarn = 5;
constexpr int kReturnError = 10;
constexpr int kReturnFail = 20;

constexpr const char* kTemplate = "NAME,LIB=LIBRARY/K,SECTION/K,SEARCH/K,LIST/S,FILES/S,REBUILD/S,NOCOLOR/S,DOCPATH/K";

// Extended help: shown on AmigaOS when '?' is typed at the template prompt.
constexpr const char* kHelp =
    "Man - show AutoDoc entries\n"
    "\n"
    "NAME      Function or library name, case-insensitive:\n"
    "            AllocVec  exec/AllocVec  exec.library/debug/StackTrace\n"
    "            \"IExec->AllocVec\" (quoted, '>' redirects)  dos\n"
    "          An AmigaDOS pattern lists the matches: #?Semaphore#?\n"
    "LIB       Search only this library or device: LIB=dos\n"
    "SECTION   Show only these sections, comma separated: SYNOPSIS,RESULT\n"
    "          Plural and spaces are ignored: result, seealso\n"
    "SEARCH    List entries whose text contains this, with the first\n"
    "          matching line. Plain text, case-insensitive; an AmigaDOS\n"
    "          pattern only if it contains #?: SEARCH=#?(MEMF_ANY|MEMF_CLEAR)\n"
    "          NAME or LIB limits the entries searched. In quotes,\n"
    "          write * as **: SEARCH=\"struct Task **\"\n"
    "LIST      List entry names instead of showing an entry\n"
    "FILES     List the indexed AutoDoc files\n"
    "REBUILD   Rebuild the index from scratch\n"
    "NOCOLOR   No bold text\n"
    "DOCPATH   AutoDoc directories separated by ';', quoted:\n"
    "            DOCPATH=\"SDK:Documentation/AutoDocs;Work:MyLib/AutoDocs\"\n"
    "          Default: SDK:Documentation/AutoDocs\n"
    "\n"
    "The index is kept in Man:Man.index, or next to the command if\n"
    "there is no Man: assign. It is updated when AutoDocs change.\n"
    "SEE ALSO references found in the index are underlined. References\n"
    "to other libraries and ambiguous names are listed with their full\n"
    "names after the entry.\n"
    "\n"
    "Examples:\n"
    "  Man AllocVecTags\n"
    "  Man AllocVecTags SECTION=SYNOPSIS\n"
    "  Man OpenDevice LIB=exec\n"
    "  Man SEARCH=MEMF_SHARED LIB=exec\n"
    "  Man dos LIST\n";

struct Options {
    std::string name;
    std::string lib;
    std::string section; // comma separated
    std::string search;
    std::string docPath; // semicolon separated directories
    bool list = false;
    bool files = false;
    bool rebuild = false;
    bool noColor = false;
};

// Called at start and exit. On AmigaOS, turns DOS requesters off and on,
// so a missing volume in DOCPATH fails instead of asking for a disk.
void init();
void cleanup();

// Returns nothing to continue, or a return code to exit with (any error has been printed).
std::optional<int> parseArgs(int argc, char** argv, Options& options);

std::optional<std::string> readFile(const std::string& path);
std::optional<std::string> readFileRange(const std::string& path, uint32_t offset, uint32_t length);

// Writes to a temporary file and renames it over 'path'.
bool writeFileAtomic(const std::string& path, std::string_view data);

// The .doc files of a directory sorted by name, or nothing if it cannot be read.
std::optional<std::vector<man::FileInfo>> listDocFiles(const std::string& dir);

// Same file or directory name: case-insensitive on AmigaOS, exact on the host.
bool samePath(const std::string& a, const std::string& b);

// "Man:Man.index" or "PROGDIR:Man.index"; nothing if neither is available.
std::optional<std::string> indexPath();

// AmigaDOS style: "SDK:" + "x" = "SDK:x", "a/b" + "x" = "a/b/x". Works for POSIX paths too.
inline std::string joinPath(const std::string& dir, const std::string& file)
{
    if (dir.empty()) {
        return file;
    }
    const char last = dir.back();
    return (last == ':' || last == '/') ? dir + file : dir + "/" + file;
}

// Returns false if the text could not be written.
bool writeOut(std::string_view text);
void writeErr(std::string_view text);

bool isInteractive();

// Ctrl-C pressed since the last call.
bool breakRequested();

// AmigaDOS pattern, case-insensitive. '*' is accepted as "#?".
// Returns an empty function if the pattern is invalid.
std::function<bool(std::string_view)> compilePattern(std::string_view pattern);

std::vector<std::string> defaultDocDirs();

} // namespace platform
