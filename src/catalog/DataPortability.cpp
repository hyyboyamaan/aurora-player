#include "aurora/catalog/DataPortability.hpp"

#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/catalog/SqlitePlaylistStore.hpp"
#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <sstream>
#include <system_error>
#include <variant>
#include <vector>

namespace aurora::catalog {

using aurora::domain::errors::Error;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::Result;

namespace {

void appendEscapedJsonString(std::string& out, std::string_view s) {
    out.push_back('"');
    for (char rawCh : s) {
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
            if (ch < 0x20) {
                char buf[7];
                std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(ch));
                out.append(buf);
            } else {
                out.push_back(rawCh);
            }
            break;
        }
    }
    out.push_back('"');
}

bool isSafeRelativePath(std::string_view rel) noexcept {
    if (rel.find('\0') != std::string_view::npos) {
        return false;
    }
    for (char rawCh : rel) {
        if (static_cast<unsigned char>(rawCh) < 0x20) {
            return false;
        }
    }
    std::size_t pos = 0;
    while (pos <= rel.size()) {
        const auto slash = rel.find_first_of("/\\", pos);
        const auto seg =
            (slash == std::string_view::npos) ? rel.substr(pos) : rel.substr(pos, slash - pos);
        if (seg == "..") {
            return false;
        }
        if (slash == std::string_view::npos) {
            break;
        }
        pos = slash + 1;
    }
    return true;
}

struct JsonValue;
using JsonArray = std::vector<JsonValue>;
using JsonObject = std::map<std::string, JsonValue>;

struct JsonValue {
    std::variant<std::nullptr_t, bool, std::int64_t, std::string, JsonArray, JsonObject> data{
        nullptr};

    [[nodiscard]] bool isObject() const noexcept {
        return std::holds_alternative<JsonObject>(data);
    }
    [[nodiscard]] bool isArray() const noexcept {
        return std::holds_alternative<JsonArray>(data);
    }
    [[nodiscard]] bool isString() const noexcept {
        return std::holds_alternative<std::string>(data);
    }
    [[nodiscard]] bool isInt() const noexcept {
        return std::holds_alternative<std::int64_t>(data);
    }
    [[nodiscard]] bool isBool() const noexcept {
        return std::holds_alternative<bool>(data);
    }
};

class JsonParser {
  public:
    explicit JsonParser(std::string_view input) : s_(input) {}

    Result<JsonValue> parse() {
        skipWs();
        auto res = parseValue(0);
        if (res.isErr()) {
            return res;
        }
        skipWs();
        if (pos_ != s_.size()) {
            return Result<JsonValue>::err(
                Error{ErrorCode::PersistenceCorruptData, "Trailing characters in JSON"});
        }
        return res;
    }

  private:
    static constexpr int kMaxDepth = 16;

