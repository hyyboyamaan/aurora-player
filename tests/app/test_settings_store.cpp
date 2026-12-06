#include "aurora/app/storage/IFileSystem.hpp"
#include "aurora/app/storage/JsonSettingsStore.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "fakes/InMemoryAppFakes.hpp"

#include <catch2/catch_test_macros.hpp>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace aurora::app;
using namespace aurora::app::storage;
using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::settings;
using namespace aurora::tests::app;

namespace {

class InMemoryFileSystem final : public IFileSystem {
  public:
    bool readOnly{false};

    bool exists(std::string_view path) const noexcept override {
        std::lock_guard<std::mutex> lock(mutex_);
        return files_.find(std::string(path)) != files_.end();
    }

    Result<void> ensureDirectory(std::string_view) override {
        if (readOnly) {
            return Result<void>::err(makeError(ErrorCode::FilePermissionDenied, "error.ro"));
        }
        return Result<void>::ok();
    }

    Result<std::string> readFile(std::string_view path) const override {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = files_.find(std::string(path));
        if (it == files_.end()) {
            return Result<std::string>::err(makeError(ErrorCode::FileNotFound, "error.not_found"));
        }
        return Result<std::string>::ok(it->second);
    }

    Result<void> writeTempAndSync(std::string_view tempPath, std::string_view content) override {
        if (readOnly) {
            return Result<void>::err(makeError(ErrorCode::FilePermissionDenied, "error.ro"));
        }
        std::lock_guard<std::mutex> lock(mutex_);
        files_.insert_or_assign(std::string(tempPath), std::string(content));
        return Result<void>::ok();
    }

    Result<void> renameFile(std::string_view fromPath, std::string_view toPath) override {
        if (readOnly) {
            return Result<void>::err(makeError(ErrorCode::FilePermissionDenied, "error.ro"));
        }
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = files_.find(std::string(fromPath));
        if (it == files_.end()) {
            return Result<void>::err(makeError(ErrorCode::FileNotFound, "error.not_found"));
        }
        files_.insert_or_assign(std::string(toPath), it->second);
        files_.erase(it);
        return Result<void>::ok();
    }

    Result<void> copyFile(std::string_view fromPath, std::string_view toPath) override {
        if (readOnly) {
            return Result<void>::err(makeError(ErrorCode::FilePermissionDenied, "error.ro"));
        }
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = files_.find(std::string(fromPath));
        if (it == files_.end()) {
            return Result<void>::err(makeError(ErrorCode::FileNotFound, "error.not_found"));
        }
        files_.insert_or_assign(std::string(toPath), it->second);
        return Result<void>::ok();
    }

    Result<void> removeFile(std::string_view path) override {
        if (readOnly) {
            return Result<void>::err(makeError(ErrorCode::FilePermissionDenied, "error.ro"));
        }
        std::lock_guard<std::mutex> lock(mutex_);
        files_.erase(std::string(path));
        return Result<void>::ok();
    }

    Result<void> removeDirectoryRecursive(std::string_view) override {
        std::lock_guard<std::mutex> lock(mutex_);
        files_.clear();
        return Result<void>::ok();
    }

    void putRaw(std::string path, std::string content) {
        std::lock_guard<std::mutex> lock(mutex_);
        files_.insert_or_assign(std::move(path), std::move(content));
    }

  private:
    mutable std::mutex mutex_;
    std::map<std::string, std::string> files_;
};

class NamedPlatform final : public IPlatformInfo {
  public:
    explicit NamedPlatform(std::string_view name) : name_(name) {}
    std::string_view osName() const noexcept override {
        return name_;
    }
    bool isMobile() const noexcept override {
        return name_ == "android";
    }
    bool supportsSystemMediaKeys() const noexcept override {
        return true;
    }
    bool supportsHardwareDecode() const noexcept override {
        return true;
    }

  private:
    std::string_view name_;
};

} // namespace

TEST_CASE("JsonSettingsStore persists across restart and stores no absolute user paths",
          "[app][settings_store]") {
    InMemoryFileSystem fs;
    FakeAppClock clock;
    InMemoryLogger logger;

    {
        JsonSettingsStore store("/cfg", fs, clock, logger);
        REQUIRE(store.set("playback.defaultVolume", 0.75).isOk());
        REQUIRE(store.set("ui.theme", std::string("dark")).isOk());
    }

    // Verify raw file contains no absolute user paths
    const auto raw = fs.readFile("/cfg/settings.json").value();
    REQUIRE(raw.find("C:\\") == std::string::npos);
    REQUIRE(raw.find("/home/") == std::string::npos);
    REQUIRE(raw.find("/Users/") == std::string::npos);

    // Reload in a fresh instance
    JsonSettingsStore reloaded("/cfg", fs, clock, logger);
    REQUIRE(std::get<double>(reloaded.get("playback.defaultVolume").value().value()) == 0.75);
    REQUIRE(std::get<std::string>(reloaded.get("ui.theme").value().value()) == "dark");
}

