#include "aurora/domain/settings/Settings.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

namespace aurora::domain::settings {

namespace {

struct JsonVal;
using JsonObj = std::map<std::string, JsonVal, std::less<>>;
using JsonArr = std::vector<JsonVal>;

struct JsonVal {
    using Storage =
        std::variant<std::nullptr_t, bool, std::int64_t, double, std::string, JsonArr, JsonObj>;
    Storage data{nullptr};
};

class MiniJsonParser {
  public:
    explicit MiniJsonParser(std::string_view input) noexcept : input_(input) {}

    std::optional<JsonVal> parse() noexcept {
        try {
            if (input_.size() > 1024U * 1024U) {
                return std::nullopt;
            }
            skipWs();
            auto val = parseValue(0);
            if (!val.has_value()) {
                return std::nullopt;
            }
            skipWs();
            if (pos_ != input_.size()) {
                return std::nullopt;
            }
            return val;
        } catch (...) {
            return std::nullopt;
        }
    }

  private:
    void skipWs() noexcept {
        while (pos_ < input_.size()) {
            const char c = input_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    std::optional<JsonVal> parseValue(std::size_t depth) {
        if (depth > 16U) {
            return std::nullopt;
        }
        skipWs();
        if (pos_ >= input_.size()) {
            return std::nullopt;
        }
        const char c = input_[pos_];
        if (c == '{') {
            return parseObject(depth + 1);
        }
        if (c == '[') {
            return parseArray(depth + 1);
        }
        if (c == '"') {
            auto s = parseString();
            if (!s.has_value()) {
                return std::nullopt;
            }
            return JsonVal{std::move(*s)};
        }
        if (c == 't' && input_.substr(pos_).starts_with("true")) {
            pos_ += 4;
            return JsonVal{true};
        }
        if (c == 'f' && input_.substr(pos_).starts_with("false")) {
            pos_ += 5;
            return JsonVal{false};
        }
        if (c == 'n' && input_.substr(pos_).starts_with("null")) {
            pos_ += 4;
            return JsonVal{nullptr};
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return parseNumber();
        }
        return std::nullopt;
    }

    std::optional<std::string> parseString() {
        if (pos_ >= input_.size() || input_[pos_] != '"') {
            return std::nullopt;
        }
        ++pos_;
        std::string out;
        while (pos_ < input_.size()) {
            const auto ch = static_cast<unsigned char>(input_[pos_++]);
            if (ch == '"') {
                return out;
            }
            if (ch == '\0' || ch < 0x20U) {
                return std::nullopt;
            }
            if (ch == '\\') {
                if (pos_ >= input_.size()) {
                    return std::nullopt;
                }
                const char esc = input_[pos_++];
                switch (esc) {
                case '"':
                    out.push_back('"');
                    break;
                case '\\':
                    out.push_back('\\');
                    break;
                case '/':
                    out.push_back('/');
                    break;
                case 'b':
                    out.push_back('\b');
                    break;
                case 'f':
                    out.push_back('\f');
                    break;
                case 'n':
                    out.push_back('\n');
                    break;
                case 'r':
                    out.push_back('\r');
                    break;
                case 't':
                    out.push_back('\t');
                    break;
                default:
                    return std::nullopt;
                }
            } else {
                out.push_back(static_cast<char>(ch));
            }
        }
        return std::nullopt;
    }

    std::optional<JsonVal> parseNumber() {
        const std::size_t start = pos_;
        if (input_[pos_] == '-') {
            ++pos_;
        }
        if (pos_ >= input_.size() || !std::isdigit(static_cast<unsigned char>(input_[pos_]))) {
            return std::nullopt;
        }
        while (pos_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[pos_]))) {
            ++pos_;
        }
        bool isFloat = false;
        if (pos_ < input_.size() && input_[pos_] == '.') {
            isFloat = true;
            ++pos_;
            if (pos_ >= input_.size() || !std::isdigit(static_cast<unsigned char>(input_[pos_]))) {
                return std::nullopt;
            }
            while (pos_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[pos_]))) {
                ++pos_;
            }
        }
        const auto token = input_.substr(start, pos_ - start);
        if (!isFloat) {
            std::int64_t val = 0;
            const auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), val);
            if (ec == std::errc{} && ptr == token.data() + token.size()) {
                return JsonVal{val};
            }
        }
        const std::string tokenStr(token);
        errno = 0;
        char* endPtr = nullptr;
        const double dval = std::strtod(tokenStr.c_str(), &endPtr);
        if (errno == ERANGE || endPtr != tokenStr.c_str() + tokenStr.size() ||
            !std::isfinite(dval)) {
            return std::nullopt;
        }
        return JsonVal{dval};
    }

    std::optional<JsonVal> parseArray(std::size_t depth) {
        ++pos_;
        std::optional<JsonVal> out(std::in_place, JsonVal{JsonArr{}});
        auto& arr = std::get<JsonArr>(out->data);
        skipWs();
        if (pos_ < input_.size() && input_[pos_] == ']') {
            ++pos_;
            return out;
        }
        while (true) {
            auto elem = parseValue(depth);
            if (!elem.has_value()) {
                return std::nullopt;
            }
            arr.push_back(std::move(*elem));
            skipWs();
            if (pos_ >= input_.size()) {
                return std::nullopt;
            }
            if (input_[pos_] == ']') {
                ++pos_;
                return out;
            }
            if (input_[pos_] != ',') {
                return std::nullopt;
            }
            ++pos_;
        }
    }

    std::optional<JsonVal> parseObject(std::size_t depth) {
        ++pos_;
        std::optional<JsonVal> out(std::in_place, JsonVal{JsonObj{}});
        auto& obj = std::get<JsonObj>(out->data);
        skipWs();
        if (pos_ < input_.size() && input_[pos_] == '}') {
            ++pos_;
            return out;
        }
        while (true) {
            skipWs();
            auto key = parseString();
            if (!key.has_value()) {
                return std::nullopt;
            }
            skipWs();
            if (pos_ >= input_.size() || input_[pos_] != ':') {
                return std::nullopt;
            }
            ++pos_;
            auto val = parseValue(depth);
            if (!val.has_value()) {
                return std::nullopt;
            }
            obj.insert_or_assign(std::move(*key), std::move(*val));
            skipWs();
            if (pos_ >= input_.size()) {
                return std::nullopt;
            }
            if (input_[pos_] == '}') {
                ++pos_;
                return out;
            }
            if (input_[pos_] != ',') {
                return std::nullopt;
            }
            ++pos_;
        }
    }

    std::string_view input_;
    std::size_t pos_{0};
};