    void skipWs() noexcept {
        while (pos_ < s_.size()) {
            const char c = s_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    Result<JsonValue> parseValue(int depth) {
        if (depth > kMaxDepth) {
            return Result<JsonValue>::err(
                Error{ErrorCode::PersistenceCorruptData, "JSON nesting exceeds limit"});
        }
        skipWs();
        if (pos_ >= s_.size()) {
            return Result<JsonValue>::err(
                Error{ErrorCode::PersistenceCorruptData, "Unexpected end of JSON"});
        }
        const char c = s_[pos_];
        if (c == '{') {
            return parseObject(depth + 1);
        }
        if (c == '[') {
            return parseArray(depth + 1);
        }
        if (c == '"') {
            auto strRes = parseString();
            if (strRes.isErr()) {
                return Result<JsonValue>::err(strRes.error());
            }
            return Result<JsonValue>::ok(JsonValue{std::move(strRes.value())});
        }
        if (c == 't' && s_.substr(pos_, 4) == "true") {
            pos_ += 4;
            return Result<JsonValue>::ok(JsonValue{true});
        }
        if (c == 'f' && s_.substr(pos_, 5) == "false") {
            pos_ += 5;
            return Result<JsonValue>::ok(JsonValue{false});
        }
        if (c == 'n' && s_.substr(pos_, 4) == "null") {
            pos_ += 4;
            return Result<JsonValue>::ok(JsonValue{nullptr});
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            return parseInt();
        }
        return Result<JsonValue>::err(
            Error{ErrorCode::PersistenceCorruptData, "Invalid JSON value"});
    }

    Result<std::string> parseString() {
        if (pos_ >= s_.size() || s_[pos_] != '"') {
            return Result<std::string>::err(
                Error{ErrorCode::PersistenceCorruptData, "Expected JSON string"});
        }
        ++pos_;
        std::string out;
        while (pos_ < s_.size()) {
            const char c = s_[pos_++];
            if (c == '"') {
                return Result<std::string>::ok(std::move(out));
            }
            if (static_cast<unsigned char>(c) < 0x20) {
                return Result<std::string>::err(
                    Error{ErrorCode::PersistenceCorruptData, "Unescaped control char in string"});
            }
            if (c == '\\') {
                if (pos_ >= s_.size()) {
                    return Result<std::string>::err(
                        Error{ErrorCode::PersistenceCorruptData, "Unterminated escape"});
                }
                const char esc = s_[pos_++];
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
                    if (pos_ + 4 > s_.size()) {
                        return Result<std::string>::err(
                            Error{ErrorCode::PersistenceCorruptData, "Invalid \\u escape"});
                    }
                    unsigned int cp = 0;
                    const auto res =
                        std::from_chars(s_.data() + pos_, s_.data() + pos_ + 4, cp, 16);
                    if (res.ec != std::errc{} || res.ptr != s_.data() + pos_ + 4) {
                        return Result<std::string>::err(
                            Error{ErrorCode::PersistenceCorruptData, "Invalid hex in \\u escape"});
                    }
                    pos_ += 4;
                    if (cp < 0x80) {
                        out.push_back(static_cast<char>(cp));
                    } else if (cp < 0x800) {
                        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                    } else {
                        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                    }
                    break;
                }
                default:
                    return Result<std::string>::err(
                        Error{ErrorCode::PersistenceCorruptData, "Unknown JSON escape"});
                }
            } else {
                out.push_back(c);
            }
        }
        return Result<std::string>::err(
            Error{ErrorCode::PersistenceCorruptData, "Unterminated JSON string"});
    }

    Result<JsonValue> parseInt() {
        const std::size_t start = pos_;
        if (s_[pos_] == '-') {
            ++pos_;
        }
        while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
            ++pos_;
        }
        std::int64_t val = 0;
        const auto res = std::from_chars(s_.data() + start, s_.data() + pos_, val);
        if (res.ec != std::errc{} || res.ptr != s_.data() + pos_) {
            return Result<JsonValue>::err(
                Error{ErrorCode::PersistenceCorruptData, "Invalid JSON integer"});
        }
        return Result<JsonValue>::ok(JsonValue{val});
    }

    Result<JsonValue> parseArray(int depth) {
        ++pos_;
        JsonArray arr;
        skipWs();
        if (pos_ < s_.size() && s_[pos_] == ']') {
            ++pos_;
            return Result<JsonValue>::ok(JsonValue{std::move(arr)});
        }
        while (true) {
            auto v = parseValue(depth);
            if (v.isErr()) {
                return v;
            }
            arr.push_back(std::move(v.value()));
            skipWs();
            if (pos_ >= s_.size()) {
                return Result<JsonValue>::err(
                    Error{ErrorCode::PersistenceCorruptData, "Unterminated JSON array"});
            }
            if (s_[pos_] == ']') {
                ++pos_;
                return Result<JsonValue>::ok(JsonValue{std::move(arr)});
            }
            if (s_[pos_] != ',') {
                return Result<JsonValue>::err(
                    Error{ErrorCode::PersistenceCorruptData, "Expected ',' in JSON array"});
            }
            ++pos_;
        }
    }

    Result<JsonValue> parseObject(int depth) {
        ++pos_;
        JsonObject obj;
        skipWs();
        if (pos_ < s_.size() && s_[pos_] == '}') {
            ++pos_;
            return Result<JsonValue>::ok(JsonValue{std::move(obj)});
        }
        while (true) {
            skipWs();
            auto key = parseString();
            if (key.isErr()) {
                return Result<JsonValue>::err(key.error());
            }
            skipWs();
            if (pos_ >= s_.size() || s_[pos_] != ':') {
                return Result<JsonValue>::err(
                    Error{ErrorCode::PersistenceCorruptData, "Expected ':' in JSON object"});
            }
            ++pos_;
            auto val = parseValue(depth);
            if (val.isErr()) {
                return val;
            }
            obj.insert_or_assign(std::move(key.value()), std::move(val.value()));
            skipWs();
            if (pos_ >= s_.size()) {
                return Result<JsonValue>::err(
                    Error{ErrorCode::PersistenceCorruptData, "Unterminated JSON object"});
            }
            if (s_[pos_] == '}') {
                ++pos_;
                return Result<JsonValue>::ok(JsonValue{std::move(obj)});
            }
            if (s_[pos_] != ',') {
                return Result<JsonValue>::err(
                    Error{ErrorCode::PersistenceCorruptData, "Expected ',' in JSON object"});
            }
            ++pos_;
        }
    }

    std::string_view s_;
    std::size_t pos_{0};
};

