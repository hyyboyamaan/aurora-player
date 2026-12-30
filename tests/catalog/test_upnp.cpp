#include "aurora/catalog/UpnpDiscovery.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::catalog;

TEST_CASE("Slice 114: UpnpDiscoveryManager opt-in, socket lifecycle, XML & URL safety",
          "[catalog][upnp]") {
    UpnpDiscoveryManager upnp;
    REQUIRE_FALSE(upnp.discoveryEnabled());
    REQUIRE_FALSE(upnp.isSocketOpen());

    // Disabled by default -> search & parse blocked, sockets closed.
    REQUIRE(upnp.beginLocalSearch("eth0", "192.168.1.0/24").isErr());
    REQUIRE_FALSE(upnp.isSocketOpen());

    upnp.setDiscoveryEnabled(true);
    REQUIRE(upnp.beginLocalSearch("eth0", "192.168.1.0/24").isOk());
    REQUIRE(upnp.isSocketOpen());

    // Public IP rejected.
    REQUIRE(upnp.parseSsdpAndDeviceXml("8.8.8.8", "http://192.168.1.10:8200/desc.xml",
                                       "<root><friendlyName>NAS</friendlyName></root>")
                .isErr());

    // Hostile URL rejected.
    REQUIRE(upnp.parseSsdpAndDeviceXml("192.168.1.10", "file:///etc/passwd",
                                       "<root><friendlyName>NAS</friendlyName></root>")
                .isErr());

    // Billion-laughs / DTD XML rejected.
    const std::string evilXml =
        "<!DOCTYPE lolz [<!ENTITY lol \"lol\">]><root><friendlyName>&lol;</friendlyName></root>";
    REQUIRE(upnp.parseSsdpAndDeviceXml("192.168.1.10", "http://192.168.1.10:8200/desc.xml", evilXml)
                .isErr());

    // Valid LAN device & DIDL-Lite parsing (filters out hostile item URLs).
    const auto dev =
        upnp.parseSsdpAndDeviceXml("192.168.1.10", "http://192.168.1.10:8200/desc.xml",
                                   "<root><device><friendlyName>Living Room "
                                   "NAS</friendlyName><UDN>uuid:123</UDN></device></root>");
    REQUIRE(dev.isOk());
    REQUIRE(dev.value().friendlyName == "Living Room NAS");

    const std::string didl =
        "<DIDL-Lite>"
        "<item><dc:title>Valid Clip</dc:title><res>http://192.168.1.10:8200/clip.mp4</res></item>"
        "<item><dc:title>Evil Clip</dc:title><res>javascript:alert(1)</res></item>"
        "</DIDL-Lite>";
    const auto items = upnp.parseDidlLiteXml(didl);
    REQUIRE(items.isOk());
    REQUIRE(items.value().size() == 1);
    REQUIRE(items.value()[0].title == "Valid Clip");

    // Disabling closes socket state immediately.
    upnp.setDiscoveryEnabled(false);
    REQUIRE_FALSE(upnp.isSocketOpen());
}
