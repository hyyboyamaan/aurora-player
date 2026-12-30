#include "aurora/catalog/BookmarkService.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>

namespace aurora::catalog {

using aurora::domain::errors::Error;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::Result;

std::string BookmarkService::sanitizeUtf8Text(std::string_view input, std::size_t maxBytes) {
    std::string out;
    out.reserve(std::min(input.size(), maxBytes));
    std::size_t i = 0;
    while (i < input.size()) {
        const auto lead = static_cast<unsigned char>(input[i]);
        if (lead < 0x20 || lead == 0x7F) {
            ++i;
            continue;
        }
        std::size_t seqLen = 1;
        if ((lead & 0x80u) == 0) {
            seqLen = 1;
        } else if ((lead & 0xE0u) == 0xC0u) {
            seqLen = 2;
        } else if ((lead & 0xF0u) == 0xE0u) {
            seqLen = 3;
        } else if ((lead & 0xF8u) == 0xF0u) {
            seqLen = 4;
        } else {
            ++i;
            continue;
        }
        if (i + seqLen > input.size() || out.size() + seqLen > maxBytes) {
            break;
        }
        bool validCont = true;
        for (std::size_t k = 1; k < seqLen; ++k) {
            if ((static_cast<unsigned char>(input[i + k]) & 0xC0u) != 0x80u) {
                validCont = false;
                break;
            }
        }
        if (!validCont) {
            ++i;
            continue;
        }
        out.append(input.substr(i, seqLen));
        i += seqLen;
    }
    return out;
}

Result<std::int64_t> BookmarkService::addBookmark(std::int64_t mediaId, std::int64_t positionMs,
                                                  std::string_view label, std::string_view note,
                                                  std::int64_t nowMs) {
    const std::string cleanLabel = sanitizeUtf8Text(label, kMaxLabelBytes);
    const std::string cleanNote = sanitizeUtf8Text(note, kMaxNoteBytes);
    const std::int64_t clampedPos = std::max<std::int64_t>(0, positionMs);

    auto stmtRes =
        db_.prepare("INSERT INTO bookmark(media_id, position_ms, label, note, created_at_ms) "
                    "VALUES(?1, ?2, ?3, ?4, ?5);");
    if (stmtRes.isErr()) {
        return Result<std::int64_t>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    if (auto r = stmt.bindInt64(1, mediaId); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = stmt.bindInt64(2, clampedPos); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = stmt.bindText(3, cleanLabel); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = stmt.bindText(4, cleanNote); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = stmt.bindInt64(5, nowMs); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = stmt.step(); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    return Result<std::int64_t>::ok(db_.lastInsertRowId());
}

Result<void> BookmarkService::renameBookmark(std::int64_t bookmarkId, std::string_view newLabel,
                                             std::string_view newNote) {
    const std::string cleanLabel = sanitizeUtf8Text(newLabel, kMaxLabelBytes);
    const std::string cleanNote = sanitizeUtf8Text(newNote, kMaxNoteBytes);

    auto stmtRes = db_.prepare("UPDATE bookmark SET label = ?1, note = ?2 WHERE id = ?3;");
    if (stmtRes.isErr()) {
        return Result<void>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    if (auto r = stmt.bindText(1, cleanLabel); r.isErr()) {
        return r;
    }
    if (auto r = stmt.bindText(2, cleanNote); r.isErr()) {
        return r;
    }
    if (auto r = stmt.bindInt64(3, bookmarkId); r.isErr()) {
        return r;
    }
    auto stepRes = stmt.step();
    if (stepRes.isErr()) {
        return Result<void>::err(stepRes.error());
    }
    return Result<void>::ok();
}

Result<void> BookmarkService::deleteBookmark(std::int64_t bookmarkId) {
    auto stmtRes = db_.prepare("DELETE FROM bookmark WHERE id = ?1;");
    if (stmtRes.isErr()) {
        return Result<void>::err(stmtRes.error());
    }
    if (auto r = stmtRes.value().bindInt64(1, bookmarkId); r.isErr()) {
        return r;
    }
    auto stepRes = stmtRes.value().step();
    if (stepRes.isErr()) {
        return Result<void>::err(stepRes.error());
    }
    return Result<void>::ok();
}

Result<std::vector<BookmarkItem>> BookmarkService::listForMedia(std::int64_t mediaId) const {
    auto stmtRes =
        db_.prepare("SELECT id, media_id, position_ms, label, note, created_at_ms "
                    "FROM bookmark WHERE media_id = ?1 ORDER BY position_ms ASC, id ASC;");
    if (stmtRes.isErr()) {
        return Result<std::vector<BookmarkItem>>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    if (auto r = stmt.bindInt64(1, mediaId); r.isErr()) {
        return Result<std::vector<BookmarkItem>>::err(r.error());
    }
    std::vector<BookmarkItem> out;
    while (true) {
        auto stepRes = stmt.step();
        if (stepRes.isErr()) {
            return Result<std::vector<BookmarkItem>>::err(stepRes.error());
        }
        if (!stepRes.value()) {
            break;
        }
        BookmarkItem item;
        item.id = stmt.columnInt64(0);
        item.mediaId = stmt.columnInt64(1);
        item.positionMs = stmt.columnInt64(2);
        item.label = stmt.columnText(3);
        item.note = stmt.columnText(4);
        item.createdAtMs = stmt.columnInt64(5);
        out.push_back(std::move(item));
    }
    return Result<std::vector<BookmarkItem>>::ok(std::move(out));
}

Result<std::vector<BookmarkItem>>
BookmarkService::listByLocatorOrHash(std::string_view locatorHash,
                                     std::string_view locatorValue) const {
    if (!locatorHash.empty()) {
        auto stmt = db_.prepare("SELECT id FROM media_item WHERE locator_hash = ?1 LIMIT 1;");
        if (stmt.isErr()) {
            return Result<std::vector<BookmarkItem>>::err(stmt.error());
        }
        if (auto r = stmt.value().bindText(1, locatorHash); r.isErr()) {
            return Result<std::vector<BookmarkItem>>::err(r.error());
        }
        auto step = stmt.value().step();
        if (step.isErr()) {
            return Result<std::vector<BookmarkItem>>::err(step.error());
        }
        if (step.value()) {
            return listForMedia(stmt.value().columnInt64(0));
        }
    }
    if (!locatorValue.empty()) {
        auto stmt = db_.prepare("SELECT id FROM media_item WHERE locator_value = ?1 LIMIT 1;");
        if (stmt.isErr()) {
            return Result<std::vector<BookmarkItem>>::err(stmt.error());
        }
        if (auto r = stmt.value().bindText(1, locatorValue); r.isErr()) {
            return Result<std::vector<BookmarkItem>>::err(r.error());
        }
        auto step = stmt.value().step();
        if (step.isErr()) {
            return Result<std::vector<BookmarkItem>>::err(step.error());
        }
        if (step.value()) {
            return listForMedia(stmt.value().columnInt64(0));
        }
    }
    return Result<std::vector<BookmarkItem>>::ok({});
}

} // namespace aurora::catalog
