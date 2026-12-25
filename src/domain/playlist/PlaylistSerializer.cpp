#include "aurora/domain/playlist/PlaylistSerializer.hpp"

#include <cctype>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

namespace aurora::domain::playlist {

namespace {

void appendEscapedJsonString(std::string& out, std::string_view sv) {
    out.push_back('"');
    for (const char rawCh : sv) {
        const auto ch = static_cast<unsigned char>(rawCh);
        switch (ch) {
        case '"':
            out.append("\\\"");
            break;
        case '\\':
            out.append("\\\\");
            break;
        case '\b':
            out.append("\\b");
            break;
        case '\f':
            out.append("\\f");
            break;
        case '\n':
            out.append("\\n");
            break;
        case '\r':
            out.append("\\r");
            break;
        case '\t':
            out.append("\\t");
            break;
        default:
            if (ch < 0x20U) {
                char buf[7];
                std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(ch));
                out.append(buf);
            } else {
                out.push_back(static_cast<char>(ch));
            }
            break;
        }
    }
    out.push_back('"');
}

[[nodiscard]] std::string_view locatorKindToString(media::LocatorKind kind) noexcept {
    switch (kind) {
    case media::LocatorKind::LocalPath:
        return "local_path";
    case media::LocatorKind::ContentUri:
        return "content_uri";
    case media::LocatorKind::NetworkUrl:
        return "network_url";
    }
    return "local_path";
}

struct JsonValue;
using JsonObject = std::map<std::string, JsonValue>;
using JsonArray = std::vector<JsonValue>;

struct JsonValue {
    using Storage = std::variant<std::nullptr_t, bool, std::int64_t, double, std::string, JsonArray,
                                 JsonObject>;
    Storage data{nullptr};
};

class JsonParser {
  public:
    explicit JsonParser(std::string_view input) : input_(input) {}

    errors::Result<JsonValue> parseRoot() {
        if (input_.size() > PlaylistLimits::kMaxJsonBytes) {
            return err("playlist JSON exceeds maximum allowed byte size");
        }
        skipWs();
        auto val = parseValue(0);
        if (val.isErr()) {
            return val;
        }
        skipWs();
        if (pos_ != input_.size()) {
            return err("unexpected trailing characters in JSON");
        }
        return val;
    }

  private:
    static errors::Result<JsonValue> err(std::string detail) {
        return errors::Result<JsonValue>::err(
            errors::makeError(errors::ErrorCode::PersistenceCorruptData,
                              "error.playlist.malformed_json", std::move(detail)));
    }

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

    errors::Result<JsonValue> parseValue(std::size_t depth) {
        if (depth > PlaylistLimits::kMaxJsonDepth) {
            return err("JSON nesting depth exceeds limit");
        }
        skipWs();
        if (pos_ >= input_.size()) {
            return err("unexpected end of JSON");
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
            if (s.isErr()) {
                return errors::Result<JsonValue>::err(s.error());
            }
            return errors::Result<JsonValue>::ok(JsonValue{std::move(s.value())});
        }
        if (c == 't' && input_.substr(pos_).starts_with("true")) {
            pos_ += 4;
            return errors::Result<JsonValue>::ok(JsonValue{true});
        }
        if (c == 'f' && input_.substr(pos_).starts_with("false")) {
            pos_ += 5;
            return errors::Result<JsonValue>::ok(JsonValue{false});
        }
        if (c == 'n' && input_.substr(pos_).starts_with("null")) {
            pos_ += 4;
            return errors::Result<JsonValue>::ok(JsonValue{nullptr});
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return parseNumber();
        }
        return err("unexpected token in JSON");
    }

