// AmigaOS 4 implementation.

#include "platform.hpp"

#include <proto/dos.h>
#include <proto/exec.h>

#include <algorithm>
#include <vector>

static const char __attribute__((used)) versionTag[] = "$VER: Man 0.4 (29.11.2026)";
static const char __attribute__((used)) stackCookie[] = "$STACK: 65536";

namespace platform {

namespace {

using autodoc::equalsNoCase;

bool write(BPTR file, std::string_view text)
{
    if (!file) {
        return false;
    }
    return text.empty() || IDOS->Write(file, text.data(), int32(text.size())) == int32(text.size());
}

uint64_t stampOf(const struct DateStamp& date)
{
    // Ticks since 1978, unique enough to notice changes.
    return (uint64_t(date.ds_Days) * 24 * 60 + uint64_t(date.ds_Minute)) * 60 * TICKS_PER_SECOND +
        uint64_t(date.ds_Tick);
}

APTR oldWindow = nullptr;

} // namespace

void init()
{
    oldWindow = IDOS->SetProcWindow((CONST_APTR)-1L);
}

void cleanup()
{
    IDOS->SetProcWindow(oldWindow);
}

std::optional<int> parseArgs(int argc, char** /*argv*/, Options& options)
{
    if (argc == 0) {
        return kReturnFail; // started from Workbench
    }

    // Same order as kTemplate.
    enum { ArgName, ArgLib, ArgSection, ArgSearch, ArgList, ArgFiles, ArgRebuild, ArgNoColor, ArgDocPath, ArgCount };
    int32 array[ArgCount] = {};

    // Own RDArgs for the extended help text.
    struct RDArgs* rdargs = (struct RDArgs*)IDOS->AllocDosObject(DOS_RDARGS, nullptr);
    if (!rdargs) {
        IDOS->PrintFault(ERROR_NO_FREE_STORE, (CONST_STRPTR) "Man");
        return kReturnFail;
    }
    rdargs->RDA_ExtHelp = (STRPTR)kHelp;

    if (!IDOS->ReadArgs((CONST_STRPTR)kTemplate, array, rdargs)) {
        const int32 err = IDOS->IoErr();
        IDOS->FreeArgs(rdargs); // dos.doc: ReadArgs() must always be matched by FreeArgs()
        IDOS->FreeDosObject(DOS_RDARGS, rdargs);
        IDOS->PrintFault(err, (CONST_STRPTR) "Man");
        return kReturnFail;
    }

    if (array[ArgName]) {
        options.name = (const char*)array[ArgName];
    }
    if (array[ArgLib]) {
        options.lib = (const char*)array[ArgLib];
    }
    if (array[ArgSection]) {
        options.section = (const char*)array[ArgSection];
    }
    if (array[ArgSearch]) {
        options.search = (const char*)array[ArgSearch];
    }
    if (array[ArgDocPath]) {
        options.docPath = (const char*)array[ArgDocPath];
    }
    options.list = array[ArgList] != 0;
    options.files = array[ArgFiles] != 0;
    options.rebuild = array[ArgRebuild] != 0;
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

std::optional<std::string> readFileRange(const std::string& path, uint32_t offset, uint32_t length)
{
    BPTR file = IDOS->Open((CONST_STRPTR)path.c_str(), MODE_OLDFILE);
    if (!file) {
        return std::nullopt;
    }

    std::string data(length, '\0');
    size_t done = 0;
    if (IDOS->ChangeFilePosition(file, int64(offset), OFFSET_BEGINNING)) {
        while (done < length) {
            const int32 bytes = IDOS->Read(file, data.data() + done, int32(std::min<size_t>(length - done, 1 << 20)));
            if (bytes <= 0) {
                break;
            }
            done += size_t(bytes);
        }
    }
    IDOS->Close(file);

    if (done != length) {
        return std::nullopt;
    }
    return data;
}

bool writeFileAtomic(const std::string& path, std::string_view data)
{
    const std::string tmp = path + ".tmp";
    BPTR file = IDOS->Open((CONST_STRPTR)tmp.c_str(), MODE_NEWFILE);
    if (!file) {
        return false;
    }
    const bool written = IDOS->Write(file, data.data(), int32(data.size())) == int32(data.size());
    const bool closed = IDOS->Close(file) != 0;
    if (!written || !closed) {
        IDOS->Delete((CONST_STRPTR)tmp.c_str());
        return false;
    }

    // Rename() does not replace an existing file, but works on a file another
    // Man has open. Move the old index aside first, so a reader never blocks
    // the update and there is always an index on disk.
    const std::string old = path + ".old";
    IDOS->Delete((CONST_STRPTR)old.c_str());
    const bool movedOld = IDOS->Rename((CONST_STRPTR)path.c_str(), (CONST_STRPTR)old.c_str()) != 0;
    if (!IDOS->Rename((CONST_STRPTR)tmp.c_str(), (CONST_STRPTR)path.c_str())) {
        if (movedOld) {
            IDOS->Rename((CONST_STRPTR)old.c_str(), (CONST_STRPTR)path.c_str());
        }
        IDOS->Delete((CONST_STRPTR)tmp.c_str());
        return false;
    }
    if (movedOld) {
        IDOS->Delete((CONST_STRPTR)old.c_str()); // fails harmlessly while still open elsewhere
    }
    return true;
}

std::optional<std::vector<man::FileInfo>> listDocFiles(const std::string& dir)
{
    APTR context = IDOS->ObtainDirContextTags(EX_StringNameInput, (CONST_STRPTR)dir.c_str(), EX_DataFields,
                                              EXF_NAME | EXF_SIZE | EXF_DATE | EXF_TYPE, TAG_END);
    if (!context) {
        return std::nullopt;
    }

    std::vector<man::FileInfo> files;
    struct ExamineData* data;
    while ((data = IDOS->ExamineDir(context))) {
        if (!man::isDocFileName((const char*)data->Name)) {
            continue;
        }
        man::FileInfo info;
        info.path = joinPath(dir, (const char*)data->Name);

        if (EXD_IS_LINK(data)) { // check links first, as in the dos.doc examples
            // ExamineObject() resolves links: use the target's size and date.
            struct ExamineData* target =
                IDOS->ExamineObjectTags(EX_StringNameInput, (CONST_STRPTR)info.path.c_str(), TAG_END);
            if (!target) {
                continue;
            }
            const bool isFile = EXD_IS_FILE(target);
            info.size = uint64_t(target->FileSize);
            info.stamp = stampOf(target->Date);
            IDOS->FreeDosObject(DOS_EXAMINEDATA, target);
            if (!isFile) {
                continue;
            }
        } else if (EXD_IS_FILE(data)) {
            info.size = uint64_t(data->FileSize);
            info.stamp = stampOf(data->Date);
        } else {
            continue;
        }
        files.push_back(std::move(info));
    }
    const bool ok = IDOS->IoErr() == ERROR_NO_MORE_ENTRIES;
    IDOS->ReleaseDirContext(context);

    if (!ok) {
        return std::nullopt;
    }
    std::sort(files.begin(), files.end(),
              [](const man::FileInfo& a, const man::FileInfo& b) { return autodoc::lessNoCase(a.path, b.path); });
    return files;
}

std::optional<std::string> indexPath()
{
    bool haveAssign = false;
    const uint32 flags = LDF_ASSIGNS | LDF_READ;
    struct DosList* list = IDOS->LockDosList(flags);
    if (list) {
        haveAssign = IDOS->FindDosEntry(list, (CONST_STRPTR) "Man", LDF_ASSIGNS) != nullptr;
        IDOS->UnLockDosList(flags);
    }
    if (haveAssign) {
        return std::string("Man:Man.index");
    }
    if (IDOS->GetProgramDir()) {
        return std::string("PROGDIR:Man.index");
    }
    return std::nullopt; // resident without a Man: assign
}

bool samePath(const std::string& a, const std::string& b)
{
    return equalsNoCase(a, b); // AmigaDOS names are case-insensitive
}

bool writeOut(std::string_view text)
{
    return write(IDOS->Output(), text);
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
    for (size_t i = 0; i < pattern.size(); i++) {
        const char c = pattern[i];
        if (c == '\'' && i + 1 < pattern.size()) { // escaped character stays as it is
            source += c;
            source += pattern[++i];
        } else if (c == '*') {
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
    // One buffer for the NUL-terminated copy; SEARCH calls this for every line.
    return [parsed, str = std::string()](std::string_view s) mutable {
        str.assign(s.data(), s.size());
        return IDOS->MatchPatternNoCase((CONST_STRPTR)parsed.data(), (CONST_STRPTR)str.c_str()) != 0;
    };
}

std::vector<std::string> defaultDocDirs()
{
    return {"SDK:Documentation/AutoDocs"};
}

} // namespace platform
