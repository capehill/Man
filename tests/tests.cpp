// Man - AutoDoc viewer for AmigaOS 4
// Copyright (C) 2026 Juha Niemimaki
// SPDX-License-Identifier: Zlib

// Host unit tests. The fixtures below are synthetic text that mimics the
// quirks found in the SDK AutoDocs (docs/FORMAT.md); the SDK files
// themselves are not part of the repository.
//
// Usage: man-tests [AutoDocs-directory]
// With a directory, also runs checks against the real AutoDoc files.

#include "../src/autodoc.hpp"
#include "../src/format.hpp"
#include "../src/index.hpp"
#include "../src/lookup.hpp"
#include "../src/platform.hpp"

#include <cstdio>
#include <filesystem>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

int failures = 0;
int checks = 0;

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        checks++;                                                                                                      \
        if (!(cond)) {                                                                                                 \
            failures++;                                                                                                \
            std::printf("%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond);                                       \
        }                                                                                                              \
    } while (0)

#define CHECK_EQ(a, b)                                                                                                 \
    do {                                                                                                               \
        checks++;                                                                                                      \
        const auto& va = (a);                                                                                          \
        const auto& vb = (b);                                                                                          \
        if (!(va == vb)) {                                                                                             \
            failures++;                                                                                                \
            std::printf("%s:%d: CHECK_EQ failed: %s == %s\n", __FILE__, __LINE__, #a, #b);                             \
        }                                                                                                              \
    } while (0)

using autodoc::Entry;

const Entry* findByFullName(const std::vector<Entry>& entries, const std::string& fullName)
{
    for (const Entry& e : entries) {
        if (e.fullName == fullName) {
            return &e;
        }
    }
    return nullptr;
}

// Form feeds, glued header repeat, an interface, CRLF lines and a trailing form feed.
const std::string kBasicDoc = "TABLE OF CONTENTS\n"
                              "\n"
                              "test.library/-copyright-\n"
                              "test.library/DoThing\n"
                              "test.library/VeryLongFunctionNameForGluing\n"
                              "test.library/extra/Helper\n"
                              "test.library/CrlfThing\n"
                              "\ftest.library/-copyright-\n"
                              "\n"
                              "   Copyright line.\n"
                              "\n"
                              "\ftest.library/DoThing                                   test.library/DoThing\n"
                              "\n"
                              "   NAME\n"
                              "\tDoThing -- does a thing (V1)\n"
                              "\n"
                              "   SYNOPSIS\n"
                              "\tint32 result = DoThing(int32 value);\n"
                              "\n"
                              "   FUNCTION\n"
                              "\tDoes the thing. Example:\n"
                              "\n"
                              "\t    #IF FOO\n"
                              "\t    ENDIF\n"
                              "\n"
                              "   RESULTS\n"
                              "\tresult - zero on failure\n"
                              "\n"
                              "   SEE ALSO\n"
                              "\tCrlfThing()\n"
                              "\n"
                              "\ftest.library/VeryLongFunctionNameForGluingy/VeryLongFunctionNameForGluing\n"
                              "\n"
                              "   NAME\n"
                              "\tVeryLongFunctionNameForGluing -- long\n"
                              "\n"
                              "\ftest.library/extra/Helper                         test.library/extra/Helper\n"
                              "\n"
                              "    NAME\n"
                              "        Helper -- in the extra interface\n"
                              "\n"
                              "    INPUTS\n"
                              "        none\n"
                              "\n"
                              "\ftest.library/CrlfThing\r\n"
                              "\r\n"
                              "   NAME\r\n"
                              "\tCrlfThing -- windows line endings\r\n"
                              "\r\n"
                              "   SYNOPSIS\r\n"
                              "\tvoid CrlfThing(void);\r\n"
                              "\f\n";

// The same entry twice, as in bsdsocket.doc, and a same-named entry with other text.
const std::string kDuplicateDoc = "\ftest.library/Dup\n   NAME\n\tDup\n"
                                  "\ftest.library/Dup\n   NAME\n\tDup\n"
                                  "\ftest.library/Dup\n   NAME\n\tDup, other text\n";

// No form feeds at all: entries start at TOC names in column 0.
const std::string kNoFormFeedDoc = "TABLE OF CONTENTS\n"
                                   "\n"
                                   "plug.library/-introduction-\n"
                                   "plug/Start\n"
                                   "plug/Stop\n"
                                   "plug.library/-introduction-              plug.library/-introduction-\n"
                                   "\n"
                                   "   PREFACE\n"
                                   "       Some text.\n"
                                   "plug/Start                                          plug/Start\n"
                                   "\n"
                                   "   NAME\n"
                                   "       Start -- start\n"
                                   "plug/Stop                                            plug/Stop\n"
                                   "\n"
                                   "   NAME\n"
                                   "       Stop -- stop\n";

// No table of contents, header without a slash, body text at heading indentation.
const std::string kNoTocDoc = "\fmy-handler                                         my-handler\n"
                              "\n"
                              "   NAME\n"
                              "   my-handler -- a handler\n"
                              "\n"
                              "   SYNOPSIS\n"
                              "   Open(\"MY:\", MODE_OLDFILE);\n"
                              "\fmy-handler/Packets                          my-handler/Packets\n"
                              "\n"
                              "   NAME\n"
                              "   Packets\n";

void testUnglue()
{
    CHECK_EQ(autodoc::unglueHeaderToken("exec.library/AbortIO"), std::string("exec.library/AbortIO"));
    CHECK_EQ(autodoc::unglueHeaderToken("amigainput.library/AIN_SetDeviceParameterinput.library/AIN_SetDeviceParameter"),
             std::string("amigainput.library/AIN_SetDeviceParameter"));
    CHECK_EQ(autodoc::unglueHeaderToken("version.library/GetLocalizedReleaseStringon.library/GetLocalizedReleaseString"),
             std::string("version.library/GetLocalizedReleaseString"));
    CHECK_EQ(autodoc::unglueHeaderToken("expansion.library/pci_device/ReadConfigByte"),
             std::string("expansion.library/pci_device/ReadConfigByte"));
}

void testSplitName()
{
    const autodoc::NameParts a = autodoc::splitName("exec.library/AllocVec");
    CHECK_EQ(a.library, std::string("exec.library"));
    CHECK(a.interface.empty());
    CHECK_EQ(a.name, std::string("AllocVec"));

    const autodoc::NameParts b = autodoc::splitName("exec.library/debug/StackTrace");
    CHECK_EQ(b.library, std::string("exec.library"));
    CHECK_EQ(b.interface, std::string("debug"));
    CHECK_EQ(b.name, std::string("StackTrace"));

    const autodoc::NameParts c = autodoc::splitName("appdir-handler");
    CHECK_EQ(c.library, std::string("appdir-handler"));
    CHECK_EQ(c.name, std::string("appdir-handler"));

    CHECK(autodoc::isSpecialName("-copyright-"));
    CHECK(autodoc::isSpecialName("--background--"));
    CHECK(!autodoc::isSpecialName("AllocVec"));
}

void testScanBasic()
{
    const autodoc::Toc toc = autodoc::readToc(kBasicDoc);
    CHECK_EQ(toc.names.size(), size_t(5));

    const std::vector<Entry> entries = autodoc::scanEntries(kBasicDoc);
    CHECK_EQ(entries.size(), size_t(5));

    std::unordered_set<std::string> names;
    for (const Entry& e : entries) {
        names.insert(e.fullName);
    }
    for (const std::string& n : toc.names) {
        CHECK(names.count(n) == 1);
    }

    const Entry* doThing = findByFullName(entries, "test.library/DoThing");
    CHECK(doThing != nullptr);
    if (doThing) {
        const std::string_view text = std::string_view(kBasicDoc).substr(doThing->offset, doThing->length);
        CHECK(text.substr(0, 20) == "test.library/DoThing");
        CHECK(text.back() == ')'); // "CrlfThing()", trailing blank lines dropped
        CHECK(!doThing->special);
    }

    const Entry* helper = findByFullName(entries, "test.library/extra/Helper");
    CHECK(helper != nullptr);
    if (helper) {
        CHECK_EQ(helper->interface, std::string("extra"));
        CHECK_EQ(helper->name, std::string("Helper"));
    }

    const Entry* copyright = findByFullName(entries, "test.library/-copyright-");
    CHECK(copyright != nullptr && copyright->special);

    CHECK(findByFullName(entries, "test.library/VeryLongFunctionNameForGluing") != nullptr);
}

void testScanDuplicates()
{
    const std::vector<Entry> entries = autodoc::scanEntries(kDuplicateDoc);
    CHECK_EQ(entries.size(), size_t(2));
}

void testScanNoFormFeed()
{
    const std::vector<Entry> entries = autodoc::scanEntries(kNoFormFeedDoc);
    CHECK_EQ(entries.size(), size_t(3));
    if (entries.size() == 3) {
        CHECK_EQ(entries[0].fullName, std::string("plug.library/-introduction-"));
        CHECK_EQ(entries[1].fullName, std::string("plug/Start"));
        CHECK_EQ(entries[2].fullName, std::string("plug/Stop"));
        CHECK_EQ(entries[1].library, std::string("plug"));
    }
}

// No form feeds, and the first header has no repeat at the right margin.
const std::string kNoFormFeedNoRepeatDoc = "TABLE OF CONTENTS\n"
                                           "\n"
                                           "x.library/One\n"
                                           "x.library/Two\n"
                                           "x.library/One\n"
                                           "\n"
                                           "   NAME\n"
                                           "\tOne\n"
                                           "x.library/Two                              x.library/Two\n"
                                           "\n"
                                           "   NAME\n"
                                           "\tTwo\n";

void testScanNoFormFeedNoRepeat()
{
    const autodoc::Toc toc = autodoc::readToc(kNoFormFeedNoRepeatDoc);
    CHECK_EQ(toc.names.size(), size_t(2)); // the repeated name is the first header
    const std::vector<Entry> entries = autodoc::scanEntries(kNoFormFeedNoRepeatDoc);
    CHECK_EQ(entries.size(), size_t(2));
    if (entries.size() == 2) {
        CHECK_EQ(entries[0].fullName, std::string("x.library/One"));
        CHECK_EQ(entries[1].fullName, std::string("x.library/Two"));
    }
}

void testScanNoToc()
{
    const std::vector<Entry> entries = autodoc::scanEntries(kNoTocDoc);
    CHECK_EQ(entries.size(), size_t(2));
    if (entries.size() == 2) {
        CHECK_EQ(entries[0].fullName, std::string("my-handler"));
        CHECK_EQ(entries[1].fullName, std::string("my-handler/Packets"));

        const std::string_view text = std::string_view(kNoTocDoc).substr(entries[0].offset, entries[0].length);
        const autodoc::ParsedEntry parsed = autodoc::parseEntry(text);
        CHECK_EQ(parsed.sections.size(), size_t(2));
        if (parsed.sections.size() == 2) {
            CHECK_EQ(parsed.sections[0].title, std::string("NAME"));
            CHECK_EQ(parsed.sections[1].title, std::string("SYNOPSIS"));
        }
    }
}

void testSections()
{
    const std::vector<Entry> entries = autodoc::scanEntries(kBasicDoc);
    const Entry* doThing = findByFullName(entries, "test.library/DoThing");
    CHECK(doThing != nullptr);
    if (!doThing) {
        return;
    }
    const autodoc::ParsedEntry parsed =
        autodoc::parseEntry(std::string_view(kBasicDoc).substr(doThing->offset, doThing->length));

    std::vector<std::string> titles;
    for (const autodoc::Section& s : parsed.sections) {
        titles.push_back(s.title);
    }
    // ENDIF in the example is deeper than NAME and must not start a section.
    const std::vector<std::string> expected = {"NAME", "SYNOPSIS", "FUNCTION", "RESULTS", "SEE ALSO"};
    CHECK(titles == expected);
    if (parsed.sections.size() == expected.size()) {
        CHECK_EQ(parsed.sections[2].lines.size(), size_t(4)); // "Does..", "", "#IF", "ENDIF"
    }

    CHECK(autodoc::sectionTitleMatches("RESULTS", "result"));
    CHECK(autodoc::sectionTitleMatches("SEE ALSO", "seealso"));
    CHECK(autodoc::sectionTitleMatches("NOTE", "NOTES"));
    CHECK(!autodoc::sectionTitleMatches("NOTES", "NAME"));

    // CRLF entry
    const Entry* crlf = findByFullName(entries, "test.library/CrlfThing");
    CHECK(crlf != nullptr);
    if (crlf) {
        const autodoc::ParsedEntry p = autodoc::parseEntry(std::string_view(kBasicDoc).substr(crlf->offset, crlf->length));
        CHECK_EQ(p.headerLine, std::string_view("test.library/CrlfThing"));
        CHECK_EQ(p.sections.size(), size_t(2));
        if (p.sections.size() == 2) {
            CHECK_EQ(p.sections[1].lines.size(), size_t(1));
            CHECK(p.sections[1].lines[0].find('\r') == std::string_view::npos);
        }
    }
}

void testFormat()
{
    const std::vector<Entry> entries = autodoc::scanEntries(kBasicDoc);
    const Entry* doThing = findByFullName(entries, "test.library/DoThing");
    CHECK(doThing != nullptr);
    if (!doThing) {
        return;
    }
    const std::string_view text = std::string_view(kBasicDoc).substr(doThing->offset, doThing->length);

    man::FormatOptions options;
    options.sections = {"synopsis", "result", "bugs"};
    const man::FormatResult r = man::formatEntry(*doThing, text, options);
    const std::vector<std::string> expected = {
        "test.library/DoThing",
        "",
        "   SYNOPSIS",
        "        int32 result = DoThing(int32 value);",
        "",
        "   RESULTS",
        "        result - zero on failure",
    };
    CHECK(r.lines == expected);
    CHECK(r.missingSections == std::vector<std::string>{"bugs"});

    man::FormatOptions color;
    color.color = true;
    color.sections = {"NAME"};
    const man::FormatResult c = man::formatEntry(*doThing, text, color);
    CHECK(c.lines.size() >= 3 && c.lines[2] == "   \x1b[1mNAME\x1b[0m");

    CHECK(man::splitList(" a, b ,,c", ',') == (std::vector<std::string>{"a", "b", "c"}));
    CHECK(man::splitList("", ',').empty());
}

void testQuery()
{
    man::Query q = man::parseQuery("AllocVec");
    CHECK(q.qualifiers.empty());
    CHECK_EQ(q.name, std::string("AllocVec"));
    CHECK(!q.pattern);

    q = man::parseQuery("exec.library/debug/StackTrace");
    CHECK(q.qualifiers == (std::vector<std::string>{"exec.library", "debug"}));
    CHECK_EQ(q.name, std::string("StackTrace"));

    q = man::parseQuery("IExec->AllocVec");
    CHECK(q.qualifiers == std::vector<std::string>{"Exec"});
    CHECK_EQ(q.name, std::string("AllocVec"));

    q = man::parseQuery("#?Vec#?");
    CHECK(q.pattern);

    q = man::parseQuery("dos.library/Open()"); // as written in SEE ALSO
    CHECK(!q.pattern);
    CHECK_EQ(q.name, std::string("Open"));

    // SEARCH: C code is plain text, "#?" makes a pattern
    CHECK(!man::isSearchPattern("#include"));
    CHECK(!man::isSearchPattern("AllocVecTags()"));
    CHECK(!man::isSearchPattern("MEMF_ANY|MEMF_CLEAR"));
    CHECK(!man::isSearchPattern("struct Task *"));
    CHECK(man::isSearchPattern("#?CLEAR"));
    CHECK_EQ(man::searchLinePattern("a|b"), std::string("#?(a|b)#?"));

    const std::vector<Entry> entries = autodoc::scanEntries(kBasicDoc);
    CHECK_EQ(man::findExact(entries, man::parseQuery("dothing")).size(), size_t(1));
    CHECK_EQ(man::findExact(entries, man::parseQuery("test/DoThing")).size(), size_t(1));
    CHECK_EQ(man::findExact(entries, man::parseQuery("ITest->DoThing")).size(), size_t(1));
    CHECK_EQ(man::findExact(entries, man::parseQuery("other.library/DoThing")).size(), size_t(0));
    CHECK_EQ(man::findExact(entries, man::parseQuery("extra/Helper")).size(), size_t(1));
    CHECK_EQ(man::findExact(entries, man::parseQuery("IExtra->Helper")).size(), size_t(1));
    CHECK_EQ(man::findLibrary(entries, "test").size(), size_t(5));
    CHECK_EQ(man::findLibrary(entries, "TEST.LIBRARY").size(), size_t(5));

    const std::vector<std::string> s = man::suggest(entries, "DoThng");
    CHECK(!s.empty() && s[0] == "DoThing");
    const std::vector<std::string> p = man::suggest(entries, "Very");
    CHECK(!p.empty() && p[0] == "VeryLongFunctionNameForGluing");
    CHECK_EQ(man::editDistanceNoCase("kitten", "SITTING"), size_t(3));
}

void testPattern()
{
    auto m = platform::compilePattern("#?Vec#?");
    CHECK(m && m("AllocVec") && m("AllocVecTags") && m("vec") && !m("AllocMem"));

    m = platform::compilePattern("Alloc(Vec|Mem)");
    CHECK(m && m("AllocVec") && m("allocmem") && !m("AllocVecTags"));

    m = platform::compilePattern("~(Alloc#?)");
    CHECK(m && !m("AllocVec") && m("FreeVec"));

    m = platform::compilePattern("[ab]?");
    CHECK(m && m("ax") && m("Bx") && !m("cx"));

    m = platform::compilePattern("Alloc*");
    CHECK(m && m("AllocVec") && !m("FreeVec"));

    CHECK(!platform::compilePattern("(abc"));

    // SEARCH line patterns, including a top-level '|'
    m = platform::compilePattern(man::searchLinePattern("MEMF_ANY|MEMF_CLEAR"));
    CHECK(m && m("  flags = MEMF_CLEAR;") && m("MEMF_ANY") && !m("MEMF_SHARED"));
    m = platform::compilePattern(man::searchLinePattern("#?CLEAR"));
    CHECK(m && m("x MEMF_CLEAR y") && !m("MEMF_ANY"));

    CHECK(autodoc::lessNoCase("AutoDocs/amiga.doc", "AutoDocs/Zlib.doc"));
    CHECK(!autodoc::lessNoCase("b", "A"));
}

void testIndex()
{
    CHECK(man::isDocFileName("exec.doc"));
    CHECK(man::isDocFileName("EXEC.DOC"));
    CHECK(!man::isDocFileName(".doc"));
    CHECK(!man::isDocFileName("exec.doc.info"));

    std::vector<std::string> reads;
    std::string basic = kBasicDoc;
    const man::FileReader reader = [&](const std::string& path) -> std::optional<std::string> {
        reads.push_back(path);
        if (path == "A:basic.doc") {
            return basic;
        }
        if (path == "A:plug.doc") {
            return kNoFormFeedDoc;
        }
        return std::nullopt;
    };

    std::vector<man::FileInfo> files = {{"A:basic.doc", kBasicDoc.size(), 1}, {"A:plug.doc", kNoFormFeedDoc.size(), 2}};
    man::Index index;
    CHECK_EQ(man::countStaleFiles(index, files), size_t(2));
    man::UpdateResult r = man::updateIndex(index, {"A:"}, files, reader);
    CHECK_EQ(r.scanned, size_t(2));
    CHECK(r.changed);
    CHECK_EQ(index.entries.size(), size_t(8));
    CHECK_EQ(index.files.size(), size_t(2));

    // Round trip
    const std::string text = index.serialize();
    std::optional<man::Index> parsed = man::Index::parse(text);
    CHECK(parsed.has_value());
    if (parsed) {
        CHECK(parsed->dirs == index.dirs);
        CHECK_EQ(parsed->files.size(), index.files.size());
        CHECK_EQ(parsed->entries.size(), index.entries.size());
        CHECK_EQ(parsed->serialize(), text);
        const Entry* helper = findByFullName(parsed->entries, "test.library/extra/Helper");
        CHECK(helper != nullptr && helper->interface == "extra" && helper->file == 0);
        const Entry* copyright = findByFullName(parsed->entries, "test.library/-copyright-");
        CHECK(copyright != nullptr && copyright->special);
    }

    // Nothing changed: no reads
    reads.clear();
    CHECK_EQ(man::countStaleFiles(index, files), size_t(0));
    r = man::updateIndex(index, {"A:"}, files, reader);
    CHECK(reads.empty());
    CHECK(!r.changed);
    CHECK_EQ(index.entries.size(), size_t(8));

    // One file changed, one removed, one unreadable added
    basic = kNoTocDoc;
    files = {{"A:basic.doc", kNoTocDoc.size(), 3}, {"A:missing.doc", 5, 5}};
    reads.clear();
    r = man::updateIndex(index, {"A:"}, files, reader);
    CHECK(reads == (std::vector<std::string>{"A:basic.doc", "A:missing.doc"}));
    CHECK_EQ(r.scanned, size_t(1));
    CHECK_EQ(r.removed, size_t(1));
    CHECK(r.errors == std::vector<std::string>{"A:missing.doc"});
    CHECK(r.changed);
    CHECK_EQ(index.files.size(), size_t(1));
    CHECK_EQ(index.entries.size(), size_t(2));

    // Invalid index text
    CHECK(!man::Index::parse("").has_value());
    CHECK(!man::Index::parse("#MANINDEX 1\n").has_value()); // older version
    CHECK(!man::Index::parse("#MANINDEX 2\nX\tfoo\n").has_value());
    CHECK(!man::Index::parse("#MANINDEX 2\nE\t0\t1\t2\tname\n").has_value()); // no file 0
    CHECK(!man::Index::parse("#MANINDEX 2\nF\t0\tx\t1\tpath\n").has_value());
    CHECK(man::Index::parse("#MANINDEX 2\n").has_value());

    // Entry ranges must lie inside the file (the index is not trusted).
    CHECK(man::Index::parse("#MANINDEX 2\nF\t0\t100\t1\tA:x.doc\nE\t0\t90\t10\ta/b\n").has_value());
    CHECK(!man::Index::parse("#MANINDEX 2\nF\t0\t100\t1\tA:x.doc\nE\t0\t90\t11\ta/b\n").has_value());
    CHECK(!man::Index::parse("#MANINDEX 2\nF\t0\t100\t1\tA:x.doc\nE\t0\t0\t0\ta/b\n").has_value());
    CHECK(!man::Index::parse("#MANINDEX 2\nF\t0\t100\t1\tA:x.doc\nE\t0\t4294967280\t32\ta/b\n").has_value());
}

Entry makeEntry(const std::string& fullName)
{
    Entry e;
    e.fullName = fullName;
    autodoc::setNameFields(e);
    return e;
}

void testReferences()
{
    const std::vector<man::ReferenceToken> t =
        man::tokenizeReferences("  AllocVec(), dos.library/Open(),  exec/io.h <dos/dos.h> \"Basic IDOS->Close(). ESC[4m 2.0 x/y.i");
    std::vector<std::string> names;
    for (const man::ReferenceToken& r : t) {
        names.push_back(r.name);
    }
    CHECK(names == (std::vector<std::string>{"AllocVec", "dos.library/Open", "IDOS->Close"}));
    if (t.size() == 3) {
        CHECK_EQ(t[0].begin, size_t(2));
        CHECK_EQ(t[0].end, size_t(12)); // "AllocVec()"
        CHECK_EQ(t[2].end - t[2].begin, std::string("IDOS->Close()").size());
    }

    const std::vector<Entry> entries = {
        makeEntry("exec.library/OpenDevice"), makeEntry("audio.device/OpenDevice"),
        makeEntry("serial.device/OpenDevice"), makeEntry("exec.library/AllocVec"),
        makeEntry("dos.library/Open"),         makeEntry("console.device/OpenDevice"),
        makeEntry("exec.library/debug/Foo"),   makeEntry("exec.library/Foo"),
    };
    const Entry& audioX = entries[1];
    const Entry& graphicsX = entries[4];

    // Same library first
    CHECK(man::resolveReference(entries, audioX, "OpenDevice") == &entries[1]);
    // Unique .library match from elsewhere
    CHECK(man::resolveReference(entries, graphicsX, "OpenDevice") == &entries[0]);
    // Unique anywhere
    CHECK(man::resolveReference(entries, audioX, "AllocVec") == &entries[3]);
    // Qualified
    CHECK(man::resolveReference(entries, graphicsX, "serial.device/OpenDevice") == &entries[2]);
    CHECK(man::resolveReference(entries, graphicsX, "IExec->AllocVec") == &entries[3]);
    // Extra qualifier dropped: "console.device/function/OpenDevice"
    CHECK(man::resolveReference(entries, graphicsX, "console.device/function/OpenDevice") == &entries[5]);
    // Same library and interface wins over the main interface
    CHECK(man::resolveReference(entries, entries[6], "Foo") == &entries[6]);
    CHECK(man::resolveReference(entries, entries[3], "Foo") == &entries[7]);
    // Unknown
    CHECK(man::resolveReference(entries, graphicsX, "Nothing") == nullptr);

    // "See also" line: other library or ambiguous name only
    CHECK(!man::referenceNeedsFullName(entries, entries[0], entries[3])); // exec AllocVec from exec, unique
    CHECK(man::referenceNeedsFullName(entries, entries[1], entries[3]));  // exec AllocVec from audio.device
    CHECK(man::referenceNeedsFullName(entries, entries[3], entries[0]));  // OpenDevice is ambiguous
    CHECK(man::referenceNeedsFullName(entries, entries[7], entries[6]));  // Foo is in two interfaces

    // Formatting: underline and footer
    const std::string doc = "\ftest.library/A\n"
                            "\n"
                            "   NAME\n"
                            "\tA -- a\n"
                            "\n"
                            "   SEE ALSO\n"
                            "\tB(), A(), C(), exec/io.h\n";
    std::vector<Entry> docEntries = autodoc::scanEntries(doc);
    docEntries.push_back(makeEntry("test.library/B"));
    CHECK_EQ(docEntries.size(), size_t(2));
    man::FormatOptions options;
    options.color = true;
    options.resolveReference = [&](const Entry& from, std::string_view ref) {
        return man::resolveReference(docEntries, from, ref);
    };
    const man::FormatResult r =
        man::formatEntry(docEntries[0], std::string_view(doc).substr(docEntries[0].offset, docEntries[0].length), options);
    CHECK(!r.lines.empty() && r.lines.back() == "        \x1b[4mB()\x1b[24m, A(), C(), exec/io.h");
    CHECK(r.references == std::vector<const Entry*>{&docEntries[1]}); // not itself, not C

    options.color = false;
    const man::FormatResult plain =
        man::formatEntry(docEntries[0], std::string_view(doc).substr(docEntries[0].offset, docEntries[0].length), options);
    CHECK(!plain.lines.empty() && plain.lines.back() == "        B(), A(), C(), exec/io.h");

    const std::vector<const Entry*> refs = {&entries[0], &entries[1], &entries[2], &entries[3]};
    const std::vector<std::string> footer = man::formatReferences(refs, 50);
    CHECK(footer == (std::vector<std::string>{"See also: exec.library/OpenDevice",
                                              "          audio.device/OpenDevice",
                                              "          serial.device/OpenDevice",
                                              "          exec.library/AllocVec"}));
    CHECK(man::formatReferences({}).empty());
}

void testSearchHelpers()
{
    CHECK_EQ(man::findNoCase("Allocate MEMF_shared memory", "memf_SHARED"), size_t(9));
    CHECK_EQ(man::findNoCase("abc", "abcd"), std::string_view::npos);

    const std::string text = "test.library/Foo MEMF_ANY\r\n   NAME\r\n\tFoo -- uses MEMF_ANY\r\n";
    const man::Matcher m = [](std::string_view l) { return man::findNoCase(l, "memf_any") != std::string_view::npos; };
    const std::optional<std::string_view> line = man::findLine(text, m);
    CHECK(line.has_value() && *line == "\tFoo -- uses MEMF_ANY"); // header skipped, '\r' stripped
    CHECK(!man::findLine("only header MEMF_ANY", m).has_value());
}

// Checks against the real SDK AutoDocs when a directory is given.
void testRealAutoDocs(const std::string& dir)
{
    namespace fs = std::filesystem;
    if (!fs::is_directory(dir)) {
        std::printf("skipping real AutoDoc checks: no directory %s\n", dir.c_str());
        return;
    }

    size_t files = 0;
    size_t entryCount = 0;
    std::vector<std::string> mismatches;
    for (const fs::directory_entry& f : fs::directory_iterator(dir)) {
        if (f.path().extension() != ".doc") {
            continue;
        }
        const std::optional<std::string> text = platform::readFile(f.path().string());
        CHECK(text.has_value());
        if (!text) {
            continue;
        }
        files++;
        const std::vector<Entry> entries = autodoc::scanEntries(*text);
        entryCount += entries.size();

        std::unordered_set<std::string> names;
        for (const Entry& e : entries) {
            names.insert(e.fullName);
            CHECK(e.offset + e.length <= text->size());
        }
        for (const std::string& n : autodoc::readToc(*text).names) {
            if (!names.count(n)) {
                mismatches.push_back(f.path().filename().string() + ": " + n);
            }
        }
    }
    std::printf("real AutoDocs: %zu files, %zu entries, %zu TOC names without an entry\n", files, entryCount,
                mismatches.size());
    for (const std::string& m : mismatches) {
        std::printf("  %s\n", m.c_str());
    }
    // amissl.doc lists a name in its TOC that has no entry; anything else is a regression.
    CHECK(mismatches.size() <= 1);

    const std::optional<std::string> exec = platform::readFile(dir + "/exec.doc");
    CHECK(exec.has_value());
    if (!exec) {
        return;
    }
    const std::vector<Entry> entries = autodoc::scanEntries(*exec);
    const man::EntryList alloc = man::findExact(entries, man::parseQuery("AllocVecTags"));
    CHECK_EQ(alloc.size(), size_t(1));
    if (alloc.size() == 1) {
        man::FormatOptions options;
        options.sections = {"SYNOPSIS"};
        const man::FormatResult r =
            man::formatEntry(*alloc[0], std::string_view(*exec).substr(alloc[0]->offset, alloc[0]->length), options);
        CHECK(r.missingSections.empty());
        CHECK(r.lines.size() >= 4);
    }
    CHECK_EQ(man::findExact(entries, man::parseQuery("exec.library/debug/StackTrace")).size(), size_t(1));

    // Whole index: every entry can be read back by offset and starts with its name.
    const std::optional<std::vector<man::FileInfo>> listed = platform::listDocFiles(dir);
    CHECK(listed.has_value() && listed->size() == files);
    if (!listed) {
        return;
    }
    man::Index index;
    const man::UpdateResult r = man::updateIndex(index, {dir}, *listed, platform::readFile);
    CHECK(r.errors.empty());
    CHECK_EQ(index.entries.size(), entryCount);
    size_t bad = 0;
    for (const Entry& e : index.entries) {
        const std::optional<std::string> text = platform::readFileRange(index.files[e.file].path, e.offset, e.length);
        if (!text || text->compare(0, e.fullName.size(), e.fullName) != 0) {
            bad++;
        }
    }
    CHECK_EQ(bad, size_t(0));
    const std::optional<man::Index> parsed = man::Index::parse(index.serialize());
    CHECK(parsed.has_value() && parsed->entries.size() == index.entries.size());

    // How many SEE ALSO references resolve (informational).
    size_t tokens = 0;
    size_t resolved = 0;
    for (const Entry& e : index.entries) {
        const std::optional<std::string> text = platform::readFileRange(index.files[e.file].path, e.offset, e.length);
        if (!text) {
            continue;
        }
        for (const autodoc::Section& sec : autodoc::parseEntry(*text).sections) {
            if (!autodoc::sectionTitleMatches(sec.title, "SEE ALSO")) {
                continue;
            }
            for (std::string_view l : sec.lines) {
                for (const man::ReferenceToken& t : man::tokenizeReferences(l)) {
                    tokens++;
                    if (man::resolveReference(index.entries, e, t.name)) {
                        resolved++;
                    }
                }
            }
        }
    }
    std::printf("SEE ALSO: %zu of %zu references resolved\n", resolved, tokens);
    CHECK(resolved * 10 >= tokens * 7);
}

} // namespace

int main(int argc, char** argv)
{
    testUnglue();
    testSplitName();
    testScanBasic();
    testScanDuplicates();
    testScanNoFormFeed();
    testScanNoToc();
    testScanNoFormFeedNoRepeat();
    testSections();
    testFormat();
    testQuery();
    testPattern();
    testIndex();
    testReferences();
    testSearchHelpers();
    if (argc > 1) {
        testRealAutoDocs(argv[1]);
    }

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