struct ParsedPlaylistEntry {
    std::string locatorHash;
    std::string relativePath;
    std::string locatorValue;
};

struct ParsedPlaylist {
    std::string name;
    std::vector<ParsedPlaylistEntry> entries;
};

struct ParsedWatchItem {
    std::string locatorHash;
    std::int64_t positionMs{0};
    std::int64_t durationMs{0};
    std::int64_t playCount{0};
    bool completed{false};
    std::int64_t lastPlayedMs{0};
};

struct ParsedBookmark {
    std::string locatorHash;
    std::int64_t positionMs{0};
    std::string label;
    std::int64_t createdAtMs{0};
};

struct ParsedExportBundle {
    ImportPreview preview;
    std::vector<ParsedPlaylist> playlists;
    std::vector<ParsedWatchItem> watchHistory;
    std::vector<ParsedBookmark> bookmarks;
    std::map<std::string, std::string> settings;
};

Result<ParsedExportBundle> parseAndValidateBundle(std::string_view jsonPayload,
                                                  const ImportLimits& limits) {
    if (jsonPayload.size() > limits.maxPayloadBytes) {
        return Result<ParsedExportBundle>::err(
            Error{ErrorCode::PersistenceCorruptData, "Import payload exceeds maxPayloadBytes"});
    }
    JsonParser parser(jsonPayload);
    auto rootRes = parser.parse();
    if (rootRes.isErr()) {
        return Result<ParsedExportBundle>::err(rootRes.error());
    }
    if (!rootRes.value().isObject()) {
        return Result<ParsedExportBundle>::err(
            Error{ErrorCode::PersistenceCorruptData, "Import root must be JSON object"});
    }
    const auto& root = std::get<JsonObject>(rootRes.value().data);

    auto verIt = root.find("schema_version");
    if (verIt == root.end() || !verIt->second.isInt() ||
        std::get<std::int64_t>(verIt->second.data) !=
            DataPortabilityManager::kCurrentExportSchemaVersion) {
        return Result<ParsedExportBundle>::err(
            Error{ErrorCode::PersistenceCorruptData, "Unsupported export schema_version"});
    }

    ParsedExportBundle bundle;
    bundle.preview.schemaVersion = DataPortabilityManager::kCurrentExportSchemaVersion;

    if (auto it = root.find("playlists"); it != root.end()) {
        if (!it->second.isArray()) {
            return Result<ParsedExportBundle>::err(
                Error{ErrorCode::PersistenceCorruptData, "playlists must be array"});
        }
        const auto& arr = std::get<JsonArray>(it->second.data);
        if (arr.size() > limits.maxPlaylists) {
            return Result<ParsedExportBundle>::err(
                Error{ErrorCode::PersistenceCorruptData, "Playlist count exceeds limit"});
        }
        for (const auto& pVal : arr) {
            if (!pVal.isObject()) {
                return Result<ParsedExportBundle>::err(
                    Error{ErrorCode::PersistenceCorruptData, "Playlist item must be object"});
            }
            const auto& pObj = std::get<JsonObject>(pVal.data);
            auto nameIt = pObj.find("name");
            if (nameIt == pObj.end() || !nameIt->second.isString()) {
                return Result<ParsedExportBundle>::err(
                    Error{ErrorCode::PersistenceCorruptData, "Playlist missing name"});
            }
            ParsedPlaylist pl;
            pl.name = std::get<std::string>(nameIt->second.data);
            if (auto entIt = pObj.find("entries"); entIt != pObj.end()) {
                if (!entIt->second.isArray()) {
                    return Result<ParsedExportBundle>::err(
                        Error{ErrorCode::PersistenceCorruptData, "Playlist entries must be array"});
                }
                const auto& entArr = std::get<JsonArray>(entIt->second.data);
                if (entArr.size() > limits.maxEntriesPerPlaylist) {
                    return Result<ParsedExportBundle>::err(
                        Error{ErrorCode::PersistenceCorruptData, "Playlist entries exceed limit"});
                }
                for (const auto& eVal : entArr) {
                    if (!eVal.isObject()) {
                        return Result<ParsedExportBundle>::err(
                            Error{ErrorCode::PersistenceCorruptData, "Entry must be object"});
                    }
                    const auto& eObj = std::get<JsonObject>(eVal.data);
                    ParsedPlaylistEntry entry;
                    if (auto hi = eObj.find("locator_hash");
                        hi != eObj.end() && hi->second.isString()) {
                        entry.locatorHash = std::get<std::string>(hi->second.data);
                    }
                    if (auto ri = eObj.find("relative_path");
                        ri != eObj.end() && ri->second.isString()) {
                        entry.relativePath = std::get<std::string>(ri->second.data);
                    }
                    if (auto vi = eObj.find("locator_value");
                        vi != eObj.end() && vi->second.isString()) {
                        entry.locatorValue = std::get<std::string>(vi->second.data);
                    }
                    if (entry.locatorHash.empty() && entry.relativePath.empty() &&
                        entry.locatorValue.empty()) {
                        return Result<ParsedExportBundle>::err(Error{
                            ErrorCode::PersistenceCorruptData, "Playlist entry has no locator"});
                    }
                    if (!isSafeRelativePath(entry.relativePath)) {
                        return Result<ParsedExportBundle>::err(
                            Error{ErrorCode::PersistenceCorruptData,
                                  "Unsafe relative_path in playlist entry"});
                    }
                    pl.entries.push_back(std::move(entry));
                    ++bundle.preview.playlistEntryCount;
                }
            }
            bundle.playlists.push_back(std::move(pl));
        }
        bundle.preview.playlistCount = bundle.playlists.size();
    }

    if (auto it = root.find("watch_history"); it != root.end()) {
        if (!it->second.isArray()) {
            return Result<ParsedExportBundle>::err(
                Error{ErrorCode::PersistenceCorruptData, "watch_history must be array"});
        }
        const auto& arr = std::get<JsonArray>(it->second.data);
        if (arr.size() > limits.maxWatchHistory) {
            return Result<ParsedExportBundle>::err(
                Error{ErrorCode::PersistenceCorruptData, "watch_history exceeds limit"});
        }
        for (const auto& wVal : arr) {
            if (!wVal.isObject()) {
                return Result<ParsedExportBundle>::err(
                    Error{ErrorCode::PersistenceCorruptData, "watch_history item must be object"});
            }
            const auto& wObj = std::get<JsonObject>(wVal.data);
            ParsedWatchItem wi;
            if (auto hi = wObj.find("locator_hash"); hi != wObj.end() && hi->second.isString()) {
                wi.locatorHash = std::get<std::string>(hi->second.data);
            }
            if (wi.locatorHash.empty()) {
                return Result<ParsedExportBundle>::err(
                    Error{ErrorCode::PersistenceCorruptData, "watch_history missing locator_hash"});
            }
            if (auto pi = wObj.find("position_ms"); pi != wObj.end() && pi->second.isInt()) {
                wi.positionMs = std::get<std::int64_t>(pi->second.data);
            }
            if (auto di = wObj.find("duration_ms"); di != wObj.end() && di->second.isInt()) {
                wi.durationMs = std::get<std::int64_t>(di->second.data);
            }
            if (auto ci = wObj.find("play_count"); ci != wObj.end() && ci->second.isInt()) {
                wi.playCount = std::get<std::int64_t>(ci->second.data);
            }
            if (auto bi = wObj.find("completed"); bi != wObj.end() && bi->second.isBool()) {
                wi.completed = std::get<bool>(bi->second.data);
            }
            if (auto li = wObj.find("last_played_ms"); li != wObj.end() && li->second.isInt()) {
                wi.lastPlayedMs = std::get<std::int64_t>(li->second.data);
            }
            if (wi.positionMs < 0 || wi.durationMs < 0 || wi.playCount < 0 || wi.lastPlayedMs < 0) {
                return Result<ParsedExportBundle>::err(
                    Error{ErrorCode::PersistenceCorruptData, "Negative value in watch_history"});
            }
            bundle.watchHistory.push_back(std::move(wi));
        }
        bundle.preview.watchHistoryCount = bundle.watchHistory.size();
    }

    if (auto it = root.find("bookmarks"); it != root.end()) {
        if (!it->second.isArray()) {
            return Result<ParsedExportBundle>::err(
                Error{ErrorCode::PersistenceCorruptData, "bookmarks must be array"});
        }
        const auto& arr = std::get<JsonArray>(it->second.data);
        if (arr.size() > limits.maxBookmarks) {
            return Result<ParsedExportBundle>::err(
                Error{ErrorCode::PersistenceCorruptData, "bookmarks exceed limit"});
        }
        for (const auto& bVal : arr) {
            if (!bVal.isObject()) {
                return Result<ParsedExportBundle>::err(
                    Error{ErrorCode::PersistenceCorruptData, "bookmark must be object"});
            }
            const auto& bObj = std::get<JsonObject>(bVal.data);
            ParsedBookmark bm;
            if (auto hi = bObj.find("locator_hash"); hi != bObj.end() && hi->second.isString()) {
                bm.locatorHash = std::get<std::string>(hi->second.data);
            }
            if (bm.locatorHash.empty()) {
                return Result<ParsedExportBundle>::err(
                    Error{ErrorCode::PersistenceCorruptData, "bookmark missing locator_hash"});
            }
            if (auto pi = bObj.find("position_ms"); pi != bObj.end() && pi->second.isInt()) {
                bm.positionMs = std::get<std::int64_t>(pi->second.data);
            }
            if (auto li = bObj.find("label"); li != bObj.end() && li->second.isString()) {
                bm.label = std::get<std::string>(li->second.data);
            }
            if (auto ci = bObj.find("created_at_ms"); ci != bObj.end() && ci->second.isInt()) {
                bm.createdAtMs = std::get<std::int64_t>(ci->second.data);
            }
            if (bm.positionMs < 0 || bm.createdAtMs < 0) {
                return Result<ParsedExportBundle>::err(
                    Error{ErrorCode::PersistenceCorruptData, "Negative value in bookmark"});
            }
            bundle.bookmarks.push_back(std::move(bm));
        }
        bundle.preview.bookmarkCount = bundle.bookmarks.size();
    }

    if (auto it = root.find("settings"); it != root.end()) {
        if (!it->second.isObject()) {
            return Result<ParsedExportBundle>::err(
                Error{ErrorCode::PersistenceCorruptData, "settings must be object"});
        }
        const auto& sObj = std::get<JsonObject>(it->second.data);
        if (sObj.size() > limits.maxSettingsKeys) {
            return Result<ParsedExportBundle>::err(
                Error{ErrorCode::PersistenceCorruptData, "settings key count exceeds limit"});
        }
        for (const auto& [k, v] : sObj) {
            if (!v.isString()) {
                return Result<ParsedExportBundle>::err(
                    Error{ErrorCode::PersistenceCorruptData, "settings values must be strings"});
            }
            bundle.settings.emplace(k, std::get<std::string>(v.data));
        }
        bundle.preview.settingsCount = bundle.settings.size();
    }

    return Result<ParsedExportBundle>::ok(std::move(bundle));
}