    errors::Result<std::string> parseString() {
        if (pos_ >= input_.size() || input_[pos_] != '"') {
            return errors::Result<std::string>::err(err("expected '\"'").error());
        }
        ++pos_;
        std::string out;
        while (pos_ < input_.size()) {
            const unsigned char ch = static_cast<unsigned char>(input_[pos_++]);
            if (ch == '"') {
                return errors::Result<std::string>::ok(std::move(out));
            }
            if (ch == '\0' || ch < 0x20U) {
                return errors::Result<std::string>::err(
                    err("unescaped control/NUL byte in string").error());
            }
            if (ch == '\\') {
                if (pos_ >= input_.size()) {
                    return errors::Result<std::string>::err(err("unterminated escape").error());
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
                case 'u': {
                    if (pos_ + 4 > input_.size()) {
                        return errors::Result<std::string>::err(
                            err("incomplete \\u escape").error());
                    }
                    std::uint32_t cp = 0;
                    const auto hex = input_.substr(pos_, 4);
                    const auto [ptr, ec] = std::from_chars(hex.data(), hex.data() + 4, cp, 16);
                    if (ec != std::errc{} || ptr != hex.data() + 4) {
                        return errors::Result<std::string>::err(
                            err("invalid \\u hex escape").error());
                    }
                    pos_ += 4;
                    if (cp == 0) {
                        return errors::Result<std::string>::err(
                            err("embedded \\u0000 NUL forbidden").error());
                    }
                    if (cp < 0x80U) {
                        out.push_back(static_cast<char>(cp));
                    } else if (cp < 0x800U) {
                        out.push_back(static_cast<char>(0xC0U | (cp >> 6U)));
                        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
                    } else {
                        out.push_back(static_cast<char>(0xE0U | (cp >> 12U)));
                        out.push_back(static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU)));
                        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
                    }
                    break;
                }
                default:
                    return errors::Result<std::string>::err(err("invalid escape sequence").error());
                }
            } else {
                out.push_back(static_cast<char>(ch));
            }
            if (out.size() > PlaylistLimits::kMaxLocatorLength * 2) {
                return errors::Result<std::string>::err(
                    err("JSON string exceeds maximum length").error());
            }
        }
        return errors::Result<std::string>::err(err("unterminated JSON string").error());
    }

    errors::Result<JsonValue> parseNumber() {
        const std::size_t start = pos_;
        if (input_[pos_] == '-') {
            ++pos_;
        }
        if (pos_ >= input_.size() || !std::isdigit(static_cast<unsigned char>(input_[pos_]))) {
            return err("invalid number");
        }
        while (pos_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[pos_]))) {
            ++pos_;
        }
        bool isFloat = false;
        if (pos_ < input_.size() && input_[pos_] == '.') {
            isFloat = true;
            ++pos_;
            if (pos_ >= input_.size() || !std::isdigit(static_cast<unsigned char>(input_[pos_]))) {
                return err("invalid fractional number");
            }
            while (pos_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[pos_]))) {
                ++pos_;
            }
        }
        if (pos_ < input_.size() && (input_[pos_] == 'e' || input_[pos_] == 'E')) {
            isFloat = true;
            ++pos_;
            if (pos_ < input_.size() && (input_[pos_] == '+' || input_[pos_] == '-')) {
                ++pos_;
            }
            if (pos_ >= input_.size() || !std::isdigit(static_cast<unsigned char>(input_[pos_]))) {
                return err("invalid exponent in number");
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
                return errors::Result<JsonValue>::ok(JsonValue{val});
            }
        }
        const std::string tokenStr(token);
        errno = 0;
        char* endPtr = nullptr;
        const double dval = std::strtod(tokenStr.c_str(), &endPtr);
        if (errno == ERANGE || endPtr != tokenStr.c_str() + tokenStr.size() ||
            !std::isfinite(dval)) {
            return err("number out of range");
        }
        return errors::Result<JsonValue>::ok(JsonValue{dval});
    }

    errors::Result<JsonValue> parseArray(std::size_t depth) {
        ++pos_; // '['
        JsonArray arr;
        skipWs();
        if (pos_ < input_.size() && input_[pos_] == ']') {
            ++pos_;
            return errors::Result<JsonValue>::ok(JsonValue{std::move(arr)});
        }
        while (true) {
            if (arr.size() > PlaylistLimits::kMaxEntries) {
                return err("JSON array exceeds maximum entry limit");
            }
            auto elem = parseValue(depth);
            if (elem.isErr()) {
                return elem;
            }
            arr.push_back(std::move(elem.value()));
            skipWs();
            if (pos_ >= input_.size()) {
                return err("unterminated JSON array");
            }
            if (input_[pos_] == ']') {
                ++pos_;
                return errors::Result<JsonValue>::ok(JsonValue{std::move(arr)});
            }
            if (input_[pos_] != ',') {
                return err("expected ',' or ']' in array");
            }
            ++pos_;
        }
    }

    errors::Result<JsonValue> parseObject(std::size_t depth) {
        ++pos_; // '{'
        JsonObject obj;
        skipWs();
        if (pos_ < input_.size() && input_[pos_] == '}') {
            ++pos_;
            return errors::Result<JsonValue>::ok(JsonValue{std::move(obj)});
        }
        while (true) {
            skipWs();
            auto key = parseString();
            if (key.isErr()) {
                return errors::Result<JsonValue>::err(key.error());
            }
            skipWs();
            if (pos_ >= input_.size() || input_[pos_] != ':') {
                return err("expected ':' after object key");
            }
            ++pos_;
            auto val = parseValue(depth);
            if (val.isErr()) {
                return val;
            }
            obj.insert_or_assign(std::move(key.value()), std::move(val.value()));
            skipWs();
            if (pos_ >= input_.size()) {
                return err("unterminated JSON object");
            }
            if (input_[pos_] == '}') {
                ++pos_;
                return errors::Result<JsonValue>::ok(JsonValue{std::move(obj)});
            }
            if (input_[pos_] != ',') {
                return err("expected ',' or '}' in object");
            }
            ++pos_;
        }
    }

    std::string_view input_;
    std::size_t pos_{0};
};

