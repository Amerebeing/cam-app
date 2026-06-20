#import "AVCamera.h"
#import <AVFoundation/AVFoundation.h>
#import <Accelerate/Accelerate.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#include <iostream>

@interface CameraDelegate : NSObject <AVCaptureVideoDataOutputSampleBufferDelegate>
@property (nonatomic, assign) std::function<void(Frame)> callback;
@end

@implementation CameraDelegate

- (void)captureOutput:(AVCaptureOutput*)output
  didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer
  fromConnection:(AVCaptureConnection*)connection {

  if (!self.callback) {
    static bool warned = false;
    if (!warned) { NSLog(@"Delegate: no callback set"); warned = true; }
    return;
  }

  @autoreleasepool {
    CVImageBufferRef imageBuffer = CMSampleBufferGetImageBuffer(sampleBuffer);
    if (!imageBuffer) return;

    CVPixelBufferLockBaseAddress(imageBuffer, kCVPixelBufferLock_ReadOnly);

    size_t width = CVPixelBufferGetWidth(imageBuffer);
    size_t height = CVPixelBufferGetHeight(imageBuffer);
    OSType fmt = CVPixelBufferGetPixelFormatType(imageBuffer);

    static bool fmt_reported = false;
    if (!fmt_reported) {
      NSLog(@"Frame: %zux%zu format=%d (%c%c%c%c)", width, height, (int)fmt,
            (char)(fmt >> 24), (char)(fmt >> 16), (char)(fmt >> 8), (char)fmt);
      std::cerr << "Frame: " << width << "x" << height
                << " format=" << (int)fmt
                << " (" << (char)(fmt >> 24) << (char)(fmt >> 16)
                << (char)(fmt >> 8) << (char)fmt << ")" << std::endl;
      fmt_reported = true;
    }

    Frame frame;
    frame.width = (int)width;
    frame.height = (int)height;
    frame.channels = 3;
    frame.timestamp = std::chrono::steady_clock::now();
    frame.data.resize(width * height * 3);
    bool converted = false;

    if (fmt == kCVPixelFormatType_32BGRA) {
      void* base = CVPixelBufferGetBaseAddress(imageBuffer);
      size_t stride = CVPixelBufferGetBytesPerRow(imageBuffer);
      if (!base) {
        CVPixelBufferUnlockBaseAddress(imageBuffer, kCVPixelBufferLock_ReadOnly);
        return;
      }
      vImage_Buffer src = { base, height, width, stride };
      vImage_Buffer dst = { frame.data.data(), height, width, width * 3 };
      vImageConvert_BGRA8888toRGB888(&src, &dst, kvImageNoFlags);
      converted = true;
    } else if (fmt == kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange ||
               fmt == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange) {
      uint8_t* y_plane = (uint8_t*)CVPixelBufferGetBaseAddressOfPlane(imageBuffer, 0);
      uint8_t* cbcr_plane = (uint8_t*)CVPixelBufferGetBaseAddressOfPlane(imageBuffer, 1);
      size_t y_stride = CVPixelBufferGetBytesPerRowOfPlane(imageBuffer, 0);
      size_t cbcr_stride = CVPixelBufferGetBytesPerRowOfPlane(imageBuffer, 1);
      uint8_t* rgb = frame.data.data();

      if (y_plane && cbcr_plane) {
        for (uint32_t y = 0; y < (uint32_t)height; y++) {
          for (uint32_t x = 0; x < (uint32_t)width; x++) {
            uint32_t yi = y * y_stride + x;
            uint32_t ci = (y / 2) * cbcr_stride + (x / 2) * 2;
            int Y = y_plane[yi];
            int Cb = cbcr_plane[ci] - 128;
            int Cr = cbcr_plane[ci + 1] - 128;

            int r = Y + (int)(1.402f * Cr);
            int g = Y - (int)(0.344f * Cb) - (int)(0.714f * Cr);
            int b = Y + (int)(1.772f * Cb);

            uint32_t di = (y * (uint32_t)width + x) * 3;
            rgb[di + 0] = (uint8_t)(r > 255 ? 255 : r < 0 ? 0 : r);
            rgb[di + 1] = (uint8_t)(g > 255 ? 255 : g < 0 ? 0 : g);
            rgb[di + 2] = (uint8_t)(b > 255 ? 255 : b < 0 ? 0 : b);
          }
        }
        converted = true;
      }
    } else if (fmt == kCVPixelFormatType_422YpCbCr8) {
      uint8_t* base = (uint8_t*)CVPixelBufferGetBaseAddress(imageBuffer);
      size_t stride = CVPixelBufferGetBytesPerRow(imageBuffer);
      if (!base) {
        CVPixelBufferUnlockBaseAddress(imageBuffer, kCVPixelBufferLock_ReadOnly);
        return;
      }
      uint8_t* rgb = frame.data.data();
      for (uint32_t y = 0; y < (uint32_t)height; y++) {
        uint32_t row_off = y * (uint32_t)stride;
        for (uint32_t x = 0; x < (uint32_t)width; x += 2) {
          uint32_t off = row_off + x * 2;
          int Cb = base[off] - 128;
          int Y0 = base[off + 1];
          int Cr = base[off + 2] - 128;
          int Y1 = base[off + 3];
          int r0 = Y0 + (int)(1.402f * Cr);
          int g0 = Y0 - (int)(0.344f * Cb) - (int)(0.714f * Cr);
          int b0 = Y0 + (int)(1.772f * Cb);
          int r1 = Y1 + (int)(1.402f * Cr);
          int g1 = Y1 - (int)(0.344f * Cb) - (int)(0.714f * Cr);
          int b1 = Y1 + (int)(1.772f * Cb);
          uint32_t di0 = (y * (uint32_t)width + x) * 3;
          uint32_t di1 = di0 + 3;
          rgb[di0 + 0] = (uint8_t)(r0 > 255 ? 255 : r0 < 0 ? 0 : r0);
          rgb[di0 + 1] = (uint8_t)(g0 > 255 ? 255 : g0 < 0 ? 0 : g0);
          rgb[di0 + 2] = (uint8_t)(b0 > 255 ? 255 : b0 < 0 ? 0 : b0);
          rgb[di1 + 0] = (uint8_t)(r1 > 255 ? 255 : r1 < 0 ? 0 : r1);
          rgb[di1 + 1] = (uint8_t)(g1 > 255 ? 255 : g1 < 0 ? 0 : g1);
          rgb[di1 + 2] = (uint8_t)(b1 > 255 ? 255 : b1 < 0 ? 0 : b1);
        }
      }
      converted = true;
    }

    CVPixelBufferUnlockBaseAddress(imageBuffer, kCVPixelBufferLock_ReadOnly);

    if (!converted) {
      static bool warned = false;
      if (!warned) {
        std::cerr << "Unhandled pixel format, skipping frame" << std::endl;
        warned = true;
      }
      return;
    }

    self.callback(std::move(frame));
  }
}