Result<std::int64_t> ensureMediaForImport(aurora::persistence::SqliteDatabase& db,
                                          const std::string& locatorHash,
                                          const std::string& relativePath,
                                          const std::string& locatorValue) {
    SqliteMediaRepository repo(db);
    if (!locatorHash.empty()) {
        auto existing = repo.findByLocatorHash(locatorHash);
        if (existing.isErr()) {
            return Result<std::int64_t>::err(existing.error());
        }
        if (existing.value().has_value()) {
            return Result<std::int64_t>::ok(existing.value()->id);
        }
    }
    MediaItemRecord item;
    item.locatorKind = 0;
    item.locatorHash = !locatorHash.empty() ? locatorHash : ("rel:" + relativePath);
    item.relativePath = relativePath;
    item.locatorValue = !locatorValue.empty() ? locatorValue : relativePath;
    return repo.upsert(item);
}

} // namespace

Result<std::string>
DataPortabilityManager::exportUserData(const std::map<std::string, std::string>& settingsSnapshot,
                                       const ExportOptions& options) const {
    std::string out;
    out.reserve(4096);
    out += "{\n  \"schema_version\": " + std::to_string(kCurrentExportSchemaVersion) + ",\n";
    out += "  \"exported_at_ms\": " + std::to_string(options.exportedAtMs) + ",\n";
    out += std::string("  \"include_absolute_paths\": ") +
           (options.includeAbsolutePaths ? "true" : "false") + ",\n";

    // Playlists
    out += "  \"playlists\": [\n";
    auto plStmt = db_.prepare("SELECT id, name FROM playlist ORDER BY id ASC;");
    if (plStmt.isErr()) {
        return Result<std::string>::err(plStmt.error());
    }
    struct PlRow {
        std::int64_t id;
        std::string name;
    };
    std::vector<PlRow> playlists;
    while (true) {
        auto step = plStmt.value().step();
        if (step.isErr()) {
            return Result<std::string>::err(step.error());
        }
        if (!step.value()) {
            break;
        }
        playlists.push_back(PlRow{plStmt.value().columnInt64(0), plStmt.value().columnText(1)});
    }

    auto entStmt =
        db_.prepare("SELECT m.locator_hash, m.relative_path, m.locator_value "
                    "FROM playlist_entry pe "
                    "INNER JOIN media_item m ON m.id = pe.media_id "
                    "WHERE pe.playlist_id = ?1 ORDER BY pe.position_index ASC, pe.id ASC;");
    if (entStmt.isErr()) {
        return Result<std::string>::err(entStmt.error());
    }

    for (std::size_t pi = 0; pi < playlists.size(); ++pi) {
        if (pi > 0) {
            out += ",\n";
        }
        out += "    {\"name\": ";
        appendEscapedJsonString(out, playlists[pi].name);
        out += ", \"entries\": [";
        if (auto r = entStmt.value().reset(); r.isErr()) {
            return Result<std::string>::err(r.error());
        }
        if (auto r = entStmt.value().bindInt64(1, playlists[pi].id); r.isErr()) {
            return Result<std::string>::err(r.error());
        }
        bool firstEntry = true;
        while (true) {
            auto step = entStmt.value().step();
            if (step.isErr()) {
                return Result<std::string>::err(step.error());
            }
            if (!step.value()) {
                break;
            }
            if (!firstEntry) {
                out += ", ";
            }
            firstEntry = false;
            out += "{\"locator_hash\": ";
            appendEscapedJsonString(out, entStmt.value().columnText(0));
            out += ", \"relative_path\": ";
            appendEscapedJsonString(out, entStmt.value().columnText(1));
            out += ", \"locator_value\": ";
            appendEscapedJsonString(
                out, options.includeAbsolutePaths ? entStmt.value().columnText(2) : "");
            out += "}";
        }
        out += "]}";
    }
    out += "\n  ],\n";

    // Watch history
    out += "  \"watch_history\": [\n";
    auto wsStmt =
        db_.prepare("SELECT m.locator_hash, ws.position_ms, ws.duration_ms, ws.play_count, "
                    "ws.completed, ws.last_played_ms "
                    "FROM watch_state ws INNER JOIN media_item m ON m.id = ws.media_id "
                    "ORDER BY ws.last_played_ms DESC;");
    if (wsStmt.isErr()) {
        return Result<std::string>::err(wsStmt.error());
    }
    bool firstWs = true;
    while (true) {
        auto step = wsStmt.value().step();
        if (step.isErr()) {
            return Result<std::string>::err(step.error());
        }
        if (!step.value()) {
            break;
        }
        if (!firstWs) {
            out += ",\n";
        }
        firstWs = false;
        out += "    {\"locator_hash\": ";
        appendEscapedJsonString(out, wsStmt.value().columnText(0));
        out += ", \"position_ms\": " + std::to_string(wsStmt.value().columnInt64(1));
        out += ", \"duration_ms\": " + std::to_string(wsStmt.value().columnInt64(2));
        out += ", \"play_count\": " + std::to_string(wsStmt.value().columnInt64(3));
        out += std::string(", \"completed\": ") +
               (wsStmt.value().columnInt64(4) != 0 ? "true" : "false");
        out += ", \"last_played_ms\": " + std::to_string(wsStmt.value().columnInt64(5)) + "}";
    }
    out += "\n  ],\n";

    // Bookmarks
    out += "  \"bookmarks\": [\n";
    auto bmStmt = db_.prepare("SELECT m.locator_hash, b.position_ms, b.label, b.created_at_ms "
                              "FROM bookmark b INNER JOIN media_item m ON m.id = b.media_id "
                              "ORDER BY b.id ASC;");
    if (bmStmt.isErr()) {
        return Result<std::string>::err(bmStmt.error());
    }
    bool firstBm = true;
    while (true) {
        auto step = bmStmt.value().step();
        if (step.isErr()) {
            return Result<std::string>::err(step.error());
        }
        if (!step.value()) {
            break;
        }
        if (!firstBm) {
            out += ",\n";
        }
        firstBm = false;
        out += "    {\"locator_hash\": ";
        appendEscapedJsonString(out, bmStmt.value().columnText(0));
        out += ", \"position_ms\": " + std::to_string(bmStmt.value().columnInt64(1));
        out += ", \"label\": ";
        appendEscapedJsonString(out, bmStmt.value().columnText(2));
        out += ", \"created_at_ms\": " + std::to_string(bmStmt.value().columnInt64(3)) + "}";
    }
    out += "\n  ],\n";

    // Settings
    out += "  \"settings\": {\n";
    bool firstSetting = true;
    for (const auto& [k, v] : settingsSnapshot) {
        if (!firstSetting) {
            out += ",\n";
        }
        firstSetting = false;
        out += "    ";
        appendEscapedJsonString(out, k);
        out += ": ";
        appendEscapedJsonString(out, v);
    }
    out += "\n  }\n}\n";
    return Result<std::string>::ok(std::move(out));
}

