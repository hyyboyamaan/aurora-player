#include "aurora/plugins/PluginManifest.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <sstream>
#include <unordered_set>

namespace aurora::plugins {

namespace {

using domain::errors::ErrorCode;
using domain::errors::makeError;
using domain::errors::Result;

constexpr std::array<std::string_view, 5> kKnownCapabilities{
    "playback.read_state",      "playback.read_metadata", "ui.now_playing_badge",
    "network.allowlisted_http", "storage.plugin_kv",
};

constexpr std::array<std::uint32_t, 64> kSha256K{
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U,
    0xab1c5ed5U, 0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU,
    0x9bdc06a7U, 0xc19bf174U, 0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU,
    0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU, 0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U,
    0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U, 0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU,
    0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U, 0xa2bfe8a1U, 0xa81a664bU,
    0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U, 0x19a4c116U,
    0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U,
    0xc67178f2U,
};

[[nodiscard]] constexpr std::uint32_t rotr(std::uint32_t x, std::uint32_t n) noexcept {
    return (x >> n) | (x << (32U - n));
}

[[nodiscard]] bool isLowerHex(std::string_view text, std::size_t expectedLen) noexcept {
    if (text.size() != expectedLen) {
        return false;
    }
    return std::all_of(text.begin(), text.end(), [](unsigned char ch) {
        return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
    });
}

[[nodiscard]] bool isValidPluginId(std::string_view id) noexcept {
    if (id.size() < 3 || id.size() > 64) {
        return false;
    }
    const auto first = static_cast<unsigned char>(id.front());
    if (!((first >= 'a' && first <= 'z') || (first >= '0' && first <= '9'))) {
        return false;
    }
    return std::all_of(id.begin(), id.end(), [](unsigned char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '-' ||
               ch == '_';
    });
}

[[nodiscard]] bool isSafeRelativePath(std::string_view path, std::size_t maxLen) noexcept {
    if (path.empty() || path.size() > maxLen) {
        return false;
    }
    if (path.front() == '/' || path.front() == '\\' || path.find('\0') != std::string_view::npos) {
        return false;
    }
    if (path.find('\\') != std::string_view::npos || path.find(':') != std::string_view::npos) {
        return false;
    }
    std::size_t start = 0;
    while (start <= path.size()) {
        const auto slash = path.find('/', start);
        const auto seg = (slash == std::string_view::npos) ? path.substr(start)
                                                           : path.substr(start, slash - start);
        if (seg.empty() || seg == "." || seg == "..") {
            return false;
        }
        if (slash == std::string_view::npos) {
            break;
        }
        start = slash + 1;
    }
    return true;
}

[[nodiscard]] Result<std::uint32_t> parseSemVerPart(std::string_view part) {
    if (part.empty() || (part.size() > 1 && part.front() == '0')) {
        return Result<std::uint32_t>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.plugin.manifest_invalid",
                      "Semver component cannot be empty or have leading zeros", false));
    }
    for (char ch : part) {
        if (!std::isdigit(static_cast<unsigned char>(ch))) {
            return Result<std::uint32_t>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.plugin.manifest_invalid",
                          "Semver component contains non-digit characters", false));
        }
    }
    std::uint32_t value = 0;
    const auto [ptr, ec] = std::from_chars(part.data(), part.data() + part.size(), value);
    if (ec != std::errc{} || ptr != part.data() + part.size()) {
        return Result<std::uint32_t>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                    "error.plugin.manifest_invalid",
                                                    "Semver component out of range", false));
    }
    return Result<std::uint32_t>::ok(value);
}

class JsonCursor final {
  public:
    explicit JsonCursor(std::string_view input) : input_(input) {}