const JsonVal* findKey(const JsonObj& obj, std::string_view key) {
    const auto it = obj.find(key);
    return it == obj.end() ? nullptr : &it->second;
}

std::optional<double> asFiniteDouble(const JsonVal* val) noexcept {
    if (!val) {
        return std::nullopt;
    }
    if (const auto* d = std::get_if<double>(&val->data)) {
        return std::isfinite(*d) ? std::optional(*d) : std::nullopt;
    }
    if (const auto* i = std::get_if<std::int64_t>(&val->data)) {
        return static_cast<double>(*i);
    }
    return std::nullopt;
}

void validateAndAssignDouble(const JsonObj& obj, std::string_view key, std::string_view fullPath,
                             double minVal, double maxVal, double& target,
                             std::vector<std::string>& fallbackFields) {
    const auto* val = findKey(obj, key);
    if (!val) {
        fallbackFields.emplace_back(fullPath);
        return;
    }
    const auto num = asFiniteDouble(val);
    if (!num.has_value()) {
        fallbackFields.emplace_back(fullPath);
        return;
    }
    if (*num < minVal || *num > maxVal) {
        target = std::clamp(*num, minVal, maxVal);
        fallbackFields.emplace_back(fullPath);
        return;
    }
    target = *num;
}

void validateAndAssignInt(const JsonObj& obj, std::string_view key, std::string_view fullPath,
                          std::int64_t minVal, std::int64_t maxVal, std::int64_t& target,
                          std::vector<std::string>& fallbackFields) {
    const auto* val = findKey(obj, key);
    const auto* num = val ? std::get_if<std::int64_t>(&val->data) : nullptr;
    if (!num) {
        fallbackFields.emplace_back(fullPath);
        return;
    }
    if (*num < minVal || *num > maxVal) {
        target = std::clamp(*num, minVal, maxVal);
        fallbackFields.emplace_back(fullPath);
        return;
    }
    target = *num;
}

void validateAndAssignBool(const JsonObj& obj, std::string_view key, std::string_view fullPath,
                           bool& target, std::vector<std::string>& fallbackFields) {
    const auto* val = findKey(obj, key);
    const auto* b = val ? std::get_if<bool>(&val->data) : nullptr;
    if (!b) {
        fallbackFields.emplace_back(fullPath);
        return;
    }
    target = *b;
}

std::string jsonValToFlatString(const JsonVal& v) {
    if (const auto* s = std::get_if<std::string>(&v.data)) {
        return *s;
    }
    if (const auto* i = std::get_if<std::int64_t>(&v.data)) {
        return std::to_string(*i);
    }
    if (const auto* d = std::get_if<double>(&v.data)) {
        return std::to_string(*d);
    }
    if (const auto* b = std::get_if<bool>(&v.data)) {
        return *b ? "true" : "false";
    }
    return {};
}

} // namespace

