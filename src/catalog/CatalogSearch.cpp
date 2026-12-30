#include "aurora/catalog/CatalogSearch.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <cctype>

namespace aurora::catalog {

using aurora::domain::errors::Error;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::Result;

namespace {

CatalogMediaKind mediaKindFromInt(int value) noexcept {
    switch (value) {
    case 1:
        return CatalogMediaKind::Video;
    case 2:
        return CatalogMediaKind::Audio;
    default:
        return CatalogMediaKind::Unknown;
    }
}

bool isFtsPunctuation(unsigned char ch) noexcept {
    return ch == '"' || ch == '*' || ch == '^' || ch == ':' || ch == '(' || ch == ')' ||
           ch == '+' || ch == '-' || ch == ';' || ch == '\'' || ch == '\\';
}

char toLowerAscii(unsigned char ch) noexcept {
    return static_cast<char>(std::tolower(ch));
}

} // namespace

std::vector<std::string> CatalogSearchEngine::extractSearchTokens(std::string_view rawQuery) {
    std::vector<std::string> tokens;
    std::string current;
    auto flushToken = [&]() {
        if (!current.empty()) {
            tokens.push_back(std::move(current));
            current.clear();
        }
    };

    for (char rawCh : rawQuery) {
        const auto ch = static_cast<unsigned char>(rawCh);
        if (std::isspace(ch) || isFtsPunctuation(ch)) {
            flushToken();
        } else {
            current.push_back(rawCh);
        }
    }
    flushToken();
    return tokens;
}

std::string CatalogSearchEngine::sanitizeFtsQuery(std::string_view rawQuery) {
    const auto tokens = extractSearchTokens(rawQuery);
    if (tokens.empty()) {
        return {};
    }
    std::string out;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        if (i > 0) {
            out.push_back(' ');
        }
        out.push_back('"');
        for (char c : tokens[i]) {
            if (c == '"') {
                out.push_back('"');
            }
            out.push_back(c);
        }
        out.append("\"*");
    }
    return out;
}

std::vector<HighlightSpan>
CatalogSearchEngine::computeHighlightSpans(std::string_view text,
                                           const std::vector<std::string>& tokens) {
    std::vector<HighlightSpan> spans;
    if (text.empty() || tokens.empty()) {
        return spans;
    }
    std::string lowerText(text.size(), '\0');
    std::transform(text.begin(), text.end(), lowerText.begin(),
                   [](unsigned char c) { return toLowerAscii(c); });

    for (const auto& token : tokens) {
        if (token.empty()) {
            continue;
        }
        std::string lowerTok(token.size(), '\0');
        std::transform(token.begin(), token.end(), lowerTok.begin(),
                       [](unsigned char c) { return toLowerAscii(c); });

        std::size_t pos = 0;
        while ((pos = lowerText.find(lowerTok, pos)) != std::string::npos) {
            spans.push_back(HighlightSpan{pos, lowerTok.size()});
            pos += lowerTok.size();
        }
    }
    std::sort(spans.begin(), spans.end(), [](const HighlightSpan& a, const HighlightSpan& b) {
        if (a.start != b.start) {
            return a.start < b.start;
        }
        return a.length > b.length;
    });
    return spans;
}

