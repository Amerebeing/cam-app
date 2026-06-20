#import "AVRecorder.h"
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <Accelerate/Accelerate.h>
#include <iostream>

AVRecorder::AVRecorder() = default;
AVRecorder::~AVRecorder() { stop(); }

bool AVRecorder::start(const std::string& filename, int width, int height, double fps) {
  stop();

  m_filename = filename;
  m_width = width;
  m_height = height;
  m_fps = fps;
  m_recording = true;

  m_worker = std::thread(&AVRecorder::worker_loop, this);
  return true;
}

void AVRecorder::stop() {
  if (m_recording) {
    m_recording = false;
    m_queue.set_done();
    if (m_worker.joinable())
      m_worker.join();
  }
}

void AVRecorder::push_frame(Frame frame) {
  if (m_recording) {
    m_queue.push(std::move(frame));
  }
}

void AVRecorder::worker_loop() {
  @autoreleasepool {
    NSString* path = [NSString stringWithUTF8String:m_filename.c_str()];
    NSURL* url = [NSURL fileURLWithPath:path];

    NSError* error = nil;
    AVAssetWriter* writer =
      [[AVAssetWriter alloc] initWithURL:url
                                fileType:AVFileTypeMPEG4
                                   error:&error];
    if (!writer) {
      std::cerr << "AVAssetWriter init failed: "
                << [[error localizedDescription] UTF8String] << std::endl;
      m_recording = false;
      return;
    }

    NSDictionary* settings = @{
      AVVideoCodecKey: AVVideoCodecTypeH264,
      AVVideoWidthKey: @(m_width),
      AVVideoHeightKey: @(m_height),
    };

    AVAssetWriterInput* input =
      [[AVAssetWriterInput alloc] initWithMediaType:AVMediaTypeVideo
                                     outputSettings:settings];
    input.expectsMediaDataInRealTime = YES;

    if (![writer canAddInput:input]) {
      std::cerr << "Cannot add video input to writer" << std::endl;
      [input release];
      [writer release];
      m_recording = false;
      return;
    }
    [writer addInput:input];

    NSDictionary* adaptAttrs = @{
      (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA),
      (id)kCVPixelBufferWidthKey: @(m_width),
      (id)kCVPixelBufferHeightKey: @(m_height),
    };
    AVAssetWriterInputPixelBufferAdaptor* adaptor =
      [[AVAssetWriterInputPixelBufferAdaptor alloc]
        initWithAssetWriterInput:input
        sourcePixelBufferAttributes:adaptAttrs];

    [writer startWriting];
    [writer startSessionAtSourceTime:kCMTimeZero];

    std::cout << "Recording started: " << m_filename << std::endl;

    CMTime pts = kCMTimeZero;
    CMTime frameDuration = CMTimeMake(1, (int32_t)m_fps);

    while (m_recording) {
      Frame frame = m_queue.pop();
      if (!m_recording || frame.empty()) break;

      CVPixelBufferRef pixelBuffer = nullptr;
      CVPixelBufferCreate(kCFAllocatorDefault,
                          frame.width, frame.height,
                          kCVPixelFormatType_32BGRA,
                          nullptr, &pixelBuffer);

      if (pixelBuffer) {
        CVPixelBufferLockBaseAddress(pixelBuffer, 0);
        uint8_t* dst = (uint8_t*)CVPixelBufferGetBaseAddress(pixelBuffer);
        uint8_t* src = frame.data.data();
        size_t src_stride = frame.width * 3;
        size_t dst_stride = CVPixelBufferGetBytesPerRow(pixelBuffer);

        for (int y = 0; y < frame.height; y++) {
          for (int x = 0; x < frame.width; x++) {
            int si = y * src_stride + x * 3;
            int di = y * dst_stride + x * 4;
            dst[di + 0] = src[si + 2];  // B
            dst[di + 1] = src[si + 1];  // G
            dst[di + 2] = src[si + 0];  // R
            dst[di + 3] = 255;           // A
          }
        }

        CVPixelBufferUnlockBaseAddress(pixelBuffer, 0);

        while (!input.isReadyForMoreMediaData && m_recording) {
          std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        if (m_recording) {
          BOOL ok = [adaptor appendPixelBuffer:pixelBuffer
                          withPresentationTime:pts];
          if (!ok) {
            std::cerr << "Failed to append pixel buffer" << std::endl;
          }
        }

        CVPixelBufferRelease(pixelBuffer);
      }

      pts = CMTimeAdd(pts, frameDuration);
    }

    [input markAsFinished];
    [writer finishWritingWithCompletionHandler:^{
      std::cout << "Recording finished: " << m_filename << std::endl;
    }];

    // Wait for finish
    while (writer.status == AVAssetWriterStatusWriting) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    [adaptor release];
    [input release];
    [writer release];
  }
}