    void skipWhitespace() noexcept {
        while (pos_ < input_.size()) {
            const char ch = input_[pos_];
            if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    [[nodiscard]] bool eof() const noexcept {
        return pos_ >= input_.size();
    }

    [[nodiscard]] char peek() const noexcept {
        return eof() ? '\0' : input_[pos_];
    }

    [[nodiscard]] bool consume(char expected) noexcept {
        skipWhitespace();
        if (peek() != expected) {
            return false;
        }
        ++pos_;
        return true;
    }

    [[nodiscard]] Result<std::string> parseString(std::size_t maxLen = 1024) {
        skipWhitespace();
        if (peek() != '"') {
            return Result<std::string>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                      "error.plugin.manifest_invalid",
                                                      "Expected JSON string", false));
        }
        ++pos_;
        std::string out;
        while (pos_ < input_.size()) {
            const char ch = input_[pos_++];
            if (ch == '"') {
                return Result<std::string>::ok(std::move(out));
            }
            if (static_cast<unsigned char>(ch) < 0x20U) {
                return Result<std::string>::err(
                    makeError(ErrorCode::ConfigurationInvalid, "error.plugin.manifest_invalid",
                              "Unescaped control character in JSON string", false));
            }
            if (ch == '\\') {
                if (pos_ >= input_.size()) {
                    return Result<std::string>::err(
                        makeError(ErrorCode::ConfigurationInvalid, "error.plugin.manifest_invalid",
                                  "Unterminated escape in JSON string", false));
                }
                const char esc = input_[pos_++];
                switch (esc) {
                case '"':
                case '\\':
                case '/':
                    out.push_back(esc);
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
                    return Result<std::string>::err(
                        makeError(ErrorCode::ConfigurationInvalid, "error.plugin.manifest_invalid",
                                  "Unsupported JSON string escape", false));
                }
            } else {
                out.push_back(ch);
            }
            if (out.size() > maxLen) {
                return Result<std::string>::err(
                    makeError(ErrorCode::ConfigurationInvalid, "error.plugin.manifest_invalid",
                              "JSON string exceeds maximum allowed length", false));
            }
        }
        return Result<std::string>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                  "error.plugin.manifest_invalid",
                                                  "Unterminated JSON string", false));
    }

    [[nodiscard]] Result<std::uint32_t> parseUint() {
        skipWhitespace();
        const std::size_t start = pos_;
        while (pos_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[pos_]))) {
            ++pos_;
        }
        if (pos_ == start) {
            return Result<std::uint32_t>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                        "error.plugin.manifest_invalid",
                                                        "Expected unsigned integer", false));
        }
        std::uint32_t val = 0;
        const auto [ptr, ec] = std::from_chars(input_.data() + start, input_.data() + pos_, val);
        if (ec != std::errc{} || ptr != input_.data() + pos_) {
            return Result<std::uint32_t>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                        "error.plugin.manifest_invalid",
                                                        "Integer out of range", false));
        }
        return Result<std::uint32_t>::ok(val);
    }

    [[nodiscard]] Result<std::vector<std::string>> parseStringArray(std::size_t maxItems = 32) {
        if (!consume('[')) {
            return Result<std::vector<std::string>>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                                   "error.plugin.manifest_invalid",
                                                                   "Expected JSON array", false));
        }
        std::vector<std::string> items;
        skipWhitespace();
        if (peek() == ']') {
            ++pos_;
            return Result<std::vector<std::string>>::ok(std::move(items));
        }
        while (true) {
            if (items.size() >= maxItems) {
                return Result<std::vector<std::string>>::err(
                    makeError(ErrorCode::ConfigurationInvalid, "error.plugin.manifest_invalid",
                              "JSON array exceeds maximum item count", false));
            }
            auto item = parseString(128);
            if (item.isErr()) {
                return Result<std::vector<std::string>>::err(item.error());
            }
            items.push_back(std::move(item).value());
            skipWhitespace();
            if (peek() == ',') {
                ++pos_;
                continue;
            }
            if (peek() == ']') {
                ++pos_;
                return Result<std::vector<std::string>>::ok(std::move(items));
            }
            return Result<std::vector<std::string>>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                                   "error.plugin.manifest_invalid",
                                                                   "Malformed JSON array", false));
        }
    }

  private:
    std::string_view input_;
    std::size_t pos_{0};
};

} // namespace