@end

AVCamera::AVCamera() = default;
AVCamera::~AVCamera() { close(); }

bool AVCamera::open(int device_id) {
  close();

  AVAuthorizationStatus auth =
    [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo];
  if (auth == AVAuthorizationStatusNotDetermined) {
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block bool granted = false;
    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo
      completionHandler:^(BOOL g) {
        granted = (BOOL)g;
        dispatch_semaphore_signal(sem);
      }];
    dispatch_semaphore_wait(sem, DISPATCH_TIME_FOREVER);
    dispatch_release(sem);
    if (!granted) {
      std::cerr << "Camera access denied by user" << std::endl;
      return false;
    }
  } else if (auth != AVAuthorizationStatusAuthorized) {
    std::cerr << "Camera access not authorized. Go to System Settings → Privacy → Camera."
              << std::endl;
    return false;
  }

  AVCaptureDeviceDiscoverySession* discovery =
    [AVCaptureDeviceDiscoverySession
      discoverySessionWithDeviceTypes:@[AVCaptureDeviceTypeBuiltInWideAngleCamera]
      mediaType:AVMediaTypeVideo
      position:AVCaptureDevicePositionUnspecified];
  NSArray<AVCaptureDevice*>* devices = discovery.devices;

  if (device_id >= (int)[devices count]) {
    std::cerr << "Camera device " << device_id << " not found (found "
              << [devices count] << ")" << std::endl;
    return false;
  }

  AVCaptureDevice* device = [devices[device_id] retain];
  if (!device) {
    std::cerr << "Failed to get camera device" << std::endl;
    return false;
  }

  NSError* error = nil;
  AVCaptureDeviceInput* input =
    [AVCaptureDeviceInput deviceInputWithDevice:device error:&error];
  if (!input) {
    std::cerr << "Failed to create camera input: "
              << [[error localizedDescription] UTF8String] << std::endl;
    [device release];
    return false;
  }

  AVCaptureSession* session = [[AVCaptureSession alloc] init];

  if (![session canAddInput:input]) {
    std::cerr << "Cannot add camera input to session" << std::endl;
    [session release];
    [device release];
    return false;
  }
  [session addInput:input];

  AVCaptureVideoDataOutput* output = [[AVCaptureVideoDataOutput alloc] init];
  output.alwaysDiscardsLateVideoFrames = YES;
  // Let the system choose the format — we handle both BGRA and NV12.

  if (![session canAddOutput:output]) {
    std::cerr << "Cannot add video output to session" << std::endl;
    [output release];
    [session release];
    [device release];
    return false;
  }
  [session addOutput:output];

  AVCaptureConnection* conn = [output connectionWithMediaType:AVMediaTypeVideo];
  if (conn.supportsVideoMirroring) {
    conn.videoMirrored = (device.position == AVCaptureDevicePositionFront);
  }

  [device lockForConfiguration:nil];
  AVFrameRateRange* bestRange = nil;
  for (AVFrameRateRange* range in device.activeFormat.videoSupportedFrameRateRanges) {
    if (!bestRange || range.maxFrameRate > bestRange.maxFrameRate)
      bestRange = range;
  }
  if (bestRange) {
    device.activeVideoMinFrameDuration = bestRange.minFrameDuration;
    device.activeVideoMaxFrameDuration = bestRange.minFrameDuration;
  }
  [device unlockForConfiguration];

  m_device = (void*)device;
  m_session = (void*)session;
  m_output = (void*)output;

  {
    std::lock_guard<std::mutex> lock(m_info_mutex);
    CMVideoDimensions dims = device.activeFormat.formatDescription
      ? CMVideoFormatDescriptionGetDimensions(device.activeFormat.formatDescription)
      : (CMVideoDimensions){0, 0};
    m_info.width = dims.width;
    m_info.height = dims.height;
    m_info.fps = bestRange ? bestRange.maxFrameRate : 30.0;
    std::cout << "Camera opened: " << m_info.width << "x" << m_info.height
              << " @" << m_info.fps << " fps" << std::endl;
  }

  m_open = true;
  return true;
}

