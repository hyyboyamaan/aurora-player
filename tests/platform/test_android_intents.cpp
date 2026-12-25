#include "aurora/platform/AndroidIntentSanitizer.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace aurora::platform;

TEST_CASE("Slice 072: AndroidIntentSanitizer accepts valid VIEW/SEND and rejects malformed intents",
          "[android_intents]") {
    const auto viewOk = AndroidIntentSanitizer::sanitize(IncomingIntentInput{
        .action = "android.intent.action.VIEW",
        .dataUri = "content://com.android.externalstorage.documents/document/primary%3Amovie.mp4",
        .mimeType = "video/mp4",
        .historyEnabled = false,
    });
    REQUIRE(viewOk.accepted);
    REQUIRE(viewOk.action == AndroidIntentAction::View);
    REQUIRE(!viewOk.shouldPersistPermission);

    const auto sendOk = AndroidIntentSanitizer::sanitize(IncomingIntentInput{
        .action = "android.intent.action.SEND",
        .streamUri = "content://media/external/audio/12",
        .mimeType = "audio/flac",
        .historyEnabled = true,
    });
    REQUIRE(sendOk.accepted);
    REQUIRE(sendOk.action == AndroidIntentAction::Send);
    REQUIRE(sendOk.shouldPersistPermission);

    // Reject broad or dangerous schemes, traversal, control chars, bad MIME, and unknown actions.
    REQUIRE(!AndroidIntentSanitizer::sanitize(IncomingIntentInput{
                                                  .action = "android.intent.action.VIEW",
                                                  .dataUri = "https://example.com/stream.mp4",
                                                  .mimeType = "video/mp4",
                                              })
                 .accepted);
    REQUIRE(!AndroidIntentSanitizer::sanitize(IncomingIntentInput{
                                                  .action = "android.intent.action.VIEW",
                                                  .dataUri = "intent://host#Intent;end",
                                              })
                 .accepted);
    REQUIRE(!AndroidIntentSanitizer::sanitize(IncomingIntentInput{
                                                  .action = "android.intent.action.VIEW",
                                                  .dataUri = "content://provider/../etc/passwd",
                                              })
                 .accepted);
    REQUIRE(!AndroidIntentSanitizer::sanitize(IncomingIntentInput{
                                                  .action = "android.intent.action.VIEW",
                                                  .dataUri = "content://provider/doc\n--arg",
                                              })
                 .accepted);
    REQUIRE(
        !AndroidIntentSanitizer::sanitize(IncomingIntentInput{
                                              .action = "android.intent.action.VIEW",
                                              .dataUri = "content://provider/doc.apk",
                                              .mimeType = "application/vnd.android.package-archive",
                                          })
             .accepted);
    const std::string hugeUri =
        "content://provider/" + std::string(AndroidIntentSanitizer::kMaxUriLength + 10, 'a');
    REQUIRE(!AndroidIntentSanitizer::sanitize(IncomingIntentInput{
                                                  .action = "android.intent.action.VIEW",
                                                  .dataUri = hugeUri,
                                              })
                 .accepted);
}