Result<ImportPreview> DataPortabilityManager::previewImport(std::string_view jsonPayload,
                                                            const ImportLimits& limits) const {
    auto bundleRes = parseAndValidateBundle(jsonPayload, limits);
    if (bundleRes.isErr()) {
        return Result<ImportPreview>::err(bundleRes.error());
    }
    return Result<ImportPreview>::ok(bundleRes.value().preview);
}

Result<ImportPreview>
DataPortabilityManager::importUserData(std::string_view jsonPayload,
                                       std::map<std::string, std::string>& outSettings,
                                       const ImportLimits& limits, bool simulateFailureAfterWrite) {
    auto bundleRes = parseAndValidateBundle(jsonPayload, limits);
    if (bundleRes.isErr()) {
        return Result<ImportPreview>::err(bundleRes.error());
    }
    const auto& bundle = bundleRes.value();

    aurora::persistence::SqliteTransaction tx(db_);
    if (auto r = tx.begin(); r.isErr()) {
        return Result<ImportPreview>::err(r.error());
    }

    auto insEntryStmt = db_.prepare(
        "INSERT INTO playlist_entry(playlist_id, media_id, position_index) VALUES(?1, ?2, ?3);");
    if (insEntryStmt.isErr()) {
        return Result<ImportPreview>::err(insEntryStmt.error());
    }
    SqlitePlaylistStore playlistStore(db_);
    for (const auto& pl : bundle.playlists) {
        auto pidRes = playlistStore.createPlaylist(pl.name, 0);
        if (pidRes.isErr()) {
            return Result<ImportPreview>::err(pidRes.error());
        }
        std::int64_t pos = 0;
        for (const auto& e : pl.entries) {
            auto midRes = ensureMediaForImport(db_, e.locatorHash, e.relativePath, e.locatorValue);
            if (midRes.isErr()) {
                return Result<ImportPreview>::err(midRes.error());
            }
            pos += SqlitePlaylistStore::kOrderGap;
            if (auto r = insEntryStmt.value().reset(); r.isErr()) {
                return Result<ImportPreview>::err(r.error());
            }
            if (auto r = insEntryStmt.value().bindInt64(1, pidRes.value()); r.isErr()) {
                return Result<ImportPreview>::err(r.error());
            }
            if (auto r = insEntryStmt.value().bindInt64(2, midRes.value()); r.isErr()) {
                return Result<ImportPreview>::err(r.error());
            }
            if (auto r = insEntryStmt.value().bindInt64(3, pos); r.isErr()) {
                return Result<ImportPreview>::err(r.error());
            }
            if (auto r = insEntryStmt.value().step(); r.isErr()) {
                return Result<ImportPreview>::err(r.error());
            }
        }
    }

    SqliteWatchStateRepository watchRepo(db_, true);
    for (const auto& wi : bundle.watchHistory) {
        auto midRes = ensureMediaForImport(db_, wi.locatorHash, "", wi.locatorHash);
        if (midRes.isErr()) {
            return Result<ImportPreview>::err(midRes.error());
        }
        WatchStateRecord rec{midRes.value(), wi.positionMs, wi.durationMs,
                             wi.playCount,   wi.completed,  wi.lastPlayedMs};
        if (auto r = watchRepo.upsert(rec); r.isErr()) {
            return Result<ImportPreview>::err(r.error());
        }
    }

    SqliteBookmarkRepository bmRepo(db_);
    for (const auto& bm : bundle.bookmarks) {
        auto midRes = ensureMediaForImport(db_, bm.locatorHash, "", bm.locatorHash);
        if (midRes.isErr()) {
            return Result<ImportPreview>::err(midRes.error());
        }
        BookmarkRecord rec{0, midRes.value(), bm.positionMs, bm.label, bm.createdAtMs};
        if (auto r = bmRepo.add(rec); r.isErr()) {
            return Result<ImportPreview>::err(r.error());
        }
    }

    if (simulateFailureAfterWrite) {
        tx.rollback();
        return Result<ImportPreview>::err(
            Error{ErrorCode::PersistenceQueryFailed, "Simulated import failure"});
    }

    if (auto cr = tx.commit(); cr.isErr()) {
        return Result<ImportPreview>::err(cr.error());
    }

    for (const auto& [k, v] : bundle.settings) {
        outSettings[k] = v;
    }
    return Result<ImportPreview>::ok(bundle.preview);
}

