// Man - AutoDoc viewer for AmigaOS 4
// Copyright (C) 2026 Juha Niemimaki
// SPDX-License-Identifier: Zlib

// Host implementation for development and tests (macOS, Linux).

#include "platform.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <unistd.h>

namespace platform {

namespace {

using autodoc::equalsNoCase;

void error(const std::string& message)
{
    writeErr("Man: " + message + "\n");
}

// AmigaDOS pattern -> ECMAScript regex. Supports ? #x * [set] (a|b) and a leading ~.
class PatternTranslator {
public:
    explicit PatternTranslator(std::string_view p) : p_(p) {}

    std::string translate()
    {
        std::string out;
        while (i_ < p_.size()) {
            if (p_[i_] == '|' || p_[i_] == ')') {
                throw std::runtime_error("unexpected");
            }
            out += atom();
        }
        return out;
    }

private:
    std::string sequenceUntilCloseOrBar()
    {
        std::string out;
        while (i_ < p_.size() && p_[i_] != '|' && p_[i_] != ')') {
            out += atom();
        }
        return out;
    }

    std::string atom()
    {
        const char c = p_[i_++];
        switch (c) {
        case '?':
            return ".";
        case '*':
            return ".*";
        case '#':
            if (i_ >= p_.size()) {
                throw std::runtime_error("dangling #");
            }
            return "(?:" + atom() + ")*";
        case '~': {
            std::string rest = sequenceUntilCloseOrBar();
            return "(?:(?!(?:" + rest + ")$).*)";
        }
        case '[': {
            std::string set = "[";
            if (i_ < p_.size() && p_[i_] == '~') {
                set += '^';
                i_++;
            }
            while (i_ < p_.size() && p_[i_] != ']') {
                if (p_[i_] == '\\' || p_[i_] == '^' || p_[i_] == '[') {
                    set += '\\';
                }
                set += p_[i_++];
            }
            if (i_ >= p_.size()) {
                throw std::runtime_error("unterminated [");
            }
            i_++;
            return set + "]";
        }
        case '(': {
            std::string out = "(?:";
            out += sequenceUntilCloseOrBar();
            while (i_ < p_.size() && p_[i_] == '|') {
                i_++;
                out += "|" + sequenceUntilCloseOrBar();
            }
            if (i_ >= p_.size() || p_[i_] != ')') {
                throw std::runtime_error("unterminated (");
            }
            i_++;
            return out + ")";
        }
        case '\'': // AmigaDOS escape
            if (i_ < p_.size()) {
                return escape(p_[i_++]);
            }
            return escape(c);
        default:
            return escape(c);
        }
    }

    static std::string escape(char c)
    {
        static const std::string special = "\\^$.|?*+()[]{}";
        if (special.find(c) != std::string::npos) {
            return std::string("\\") + c;
        }
        return std::string(1, c);
    }

    std::string_view p_;
    size_t i_ = 0;
};

} // namespace

std::optional<int> parseArgs(int argc, char** argv, Options& options)
{
    auto value = [&](int& i, std::string_view arg, size_t eq, std::string& out) -> bool {
        if (eq != std::string_view::npos) {
            out = std::string(arg.substr(eq + 1));
            return true;
        }
        if (i + 1 >= argc) {
            error("keyword needs an argument: " + std::string(arg));
            return false;
        }
        out = argv[++i];
        return true;
    };

    for (int i = 1; i < argc; i++) {
        const std::string_view arg = argv[i];
        if (arg == "?") {
            writeOut(std::string(kTemplate) + "\n\n" + kHelp);
            return kReturnOk;
        }
        const size_t eq = arg.find('=');
        const std::string_view key = arg.substr(0, eq);

        if (equalsNoCase(key, "SECTION")) {
            if (!value(i, arg, eq, options.section)) {
                return kReturnFail;
            }
        } else if (equalsNoCase(key, "SEARCH")) {
            if (!value(i, arg, eq, options.search)) {
                return kReturnFail;
            }
        } else if (equalsNoCase(key, "DOCPATH")) {
            if (!value(i, arg, eq, options.docPath)) {
                return kReturnFail;
            }
        } else if (equalsNoCase(key, "LIB") || equalsNoCase(key, "LIBRARY")) {
            if (!value(i, arg, eq, options.lib)) {
                return kReturnFail;
            }
        } else if (equalsNoCase(key, "NAME") && (eq != std::string_view::npos || i + 1 < argc)) {
            if (!value(i, arg, eq, options.name)) {
                return kReturnFail;
            }
        } else if (equalsNoCase(arg, "LIST")) {
            options.list = true;
        } else if (equalsNoCase(arg, "FILES")) {
            options.files = true;
        } else if (equalsNoCase(arg, "REBUILD")) {
            options.rebuild = true;
        } else if (equalsNoCase(arg, "NOCOLOR")) {
            options.noColor = true;
        } else if (options.name.empty()) {
            options.name = std::string(arg);
        } else {
            error("wrong number of arguments");
            return kReturnFail;
        }
    }
    return std::nullopt;
}

std::optional<std::string> readFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    if (in.bad()) {
        return std::nullopt;
    }
    return ss.str();
}

