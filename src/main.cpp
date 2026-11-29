// Man - show AutoDoc entries in the shell.

#include "autodoc.hpp"
#include "format.hpp"
#include "index.hpp"
#include "lookup.hpp"
#include "platform.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace {

using autodoc::Entry;
using man::EntryList;
using man::Index;
using platform::kReturnError;
using platform::kReturnFail;
using platform::kReturnOk;
using platform::kReturnWarn;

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

private:
    std::string buffer_;
    bool broken_ = false;
};

// Restores DOS requesters on every return path.
struct PlatformSession {
    PlatformSession() { platform::init(); }
    ~PlatformSession() { platform::cleanup(); }
    PlatformSession(const PlatformSession&) = delete;
    PlatformSession& operator=(const PlatformSession&) = delete;
};

void error(const std::string& message)
{
    platform::writeErr("Man: " + message + "\n");
}

std::string join(const std::vector<std::string>& items, const std::string& separator)
{
    std::string out;
    for (const std::string& s : items) {
        out += out.empty() ? s : separator + s;
    }
    return out;
}

// Loads the saved index and brings it up to date with the AutoDoc directories.
std::optional<Index> loadIndex(const std::vector<std::string>& dirs, bool rebuild)
{
    const std::optional<std::string> path = platform::indexPath();

    Index index;
    bool loaded = false;
    if (path && !rebuild) {
        if (const std::optional<std::string> text = platform::readFile(*path)) {
            if (std::optional<Index> parsed = Index::parse(*text)) {
                index = std::move(*parsed);
                loaded = true;
            }
        }
    }

    std::vector<man::FileInfo> current;
    size_t readableDirs = 0;
    for (const std::string& dir : dirs) {
        std::optional<std::vector<man::FileInfo>> files = platform::listDocFiles(dir);
        if (!files) {
            error("cannot read directory " + dir);
            continue;
        }
        readableDirs++;
        for (man::FileInfo& f : *files) {
            const bool duplicate = std::any_of(current.begin(), current.end(),
                                               [&](const man::FileInfo& c) { return c.path == f.path; });
            if (!duplicate) {
                current.push_back(std::move(f));
            }
        }
    }
    if (readableDirs == 0) {
        return std::nullopt;
    }

    const size_t stale = man::countStaleFiles(index, current);
    if (stale > 0 && platform::isInteractive()) {
        platform::writeErr("Man: indexing " + std::to_string(stale) + (stale == 1 ? " file...\n" : " files...\n"));
    }

    const man::UpdateResult result = man::updateIndex(index, dirs, current, platform::readFile);
    for (const std::string& f : result.errors) {
        error("cannot read " + f);
    }

    if (result.changed || !loaded) {
        if (!path) {
            error("no Man: assign or program directory, index not saved");
        } else if (!platform::writeFileAtomic(*path, index.serialize())) {
            error("cannot save index " + *path);
        }
    }
    return index;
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

int listFiles(Printer& out, const Index& index)
{
    std::vector<size_t> counts(index.files.size());
    for (const Entry& e : index.entries) {
        counts[e.file]++;
    }
    for (size_t i = 0; i < index.files.size(); i++) {
        std::string count = std::to_string(counts[i]);
        count.insert(0, count.size() < 5 ? 5 - count.size() : 0, ' ');
        if (!out.line(count + "  " + index.files[i].path)) {
            return kReturnWarn;
        }
    }
    return out.flush() ? kReturnOk : kReturnWarn;
}

int showEntries(Printer& out, const Index& index, const EntryList& entries, const man::FormatOptions& options)
{
    int rc = kReturnOk;
    bool first = true;
    for (const Entry* e : entries) {
        const std::string& path = index.files[e->file].path;
        const std::optional<std::string> text = platform::readFileRange(path, e->offset, e->length);
        if (!text || text->compare(0, e->fullName.size(), e->fullName) != 0) {
            error("cannot read " + e->fullName + " from " + path + ", try REBUILD");
            rc = kReturnError;
            continue;
        }
        const man::FormatResult result = man::formatEntry(*e, *text, options);

        if (!options.sections.empty() && result.missingSections.size() == options.sections.size()) {
            error("no section " + join(options.sections, ",") + " in " + e->fullName);
            rc = std::max(rc, kReturnWarn);
            continue;
        }
        if (!first && !out.line("")) {
            return kReturnWarn;
        }
        first = false;
        std::vector<std::string> lines = result.lines;
        // Only the references that cannot be reached by their plain name.
        std::vector<const Entry*> qualified;
        for (const Entry* r : result.references) {
            if (man::referenceNeedsFullName(index.entries, *e, *r)) {
                qualified.push_back(r);
            }
        }
        const std::vector<std::string> references = man::formatReferences(qualified);
        if (!references.empty()) {
            lines.emplace_back();
            lines.insert(lines.end(), references.begin(), references.end());
        }
        for (const std::string& line : lines) {
            if (!out.line(line)) {
                return kReturnWarn;
            }
        }
    }
    return out.flush() ? rc : kReturnWarn;
}

// Lists the candidates whose text contains 'term', with the first matching line.
int searchEntries(Printer& out, const Index& index, EntryList candidates, const std::string& term, bool namesOnly,
                  bool color)
{
    const bool pattern = man::isPatternString(term);
    man::Matcher matches;
    if (pattern) {
        matches = platform::compilePattern("#?" + term + "#?");
        if (!matches) {
            error("bad pattern '" + term + "'");
            return kReturnFail;
        }
    } else {
        matches = [&term](std::string_view line) { return man::findNoCase(line, term) != std::string_view::npos; };
    }

    // One read per file.
    std::stable_sort(candidates.begin(), candidates.end(), [](const Entry* a, const Entry* b) {
        return a->file != b->file ? a->file < b->file : a->offset < b->offset;
    });

    size_t found = 0;
    size_t i = 0;
    while (i < candidates.size()) {
        const uint32_t file = candidates[i]->file;
        if (platform::breakRequested()) {
            platform::writeErr("***Break\n");
            return kReturnWarn;
        }
        const std::string& path = index.files[file].path;
        const std::optional<std::string> text = platform::readFile(path);
        if (!text) {
            error("cannot read " + path);
        }
        for (; i < candidates.size() && candidates[i]->file == file; i++) {
            const Entry* e = candidates[i];
            if (!text || size_t(e->offset) + e->length > text->size()) {
                continue;
            }
            const std::optional<std::string_view> line =
                man::findLine(std::string_view(*text).substr(e->offset, e->length), matches);
            if (!line) {
                continue;
            }
            found++;
            std::string output = e->fullName;
            if (!namesOnly) {
                std::string snippet = autodoc::expandTabs(*line);
                const size_t start = snippet.find_first_not_of(' ');
                snippet.erase(0, start == std::string::npos ? snippet.size() : start);
                const size_t at = pattern ? std::string::npos : man::findNoCase(snippet, term);
                if (color && at != std::string::npos) {
                    snippet = snippet.substr(0, at) + man::bold(snippet.substr(at, term.size()), true) +
                        snippet.substr(at + term.size());
                }
                output += ": " + snippet;
            }
            if (!out.line(output)) {
                return kReturnWarn;
            }
        }
    }
    if (!out.flush()) {
        return kReturnWarn;
    }
    if (found == 0) {
        error("no entries contain '" + term + "'");
        return kReturnWarn;
    }
    return kReturnOk;
}

// "Man dos": introduction entries such as --background--, or the entry list.
int showLibrary(Printer& out, const Index& index, const EntryList& library, bool list,
                const man::FormatOptions& options)
{
    if (list) {
        return listEntries(out, library);
    }
    EntryList intro;
    for (const Entry* e : library) {
        if (e->special && e->name != "-copyright-") {
            intro.push_back(e);
        }
    }
    return intro.empty() ? listEntries(out, library) : showEntries(out, index, intro, options);
}

void printNotFound(const Index& index, const man::Query& query, const std::string& input)
{
    error("no entry '" + input + "' found");
    if (query.pattern) {
        return;
    }
    const std::vector<std::string> names = man::suggest(index.entries, query.name);
    if (!names.empty()) {
        platform::writeErr("Did you mean: " + join(names, ", ") + "?\n");
    }
}

int run(const platform::Options& opts)
{
    const bool onlyIndex = opts.rebuild || opts.files;
    if (opts.name.empty() && opts.lib.empty() && opts.search.empty() && !opts.list && !onlyIndex) {
        error("required argument missing");
        platform::writeErr(std::string("Usage: Man ") + platform::kTemplate + "\n\n" + platform::kHelp);
        return kReturnFail;
    }

    const std::vector<std::string> dirs =
        opts.docPath.empty() ? platform::defaultDocDirs() : man::splitList(opts.docPath, ';');
    const std::optional<Index> index = loadIndex(dirs, opts.rebuild);
    if (!index) {
        return kReturnError;
    }

    Printer out;
    if (opts.files) {
        return listFiles(out, *index);
    }

    man::FormatOptions format;
    format.color = !opts.noColor && platform::isInteractive();
    format.sections = man::splitList(opts.section, ',');
    format.resolveReference = [&index](const Entry& from, std::string_view reference) {
        return man::resolveReference(index->entries, from, reference);
    };

    EntryList all;
    for (const Entry& e : index->entries) {
        all.push_back(&e);
    }

    if (opts.name.empty()) {
        if (!opts.search.empty()) {
            const EntryList candidates = opts.lib.empty() ? all : man::findLibrary(index->entries, opts.lib);
            if (candidates.empty()) {
                error("no library '" + opts.lib + "' found");
                return kReturnWarn;
            }
            return searchEntries(out, *index, candidates, opts.search, opts.list, format.color);
        }
        if (!opts.lib.empty()) {
            const EntryList library = man::findLibrary(index->entries, opts.lib);
            if (library.empty()) {
                error("no library '" + opts.lib + "' found");
                return kReturnWarn;
            }
            return showLibrary(out, *index, library, opts.list, format);
        }
        if (opts.list) {
            return listEntries(out, all);
        }
        // REBUILD alone
        platform::writeOut("Man: " + std::to_string(index->entries.size()) + " entries in " +
                           std::to_string(index->files.size()) + " files\n");
        return kReturnOk;
    }

    man::Query query = man::parseQuery(opts.name);
    if (!opts.lib.empty()) {
        query.qualifiers.push_back(opts.lib);
    }

    EntryList matches;
    if (query.pattern) {
        const man::Matcher matcher = platform::compilePattern(query.name);
        if (!matcher) {
            error("bad pattern '" + query.name + "'");
            return kReturnFail;
        }
        matches = man::findPattern(index->entries, query, matcher);
    } else {
        matches = man::findExact(index->entries, query);
    }

    if (matches.empty() && !query.pattern && query.qualifiers.empty()) {
        const EntryList library = man::findLibrary(index->entries, query.name);
        if (!library.empty()) {
            if (!opts.search.empty()) {
                return searchEntries(out, *index, library, opts.search, opts.list, format.color);
            }
            return showLibrary(out, *index, library, opts.list, format);
        }
    }

    if (matches.empty()) {
        printNotFound(*index, query, opts.name);
        return kReturnWarn;
    }
    if (!opts.search.empty()) {
        return searchEntries(out, *index, matches, opts.search, opts.list, format.color);
    }
    if (opts.list || (query.pattern && matches.size() > 1)) {
        return listEntries(out, matches);
    }
    if (matches.size() > 1) {
        error("'" + opts.name + "' is ambiguous, add a library prefix or LIB:");
        listEntries(out, matches);
        return kReturnWarn;
    }
    return showEntries(out, *index, matches, format);
}

} // namespace

int main(int argc, char** argv)
{
    PlatformSession session;
    platform::Options opts;
    if (const std::optional<int> rc = platform::parseArgs(argc, argv, opts)) {
        return *rc;
    }
    return run(opts);
}
