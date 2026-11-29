// AmigaOS 4 implementation.

#include "platform.hpp"

#include <proto/dos.h>
#include <proto/exec.h>

#include <vector>

static const char __attribute__((used)) versionTag[] = "$VER: Man 0.1 (29.11.2026)";
static const char __attribute__((used)) stackCookie[] = "$STACK: 65536";

namespace platform {

namespace {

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

void write(BPTR file, std::string_view text)
{
    if (file && !text.empty()) {
        IDOS->Write(file, text.data(), int32(text.size()));
    }
}

} // namespace

std::optional<int> parseArgs(int argc, char** /*argv*/, Options& options)
{
    if (argc == 0) {
        return kReturnFail; // started from Workbench
    }

    enum { ArgName, ArgSection, ArgList, ArgNoColor, ArgDocPath, ArgCount };
    int32 array[ArgCount] = {};

    // Own RDArgs for the extended help text.
    struct RDArgs* rdargs = (struct RDArgs*)IDOS->AllocDosObject(DOS_RDARGS, nullptr);
    if (!rdargs) {
        IDOS->PrintFault(ERROR_NO_FREE_STORE, (CONST_STRPTR) "Man");
        return kReturnFail;
    }
    rdargs->RDA_ExtHelp = (STRPTR)kHelp;

    if (!IDOS->ReadArgs((CONST_STRPTR)kTemplate, array, rdargs)) {
        IDOS->PrintFault(IDOS->IoErr(), (CONST_STRPTR) "Man");
        IDOS->FreeDosObject(DOS_RDARGS, rdargs);
        return kReturnFail;
    }

    if (array[ArgName]) {
        options.name = (const char*)array[ArgName];
    }
    if (array[ArgSection]) {
        options.section = (const char*)array[ArgSection];
    }
    if (array[ArgDocPath]) {
        options.docPath = (const char*)array[ArgDocPath];
    }
    options.list = array[ArgList] != 0;
    options.noColor = array[ArgNoColor] != 0;

    IDOS->FreeArgs(rdargs);
    IDOS->FreeDosObject(DOS_RDARGS, rdargs);
    return std::nullopt;
}

std::optional<std::string> readFile(const std::string& path)
{
    BPTR file = IDOS->Open((CONST_STRPTR)path.c_str(), MODE_OLDFILE);
    if (!file) {
        return std::nullopt;
    }

    std::string data;
    std::vector<char> buffer(32768);
    int32 bytes;
    while ((bytes = IDOS->Read(file, buffer.data(), int32(buffer.size()))) > 0) {
        data.append(buffer.data(), size_t(bytes));
    }
    IDOS->Close(file);

    if (bytes < 0) {
        return std::nullopt;
    }
    return data;
}

void writeOut(std::string_view text)
{
    write(IDOS->Output(), text);
}

void writeErr(std::string_view text)
{
    BPTR err = IDOS->ErrorOutput();
    write(err ? err : IDOS->Output(), text);
}

bool isInteractive()
{
    return IDOS->IsInteractive(IDOS->Output()) != 0;
}

bool breakRequested()
{
    return (IDOS->CheckSignal(SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) != 0;
}

std::function<bool(std::string_view)> compilePattern(std::string_view pattern)
{
    std::string source;
    for (char c : pattern) {
        if (c == '*') {
            source += "#?";
        } else {
            source += c;
        }
    }

    std::vector<char> parsed(source.size() * 2 + 2);
    const int32 wild =
        IDOS->ParsePatternNoCase((CONST_STRPTR)source.c_str(), (STRPTR)parsed.data(), int32(parsed.size()));
    if (wild < 0) {
        return {};
    }
    if (wild == 0) {
        return [source](std::string_view s) { return equalsNoCase(s, source); };
    }
    return [parsed](std::string_view s) {
        const std::string str(s);
        return IDOS->MatchPatternNoCase((CONST_STRPTR)parsed.data(), (CONST_STRPTR)str.c_str()) != 0;
    };
}

std::vector<std::string> defaultDocDirs()
{
    return {"SDK:Documentation/AutoDocs"};
}

} // namespace platform
