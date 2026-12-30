#include "aurora/domain/playback/StreamingProtocolPolicy.hpp"

#include <QCoreApplication>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::playback;

TEST_CASE("Slice 112: StreamingProtocolPolicy whitelist, RTSP opt-in, and HLS master/live parsing",
          "[playback][protocols]") {
    StreamingProtocolPolicy policy;
    REQUIRE_FALSE(policy.rtspEnabled());
    REQUIRE(policy.isSchemeAllowed("https"));
    REQUIRE_FALSE(policy.isSchemeAllowed("rtsp"));
    REQUIRE_FALSE(policy.isSchemeAllowed("rtmp"));
    REQUIRE(policy.mpvProtocolWhitelist().find("rtsp") == std::string::npos);

    policy.setRtspEnabled(true);
    REQUIRE(policy.isSchemeAllowed("rtsp"));
    REQUIRE(policy.mpvProtocolWhitelist().find("rtsp") != std::string::npos);

    const std::string masterM3u8 = "#EXTM3U\n"
                                   "#EXT-X-STREAM-INF:BANDWIDTH=1200000,RESOLUTION=1280x720\n"
                                   "720p.m3u8\n"
                                   "#EXT-X-STREAM-INF:BANDWIDTH=3000000,RESOLUTION=1920x1080\n"
                                   "1080p.m3u8\n";
    const auto variants = StreamingProtocolPolicy::parseHlsMasterVariants(masterM3u8);
    REQUIRE(variants.size() == 2);
    REQUIRE(variants[0].resolution == "1280x720");
    REQUIRE(variants[1].bandwidthBps == 3000000);
    REQUIRE_FALSE(StreamingProtocolPolicy::isLiveHlsPlaylist(masterM3u8));

    const std::string liveMedia = "#EXTM3U\n#EXTINF:2.0,\nseg1.ts\n";
    const std::string vodMedia = "#EXTM3U\n#EXTINF:2.0,\nseg1.ts\n#EXT-X-ENDLIST\n";
    REQUIRE(StreamingProtocolPolicy::isLiveHlsPlaylist(liveMedia));
    REQUIRE_FALSE(StreamingProtocolPolicy::isLiveHlsPlaylist(vodMedia));

    // Local controlled HLS response smoke (no internet).
    int argc = 0;
    QCoreApplication app(argc, nullptr);
    QTcpServer server;
    REQUIRE(server.listen(QHostAddress::LocalHost, 0));
    QTcpSocket client;
    client.connectToHost(QHostAddress::LocalHost, server.serverPort());
    REQUIRE(client.waitForConnected(2000));
    REQUIRE(server.waitForNewConnection(2000));
    auto* conn = server.nextPendingConnection();
    REQUIRE(conn != nullptr);
    conn->write("HTTP/1.1 200 OK\r\nContent-Type: application/vnd.apple.mpegurl\r\n\r\n");
    conn->write(liveMedia.c_str(), static_cast<qint64>(liveMedia.size()));
    conn->flush();
    REQUIRE(client.waitForReadyRead(2000));
    REQUIRE(client.readAll().contains("#EXTM3U"));
}
