#import <Foundation/Foundation.h>
#if defined(__APPLE__)
#import <MediaPlayer/MediaPlayer.h>

extern "C" void aurora_macos_publish_now_playing(const char* title, const char* artist,
                                                 double durationSec, double elapsedSec,
                                                 bool playing) {
    @autoreleasepool {
        NSMutableDictionary* info = [NSMutableDictionary dictionary];
        if (title != nullptr) {
            info[MPMediaItemPropertyTitle] = [NSString stringWithUTF8String:title];
        }
        if (artist != nullptr && artist[0] != '\0') {
            info[MPMediaItemPropertyArtist] = [NSString stringWithUTF8String:artist];
        }
        info[MPMediaItemPropertyPlaybackDuration] = @(durationSec);
        info[MPNowPlayingInfoPropertyElapsedPlaybackTime] = @(elapsedSec);
        info[MPNowPlayingInfoPropertyPlaybackRate] = @(playing ? 1.0 : 0.0);
        [[MPNowPlayingInfoCenter defaultCenter] setNowPlayingInfo:info];
    }
}

extern "C" void aurora_macos_clear_now_playing(void) {
    @autoreleasepool {
        [[MPNowPlayingInfoCenter defaultCenter] setNowPlayingInfo:nil];
    }
}
#endif