Result<SemVer> SemVer::parse(std::string_view text) {
    if (text.empty() || text.size() > 32) {
        return Result<SemVer>::err(makeError(ErrorCode::ConfigurationInvalid,
                                             "error.plugin.manifest_invalid",
                                             "Invalid semver length", false));
    }
    const auto dot1 = text.find('.');
    if (dot1 == std::string_view::npos) {
        return Result<SemVer>::err(makeError(ErrorCode::ConfigurationInvalid,
                                             "error.plugin.manifest_invalid",
                                             "Semver must be MAJOR.MINOR.PATCH", false));
    }
    const auto dot2 = text.find('.', dot1 + 1);
    if (dot2 == std::string_view::npos || text.find('.', dot2 + 1) != std::string_view::npos) {
        return Result<SemVer>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.plugin.manifest_invalid",
                      "Semver must contain exactly three dot-separated numbers", false));
    }

    auto maj = parseSemVerPart(text.substr(0, dot1));
    if (maj.isErr()) {
        return Result<SemVer>::err(maj.error());
    }
    auto min = parseSemVerPart(text.substr(dot1 + 1, dot2 - dot1 - 1));
    if (min.isErr()) {
        return Result<SemVer>::err(min.error());
    }
    auto pat = parseSemVerPart(text.substr(dot2 + 1));
    if (pat.isErr()) {
        return Result<SemVer>::err(pat.error());
    }

    return Result<SemVer>::ok(SemVer{maj.value(), min.value(), pat.value()});
}

std::string SemVer::toString() const {
    return std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch);
}

void TrustedPublisherStore::addPublisher(std::string publisherId, std::string publicKeyHex) {
    publishers_.insert_or_assign(std::move(publisherId),
                                 PublisherRecord{std::move(publicKeyHex), false});
}

void TrustedPublisherStore::revokePublisher(std::string_view publisherId) {
    if (const auto it = publishers_.find(std::string(publisherId)); it != publishers_.end()) {
        it->second.revoked = true;
    }
}

bool TrustedPublisherStore::isTrusted(std::string_view publisherId) const {
    const auto it = publishers_.find(std::string(publisherId));
    return it != publishers_.end() && !it->second.revoked && !it->second.publicKeyHex.empty();
}

std::string TrustedPublisherStore::publicKeyHex(std::string_view publisherId) const {
    const auto it = publishers_.find(std::string(publisherId));
    if (it == publishers_.end() || it->second.revoked) {
        return {};
    }
    return it->second.publicKeyHex;
}

bool isKnownCapability(std::string_view capability) {
    return std::find(kKnownCapabilities.begin(), kKnownCapabilities.end(), capability) !=
           kKnownCapabilities.end();
}

std::vector<std::string_view> knownCapabilities() {
    return {kKnownCapabilities.begin(), kKnownCapabilities.end()};
}

