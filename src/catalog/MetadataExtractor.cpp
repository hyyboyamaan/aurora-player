#include "aurora/catalog/MetadataExtractor.hpp"

#include <algorithm>
#include <future>
#include <sstream>

namespace aurora::catalog {
namespace {

using aurora::domain::errors::Error;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::Result;

std::string escapeJson(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (const char ch : s) {
        switch (ch) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        default:
            out.push_back(ch);
            break;
        }
    }
    return out;
}

bool isValidUtf8Continuation(unsigned char c) noexcept {
    return (c & 0xC0U) == 0x80U;
}

} // namespace

std::string SafeMetadataExtractor::sanitizeUtf8AndControl(std::string_view input,
                                                          std::size_t maxBytes) {
    std::string out;
    out.reserve((std::min)(input.size(), maxBytes));

    std::size_t i = 0;
    while (i < input.size() && out.size() < maxBytes) {
        const auto b0 = static_cast<unsigned char>(input[i]);
        if (b0 < 0x80U) {
            if (b0 < 0x20U || b0 == 0x7FU) {
                if (b0 == '\t' || b0 == '\n' || b0 == '\r') {
                    out.push_back(' ');
                }
            } else {
                out.push_back(static_cast<char>(b0));
            }
            ++i;
            continue;
        }

        std::size_t seqLen = 0;
        if ((b0 & 0xE0U) == 0xC0U && b0 >= 0xC2U) {
            seqLen = 2;
        } else if ((b0 & 0xF0U) == 0xE0U) {
            seqLen = 3;
        } else if ((b0 & 0xF8U) == 0xF0U && b0 <= 0xF4U) {
            seqLen = 4;
        }

        bool valid = (seqLen >= 2) && (i + seqLen <= input.size());
        if (valid) {
            for (std::size_t j = 1; j < seqLen; ++j) {
                if (!isValidUtf8Continuation(static_cast<unsigned char>(input[i + j]))) {
                    valid = false;
                    break;
                }
            }
        }

        if (valid) {
            if (out.size() + seqLen > maxBytes) {
                break;
            }
            out.append(input.substr(i, seqLen));
            i += seqLen;
        } else {
            // Replace invalid UTF-8 byte with ASCII '?' to guarantee valid UTF-8 output.
            out.push_back('?');
            ++i;
        }
    }
    return out;
}

Result<NormalizedMetadata>
SafeMetadataExtractor::extract(const domain::media::MediaLocator& locator,
                               const MetadataExtractLimits& limits) {
    if (locator.rawString().empty()) {
        return Result<NormalizedMetadata>::err(
            Error{ErrorCode::FileNotFound, "Empty media locator"});
    }

    auto fut =
        std::async(std::launch::async, [this, locator, maxCover = limits.maxCoverArtBytes]() {
            return backend_.probe(locator, maxCover);
        });

    if (fut.wait_for(limits.timeout) != std::future_status::ready) {
        return Result<NormalizedMetadata>::err(
            Error{ErrorCode::FileReadFailed, "Metadata probe timed out"});
    }

    auto rawRes = fut.get();
    if (rawRes.isErr()) {
        return Result<NormalizedMetadata>::err(rawRes.error());
    }

    const RawProbeOutput& raw = rawRes.value();
    NormalizedMetadata norm;
    norm.title = sanitizeUtf8AndControl(raw.title, limits.maxStringBytes);
    norm.artist = sanitizeUtf8AndControl(raw.artist, limits.maxStringBytes);
    norm.album = sanitizeUtf8AndControl(raw.album, limits.maxStringBytes);
    norm.durationMs = raw.durationMs < 0 ? 0 : raw.durationMs;
    norm.videoCodec = sanitizeUtf8AndControl(raw.videoCodec, 64);
    norm.audioCodec = sanitizeUtf8AndControl(raw.audioCodec, 64);
    norm.width = raw.width < 0 ? 0 : raw.width;
    norm.height = raw.height < 0 ? 0 : raw.height;
    norm.channels = raw.channels < 0 ? 0 : raw.channels;

    const std::size_t chapLimit = (std::min)(raw.chapters.size(), limits.maxChapters);
    norm.chapters.reserve(chapLimit);
    for (std::size_t i = 0; i < chapLimit; ++i) {
        norm.chapters.push_back(RawChapterProbe{
            sanitizeUtf8AndControl(raw.chapters[i].title, limits.maxStringBytes),
            raw.chapters[i].startMs < 0 ? 0 : raw.chapters[i].startMs,
        });
    }

    for (const auto& [k, v] : raw.tags) {
        if (norm.tags.size() >= limits.maxTagCount) {
            break;
        }
        std::string key = sanitizeUtf8AndControl(k, limits.maxTagKeyBytes);
        if (key.empty()) {
            continue;
        }
        norm.tags.emplace(std::move(key), sanitizeUtf8AndControl(v, limits.maxTagValueBytes));
    }

    if (raw.coverArtOversized || raw.coverArtBytes.size() > limits.maxCoverArtBytes) {
        norm.coverArtTruncated = true;
    } else {
        norm.coverArtBytes = raw.coverArtBytes;
    }

    return Result<NormalizedMetadata>::ok(std::move(norm));
}

MediaMetadataRecord SafeMetadataExtractor::toCatalogRecord(std::int64_t mediaId,
                                                           const NormalizedMetadata& meta,
                                                           std::int64_t extractedAtMs) {
    MediaMetadataRecord rec;
    rec.mediaId = mediaId;
    rec.title = meta.title;
    rec.artist = meta.artist;
    rec.album = meta.album;
    rec.durationMs = meta.durationMs;
    rec.videoCodec = meta.videoCodec;
    rec.audioCodec = meta.audioCodec;
    rec.width = meta.width;
    rec.height = meta.height;
    rec.channels = meta.channels;
    rec.extractedAtMs = extractedAtMs;

    std::ostringstream ch;
    ch << '[';
    for (std::size_t i = 0; i < meta.chapters.size(); ++i) {
        if (i > 0)
            ch << ',';
        ch << "{\"title\":\"" << escapeJson(meta.chapters[i].title)
           << "\",\"startMs\":" << meta.chapters[i].startMs << '}';
    }
    ch << ']';
    rec.chaptersJson = ch.str();

    std::ostringstream tg;
    tg << '{';
    bool first = true;
    for (const auto& [k, v] : meta.tags) {
        if (!first)
            tg << ',';
        first = false;
        tg << '"' << escapeJson(k) << "\":\"" << escapeJson(v) << '"';
    }
    tg << '}';
    rec.tagsJson = tg.str();
    return rec;
}

Result<void> CatalogMetadataSync::extractAndStore(std::int64_t mediaId,
                                                  const domain::media::MediaLocator& locator,
                                                  std::int64_t nowMs,
                                                  const MetadataExtractLimits& limits) {
    if (const auto existing = repo_.findMetadata(mediaId);
        existing.isOk() && existing.value().has_value() &&
        !existing.value()->extractionError.empty()) {
        // Already failed previously; do not re-probe endlessly.
        return Result<void>::ok();
    }

    auto res = extractor_.extract(locator, limits);
    if (res.isErr()) {
        MediaMetadataRecord errRec;
        errRec.mediaId = mediaId;
        errRec.extractionError = std::to_string(static_cast<std::uint32_t>(res.error().code)) +
                                 ": " + res.error().userMessageKey;
        errRec.extractedAtMs = nowMs;
        return repo_.upsertMetadata(errRec);
    }

    return repo_.upsertMetadata(
        SafeMetadataExtractor::toCatalogRecord(mediaId, res.value(), nowMs));
}

} // namespace aurora::catalog
