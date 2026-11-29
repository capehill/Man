// Man - show AutoDoc entries in the shell.

#include "autodoc.hpp"
#include "format.hpp"
#include "lookup.hpp"
#include "platform.hpp"

#include <optional>
#include <string>
#include <vector>

namespace {

using autodoc::Entry;
using man::EntryList;
using platform::kReturnError;
using platform::kReturnFail;
using platform::kReturnOk;
using platform::kReturnWarn;

// Phase 1 reads only this file. See DESIGN.md, section 8.
const char* const kDocFile = "exec.doc";

// Buffers output and stops on Ctrl-C.
class Printer {
public:
    bool line(std::string_view s)
    {
        buffer_.append(s);
        buffer_ += '\n';
        return buffer_.size() < 4096 || flush();
    }

    bool flush()
    {
        if (broken_) {
            return false;
        }
        if (platform::breakRequested()) {
            broken_ = true;
            buffer_.clear();
            platform::writeErr("***Break\n");
            return false;
        }
        platform::writeOut(buffer_);
        buffer_.clear();
        return true;
    }

    bool broken() const { return broken_; }

private:
    std::string buffer_;
    bool broken_ = false;
};

struct Doc {
    std::string path;
    std::string text;
    std::vector<Entry> entries;
};

void error(const std::string& message)
{
    platform::writeErr("Man: " + message + "\n");
}

std::string joinPath(const std::string& dir, const std::string& file)
{
    if (dir.empty()) {
        return file;
    }
    const char last = dir.back();
    return (last == ':' || last == '/') ? dir + file : dir + "/" + file;
}

std::optional<Doc> loadDoc(const std::vector<std::string>& dirs, const std::string& file)
{
    for (const std::string& dir : dirs) {
        const std::string path = joinPath(dir, file);
        if (std::optional<std::string> text = platform::readFile(path)) {
            Doc doc;
            doc.path = path;
            doc.text = std::move(*text);
            doc.entries = autodoc::scanEntries(doc.text);
            return doc;
        }
    }
    std::string where;
    for (const std::string& dir : dirs) {
        where += where.empty() ? dir : ", " + dir;
    }
    error("cannot open " + file + " in " + where);
    return std::nullopt;
}

int listEntries(Printer& out, const EntryList& entries)
{
    for (const Entry* e : entries) {
        if (!out.line(e->fullName)) {
            return kReturnWarn;
        }
    }
    return out.flush() ? kReturnOk : kReturnWarn;
}

int showEntries(Printer& out, const Doc& doc, const EntryList& entries, const man::FormatOptions& options)
{
    int rc = kReturnOk;
    bool first = true;
    for (const Entry* e : entries) {
        const std::string_view text = std::string_view(doc.text).substr(e->offset, e->length);
        const man::FormatResult result = man::formatEntry(*e, text, options);

        if (!options.sections.empty() && result.missingSections.size() == options.sections.size()) {
            std::string wanted;
            for (const std::string& s : options.sections) {
                wanted += wanted.empty() ? s : "," + s;
            }
            error("no section " + wanted + " in " + e->fullName);
            rc = kReturnWarn;
            continue;
        }
        if (!first && !out.line("")) {
            return kReturnWarn;
        }
        first = false;
        for (const std::string& line : result.lines) {
            if (!out.line(line)) {
                return kReturnWarn;
            }
        }
    }
    return out.flush() ? rc : kReturnWarn;
}

void printNotFound(const Doc& doc, const man::Query& query, const std::string& input)
{
    error("no entry '" + input + "' found");
    if (query.pattern) {
        return;
    }
    const std::vector<std::string> names = man::suggest(doc.entries, query.name);
    if (!names.empty()) {
        std::string list;
        for (const std::string& n : names) {
            list += list.empty() ? n : ", " + n;
        }
        platform::writeErr("Did you mean: " + list + "?\n");
    }
}

int run(const platform::Options& opts)
{
    if (opts.name.empty() && !opts.list) {
        error("required argument missing");
        platform::writeErr(std::string("Usage: Man ") + platform::kTemplate + "\n\n" + platform::kHelp);
        return kReturnFail;
    }

    const std::vector<std::string> dirs =
        opts.docPath.empty() ? platform::defaultDocDirs() : man::splitList(opts.docPath, ';');
    const std::optional<Doc> doc = loadDoc(dirs, kDocFile);
    if (!doc) {
        return kReturnError;
    }

    man::FormatOptions format;
    format.color = !opts.noColor && platform::isInteractive();
    format.sections = man::splitList(opts.section, ',');

    Printer out;

    if (opts.name.empty()) {
        EntryList all;
        for (const Entry& e : doc->entries) {
            all.push_back(&e);
        }
        return listEntries(out, all);
    }

    const man::Query query = man::parseQuery(opts.name);
    EntryList matches;
    if (query.pattern) {
        const man::Matcher matcher = platform::compilePattern(query.name);
        if (!matcher) {
            error("bad pattern '" + query.name + "'");
            return kReturnFail;
        }
        matches = man::findPattern(doc->entries, query, matcher);
    } else {
        matches = man::findExact(doc->entries, query);
    }

    // "Man exec.library": introduction entries, or the function list.
    if (matches.empty() && !query.pattern && query.qualifiers.empty()) {
        const EntryList library = man::findLibrary(doc->entries, query.name);
        if (!library.empty()) {
            if (opts.list) {
                return listEntries(out, library);
            }
            EntryList intro;
            for (const Entry* e : library) {
                if (e->special && e->name != "-copyright-") {
                    intro.push_back(e);
                }
            }
            return intro.empty() ? listEntries(out, library) : showEntries(out, *doc, intro, format);
        }
    }

    if (matches.empty()) {
        printNotFound(*doc, query, opts.name);
        return kReturnWarn;
    }
    if (opts.list || (query.pattern && matches.size() > 1)) {
        return listEntries(out, matches);
    }
    if (matches.size() > 1) {
        error("'" + opts.name + "' is ambiguous, add a library or interface:");
        listEntries(out, matches);
        return kReturnWarn;
    }
    return showEntries(out, *doc, matches, format);
}

} // namespace

int main(int argc, char** argv)
{
    platform::Options opts;
    if (const std::optional<int> rc = platform::parseArgs(argc, argv, opts)) {
        return *rc;
    }
    return run(opts);
}
