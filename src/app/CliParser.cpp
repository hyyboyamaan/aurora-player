#include "aurora/app/CliParser.hpp"

#include "aurora/domain/BuildInfo.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <sstream>
#include <system_error>

namespace aurora::app {
namespace {

bool hasUnsafeControlChars(std::string_view s) noexcept {
    for (const char ch : s) {
        const auto uch = static_cast<unsigned char>(ch);
        if (uch < 0x20 || uch == 0x7F) {
            return true;
        }
    }
    return false;
}

std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

bool isWindowsDrivePath(std::string_view s) noexcept {
    return s.size() >= 2 && std::isalpha(static_cast<unsigned char>(s[0])) != 0 && s[1] == ':';
}

std::optional<std::string> extractScheme(std::string_view s) {
    if (isWindowsDrivePath(s)) {
        return std::nullopt;
    }
    const std::size_t colonPos = s.find(':');
    if (colonPos == std::string_view::npos || colonPos < 2) {
        return std::nullopt;
    }
    const std::string_view prefix = s.substr(0, colonPos);
    if (std::isalpha(static_cast<unsigned char>(prefix[0])) == 0) {
        return std::nullopt;
    }
    for (std::size_t i = 1; i < prefix.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(prefix[i]);
        if (std::isalnum(c) == 0 && c != '+' && c != '-' && c != '.') {
            return std::nullopt;
        }
    }
    return toLowerAscii(prefix);
}

bool isAllowedNetworkScheme(std::string_view scheme) noexcept {
    return scheme == "http" || scheme == "https" || scheme == "rtsp" || scheme == "rtsps" ||
           scheme == "mms" || scheme == "rtmp";
}

std::filesystem::path utf8ToPath(std::string_view utf8) {
    const std::u8string u8(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size());
    return std::filesystem::path(u8);
}

std::string pathToUtf8(const std::filesystem::path& path) {
    const std::u8string u8 = path.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

std::optional<double> parseStrictDouble(std::string_view text) noexcept {
    if (text.empty()) {
        return std::nullopt;
    }
    double val = 0.0;
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(begin, end, val);
    if (ec != std::errc{} || ptr != end || !std::isfinite(val) || val < 0.0) {
        return std::nullopt;
    }
    return val;
}

CliParseResult makeError(std::string message) {
    CliParseResult res;
    res.ok = false;
    res.error = std::move(message);
    return res;
}

} // namespace

std::optional<double> CliParser::parseStartTimeSeconds(std::string_view value) {
    if (value.empty() || hasUnsafeControlChars(value)) {
        return std::nullopt;
    }

    const std::size_t firstColon = value.find(':');
    if (firstColon == std::string_view::npos) {
        return parseStrictDouble(value);
    }

    const std::size_t secondColon = value.find(':', firstColon + 1);
    if (secondColon == std::string_view::npos) {
        // MM:SS[.sss]
        const auto minsStr = value.substr(0, firstColon);
        const auto secsStr = value.substr(firstColon + 1);
        long long mins = 0;
        const auto [mPtr, mEc] =
            std::from_chars(minsStr.data(), minsStr.data() + minsStr.size(), mins);
        if (mEc != std::errc{} || mPtr != minsStr.data() + minsStr.size() || mins < 0) {
            return std::nullopt;
        }
        const auto secs = parseStrictDouble(secsStr);
        if (!secs.has_value() || *secs >= 60.0) {
            return std::nullopt;
        }
        return static_cast<double>(mins) * 60.0 + *secs;
    }

    // HH:MM:SS[.sss]
    if (value.find(':', secondColon + 1) != std::string_view::npos) {
        return std::nullopt;
    }
    const auto hrsStr = value.substr(0, firstColon);
    const auto minsStr = value.substr(firstColon + 1, secondColon - firstColon - 1);
    const auto secsStr = value.substr(secondColon + 1);

    long long hrs = 0;
    long long mins = 0;
    const auto [hPtr, hEc] = std::from_chars(hrsStr.data(), hrsStr.data() + hrsStr.size(), hrs);
    const auto [mPtr, mEc] = std::from_chars(minsStr.data(), minsStr.data() + minsStr.size(), mins);
    if (hEc != std::errc{} || hPtr != hrsStr.data() + hrsStr.size() || hrs < 0 ||
        mEc != std::errc{} || mPtr != minsStr.data() + minsStr.size() || mins < 0 || mins >= 60) {
        return std::nullopt;
    }
    const auto secs = parseStrictDouble(secsStr);
    if (!secs.has_value() || *secs >= 60.0) {
        return std::nullopt;
    }
    return static_cast<double>(hrs) * 3600.0 + static_cast<double>(mins) * 60.0 + *secs;
}

std::string CliParser::helpText() {
    std::ostringstream out;
    out << aurora::domain::BuildInfo::appName() << " " << aurora::domain::BuildInfo::version()
        << "\n"
        << "Usage: aurora_desktop [OPTIONS] [--] [MEDIA...]\n\n"
        << "Options:\n"
        << "  -h, --help          Show this help text and exit\n"
        << "  -v, --version       Show version information and exit\n"
        << "  --enqueue           Append media targets to the playback queue\n"
        << "  --fullscreen        Start in fullscreen mode\n"
        << "  --paused            Load initial media paused\n"
        << "  --start=<time>      Seek to start time (seconds, MM:SS, or HH:MM:SS)\n"
        << "  --new-instance      Launch a separate instance instead of forwarding\n"
        << "  --e2e-smoke         Run headless UI smoke verification and exit\n"
        << "  --gallery           Open the developer component gallery\n"
        << "  --                  Treat all following arguments as media paths/URLs\n";
    return out.str();
}

std::string CliParser::versionText() {
    return std::string(aurora::domain::BuildInfo::appName()) + " " +
           std::string(aurora::domain::BuildInfo::version()) + "\n";
}

CliParseResult CliParser::parse(const std::vector<std::string>& args,
                                const std::filesystem::path& cwd) {
    CliParseResult result;
    bool endOfOptions = false;

    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg.empty()) {
            return makeError("Empty command-line argument is not allowed.");
        }
        if (arg.size() > kMaxArgLength) {
            return makeError("Command-line argument exceeds maximum allowed length.");
        }
        if (hasUnsafeControlChars(arg)) {
            return makeError("Command-line argument contains invalid control characters.");
        }