void AVCamera::close() {
  stop_capture();
  if (m_open) {
    if (m_output) {
      [(AVCaptureVideoDataOutput*)m_output setSampleBufferDelegate:nil queue:nullptr];
      [(AVCaptureVideoDataOutput*)m_output release];
      m_output = nullptr;
    }
    if (m_delegate) {
      [(id)m_delegate release];
      m_delegate = nullptr;
    }
    if (m_session) {
      [(AVCaptureSession*)m_session release];
      m_session = nullptr;
    }
    if (m_device) {
      [(AVCaptureDevice*)m_device release];
      m_device = nullptr;
    }
    m_open = false;
  }
}

bool AVCamera::is_open() const { return m_open; }

void AVCamera::set_frame_callback(FrameCallback cb) {
  m_callback = std::move(cb);
  if (m_output) {
    // Release previous delegate if any
    if (m_delegate) {
      [(id)m_delegate release];
      m_delegate = nullptr;
    }
    CameraDelegate* delegate = [[CameraDelegate alloc] init];
    delegate.callback = m_callback;
    m_delegate = (void*)[delegate retain];  // output holds weak ref; we keep it alive
    dispatch_queue_t queue = dispatch_queue_create("camera.frame", DISPATCH_QUEUE_SERIAL);
    [(AVCaptureVideoDataOutput*)m_output
      setSampleBufferDelegate:delegate queue:queue];
    // delegate retained above, safe to release this ref (still have m_delegate)
    [delegate release];
    dispatch_release(queue);
  }
}