const JsonValue* findKey(const JsonObject& obj, std::string_view key) {
    const auto it = obj.find(std::string(key));
    return it == obj.end() ? nullptr : &it->second;
}

} // namespace

errors::Result<std::string> serializePlaylistToJson(const Playlist& playlist) {
    auto validated = Playlist::create(playlist);
    if (validated.isErr()) {
        return errors::Result<std::string>::err(validated.error());
    }

    std::string out;
    out.reserve(512);
    out.append("{\n  \"schemaVersion\": ");
    out.append(std::to_string(Playlist::kCurrentSchemaVersion));
    out.append(",\n  \"id\": ");
    appendEscapedJsonString(out, playlist.id);
    out.append(",\n  \"name\": ");
    appendEscapedJsonString(out, playlist.name);
    out.append(",\n  \"createdAtEpochMs\": ");
    out.append(std::to_string(playlist.createdAtEpochMs));
    out.append(",\n  \"modifiedAtEpochMs\": ");
    out.append(std::to_string(playlist.modifiedAtEpochMs));
    out.append(",\n  \"entries\": [");

    for (std::size_t i = 0; i < playlist.entries.size(); ++i) {
        const auto& item = playlist.entries[i].item;
        if (i > 0) {
            out.push_back(',');
        }
        out.append("\n    {\n      \"id\": ");
        appendEscapedJsonString(out, item.id());
        out.append(",\n      \"locatorKind\": ");
        appendEscapedJsonString(out, locatorKindToString(item.locator().kind()));
        out.append(",\n      \"locator\": ");
        appendEscapedJsonString(out, item.locator().rawString());
        out.append(",\n      \"displayTitle\": ");
        appendEscapedJsonString(out, item.displayTitle());
        if (item.duration().has_value()) {
            out.append(",\n      \"durationMs\": ");
            out.append(std::to_string(item.duration()->count()));
        }
        out.append("\n    }");
    }

    if (!playlist.entries.empty()) {
        out.push_back('\n');
        out.append("  ");
    }
    out.append("]\n}\n");
    return errors::Result<std::string>::ok(std::move(out));
}