std::optional<std::string> readFileRange(const std::string& path, uint32_t offset, uint32_t length)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    in.seekg(std::streamoff(offset));
    std::string data(length, '\0');
    in.read(data.data(), std::streamsize(length));
    if (in.gcount() != std::streamsize(length)) {
        return std::nullopt;
    }
    return data;
}

bool writeFileAtomic(const std::string& path, std::string_view data)
{
    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            return false;
        }
        out.write(data.data(), std::streamsize(data.size()));
        out.close(); // flush now, so a full disk is noticed
        if (!out) {
            std::remove(tmp.c_str());
            return false;
        }
    }
    if (std::rename(tmp.c_str(), path.c_str()) != 0) {
        std::remove(tmp.c_str());
        return false;
    }
    return true;
}

std::optional<std::vector<man::FileInfo>> listDocFiles(const std::string& dir)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::directory_iterator it(dir, ec);
    if (ec) {
        return std::nullopt;
    }
    std::vector<man::FileInfo> files;
    // increment(ec) instead of range-for, which throws on errors
    for (; it != fs::directory_iterator(); it.increment(ec)) {
        if (ec) {
            return std::nullopt;
        }
        const fs::directory_entry& e = *it;
        const std::string name = e.path().filename().string();
        if (!e.is_regular_file(ec) || !man::isDocFileName(name)) { // follows symlinks
            continue;
        }
        man::FileInfo info;
        info.path = joinPath(dir, name);
        info.size = uint64_t(e.file_size(ec));
        info.stamp = uint64_t(e.last_write_time(ec).time_since_epoch().count());
        files.push_back(std::move(info));
    }
    if (ec) {
        return std::nullopt;
    }
    // Same order as on AmigaOS.
    std::sort(files.begin(), files.end(),
              [](const man::FileInfo& a, const man::FileInfo& b) { return autodoc::lessNoCase(a.path, b.path); });
    return files;
}

std::optional<std::string> indexPath()
{
    const char* env = std::getenv("MAN_INDEX"); // host only, for tests
    return std::string(env && *env ? env : "Man.index");
}

void init()
{
}

void cleanup()
{
}

bool samePath(const std::string& a, const std::string& b)
{
    return a == b;
}

bool writeOut(std::string_view text)
{
    return std::fwrite(text.data(), 1, text.size(), stdout) == text.size() && std::fflush(stdout) == 0;
}

void writeErr(std::string_view text)
{
    std::fflush(stdout);
    std::fwrite(text.data(), 1, text.size(), stderr);
}

bool isInteractive()
{
    return isatty(STDOUT_FILENO) != 0;
}

bool breakRequested()
{
    return false; // Ctrl-C terminates the process on the host
}

std::function<bool(std::string_view)> compilePattern(std::string_view pattern)
{
    try {
        const std::regex re(PatternTranslator(pattern).translate(), std::regex::ECMAScript | std::regex::icase);
        return [re](std::string_view s) { return std::regex_match(s.begin(), s.end(), re); };
    } catch (const std::exception&) {
        return {};
    }
}

std::vector<std::string> defaultDocDirs()
{
    return {"AutoDocs"};
}

} // namespace platform