std::string sha256Hex(std::string_view data) {
    std::array<std::uint32_t, 8> h{
        0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
        0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U,
    };

    std::vector<std::uint8_t> msg(data.begin(), data.end());
    const std::uint64_t bitLen = static_cast<std::uint64_t>(msg.size()) * 8ULL;
    msg.push_back(0x80U);
    while ((msg.size() % 64U) != 56U) {
        msg.push_back(0x00U);
    }
    for (int shift = 56; shift >= 0; shift -= 8) {
        msg.push_back(static_cast<std::uint8_t>((bitLen >> shift) & 0xffU));
    }

    for (std::size_t chunk = 0; chunk < msg.size(); chunk += 64U) {
        std::array<std::uint32_t, 64> w{};
        for (std::size_t i = 0; i < 16; ++i) {
            const std::size_t idx = chunk + (i * 4U);
            w[i] = (static_cast<std::uint32_t>(msg[idx]) << 24U) |
                   (static_cast<std::uint32_t>(msg[idx + 1U]) << 16U) |
                   (static_cast<std::uint32_t>(msg[idx + 2U]) << 8U) |
                   static_cast<std::uint32_t>(msg[idx + 3U]);
        }
        for (std::size_t i = 16; i < 64; ++i) {
            const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        std::uint32_t a = h[0];
        std::uint32_t b = h[1];
        std::uint32_t c = h[2];
        std::uint32_t d = h[3];
        std::uint32_t e = h[4];
        std::uint32_t f = h[5];
        std::uint32_t g = h[6];
        std::uint32_t hh = h[7];

        for (std::size_t i = 0; i < 64; ++i) {
            const std::uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const std::uint32_t ch = (e & f) ^ ((~e) & g);
            const std::uint32_t temp1 = hh + S1 + ch + kSha256K[i] + w[i];
            const std::uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t temp2 = S0 + maj;

            hh = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }

        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
        h[5] += f;
        h[6] += g;
        h[7] += hh;
    }

    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(64);
    for (std::uint32_t word : h) {
        for (int shift = 28; shift >= 0; shift -= 4) {
            out.push_back(kHex[(word >> shift) & 0x0fU]);
        }
    }
    return out;
}

std::string canonicalManifestPayload(const PluginManifest& manifest) {
    std::vector<std::string> caps = manifest.requestedCapabilities;
    std::sort(caps.begin(), caps.end());

    std::ostringstream out;
    out << "id=" << manifest.id << "\n"
        << "name=" << manifest.name << "\n"
        << "version=" << manifest.version.toString() << "\n"
        << "author=" << manifest.author << "\n"
        << "apiVersion=" << manifest.apiVersion << "\n"
        << "minAppVersion=" << manifest.minAppVersion.toString() << "\n"
        << "entryPoint=" << manifest.entryPoint << "\n"
        << "contentSha256=" << manifest.contentSha256 << "\n";
    for (const auto& cap : caps) {
        out << "cap=" << cap << "\n";
    }
    return out.str();
}

std::string
CanonicalPluginSignatureVerifier::computeSignatureHex(const PluginManifest& manifest,
                                                      std::string_view publisherPublicKeyHex) {
    return sha256Hex(std::string(publisherPublicKeyHex) + "\n" +
                     canonicalManifestPayload(manifest));
}

Result<void> CanonicalPluginSignatureVerifier::verify(const PluginManifest& manifest,
                                                      const PluginSignature& signature,
                                                      const TrustedPublisherStore& store) const {
    if (signature.algorithm != "aurora-sha256-keyed-v1") {
        return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                           "error.plugin.signature_invalid",
                                           "Unsupported plugin signature algorithm", false));
    }
    if (!store.isTrusted(signature.publisherId)) {
        return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                           "error.plugin.untrusted_publisher",
                                           "Publisher is unknown or revoked", false));
    }
    const auto pubKey = store.publicKeyHex(signature.publisherId);
    const auto expected = computeSignatureHex(manifest, pubKey);
    if (signature.signatureHex.size() != expected.size()) {
        return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                           "error.plugin.signature_invalid",
                                           "Plugin signature verification failed", false));
    }
    unsigned char diff = 0;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        diff |= static_cast<unsigned char>(signature.signatureHex[i] ^ expected[i]);
    }
    if (diff != 0) {
        return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                           "error.plugin.signature_invalid",
                                           "Plugin signature mismatch", false));
    }
    return Result<void>::ok();
}