TEST_CASE("JsonSettingsStore recovers from truncated, garbage, and power-loss temp files",
          "[app][settings_store]") {
    InMemoryFileSystem fs;
    FakeAppClock clock;
    clock.setEpochMs(123456);
    InMemoryLogger logger;
    std::vector<SettingsWarningEvent> warnings;

    // 1. Seed valid settings + .bak
    {
        JsonSettingsStore store("/cfg", fs, clock, logger);
        REQUIRE(store.set("playback.defaultVolume", 0.5).isOk());
        REQUIRE(store.set("playback.defaultVolume", 0.8).isOk()); // creates .bak with 0.5
    }

    // 2. Truncated primary file -> quarantined, .bak restored, warning surfaced
    fs.putRaw("/cfg/settings.json", "{\"schemaVersion\": 1, \"playback\": ");
    {
        JsonSettingsStore recovered("/cfg", fs, clock, logger,
                                    [&](const SettingsWarningEvent& w) { warnings.push_back(w); });
        REQUIRE(fs.exists("/cfg/settings.corrupt.123456.json"));
        REQUIRE(std::get<double>(recovered.get("playback.defaultVolume").value().value()) == 0.5);
        REQUIRE(warnings.size() == 1);
        REQUIRE(warnings[0].messageKey == "warning.settings.restored_backup");
    }

    // 3. Garbage bytes with no valid .bak -> quarantined, defaults restored
    fs.removeFile("/cfg/settings.json.bak");
    fs.putRaw("/cfg/settings.json", "\xff\xfeGARBAGE_BYTES");
    clock.setEpochMs(789000);
    {
        JsonSettingsStore recovered("/cfg", fs, clock, logger,
                                    [&](const SettingsWarningEvent& w) { warnings.push_back(w); });
        REQUIRE(fs.exists("/cfg/settings.corrupt.789000.json"));
        REQUIRE(recovered.data() == Settings::defaults());
        REQUIRE(warnings.size() == 2);
        REQUIRE(warnings[1].messageKey == "warning.settings.restored_defaults");
    }

    // 4. Power-loss simulation: leftover partial .tmp alongside valid settings.json
    fs.putRaw("/cfg/settings.json", Settings::toJson(Settings::defaults()));
    fs.putRaw("/cfg/settings.json.tmp", "{\"partial\":");
    {
        JsonSettingsStore afterCrash("/cfg", fs, clock, logger);
        REQUIRE(afterCrash.data() == Settings::defaults());
    }
}

TEST_CASE("JsonSettingsStore handles read-only dir, concurrent writes, reset, and deleteAllAppData",
          "[app][settings_store]") {
    InMemoryFileSystem fs;
    FakeAppClock clock;
    NullLogger logger;

    JsonSettingsStore store("/cfg", fs, clock, logger);
    REQUIRE(store.set("playback.defaultVolume", 0.9).isOk());

    // Read-only dir rejects write without corrupting in-memory or existing data
    fs.readOnly = true;
    REQUIRE(store.set("playback.defaultVolume", 0.3).isErr());
    REQUIRE(store.data().playback.defaultVolume == 0.9);
    fs.readOnly = false;

    // Concurrent write attempt from two threads stays consistent
    std::thread t1([&]() { (void)store.set("ui.reducedMotion", true); });
    std::thread t2([&]() { (void)store.set("playback.defaultSpeed", 1.5); });
    t1.join();
    t2.join();
    REQUIRE_FALSE(Settings::fromJson(fs.readFile("/cfg/settings.json").value()).jsonMalformed);

    // Reset & deleteAllAppData hook
    bool hookCalled = false;
    store.registerDeleteDataHook([&]() {
        hookCalled = true;
        return Result<void>::ok();
    });
    REQUIRE(store.resetToDefaults().isOk());
    REQUIRE(store.data() == Settings::defaults());

    REQUIRE(store.deleteAllAppData().isOk());
    REQUIRE(hookCalled);
    REQUIRE_FALSE(fs.exists("/cfg/settings.json"));
}

TEST_CASE("resolveSettingsConfigDirectory resolves per-platform paths", "[app][settings_store]") {
    auto env = [](std::string_view key) -> std::string {
        if (key == "APPDATA")
            return R"(C:\Users\Test\AppData\Roaming)";
        if (key == "HOME")
            return "/home/test";
        if (key == "XDG_CONFIG_HOME")
            return "/home/test/.xdg";
        if (key == "AURORA_ANDROID_FILES_DIR")
            return "/data/user/0/org.example.aurora/files";
        return {};
    };

    REQUIRE(resolveSettingsConfigDirectory(NamedPlatform("windows"), env) ==
            R"(C:\Users\Test\AppData\Roaming/AuroraPlayer)");
    REQUIRE(resolveSettingsConfigDirectory(NamedPlatform("macos"), env) ==
            "/home/test/Library/Application Support/AuroraPlayer");
    REQUIRE(resolveSettingsConfigDirectory(NamedPlatform("linux"), env) ==
            "/home/test/.xdg/AuroraPlayer");
    REQUIRE(resolveSettingsConfigDirectory(NamedPlatform("android"), env) ==
            "/data/user/0/org.example.aurora/files/config");
}