SettingsLoadResult Settings::fromJson(std::string_view json,
                                      const MigrationHook& migrationHook) noexcept {
    SettingsLoadResult res;
    try {
        MiniJsonParser parser(json);
        const auto rootOpt = parser.parse();
        if (!rootOpt.has_value()) {
            res.jsonMalformed = true;
            res.fallbackFields.emplace_back("<root>");
            return res;
        }
        const auto* root = std::get_if<JsonObj>(&rootOpt->data);
        if (!root) {
            res.jsonMalformed = true;
            res.fallbackFields.emplace_back("<root>");
            return res;
        }

        std::uint32_t parsedVersion = kCurrentSchemaVersion;
        if (const auto* verVal = findKey(*root, "schemaVersion")) {
            if (const auto* verInt = std::get_if<std::int64_t>(&verVal->data);
                verInt && *verInt >= 0) {
                parsedVersion = static_cast<std::uint32_t>(*verInt);
            } else {
                res.fallbackFields.emplace_back("schemaVersion");
            }
        } else {
            res.fallbackFields.emplace_back("schemaVersion");
        }

        if (parsedVersion < kCurrentSchemaVersion && migrationHook) {
            std::map<std::string, std::string, std::less<>> flat;
            for (const auto& [k, v] : *root) {
                flat.emplace(k, jsonValToFlatString(v));
            }
            if (migrationHook(parsedVersion, flat, res.settings, res.fallbackFields)) {
                res.settings.schemaVersion = kCurrentSchemaVersion;
                res.migratedFromOldVersion = true;
                return res;
            }
        }

        if (parsedVersion > kCurrentSchemaVersion) {
            res.fallbackFields.emplace_back("schemaVersion");
            return res;
        }

        for (const auto& [k, _] : *root) {
            if (k != "schemaVersion" && k != "playback" && k != "ui" && k != "privacy" &&
                k != "library") {
                res.unknownFields.push_back(k);
            }
        }

        // Playback
        if (const auto* pbVal = findKey(*root, "playback");
            pbVal && std::holds_alternative<JsonObj>(pbVal->data)) {
            const auto& pb = std::get<JsonObj>(pbVal->data);
            for (const auto& [k, _] : pb) {
                if (k != "defaultVolume" && k != "defaultSpeed" && k != "resumeThresholdMs" &&
                    k != "skipForwardSeconds" && k != "skipBackwardSeconds" && k != "exactSeek") {
                    res.unknownFields.push_back("playback." + k);
                }
            }
            validateAndAssignDouble(pb, "defaultVolume", "playback.defaultVolume",
                                    PlaybackSettings::kMinVolume, PlaybackSettings::kMaxVolume,
                                    res.settings.playback.defaultVolume, res.fallbackFields);
            validateAndAssignDouble(pb, "defaultSpeed", "playback.defaultSpeed",
                                    PlaybackSettings::kMinSpeed, PlaybackSettings::kMaxSpeed,
                                    res.settings.playback.defaultSpeed, res.fallbackFields);
            validateAndAssignInt(pb, "resumeThresholdMs", "playback.resumeThresholdMs",
                                 PlaybackSettings::kMinResumeThresholdMs,
                                 PlaybackSettings::kMaxResumeThresholdMs,
                                 res.settings.playback.resumeThresholdMs, res.fallbackFields);
            if (findKey(pb, "skipForwardSeconds")) {
                validateAndAssignInt(pb, "skipForwardSeconds", "playback.skipForwardSeconds",
                                     PlaybackSettings::kMinSkipSeconds,
                                     PlaybackSettings::kMaxSkipSeconds,
                                     res.settings.playback.skipForwardSeconds, res.fallbackFields);
            }
            if (findKey(pb, "skipBackwardSeconds")) {
                validateAndAssignInt(pb, "skipBackwardSeconds", "playback.skipBackwardSeconds",
                                     PlaybackSettings::kMinSkipSeconds,
                                     PlaybackSettings::kMaxSkipSeconds,
                                     res.settings.playback.skipBackwardSeconds, res.fallbackFields);
            }
            if (findKey(pb, "exactSeek")) {
                validateAndAssignBool(pb, "exactSeek", "playback.exactSeek",
                                      res.settings.playback.exactSeek, res.fallbackFields);
            }
        } else {
            res.fallbackFields.emplace_back("playback");
        }

        // UI
        if (const auto* uiVal = findKey(*root, "ui");
            uiVal && std::holds_alternative<JsonObj>(uiVal->data)) {
            const auto& ui = std::get<JsonObj>(uiVal->data);
            for (const auto& [k, _] : ui) {
                if (k != "theme" && k != "language" && k != "reducedMotion") {
                    res.unknownFields.push_back("ui." + k);
                }
            }
            if (const auto* themeVal = findKey(ui, "theme")) {
                if (const auto* s = std::get_if<std::string>(&themeVal->data)) {
                    if (*s == "system") {
                        res.settings.ui.theme = ThemeMode::System;
                    } else if (*s == "light") {
                        res.settings.ui.theme = ThemeMode::Light;
                    } else if (*s == "dark") {
                        res.settings.ui.theme = ThemeMode::Dark;
                    } else if (*s == "highContrast" || *s == "high-contrast") {
                        res.settings.ui.theme = ThemeMode::HighContrast;
                    } else {
                        res.fallbackFields.emplace_back("ui.theme");
                    }
                } else {
                    res.fallbackFields.emplace_back("ui.theme");
                }
            } else {
                res.fallbackFields.emplace_back("ui.theme");
            }

            if (const auto* langVal = findKey(ui, "language")) {
                if (const auto* s = std::get_if<std::string>(&langVal->data);
                    s && !s->empty() && s->size() <= 32U) {
                    res.settings.ui.language = *s;
                } else {
                    res.fallbackFields.emplace_back("ui.language");
                }
            } else {
                res.fallbackFields.emplace_back("ui.language");
            }

            validateAndAssignBool(ui, "reducedMotion", "ui.reducedMotion",
                                  res.settings.ui.reducedMotion, res.fallbackFields);
        } else {
            res.fallbackFields.emplace_back("ui");
        }

        // Privacy
        if (const auto* privVal = findKey(*root, "privacy");
            privVal && std::holds_alternative<JsonObj>(privVal->data)) {
            const auto& priv = std::get<JsonObj>(privVal->data);
            for (const auto& [k, _] : priv) {
                if (k != "recordHistory" && k != "requireNetworkConfirmation") {
                    res.unknownFields.push_back("privacy." + k);
                }
            }
            validateAndAssignBool(priv, "recordHistory", "privacy.recordHistory",
                                  res.settings.privacy.recordHistory, res.fallbackFields);
            validateAndAssignBool(
                priv, "requireNetworkConfirmation", "privacy.requireNetworkConfirmation",
                res.settings.privacy.requireNetworkConfirmation, res.fallbackFields);
        } else {
            res.fallbackFields.emplace_back("privacy");
        }

        // Library
        if (const auto* libVal = findKey(*root, "library");
            libVal && std::holds_alternative<JsonObj>(libVal->data)) {
            const auto& lib = std::get<JsonObj>(libVal->data);
            for (const auto& [k, _] : lib) {
                if (k != "enabled") {
                    res.unknownFields.push_back("library." + k);
                }
            }
            validateAndAssignBool(lib, "enabled", "library.enabled", res.settings.library.enabled,
                                  res.fallbackFields);
        } else {
            res.fallbackFields.emplace_back("library");
        }
    } catch (...) {
        res.settings = defaults();
        res.jsonMalformed = true;
        res.fallbackFields.emplace_back("<exception>");
    }
    return res;
}

