// Host implementation for development and tests (macOS, Linux).

#include "platform.hpp"

#include <cctype>
#include <cstdio>
#include <fstream>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <unistd.h>

namespace platform {

namespace {

bool equalsNoCase(std::string_view a, std::string_view b)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); i++) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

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
        } else if (equalsNoCase(key, "DOCPATH")) {
            if (!value(i, arg, eq, options.docPath)) {
                return kReturnFail;
            }
        } else if (equalsNoCase(key, "NAME") && (eq != std::string_view::npos || i + 1 < argc)) {
            if (!value(i, arg, eq, options.name)) {
                return kReturnFail;
            }
        } else if (equalsNoCase(arg, "LIST")) {
            options.list = true;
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

void writeOut(std::string_view text)
{
    std::fwrite(text.data(), 1, text.size(), stdout);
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