void AVCamera::start_capture() {
  if (m_session) {
    [(AVCaptureSession*)m_session startRunning];
  }
}

void AVCamera::stop_capture() {
  if (m_session) {
    [(AVCaptureSession*)m_session stopRunning];
  }
}

AVCameraInfo AVCamera::get_info() const {
  std::lock_guard<std::mutex> lock(m_info_mutex);
  return m_info;
}

// --- AVFoundation controls (macOS) ---

static AVCaptureDevice* dev(void* p) {
  return (AVCaptureDevice*)p;
}

bool AVCamera::has_exposure() const { return m_device; }

void AVCamera::set_exposure_auto(bool auto_mode) {
  if (!m_device) return;
  AVCaptureDevice* d = dev(m_device);
  [d lockForConfiguration:nil];
  if (auto_mode) {
    if ([d isExposureModeSupported:AVCaptureExposureModeContinuousAutoExposure])
      d.exposureMode = AVCaptureExposureModeContinuousAutoExposure;
  } else {
    if ([d isExposureModeSupported:AVCaptureExposureModeLocked])
      d.exposureMode = AVCaptureExposureModeLocked;
  }
  [d unlockForConfiguration];
}

bool AVCamera::exposure_auto() const {
  if (!m_device) return true;
  return [dev(m_device) exposureMode] == AVCaptureExposureModeContinuousAutoExposure;
}

void AVCamera::set_iso(float) {}
float AVCamera::iso() const { return 0; }
float AVCamera::min_iso() const { return 0; }
float AVCamera::max_iso() const { return 0; }
void AVCamera::set_exposure_duration_sec(float) {}
float AVCamera::exposure_duration_sec() const { return 0; }

bool AVCamera::has_focus() const { return m_device; }

void AVCamera::set_focus_auto(bool auto_mode) {
  if (!m_device) return;
  AVCaptureDevice* d = dev(m_device);
  [d lockForConfiguration:nil];
  if (auto_mode) {
    if ([d isFocusModeSupported:AVCaptureFocusModeContinuousAutoFocus])
      d.focusMode = AVCaptureFocusModeContinuousAutoFocus;
  } else {
    if ([d isFocusModeSupported:AVCaptureFocusModeLocked])
      d.focusMode = AVCaptureFocusModeLocked;
  }
  [d unlockForConfiguration];
}

bool AVCamera::focus_auto() const {
  if (!m_device) return true;
  return [dev(m_device) focusMode] == AVCaptureFocusModeContinuousAutoFocus;
}

void AVCamera::set_focus_position(float) {}
float AVCamera::focus_position() const { return 0.5f; }

bool AVCamera::has_white_balance() const { return m_device; }

void AVCamera::set_white_balance_auto(bool auto_mode) {
  if (!m_device) return;
  AVCaptureDevice* d = dev(m_device);
  [d lockForConfiguration:nil];
  if (auto_mode) {
    if ([d isWhiteBalanceModeSupported:AVCaptureWhiteBalanceModeContinuousAutoWhiteBalance])
      d.whiteBalanceMode = AVCaptureWhiteBalanceModeContinuousAutoWhiteBalance;
  } else {
    if ([d isWhiteBalanceModeSupported:AVCaptureWhiteBalanceModeLocked])
      d.whiteBalanceMode = AVCaptureWhiteBalanceModeLocked;
  }
  [d unlockForConfiguration];
}

bool AVCamera::white_balance_auto() const {
  if (!m_device) return true;
  return [dev(m_device) whiteBalanceMode] == AVCaptureWhiteBalanceModeContinuousAutoWhiteBalance;
}

void AVCamera::set_white_balance_temp(float) {}
float AVCamera::white_balance_temp() const { return 5000; }
