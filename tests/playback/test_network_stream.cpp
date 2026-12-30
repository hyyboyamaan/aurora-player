#include "aurora/domain/playback/NetworkStream.hpp"

#include <QCoreApplication>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::playback;

TEST_CASE("Slice 108: NetworkUrl allow-list, credential rejection, and host-only redaction",
          "[playback][network_stream]") {
    // Reject disallowed schemes, embedded credentials, and control chars.
    REQUIRE(NetworkUrl::parse("file:///C:/secret.mp4").isErr());
    REQUIRE(NetworkUrl::parse("javascript:alert(1)").isErr());
    REQUIRE(NetworkUrl::parse("ftp://example.com/a.mp4").isErr());
    REQUIRE(NetworkUrl::parse("https://user:pass@example.com/video.mp4").isErr());
    REQUIRE(NetworkUrl::parse("https://example.com/a\nb").isErr());

    auto ok = NetworkUrl::parse("HTTPS://Media.Example.com:8443/stream.mp4?token=SECRET_TOKEN");
    REQUIRE(ok.isOk());
    REQUIRE(ok.value().scheme == "https");
    REQUIRE(ok.value().host == "media.example.com");
    REQUIRE(ok.value().port == 8443);
    const std::string redacted = ok.value().redactedHostOnly();
    REQUIRE(redacted == "https://media.example.com:8443");
    REQUIRE(redacted.find("SECRET_TOKEN") == std::string::npos);
}

TEST_CASE("Slice 108: NetworkStreamPolicy consent, safe mpv options, and local HTTP server",
          "[playback][network_stream]") {
    NetworkStreamPolicy policy;
    const auto httpUrl = NetworkUrl::parse("http://127.0.0.1:8080/live.ts").value();
    const auto httpsUrl = NetworkUrl::parse("https://stream.local/video.mp4").value();

    // Off-by-default: both require confirmation.
    REQUIRE(policy.requiresConfirmation(httpUrl));
    REQUIRE(policy.requiresConfirmation(httpsUrl));

    policy.confirmHostForSession("127.0.0.1");
    REQUIRE_FALSE(policy.requiresConfirmation(httpUrl));
    REQUIRE(policy.requiresConfirmation(httpsUrl));

    policy.setAlwaysAllowHttps(true);
    REQUIRE_FALSE(policy.requiresConfirmation(httpsUrl));

    // Safe engine options.
    const auto opts = NetworkStreamPolicy::mpvNetworkOptions();
    auto findOpt = [&](std::string_view key) -> std::string {
        for (const auto& [k, v] : opts) {
            if (k == key) {
                return v;
            }
        }
        return {};
    };
    REQUIRE(findOpt("tls-verify") == "yes");
    REQUIRE(findOpt("ytdl") == "no");
    REQUIRE(findOpt("network-timeout") == "10");

    REQUIRE(NetworkStreamPolicy::classifyHttpStatus(404) ==
            NetworkStreamErrorKind::HttpClientError);
    REQUIRE(NetworkStreamPolicy::classifyHttpStatus(503) ==
            NetworkStreamErrorKind::HttpServerError);

    // Local loopback TCP server smoke (no internet).
    int argc = 0;
    QCoreApplication app(argc, nullptr);
    QTcpServer server;
    REQUIRE(server.listen(QHostAddress::LocalHost, 0));
    const auto localUrl =
        NetworkUrl::parse("http://127.0.0.1:" + std::to_string(server.serverPort()) + "/clip.mp4");
    REQUIRE(localUrl.isOk());

    QTcpSocket client;
    client.connectToHost(QHostAddress::LocalHost, server.serverPort());
    REQUIRE(client.waitForConnected(2000));
    REQUIRE(server.waitForNewConnection(2000));
    auto* conn = server.nextPendingConnection();
    REQUIRE(conn != nullptr);
    conn->write("HTTP/1.1 200 OK\r\nContent-Length: 4\r\n\r\nDATA");
    conn->flush();
    REQUIRE(client.waitForReadyRead(2000));
    const QByteArray reply = client.readAll();
    REQUIRE(reply.contains("200 OK"));
}