Result<void>
DataPortabilityManager::deleteAllLibraryData(const std::filesystem::path& thumbnailCacheDir) {
    aurora::persistence::SqliteTransaction tx(db_);
    if (auto r = tx.begin(); r.isErr()) {
        return r;
    }
    const char* statements[] = {
        "DELETE FROM bookmark;",          "DELETE FROM playlist_entry;",
        "DELETE FROM playlist;",          "DELETE FROM smart_playlist;",
        "DELETE FROM saved_queue_entry;", "DELETE FROM saved_queue_state;",
        "DELETE FROM watch_state;",       "DELETE FROM metadata;",
        "DELETE FROM media_item;",        "DELETE FROM library_root;",
    };
    for (const char* sql : statements) {
        if (auto r = db_.execute(sql); r.isErr()) {
            return r;
        }
    }
    if (auto r = tx.commit(); r.isErr()) {
        return r;
    }

    if (!thumbnailCacheDir.empty()) {
        std::error_code ec;
        if (std::filesystem::exists(thumbnailCacheDir, ec)) {
            std::filesystem::remove_all(thumbnailCacheDir, ec);
            if (ec) {
                return Result<void>::err(
                    Error{ErrorCode::FileWriteFailed, "Failed to clear thumbnail cache dir"});
            }
        }
    }
    return Result<void>::ok();
}