Result<PluginManifest> parsePluginManifest(std::string_view jsonText, std::size_t maxBytes) {
    if (jsonText.empty() || jsonText.size() > maxBytes) {
        return Result<PluginManifest>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.plugin.manifest_invalid",
                      "Manifest is empty or exceeds size limit", false));
    }

    JsonCursor cur(jsonText);
    if (!cur.consume('{')) {
        return Result<PluginManifest>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                     "error.plugin.manifest_invalid",
                                                     "Manifest root must be a JSON object", false));
    }

    PluginManifest manifest;
    std::unordered_set<std::string> seenKeys;
    bool hasVersion = false;
    bool hasMinAppVersion = false;
    bool hasApiVersion = false;
    bool hasCapabilities = false;

    cur.skipWhitespace();
    if (cur.peek() == '}') {
        return Result<PluginManifest>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                     "error.plugin.manifest_invalid",
                                                     "Manifest object is empty", false));
    }

    while (true) {
        auto keyRes = cur.parseString(64);
        if (keyRes.isErr()) {
            return Result<PluginManifest>::err(keyRes.error());
        }
        const std::string key = std::move(keyRes).value();
        if (!seenKeys.insert(key).second) {
            return Result<PluginManifest>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                         "error.plugin.manifest_invalid",
                                                         "Duplicate manifest key: " + key, false));
        }
        if (!cur.consume(':')) {
            return Result<PluginManifest>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                         "error.plugin.manifest_invalid",
                                                         "Expected ':' after manifest key", false));
        }

        if (key == "id") {
            auto val = cur.parseString(128);
            if (val.isErr()) {
                return Result<PluginManifest>::err(val.error());
            }
            manifest.id = std::move(val).value();
        } else if (key == "name") {
            auto val = cur.parseString(128);
            if (val.isErr()) {
                return Result<PluginManifest>::err(val.error());
            }
            manifest.name = std::move(val).value();
        } else if (key == "version") {
            auto val = cur.parseString(32);
            if (val.isErr()) {
                return Result<PluginManifest>::err(val.error());
            }
            auto sv = SemVer::parse(val.value());
            if (sv.isErr()) {
                return Result<PluginManifest>::err(sv.error());
            }
            manifest.version = sv.value();
            hasVersion = true;
        } else if (key == "author") {
            auto val = cur.parseString(128);
            if (val.isErr()) {
                return Result<PluginManifest>::err(val.error());
            }
            manifest.author = std::move(val).value();
        } else if (key == "apiVersion") {
            auto val = cur.parseUint();
            if (val.isErr()) {
                return Result<PluginManifest>::err(val.error());
            }
            manifest.apiVersion = val.value();
            hasApiVersion = true;
        } else if (key == "minAppVersion") {
            auto val = cur.parseString(32);
            if (val.isErr()) {
                return Result<PluginManifest>::err(val.error());
            }
            auto sv = SemVer::parse(val.value());
            if (sv.isErr()) {
                return Result<PluginManifest>::err(sv.error());
            }
            manifest.minAppVersion = sv.value();
            hasMinAppVersion = true;
        } else if (key == "requestedCapabilities") {
            auto val = cur.parseStringArray(16);
            if (val.isErr()) {
                return Result<PluginManifest>::err(val.error());
            }
            manifest.requestedCapabilities = std::move(val).value();
            hasCapabilities = true;
        } else if (key == "entryPoint") {
            auto val = cur.parseString(256);
            if (val.isErr()) {
                return Result<PluginManifest>::err(val.error());
            }
            manifest.entryPoint = std::move(val).value();
        } else if (key == "contentSha256") {
            auto val = cur.parseString(64);
            if (val.isErr()) {
                return Result<PluginManifest>::err(val.error());
            }
            manifest.contentSha256 = std::move(val).value();
        } else {
            return Result<PluginManifest>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                         "error.plugin.manifest_invalid",
                                                         "Unknown manifest field: " + key, false));
        }

        if (cur.consume(',')) {
            continue;
        }
        if (cur.consume('}')) {
            break;
        }
        return Result<PluginManifest>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                     "error.plugin.manifest_invalid",
                                                     "Malformed JSON object in manifest", false));
    }

    cur.skipWhitespace();
    if (!cur.eof()) {
        return Result<PluginManifest>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                     "error.plugin.manifest_invalid",
                                                     "Trailing data after manifest object", false));
    }

    if (!hasVersion || !hasMinAppVersion || !hasApiVersion || !hasCapabilities ||
        manifest.id.empty() || manifest.name.empty() || manifest.author.empty() ||
        manifest.entryPoint.empty() || manifest.contentSha256.empty()) {
        return Result<PluginManifest>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                     "error.plugin.manifest_invalid",
                                                     "Missing required manifest field", false));
    }

    return Result<PluginManifest>::ok(std::move(manifest));
}

