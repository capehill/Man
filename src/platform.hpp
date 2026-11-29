#pragma once

// The only OS-dependent part. platform_amiga.cpp implements this on AmigaOS 4,
// platform_posix.cpp on macOS/Linux for development and tests.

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

constexpr const char* kTemplate = "NAME,SECTION/K,LIST/S,NOCOLOR/S,DOCPATH/K";

// Extended help: shown on AmigaOS when '?' is typed at the template prompt.
constexpr const char* kHelp =
    "Man - show AutoDoc entries\n"
    "\n"
    "NAME      Function or library name, case-insensitive:\n"
    "            AllocVec  exec/AllocVec  exec.library/debug/StackTrace\n"
    "            \"IExec->AllocVec\" (quoted, '>' redirects)  exec\n"
    "          An AmigaDOS pattern lists the matches: #?Semaphore#?\n"
    "SECTION   Show only these sections, comma separated: SYNOPSIS,RESULT\n"
    "          Plural and spaces are ignored: result, seealso\n"
    "LIST      List entry names instead of showing an entry\n"
    "NOCOLOR   No bold text\n"
    "DOCPATH   AutoDoc directories separated by ';', quoted:\n"
    "            DOCPATH=\"SDK:Documentation/AutoDocs;Work:MyLib/AutoDocs\"\n"
    "          Default: SDK:Documentation/AutoDocs\n"
    "\n"
    "Examples:\n"
    "  Man AllocVecTags\n"
    "  Man AllocVecTags SECTION=SYNOPSIS\n"
    "  Man exec LIST\n";

struct Options {
    std::string name;
    std::string section; // comma separated
    std::string docPath; // semicolon separated directories
    bool list = false;
    bool noColor = false;
};

// Returns nothing to continue, or a return code to exit with (any error has been printed).
std::optional<int> parseArgs(int argc, char** argv, Options& options);

std::optional<std::string> readFile(const std::string& path);

void writeOut(std::string_view text);
void writeErr(std::string_view text);

bool isInteractive();

// Ctrl-C pressed since the last call.
bool breakRequested();

// AmigaDOS pattern, case-insensitive. '*' is accepted as "#?".
// Returns an empty function if the pattern is invalid.
std::function<bool(std::string_view)> compilePattern(std::string_view pattern);

std::vector<std::string> defaultDocDirs();

} // namespace platform