Result<void> DataPortabilityManager::resetApp(const std::filesystem::path& dbPath,
                                              const std::filesystem::path& thumbnailCacheDir,
                                              const std::filesystem::path& settingsFilePath,
                                              const std::filesystem::path& backupsDir) {
    db_.close();
    std::error_code ec;
    auto removeIfPresent = [&](const std::filesystem::path& p) -> Result<void> {
        if (p.empty()) {
            return Result<void>::ok();
        }
        if (std::filesystem::exists(p, ec)) {
            std::filesystem::remove_all(p, ec);
            if (ec) {
                return Result<void>::err(
                    Error{ErrorCode::FileWriteFailed, "Failed to remove reset target"});
            }
        }
        return Result<void>::ok();
    };

    if (auto r = removeIfPresent(dbPath); r.isErr()) {
        return r;
    }
    if (!dbPath.empty()) {
        (void)removeIfPresent(std::filesystem::path(dbPath.string() + "-wal"));
        (void)removeIfPresent(std::filesystem::path(dbPath.string() + "-shm"));
    }
    if (auto r = removeIfPresent(thumbnailCacheDir); r.isErr()) {
        return r;
    }
    if (auto r = removeIfPresent(settingsFilePath); r.isErr()) {
        return r;
    }
    if (auto r = removeIfPresent(backupsDir); r.isErr()) {
        return r;
    }
    return Result<void>::ok();
}

