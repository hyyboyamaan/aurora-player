#include "aurora/app/playback/M3uPlaylistCodec.hpp"
#include "aurora/domain/errors/Redaction.hpp"
#include "aurora/domain/playlist/PlaylistSerializer.hpp"
#include "aurora/domain/security/InputValidators.hpp"
#include "aurora/plugins/CapabilityBroker.hpp"
#include "aurora/plugins/PluginManifest.hpp"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::fuzz {

void fuzzOneInput(std::span<const std::uint8_t> data) {
    const std::string_view text(reinterpret_cast<const char*>(data.data()), data.size());

    (void)app::playback::M3uPlaylistCodec::importM3u(text);
    (void)domain::playlist::deserializePlaylistFromJson(text);
    (void)plugins::parsePluginManifest(text);
    (void)domain::security::validateSafePath(text);
    (void)domain::security::validateSafeUrl(text);
    (void)domain::security::validateArchiveEntry(text, data.size() * 10ULL, data.size(), false);
    (void)plugins::decodeIpcFrame(data);
    (void)domain::errors::redactSensitiveText(text);
}

} // namespace aurora::fuzz

#ifdef AURORA_LIBFUZZER_ENTRY
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    if (data != nullptr) {
        aurora::fuzz::fuzzOneInput(std::span<const std::uint8_t>(data, size));
    }
    return 0;
}
#endif

TEST_CASE("Slice 132: Fuzz smoke corpus and mutated inputs never crash app-owned parsers",
          "[fuzz_smoke]") {
    const std::vector<std::string> corpus{
        "",
        "\0\0\0\0",
        "#EXTM3U\n#EXTINF:-1,Track\n../../etc/passwd\nhttps://user:pw@host.com/a.mp3\n",
        "{}",
        R"({"id":"a","version":"01.0","requestedCapabilities":["bad"]})",
        R"({"items":[{"locator":"..\\..\\secret.mkv"}]})",
        "C:\\Users\\Alice\\..\\..\\Windows\\System32\\CON",
        "https://xn--pple-43d.com:99999/stream?token=abc",
        std::string(4096, 'A'),
    };

    for (const auto& seed : corpus) {
        aurora::fuzz::fuzzOneInput(std::span<const std::uint8_t>(
            reinterpret_cast<const std::uint8_t*>(seed.data()), seed.size()));
    }

    std::mt19937 rng(132U);
    for (int iter = 0; iter < 500; ++iter) {
        const std::size_t len = rng() % 256U;
        std::vector<std::uint8_t> buf(len);
        for (auto& b : buf) {
            b = static_cast<std::uint8_t>(rng() & 0xffU);
        }
        aurora::fuzz::fuzzOneInput(buf);
    }
    SUCCEED();
}
