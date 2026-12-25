#import <Foundation/Foundation.h>

#include "aurora/platform/MacosBookmarks.hpp"

namespace aurora::platform {

class MacosSecurityBookmarkBridge final : public IMacosBookmarkBackend {
  public:
    std::optional<std::string> createBookmarkBase64(std::string_view path) override {
        @autoreleasepool {
            NSString* nsPath = [[NSString alloc] initWithBytes:path.data()
                                                        length:path.size()
                                                      encoding:NSUTF8StringEncoding];
            NSURL* url = [NSURL fileURLWithPath:nsPath];
            NSError* err = nil;
            NSData* data = [url bookmarkDataWithOptions:NSURLBookmarkCreationWithSecurityScope
                         includingResourceValuesForKeys:nil
                                          relativeToURL:nil
                                                  error:&err];
            if (data == nil || err != nil) {
                return std::nullopt;
            }
            NSString* b64 = [data base64EncodedStringWithOptions:0];
            return std::string([b64 UTF8String]);
        }
    }

    BookmarkResolveResult resolveBookmarkBase64(std::string_view bookmarkBase64) override {
        @autoreleasepool {
            NSString* b64 = [[NSString alloc] initWithBytes:bookmarkBase64.data()
                                                     length:bookmarkBase64.size()
                                                   encoding:NSUTF8StringEncoding];
            NSData* data = [[NSData alloc] initWithBase64EncodedString:b64 options:0];
            if (data == nil) {
                return BookmarkResolveResult{.status = BookmarkResolveStatus::RevokedOrMissing,
                                             .promptRepick = true};
            }
            BOOL isStale = NO;
            NSError* err = nil;
            NSURL* url = [NSURL URLByResolvingBookmarkData:data
                                                   options:NSURLBookmarkResolutionWithSecurityScope
                                             relativeToURL:nil
                                       bookmarkDataIsStale:&isStale
                                                     error:&err];
            if (url == nil || err != nil) {
                return BookmarkResolveResult{.status = BookmarkResolveStatus::RevokedOrMissing,
                                             .promptRepick = true};
            }
            BookmarkResolveResult res;
            res.resolvedPath = std::string([[url path] UTF8String]);
            res.status = isStale ? BookmarkResolveStatus::StaleRefreshed
                                 : BookmarkResolveStatus::Ok;
            if (isStale) {
                if (auto refreshed = createBookmarkBase64(res.resolvedPath)) {
                    res.refreshedBookmarkBase64 = *refreshed;
                }
            }
            return res;
        }
    }

    bool startAccessing(std::string_view resolvedPath) override {
        @autoreleasepool {
            NSString* nsPath = [[NSString alloc] initWithBytes:resolvedPath.data()
                                                        length:resolvedPath.size()
                                                      encoding:NSUTF8StringEncoding];
            NSURL* url = [NSURL fileURLWithPath:nsPath];
            return [url startAccessingSecurityScopedResource];
        }
    }

    void stopAccessing(std::string_view resolvedPath) override {
        @autoreleasepool {
            NSString* nsPath = [[NSString alloc] initWithBytes:resolvedPath.data()
                                                        length:resolvedPath.size()
                                                      encoding:NSUTF8StringEncoding];
            NSURL* url = [NSURL fileURLWithPath:nsPath];
            [url stopAccessingSecurityScopedResource];
        }
    }
};

} // namespace aurora::platform