Result<std::vector<SearchResultItem>>
CatalogSearchEngine::search(const SearchFilter& filter, const std::atomic<bool>* cancelFlag) const {
    if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed)) {
        return Result<std::vector<SearchResultItem>>::err(
            Error{ErrorCode::PlatformDialogCancelled, "Search cancelled"});
    }

    const auto tokens = extractSearchTokens(filter.query);
    const std::string ftsQuery = sanitizeFtsQuery(filter.query);
    const bool hasFts = !ftsQuery.empty();

    std::string sql =
        "SELECT m.id, m.root_id, m.locator_kind, m.locator_value, m.locator_hash, "
        "m.relative_path, m.file_size_bytes, m.mtime_ms, m.media_kind, m.tombstone_at_ms, "
        "m.created_at_ms, m.updated_at_ms, "
        "COALESCE(md.title, ''), COALESCE(md.artist, ''), COALESCE(md.album, ''), "
        "COALESCE(md.duration_ms, 0), COALESCE(md.video_codec, ''), COALESCE(md.audio_codec, ''), "
        "COALESCE(md.width, 0), COALESCE(md.height, 0), "
        "ws.position_ms, ws.duration_ms, ws.play_count, ws.completed, ws.last_played_ms, ";
    if (hasFts) {
        sql += "bm25(catalog_fts) AS rank ";
    } else {
        sql += "0.0 AS rank ";
    }
    sql += "FROM media_item m ";
    if (hasFts) {
        sql += "INNER JOIN catalog_fts ON catalog_fts.rowid = m.id ";
    }
    sql += "LEFT JOIN metadata md ON md.media_id = m.id "
           "LEFT JOIN watch_state ws ON ws.media_id = m.id "
           "WHERE m.tombstone_at_ms IS NULL ";

    enum class ParamType { Int64, Text };
    struct BoundParam {
        ParamType type;
        std::int64_t intVal{0};
        std::string textVal;
    };
    std::vector<BoundParam> params;
    auto bindNextInt = [&](std::int64_t val) {
        params.push_back(BoundParam{ParamType::Int64, val, {}});
        return "?" + std::to_string(params.size());
    };
    auto bindNextText = [&](std::string val) {
        params.push_back(BoundParam{ParamType::Text, 0, std::move(val)});
        return "?" + std::to_string(params.size());
    };

    if (hasFts) {
        sql += "AND catalog_fts MATCH " + bindNextText(ftsQuery) + " ";
    }
    if (filter.mediaKind.has_value()) {
        sql +=
            "AND m.media_kind = " + bindNextInt(static_cast<std::int64_t>(*filter.mediaKind)) + " ";
    }
    if (filter.rootId.has_value()) {
        sql += "AND m.root_id = " + bindNextInt(*filter.rootId) + " ";
    }
    if (filter.minDurationMs.has_value()) {
        sql += "AND COALESCE(md.duration_ms, 0) >= " + bindNextInt(*filter.minDurationMs) + " ";
    }
    if (filter.maxDurationMs.has_value()) {
        sql += "AND COALESCE(md.duration_ms, 0) <= " + bindNextInt(*filter.maxDurationMs) + " ";
    }
    if (filter.minWidth.has_value()) {
        sql += "AND COALESCE(md.width, 0) >= " + bindNextInt(*filter.minWidth) + " ";
    }
    if (filter.minHeight.has_value()) {
        sql += "AND COALESCE(md.height, 0) >= " + bindNextInt(*filter.minHeight) + " ";
    }
    if (!filter.videoCodec.empty()) {
        sql += "AND LOWER(COALESCE(md.video_codec, '')) = LOWER(" +
               bindNextText(filter.videoCodec) + ") ";
    }
    if (!filter.audioCodec.empty()) {
        sql += "AND LOWER(COALESCE(md.audio_codec, '')) = LOWER(" +
               bindNextText(filter.audioCodec) + ") ";
    }
    switch (filter.watched) {
    case WatchedFilter::Unwatched:
        sql += "AND (ws.media_id IS NULL OR (ws.completed = 0 AND ws.position_ms = 0)) ";
        break;
    case WatchedFilter::Watched:
        sql += "AND ws.completed = 1 ";
        break;
    case WatchedFilter::InProgress:
        sql += "AND ws.completed = 0 AND ws.position_ms > 0 ";
        break;
    case WatchedFilter::Any:
        break;
    }
    if (filter.addedAfterMs.has_value()) {
        sql += "AND m.created_at_ms >= " + bindNextInt(*filter.addedAfterMs) + " ";
    }
    if (filter.addedBeforeMs.has_value()) {
        sql += "AND m.created_at_ms <= " + bindNextInt(*filter.addedBeforeMs) + " ";
    }

    if (hasFts) {
        sql += "ORDER BY rank ASC, m.id ASC ";
    } else {
        sql += "ORDER BY m.id ASC ";
    }
    sql += "LIMIT " + bindNextInt(std::max(1, filter.limit)) + " OFFSET " +
           bindNextInt(std::max(0, filter.offset)) + ";";

    auto stmtRes = db_.prepare(sql);
    if (stmtRes.isErr()) {
        return Result<std::vector<SearchResultItem>>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    for (std::size_t i = 0; i < params.size(); ++i) {
        const int idx = static_cast<int>(i + 1);
        if (params[i].type == ParamType::Int64) {
            if (auto r = stmt.bindInt64(idx, params[i].intVal); r.isErr()) {
                return Result<std::vector<SearchResultItem>>::err(r.error());
            }
        } else {
            if (auto r = stmt.bindText(idx, params[i].textVal); r.isErr()) {
                return Result<std::vector<SearchResultItem>>::err(r.error());
            }
        }
    }

    std::vector<SearchResultItem> out;
    while (true) {
        if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed)) {
            return Result<std::vector<SearchResultItem>>::err(
                Error{ErrorCode::PlatformDialogCancelled, "Search cancelled"});
        }
        auto stepRes = stmt.step();
        if (stepRes.isErr()) {
            return Result<std::vector<SearchResultItem>>::err(stepRes.error());
        }
        if (!stepRes.value()) {
            break;
        }
        SearchResultItem row;
        row.item.id = stmt.columnInt64(0);
        if (!stmt.isNull(1)) {
            row.item.rootId = stmt.columnInt64(1);
        }
        row.item.locatorKind = static_cast<std::int32_t>(stmt.columnInt64(2));
        row.item.locatorValue = stmt.columnText(3);
        row.item.locatorHash = stmt.columnText(4);
        row.item.relativePath = stmt.columnText(5);
        row.item.fileSizeBytes = stmt.columnInt64(6);
        row.item.mtimeMs = stmt.columnInt64(7);
        row.item.mediaKind = mediaKindFromInt(static_cast<int>(stmt.columnInt64(8)));
        if (!stmt.isNull(9)) {
            row.item.tombstoneAtMs = stmt.columnInt64(9);
        }
        row.item.createdAtMs = stmt.columnInt64(10);
        row.item.updatedAtMs = stmt.columnInt64(11);

        row.metadata.mediaId = row.item.id;
        row.metadata.title = stmt.columnText(12);
        row.metadata.artist = stmt.columnText(13);
        row.metadata.album = stmt.columnText(14);
        row.metadata.durationMs = stmt.columnInt64(15);
        row.metadata.videoCodec = stmt.columnText(16);
        row.metadata.audioCodec = stmt.columnText(17);
        row.metadata.width = static_cast<std::int32_t>(stmt.columnInt64(18));
        row.metadata.height = static_cast<std::int32_t>(stmt.columnInt64(19));

        if (!stmt.isNull(20)) {
            WatchStateRecord ws;
            ws.mediaId = row.item.id;
            ws.positionMs = stmt.columnInt64(20);
            ws.durationMs = stmt.columnInt64(21);
            ws.playCount = stmt.columnInt64(22);
            ws.completed = stmt.columnInt64(23) != 0;
            ws.lastPlayedMs = stmt.columnInt64(24);
            row.watchState = ws;
        }
        row.rank = stmt.columnDouble(25);
        row.titleHighlights = computeHighlightSpans(row.metadata.title, tokens);
        out.push_back(std::move(row));
    }

    return Result<std::vector<SearchResultItem>>::ok(std::move(out));
}

} // namespace aurora::catalog