errors::Result<Playlist> deserializePlaylistFromJson(std::string_view json) {
    JsonParser parser(json);
    auto rootRes = parser.parseRoot();
    if (rootRes.isErr()) {
        return errors::Result<Playlist>::err(rootRes.error());
    }

    const auto* rootObj = std::get_if<JsonObject>(&rootRes.value().data);
    if (rootObj == nullptr) {
        return errors::Result<Playlist>::err(errors::makeError(
            errors::ErrorCode::PersistenceCorruptData, "error.playlist.invalid_root",
            "playlist root must be a JSON object"));
    }

    const auto* verVal = findKey(*rootObj, "schemaVersion");
    const auto* verInt = verVal ? std::get_if<std::int64_t>(&verVal->data) : nullptr;
    if (verInt == nullptr ||
        *verInt != static_cast<std::int64_t>(Playlist::kCurrentSchemaVersion)) {
        return errors::Result<Playlist>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid, "error.playlist.unsupported_schema",
            "unsupported or missing playlist schemaVersion"));
    }

    const auto* idVal = findKey(*rootObj, "id");
    const auto* idStr = idVal ? std::get_if<std::string>(&idVal->data) : nullptr;
    const auto* nameVal = findKey(*rootObj, "name");
    const auto* nameStr = nameVal ? std::get_if<std::string>(&nameVal->data) : nullptr;
    const auto* entriesVal = findKey(*rootObj, "entries");
    const auto* entriesArr = entriesVal ? std::get_if<JsonArray>(&entriesVal->data) : nullptr;

    if (!idStr || !nameStr || !entriesArr) {
        return errors::Result<Playlist>::err(errors::makeError(
            errors::ErrorCode::PersistenceCorruptData, "error.playlist.missing_fields",
            "playlist missing required id, name, or entries"));
    }

    Playlist playlist;
    playlist.id = *idStr;
    playlist.name = *nameStr;

    if (const auto* createdVal = findKey(*rootObj, "createdAtEpochMs")) {
        const auto* createdInt = std::get_if<std::int64_t>(&createdVal->data);
        if (!createdInt) {
            return errors::Result<Playlist>::err(errors::makeError(
                errors::ErrorCode::PersistenceCorruptData, "error.playlist.invalid_timestamp",
                "createdAtEpochMs must be an integer"));
        }
        playlist.createdAtEpochMs = *createdInt;
    }

    if (const auto* modVal = findKey(*rootObj, "modifiedAtEpochMs")) {
        const auto* modInt = std::get_if<std::int64_t>(&modVal->data);
        if (!modInt) {
            return errors::Result<Playlist>::err(errors::makeError(
                errors::ErrorCode::PersistenceCorruptData, "error.playlist.invalid_timestamp",
                "modifiedAtEpochMs must be an integer"));
        }
        playlist.modifiedAtEpochMs = *modInt;
    }

    if (entriesArr->size() > PlaylistLimits::kMaxEntries) {
        return errors::Result<Playlist>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid, "error.playlist.too_many_entries",
            "playlist entry count exceeds maximum limit"));
    }

    playlist.entries.reserve(entriesArr->size());
    for (const auto& elem : *entriesArr) {
        const auto* entryObj = std::get_if<JsonObject>(&elem.data);
        if (!entryObj) {
            return errors::Result<Playlist>::err(errors::makeError(
                errors::ErrorCode::PersistenceCorruptData, "error.playlist.invalid_entry",
                "playlist entry must be an object"));
        }

        const auto* eIdVal = findKey(*entryObj, "id");
        const auto* eId = eIdVal ? std::get_if<std::string>(&eIdVal->data) : nullptr;
        const auto* eKindVal = findKey(*entryObj, "locatorKind");
        const auto* eKind = eKindVal ? std::get_if<std::string>(&eKindVal->data) : nullptr;
        const auto* eLocVal = findKey(*entryObj, "locator");
        const auto* eLoc = eLocVal ? std::get_if<std::string>(&eLocVal->data) : nullptr;
        const auto* eTitleVal = findKey(*entryObj, "displayTitle");
        const auto* eTitle = eTitleVal ? std::get_if<std::string>(&eTitleVal->data) : nullptr;

        if (!eId || !eKind || !eLoc || !eTitle) {
            return errors::Result<Playlist>::err(errors::makeError(
                errors::ErrorCode::PersistenceCorruptData, "error.playlist.invalid_entry",
                "playlist entry missing required fields"));
        }

        std::optional<std::chrono::milliseconds> duration;
        if (const auto* durVal = findKey(*entryObj, "durationMs")) {
            const auto* durInt = std::get_if<std::int64_t>(&durVal->data);
            if (!durInt) {
                return errors::Result<Playlist>::err(errors::makeError(
                    errors::ErrorCode::PersistenceCorruptData, "error.playlist.invalid_duration",
                    "durationMs must be an integer"));
            }
            duration = std::chrono::milliseconds{*durInt};
        }

        errors::Result<media::MediaLocator> locRes = errors::Result<media::MediaLocator>::err(
            errors::makeError(errors::ErrorCode::ConfigurationInvalid,
                              "error.playlist.invalid_locator_kind", "unknown locatorKind"));

        if (*eKind == "local_path") {
            locRes = media::MediaLocator::fromLocalPath(*eLoc);
        } else if (*eKind == "content_uri") {
            locRes = media::MediaLocator::fromContentUri(*eLoc);
        } else if (*eKind == "network_url") {
            locRes = media::MediaLocator::fromNetworkUrl(*eLoc);
        }

        if (locRes.isErr()) {
            return errors::Result<Playlist>::err(locRes.error());
        }

        auto itemRes = media::MediaItem::create(*eId, std::move(locRes.value()), *eTitle, duration);
        if (itemRes.isErr()) {
            return errors::Result<Playlist>::err(itemRes.error());
        }

        playlist.entries.push_back(PlaylistEntry{.item = std::move(itemRes.value())});
    }

    return Playlist::create(std::move(playlist));
}

} // namespace aurora::domain::playlist
