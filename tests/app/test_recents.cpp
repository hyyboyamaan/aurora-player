#include "aurora/app/playback/ResumePolicy.hpp"
#include "aurora/app/storage/IFileSystem.hpp"
#include "aurora/app/storage/RecentMediaStore.hpp"
#include "aurora/domain/logging/LogSinks.hpp"

#include <catch2/catch_test_macros.hpp>
#include <map>
#include <mutex>
#include <string>

using namespace aurora::app;
using namespace aurora::app::playback;
using namespace aurora::app::storage;
using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::media;

namespace {

class RecentsMemoryFs final : public IFileSystem {
  public:
    std::map<std::string, std::string> files{};

    bool exists(std::string_view path) const noexcept override {
        std::lock_guard<std::mutex> lock(mutex_);
        return files.find(std::string(path)) != files.end();
    }
    Result<void> ensureDirectory(std::string_view) override {
        return Result<void>::ok();
    }
    Result<std::string> readFile(std::string_view path) const override {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = files.find(std::string(path));
        if (it == files.end()) {
            return Result<std::string>::err(makeError(ErrorCode::FileNotFound, "error.not_found"));
        }
        return Result<std::string>::ok(it->second);
    }
    Result<void> writeTempAndSync(std::string_view tempPath, std::string_view content) override {
        std::lock_guard<std::mutex> lock(mutex_);
        files[std::string(tempPath)] = std::string(content);
        return Result<void>::ok();
    }
    Result<void> renameFile(std::string_view tempPath, std::string_view targetPath) override {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = files.find(std::string(tempPath));
        if (it == files.end()) {
            return Result<void>::err(makeError(ErrorCode::FileNotFound, "error.not_found"));
        }
        files[std::string(targetPath)] = it->second;
        files.erase(it);
        return Result<void>::ok();
    }
    Result<void> copyFile(std::string_view, std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> removeFile(std::string_view path) override {
        std::lock_guard<std::mutex> lock(mutex_);
        files.erase(std::string(path));
        return Result<void>::ok();
    }
    Result<void> removeDirectoryRecursive(std::string_view) override {
        return Result<void>::ok();
    }

  private:
    mutable std::mutex mutex_{};
};

RecentMediaEntry makeEntry(std::string id, std::string path, std::string title,
                           std::int64_t durationMs, std::int64_t resumeMs, std::int64_t epochMs) {
    auto loc = MediaLocator::fromLocalPath(std::move(path));
    REQUIRE(loc.isOk());
    auto item = MediaItem::create(std::move(id), std::move(loc.value()), std::move(title),
                                  std::chrono::milliseconds{durationMs});
    REQUIRE(item.isOk());
    return RecentMediaEntry{
        .item = std::move(item.value()),
        .lastPlayedEpochMs = epochMs,
        .resumePosition = std::chrono::milliseconds{resumeMs},
    };
}

} // namespace

TEST_CASE("Slice 058: Recent media store cap, dedupe, persistence, missing check, and privacy wipe",
          "[recents]") {
    RecentsMemoryFs fs;
    NullLogger logger;

    {
        JsonRecentMediaStore store("/cfg", fs, logger, /*maxEntries=*/3, /*historyEnabled=*/true);
        REQUIRE(store.recordPlayed(makeEntry("1", "/m/a.mp4", "Alpha", 100000, 20000, 10)).isOk());
        REQUIRE(store.recordPlayed(makeEntry("2", "/m/b.mp4", "Beta", 100000, 30000, 20)).isOk());
        // Re-opening same locator dedupes and moves to top.
        REQUIRE(store.recordPlayed(makeEntry("1b", "/m/a.mp4", "Alpha", 100000, 50000, 30)).isOk());

        auto listed = store.listRecent(10);
        REQUIRE(listed.isOk());
        REQUIRE(listed.value().size() == 2);
        REQUIRE(listed.value()[0].item.displayTitle() == "Alpha");
        REQUIRE(listed.value()[0].resumePosition.count() == 50000);

        // Exceeding cap of 3 drops oldest.
        REQUIRE(store.recordPlayed(makeEntry("3", "/m/c.mp4", "Gamma", 100000, 10000, 40)).isOk());
        REQUIRE(store.recordPlayed(makeEntry("4", "/m/d.mp4", "Delta", 100000, 15000, 50)).isOk());
        listed = store.listRecent(10);
        REQUIRE(listed.value().size() == 3);
        REQUIRE(listed.value()[0].item.displayTitle() == "Delta");
        REQUIRE(listed.value()[2].item.displayTitle() == "Alpha");
    }

    // Survives restart + missing file detection.
    {
        JsonRecentMediaStore reopened("/cfg", fs, logger, 3, true);
        const auto listed = reopened.listRecent(10);
        REQUIRE(listed.isOk());
        REQUIRE(listed.value().size() == 3);
        REQUIRE(!reopened.isEntryAvailable(listed.value()[0]));
        fs.files["/m/d.mp4"] = "media";
        REQUIRE(reopened.isEntryAvailable(listed.value()[0]));
        REQUIRE(JsonRecentMediaStore::safeDisplayLabel(listed.value()[0]) == "Delta");

        // Disabled history wipes existing data and writes nothing.
        reopened.setHistoryEnabled(false);
        REQUIRE(reopened.listRecent(10).value().empty());
        REQUIRE(
            reopened.recordPlayed(makeEntry("5", "/m/e.mp4", "Echo", 100000, 10000, 60)).isOk());
        REQUIRE(reopened.listRecent(10).value().empty());
    }
}

TEST_CASE("Slice 058: ResumePolicy >5% and <95% thresholds and mode behavior", "[recents]") {
    using ms = std::chrono::milliseconds;
    REQUIRE(!ResumePolicy::isWithinResumeWindow(ms{5000}, ms{100000}));  // exactly 5% -> false
    REQUIRE(ResumePolicy::isWithinResumeWindow(ms{5001}, ms{100000}));   // >5% -> true
    REQUIRE(ResumePolicy::isWithinResumeWindow(ms{94999}, ms{100000}));  // <95% -> true
    REQUIRE(!ResumePolicy::isWithinResumeWindow(ms{95000}, ms{100000})); // exactly 95% -> false
    REQUIRE(!ResumePolicy::isWithinResumeWindow(ms{1000}, ms{0}));

    const auto ask = ResumePolicy::evaluate(ms{30000}, ms{100000}, ResumeMode::Ask);
    REQUIRE(ask.eligible);
    REQUIRE(ask.shouldPrompt);
    REQUIRE(!ask.shouldAutoSeek);

    const auto always = ResumePolicy::evaluate(ms{30000}, ms{100000}, ResumeMode::Always);
    REQUIRE(always.eligible);
    REQUIRE(!always.shouldPrompt);
    REQUIRE(always.shouldAutoSeek);

    const auto never = ResumePolicy::evaluate(ms{30000}, ms{100000}, ResumeMode::Never);
    REQUIRE(!never.eligible);
}
