#import "AVSnapshot.h"
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#include <iostream>

AVSnapshot::AVSnapshot() = default;

void AVSnapshot::save(Frame frame) {
  std::thread(&AVSnapshot::save_async, this, std::move(frame)).detach();
}

void AVSnapshot::save_async(Frame frame) {
  @autoreleasepool {
    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    char buf[64];
    strftime(buf, sizeof(buf), "snapshots/snap_%Y%m%d_%H%M%S.png",
             std::localtime(&t));
    m_last_file = buf;

    // Ensure directory exists
    NSFileManager* fm = [NSFileManager defaultManager];
    [fm createDirectoryAtPath:@"snapshots"
  withIntermediateDirectories:YES attributes:nil error:nil];

    CGDataProviderRef provider =
      CGDataProviderCreateWithData(nullptr,
        frame.data.data(),
        frame.width * frame.height * 3,
        nullptr);

    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGImageRef image =
      CGImageCreate(frame.width, frame.height, 8, 24,
                    frame.width * 3, cs,
                    kCGBitmapByteOrderDefault,
                    provider, nullptr, NO,
                    kCGRenderingIntentDefault);

    NSString* path = [NSString stringWithUTF8String:m_last_file.c_str()];
    NSURL* url = [NSURL fileURLWithPath:path];
    CGImageDestinationRef dest =
      CGImageDestinationCreateWithURL((__bridge CFURLRef)url,
                                      CFSTR("public.png"), 1, nullptr);
    if (dest) {
      CGImageDestinationAddImage(dest, image, nullptr);
      CGImageDestinationFinalize(dest);
      CFRelease(dest);
      std::cout << "Snapshot saved: " << m_last_file << std::endl;
    }

    CGImageRelease(image);
    CGColorSpaceRelease(cs);
    CGDataProviderRelease(provider);
  }
}