        if (!endOfOptions && arg == "--") {
            endOfOptions = true;
            continue;
        }

        if (!endOfOptions && arg.size() > 1 && arg[0] == '-') {
            if (arg == "-h" || arg == "--help") {
                result.action = CliAction::ShowHelp;
                result.output = helpText();
                return result;
            }
            if (arg == "-v" || arg == "--version") {
                result.action = CliAction::ShowVersion;
                result.output = versionText();
                return result;
            }
            if (arg == "--enqueue") {
                result.options.enqueue = true;
                continue;
            }
            if (arg == "--fullscreen") {
                result.options.fullscreen = true;
                continue;
            }
            if (arg == "--paused") {
                result.options.paused = true;
                continue;
            }
            if (arg == "--new-instance") {
                result.options.newInstance = true;
                continue;
            }
            if (arg == "--e2e-smoke") {
                result.options.e2eSmoke = true;
                continue;
            }
            if (arg == "--gallery") {
                result.options.openGallery = true;
                continue;
            }
            if (arg.rfind("--start=", 0) == 0) {
                const auto parsed = parseStartTimeSeconds(std::string_view(arg).substr(8));
                if (!parsed.has_value()) {
                    return makeError("Invalid --start time value.");
                }
                result.options.startSeconds = *parsed;
                continue;
            }
            if (arg == "--start") {
                if (i + 1 >= args.size()) {
                    return makeError("--start requires a time value.");
                }
                ++i;
                const auto parsed = parseStartTimeSeconds(args[i]);
                if (!parsed.has_value()) {
                    return makeError("Invalid --start time value.");
                }
                result.options.startSeconds = *parsed;
                continue;
            }
            return makeError("Unknown option: " + arg);
        }

        if (result.options.targets.size() >= kMaxTargetCount) {
            return makeError("Too many media targets specified.");
        }

        CliTarget target;
        target.original = arg;

        if (const auto scheme = extractScheme(arg); scheme.has_value()) {
            if (*scheme == "file") {
                std::string localPart = arg.substr(5);
                if (localPart.rfind("//", 0) == 0) {
                    localPart = localPart.substr(2);
                }
#ifdef _WIN32
                if (localPart.size() >= 3 && localPart[0] == '/' &&
                    isWindowsDrivePath(std::string_view(localPart).substr(1))) {
                    localPart.erase(localPart.begin());
                }
#endif
                if (localPart.empty()) {
                    return makeError("Empty file:// URI.");
                }
                std::filesystem::path resolved = utf8ToPath(localPart);
                if (resolved.is_relative()) {
                    resolved = cwd / resolved;
                }
                resolved = resolved.lexically_normal();
                target.resolved = pathToUtf8(resolved);
                std::error_code ec;
                target.kind = std::filesystem::is_directory(resolved, ec)
                                  ? CliTargetKind::LocalDirectory
                                  : CliTargetKind::LocalFile;
            } else if (isAllowedNetworkScheme(*scheme)) {
                if (arg.find("://") == std::string::npos) {
                    return makeError("Malformed network URL: missing authority separator.");
                }
                target.resolved = arg;
                target.kind = CliTargetKind::NetworkUrl;
                target.requiresNetworkConfirmation = true;
            } else {
                return makeError("Unsupported URI scheme: " + *scheme);
            }
        } else {
            std::filesystem::path resolved = utf8ToPath(arg);
            if (resolved.is_relative()) {
                resolved = cwd / resolved;
            }
            resolved = resolved.lexically_normal();
            target.resolved = pathToUtf8(resolved);
            std::error_code ec;
            target.kind = std::filesystem::is_directory(resolved, ec)
                              ? CliTargetKind::LocalDirectory
                              : CliTargetKind::LocalFile;
        }

        result.options.targets.push_back(std::move(target));
    }

    return result;
}

} // namespace aurora::app