std::string Settings::toJson(const Data& data) {
    std::ostringstream oss;
    oss << "{\n"
        << "  \"schemaVersion\": " << data.schemaVersion << ",\n"
        << "  \"playback\": {\n"
        << "    \"defaultVolume\": " << data.playback.defaultVolume << ",\n"
        << "    \"defaultSpeed\": " << data.playback.defaultSpeed << ",\n"
        << "    \"resumeThresholdMs\": " << data.playback.resumeThresholdMs << ",\n"
        << "    \"skipForwardSeconds\": " << data.playback.skipForwardSeconds << ",\n"
        << "    \"skipBackwardSeconds\": " << data.playback.skipBackwardSeconds << ",\n"
        << "    \"exactSeek\": " << (data.playback.exactSeek ? "true" : "false") << "\n"
        << "  },\n"
        << "  \"ui\": {\n"
        << "    \"theme\": \"" << toString(data.ui.theme) << "\",\n"
        << "    \"language\": \"" << data.ui.language << "\",\n"
        << "    \"reducedMotion\": " << (data.ui.reducedMotion ? "true" : "false") << "\n"
        << "  },\n"
        << "  \"privacy\": {\n"
        << "    \"recordHistory\": " << (data.privacy.recordHistory ? "true" : "false") << ",\n"
        << "    \"requireNetworkConfirmation\": "
        << (data.privacy.requireNetworkConfirmation ? "true" : "false") << "\n"
        << "  },\n"
        << "  \"library\": {\n"
        << "    \"enabled\": " << (data.library.enabled ? "true" : "false") << "\n"
        << "  }\n"
        << "}\n";
    return oss.str();
}

} // namespace aurora::domain::settings