Result<void> validatePluginManifest(const PluginManifest& manifest,
                                    const SemVer& currentAppVersion) {
    if (!isValidPluginId(manifest.id)) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.manifest_invalid",
                                           "Invalid plugin id format", false));
    }
    if (manifest.name.empty() || manifest.name.size() > 128) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.manifest_invalid", "Invalid plugin name",
                                           false));
    }
    if (manifest.author.empty() || manifest.author.size() > 128) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.manifest_invalid", "Invalid plugin author",
                                           false));
    }
    if (manifest.apiVersion != kSupportedPluginApiVersion) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.api_incompatible",
                                           "Unsupported plugin API version", false));
    }
    if (currentAppVersion < manifest.minAppVersion) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.app_too_old",
                                           "Plugin requires newer Aurora Player version", false));
    }
    if (!isSafeRelativePath(manifest.entryPoint, 256)) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.manifest_invalid",
                                           "Invalid plugin entryPoint path", false));
    }
    if (!isLowerHex(manifest.contentSha256, 64)) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.manifest_invalid",
                                           "Invalid contentSha256 hex digest", false));
    }
    std::unordered_set<std::string> seenCaps;
    for (const auto& cap : manifest.requestedCapabilities) {
        if (!isKnownCapability(cap)) {
            return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                               "error.plugin.unknown_capability",
                                               "Unknown capability requested: " + cap, false));
        }
        if (!seenCaps.insert(cap).second) {
            return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                               "error.plugin.manifest_invalid",
                                               "Duplicate capability in manifest: " + cap, false));
        }
    }
    return Result<void>::ok();
}

Result<void> checkDuplicatePluginId(const std::vector<PluginManifest>& installed,
                                    const PluginManifest& candidate) {
    for (const auto& existing : installed) {
        if (existing.id == candidate.id) {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.plugin.duplicate_id",
                          "Plugin ID already installed: " + candidate.id, false));
        }
    }
    return Result<void>::ok();
}

Result<void> checkUpgradeAllowed(const PluginManifest& installed, const PluginManifest& candidate) {
    if (installed.id != candidate.id) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.plugin.id_mismatch",
                                           "Plugin ID mismatch during upgrade", false));
    }
    if (candidate.version < installed.version) {
        return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                           "error.plugin.downgrade_blocked",
                                           "Plugin version downgrade is rejected", false));
    }
    return Result<void>::ok();
}

Result<void> verifyContentHash(const PluginManifest& manifest, std::string_view contentBytes) {
    const auto actual = sha256Hex(contentBytes);
    if (actual != manifest.contentSha256) {
        return Result<void>::err(makeError(ErrorCode::PersistenceCorruptData,
                                           "error.plugin.tampered_content",
                                           "Plugin content SHA-256 mismatch", false));
    }
    return Result<void>::ok();
}

Result<void> validatePackageEntries(const std::vector<PackageEntry>& entries) {
    if (entries.empty()) {
        return Result<void>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                           "error.plugin.package_invalid",
                                           "Plugin package contains no entries", false));
    }
    if (entries.size() > kMaxPackageFiles) {
        return Result<void>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                           "error.plugin.package_invalid",
                                           "Plugin package exceeds maximum file count", false));
    }

    std::uint64_t totalUncompressed = 0;
    std::unordered_set<std::string> seenPaths;
    for (const auto& entry : entries) {
        if (entry.isSymlink) {
            return Result<void>::err(
                makeError(ErrorCode::PlatformPermissionDenied, "error.plugin.package_symlink",
                          "Symlinks are forbidden inside plugin packages", false));
        }
        if (!isSafeRelativePath(entry.path, 256)) {
            return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                               "error.plugin.package_path_traversal",
                                               "Unsafe archive entry path rejected", false));
        }
        if (!seenPaths.insert(entry.path).second) {
            return Result<void>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                               "error.plugin.package_invalid",
                                               "Duplicate entry path in plugin package", false));
        }
        if (entry.uncompressedSize > kMaxPackageUncompressedBytes - totalUncompressed) {
            return Result<void>::err(
                makeError(ErrorCode::FileUnsupportedFormat, "error.plugin.package_oversized",
                          "Plugin package exceeds uncompressed size limit", false));
        }
        totalUncompressed += entry.uncompressedSize;
        if (entry.uncompressedSize > 0) {
            if (entry.compressedSize == 0 ||
                entry.uncompressedSize > entry.compressedSize * kMaxPackageCompressionRatio) {
                return Result<void>::err(
                    makeError(ErrorCode::PlatformPermissionDenied, "error.plugin.package_zip_bomb",
                              "Plugin package compression ratio exceeds limit", false));
            }
        }
    }

    return Result<void>::ok();
}

} // namespace aurora::plugins