Result<std::size_t> DataPortabilityManager::pruneBackups(const std::filesystem::path& backupDir,
                                                         std::size_t maxKeep) {
    std::error_code ec;
    if (!std::filesystem::exists(backupDir, ec)) {
        return Result<std::size_t>::ok(0);
    }
    struct BackupFile {
        std::filesystem::path path;
        std::filesystem::file_time_type mtime;
    };
    std::vector<BackupFile> files;
    for (const auto& entry : std::filesystem::directory_iterator(backupDir, ec)) {
        if (ec) {
            return Result<std::size_t>::err(
                Error{ErrorCode::FileReadFailed, "Failed to iterate backup directory"});
        }
        if (!entry.is_regular_file()) {
            continue;
        }
        files.push_back(BackupFile{entry.path(), entry.last_write_time(ec)});
    }
    if (files.size() <= maxKeep) {
        return Result<std::size_t>::ok(0);
    }
    std::sort(files.begin(), files.end(), [](const BackupFile& a, const BackupFile& b) {
        if (a.mtime != b.mtime) {
            return a.mtime > b.mtime;
        }
        return a.path.filename().string() > b.path.filename().string();
    });

    std::size_t removed = 0;
    for (std::size_t i = maxKeep; i < files.size(); ++i) {
        if (std::filesystem::remove(files[i].path, ec) && !ec) {
            ++removed;
        }
    }
    return Result<std::size_t>::ok(removed);
}

} // namespace aurora::catalog
