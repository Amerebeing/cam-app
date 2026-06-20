# Build Log — Real-Time Camera App

A chronological account of building a real-time camera capture and visualization application on macOS using C++17, OpenGL 4.1, GLSL 4.10, and ImGui — with two variants: an OpenCV-backed version (`cam-app`) and a zero-OpenCV AVFoundation-only version (`cam-app-avf`).

---

## Table of Contents

1. [Project Overview](#1-project-overview)
2. [Phase 1: OpenCV-Based Prototype](#2-phase-1-opencv-based-prototype)
3. [Issue 1: FPS Drop During Recording](#3-issue-1-fps-drop-during-recording)
4. [Issue 2: Slow-Motion Recorded Video](#4-issue-2-slow-motion-recorded-video)
5. [Phase 2: AVFoundation-Only Variant](#5-phase-2-avfoundation-only-variant)
6. [Issue 3: macOS Camera Controls Are Severely Limited](#6-issue-3-macos-camera-controls-are-severely-limited)
7. [Issue 4: macOS Has No Camera Brightness/Contrast/Saturation APIs](#7-issue-4-macos-has-no-camera-brightnesscontrastsaturation-apis)
8. [Issue 5: Black Screen — Part 1: Delegate Deallocated](#8-issue-5-black-screen--part-1-delegate-deallocated)
9. [Issue 6: Black Screen — Part 2: Unhandled Pixel Format](#9-issue-6-black-screen--part-2-unhandled-pixel-format)
10. [Issue 7: NV12 — Planar Pixel Buffer Gotchas](#10-issue-7-nv12--planar-pixel-buffer-gotchas)
11. [Issue 8: Retina Displays — Framebuffer Size vs Window Size](#11-issue-8-retina-displays--framebuffer-size-vs-window-size)
12. [Issue 9: Code Signing & Camera Permission on macOS](#12-issue-9-code-signing--camera-permission-on-macos)
13. [Issue 10: GLSL Version on macOS](#13-issue-10-glsl-version-on-macos)
14. [Threading Architecture](#14-threading-architecture)
15. [Current Status](#15-current-status)

---

## 1. Project Overview

### Goal
Build a desktop application that:
- Captures live webcam feed
- Displays it with real-time GLSL shader effects
- Offers camera controls (exposure, focus, brightness, contrast)
- Supports snapshot (PNG) and recording (MP4/H.264)
- Handles camera disconnection gracefully
- Remains fully responsive under recording load

### Constraints
- **Language**: C++17
- **Graphics**: OpenGL 4.1 (macOS limit), GLSL 4.10
- **Windowing**: GLFW
- **UI**: Dear ImGui
- **Build**: CMake
- **Platform**: macOS (Apple Clang 17, Homebrew)

### Two Variants

| Variant | Camera | Recording | Snapshot |
|---------|--------|-----------|----------|
| `cam-app/` | OpenCV `cv::VideoCapture` | OpenCV `cv::VideoWriter` | OpenCV `cv::imwrite` |
| `cam-app-avf/` | AVFoundation `AVCaptureSession` | AVFoundation `AVAssetWriter` | Core Graphics `CGImageDestination` |

Both share identical Renderer (FBO/PBO/effects), UI (ImGui), Core (Frame/SafeQueue), and Shader code.

---

## 2. Phase 1: OpenCV-Based Prototype

The initial `cam-app` used OpenCV for everything — capture, recording, snapshots, camera controls — because it is the fastest path to a working prototype.

### Camera Capture Thread (`CameraDevice.cpp`)

A dedicated `std::thread` runs a capture loop:
```cpp
void capture_loop() {
    cv::Mat bgr;
    while (m_running) {
        if (m_cap.read(bgr)) {
            cv::Mat rgb;
            cv::cvtColor(bgr, rgb, cv::COLOR_BGR2RGB);
            Frame f = { rgb.cols, rgb.rows, 3, ... };
            memcpy(f.data.data(), rgb.data, rgb.total() * rgb.elemSize());
            m_callback(std::move(f));
        }
    }
}
```

The frame is pushed to the main thread through a mutex-protected swap (`m_latest_frame`).

### Architecture at This Point

```
Camera Thread → mutex-locked Frame swap → Main Thread
    ↓ upload to OpenGL texture
    ↓ FBO → Effects shader → blit to screen
    ↓ PBO async readback → Recorder thread → MP4 file
    ↓ glReadPixels → Snapshot thread → PNG file
```

This worked well — until recording was enabled.

---

## 3. Issue 1: FPS Drop During Recording

### Symptom
When recording starts, the display FPS drops from ~60 to ~20. The UI becomes sluggish.

### Root Cause
The recording reads pixels back from the GPU to CPU every frame:

```cpp
// Naive approach — BLOCKING!
std::vector<uint8_t> pixels(w * h * 3);
glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
```

`glReadPixels` is a **synchronous** GPU→CPU transfer. It stalls the render pipeline until all pending GPU commands complete and the pixel data is available. At 1920×1080, this takes 5–15ms per frame — the equivalent of dropping 30–50% of frames.

### Solution: PBO Double-Buffering

**Pixel Buffer Objects** allow asynchronous GPU→CPU transfers. Two PBOs are alternated:

```
Frame N:        glReadPixels(..., PBO_A)    ← GPU writes to PBO (async)
Frame N+1:  CPU ← glMapBuffer(PBO_A)        ← non-blocking (data already there)
                glReadPixels(..., PBO_B)    ← next async readback
Frame N+2: CPU ← glMapBuffer(PBO_B)
                glReadPixels(..., PBO_A)    ← ping-pong
```

Key code in `Renderer::trigger_async_readback()`:

```cpp
glBindBuffer(GL_PIXEL_PACK_BUFFER, m_pbo[m_pbo_write_idx]);
glReadPixels(0, 0, m_fbo_width, m_fbo_height, GL_RGB, GL_UNSIGNED_BYTE, 0);
glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
```

And `retrieve_async_readback()`:

```cpp
glBindBuffer(GL_PIXEL_PACK_BUFFER, m_pbo[m_pbo_read_idx]);
void* ptr = glMapBuffer(GL_PIXEL_PACK_BUFFER, GL_READ_ONLY);
if (ptr) { memcpy(frame.data.data(), ptr, size); glUnmapBuffer(...); }
std::swap(m_pbo_read_idx, m_pbo_write_idx);
```

This introduces a **one-frame latency** (the frame you see on screen is the one being read back) but eliminates the FPS drop entirely. The GPU completes the readback in the background while the CPU continues rendering the next frame.

### Trade-off
- **Pro**: Zero FPS impact during recording
- **Con**: One frame of latency between displayed content and recorded content (imperceptible for real-time video)
- **Con**: Two PBOs = 2× GPU memory for readback

---

## 4. Issue 2: Slow-Motion Recorded Video

### Symptom
Recorded video plays back in slow motion. A 10-second recording produces a 30-second video.

### Root Cause
The PBO readback was polled every render loop iteration (~0.016s = 60 Hz push rate), but the camera captures at 30 fps. The recorder's `SafeQueue` received frames at 60 fps, and `cv::VideoWriter` encoded them all at the configured 30 fps — duplicating every frame, effectively halving playback speed.

```cpp
// BUG: Pushes every render frame
Frame f = m_renderer.retrieve_async_readback();
m_recorder.push_frame(std::move(f));
m_renderer.trigger_async_readback();
```

### Solution: Wall-Clock Throttle

Track `m_last_record_time` and only push when the elapsed time exceeds the camera's frame interval:

```cpp
auto now = std::chrono::steady_clock::now();
float elapsed = std::chrono::duration<float>(now - m_last_record_time).count();
if (elapsed >= 1.0f / m_record_fps) {
    m_recorder.push_frame(std::move(prev));
    m_last_record_time = now;
}
```

`m_record_fps` is set to `max(camera_fps, 15.0)` to avoid recording faster than the camera captures.

### Why This Fixes It
The recorder now receives one frame per camera frame interval. Since the display runs at 60 fps and the camera at 30 fps, we skip every other PBO readback result — which is fine because the PBO just holds stale data from the previous frame.

---

## 5. Phase 2: AVFoundation-Only Variant

### Motivation
The OpenCV dependency was convenient but heavyweight. The task required demonstrating native platform integration. AVFoundation is the "right way" on macOS.

### New Files Created

```
cam-app-avf/src/
  Camera/AVCamera.h/.mm     — AVFoundation capture
  Capture/AVRecorder.h/.mm  — AVAssetWriter H.264 recording
  Capture/AVSnapshot.h/.mm  — Core Graphics PNG snapshot
```

### AVCamera Architecture

```
AVCaptureDevice (physical camera)
  → AVCaptureDeviceInput
    → AVCaptureSession
      → AVCaptureVideoDataOutput
        → CameraDelegate (ObjC)
          → didOutputSampleBuffer:
            → pixel format conversion
              → std::function<void(Frame)> callback
                → App::frame_callback()
```

### AVRecorder Architecture

```
App main thread: push_frame(Frame)
  → SafeQueue<Frame>
    → Worker thread:
      → RGB→BGRA conversion
        → CVPixelBuffer creation
          → AVAssetWriterInputPixelBufferAdaptor append
```

### AVSnapshot Architecture

Each snapshot spawns a fire-and-forget thread:
```
App main thread: save(Frame)
  → std::thread([frame] {
      → CGDataProvider from raw RGB bytes
        → CGImageCreate (width, height, 8, 24, width*3, rgbColorSpace)
          → CGImageDestination (file URL, kUTTypePNG)
            → CGImageDestinationFinalize
    }).detach()
```

---

## 6. Issue 3: macOS Camera Controls Are Severely Limited

### Symptom
Setting `ISO`, `lensPosition`, or `deviceWhiteBalanceGains` fails to compile on macOS: `API_UNAVAILABLE(macos)`.

### Root Cause
These AVFoundation APIs are **iOS/macCatalyst only**. On macOS, exposure control is limited to auto↔lock toggles:

| Feature | iOS | macOS |
|---------|-----|-------|
| `AVCaptureExposureModeContinuousAutoExposure` | ✓ | ✓ |
| `AVCaptureExposureModeLocked` | ✓ | ✓ |
| `setExposureModeCustomWithDuration:ISO:` | ✓ | ❌ |
| `ISO` property | ✓ | ❌ |
| `lensPosition` property | ✓ | ❌ |
| `deviceWhiteBalanceGains` | ✓ | ❌ |

### Solution
Expose only what macOS supports:

```objc
void set_exposure_auto(bool auto_mode) {
    [device lockForConfiguration:nil];
    if (auto_mode) {
        if ([device isExposureModeSupported:AVCaptureExposureModeContinuousAutoExposure])
            device.exposureMode = AVCaptureExposureModeContinuousAutoExposure;
    } else {
        if ([device isExposureModeSupported:AVCaptureExposureModeLocked])
            device.exposureMode = AVCaptureExposureModeLocked;
    }
    [device unlockForConfiguration];
}
```

Manual ISO, exposure duration, focus position, and white-balance temperature setters are declared in the header (to avoid conditional compilation in App/UI code) but are **stubbed as no-ops** at compile time.

---

## 7. Issue 4: macOS Has No Camera Brightness/Contrast/Saturation APIs

### Symptom
OpenCV's `cv::VideoCapture::set(CAP_PROP_BRIGHTNESS, ...)` silently succeeds but does nothing on the built-in FaceTime camera.

### Root Cause
OpenCV's macOS backend delegates to AVFoundation, which does not expose brightness/contrast/saturation as camera properties. These are typically applied as image processing stages, not camera sensor settings.

### Solution: GLSL Display Shader

Instead of camera properties, apply brightness/contrast/saturation as a **final color adjustment pass** during the blit-to-screen operation:

```glsl
// display.fs
uniform float u_brightness;  // [-0.5, 0.5]
uniform float u_contrast;    // [0.0, 3.0]
uniform float u_saturation;  // [0.0, 3.0]

vec3 c = color.rgb + u_brightness;
c = (c - 0.5) * u_contrast + 0.5;
float luma = dot(c, vec3(0.299, 0.587, 0.114));
c = mix(vec3(luma), c, u_saturation);
```

This approach:
- Works on **any** camera regardless of hardware capabilities
- Is **pixel-format independent** (applied after conversion)
- Costs essentially zero (one fragment shader pass on the already-rendered FBO)
- Can be animated/changed in real-time without touching camera hardware

The OpenCV variant does not have this — it relies on camera hardware controls that silently fail.

### Trade-off
- The adjustments affect display only, not the recorded/snapshotted frame (which reads from the FBO before the display pass). This is arguably correct — you record what the camera actually sees, not what the monitor shows.

---

## 8. Issue 5: Black Screen — Part 1: Delegate Deallocated

### Symptom
Camera green light turns on. The FPS counter shows 60 (render loop speed). But the camera view is black. No "Frame:" log appears.

### Root Cause
The `CameraDelegate` (ObjC object) was created and immediately released:

```objc
void AVCamera::set_frame_callback(FrameCallback cb) {
    CameraDelegate* delegate = [[CameraDelegate alloc] init];
    delegate.callback = m_callback;
    dispatch_queue_t queue = dispatch_queue_create("camera.frame", DISPATCH_QUEUE_SERIAL);
    [(AVCaptureVideoDataOutput*)m_output
        setSampleBufferDelegate:delegate queue:queue];
    [delegate release];       // ← BUG: delegate released immediately
    dispatch_release(queue);
}
```

According to Apple's documentation, `AVCaptureVideoDataOutput` holds a **weak reference** (assign, not retain) to its delegate. When we released the delegate, it was deallocated. The output's delegate pointer became dangling — `captureOutput:didOutputSampleBuffer:` was never called.

### Solution: Store Delegate as Class Member

Keep the delegate alive for the lifetime of the camera:

```cpp
// AVCamera.h
void* m_delegate = nullptr;  // CameraDelegate*, retained by us

// AVCamera.mm
void AVCamera::set_frame_callback(FrameCallback cb) {
    CameraDelegate* delegate = [[CameraDelegate alloc] init];
    delegate.callback = m_callback;
    m_delegate = (void*)[delegate retain];  // Extra retain — we own it now
    [(AVCaptureVideoDataOutput*)m_output setSampleBufferDelegate:delegate queue:queue];
    [delegate release];  // Release the alloc-init balance (still alive via retain)
}

void AVCamera::close() {
    [(AVCaptureVideoDataOutput*)m_output setSampleBufferDelegate:nil queue:nullptr];
    [(id)m_delegate release];
    m_delegate = nullptr;
}
```

### Key Learning
When using Objective-C objects as delegates for AVFoundation (or any Apple framework), **you must keep a strong reference** to the delegate yourself. The framework only holds a weak reference to avoid circular retain cycles.

---

## 9. Issue 6: Black Screen — Part 2: Unhandled Pixel Format

### Symptom
Camera green light is on. Delegate is called (confirmed via `NSLog`). Frame data is allocated. But the screen is black.

Terminal output after adding format logging:
```
Frame: 1920x1080 format=846624121 (2vuy)
Unhandled pixel format, skipping frame
```

### Root Cause
The macOS FaceTime HD camera delivers frames in **`kCVPixelFormatType_422YpCbCr8` (`2vuy`)** — packed UYVY 4:2:2 — regardless of what `videoSettings` requests.

The original code only handled:
- `kCVPixelFormatType_32BGRA` — via `vImageConvert_BGRA8888toRGB888`
- `kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange` — via manual BT.601 loop

`2vuy` fell through to the unhandled branch, and the frame was skipped.

### Solution: Add UYVY Converter

`2vuy` (UYVY) is a packed 4:2:2 format. Each 4-byte group represents 2 pixels:

```
Byte:   [0]    [1]    [2]    [3]
       Cb/U   Y0     Cr/V   Y1
       ←--- pixel 0 --→ ←--- pixel 1 --→
```

Both pixels share the same chroma (Cb, Cr). The conversion uses the same BT.601 coefficients:

```cpp
for (uint32_t y = 0; y < height; y++) {
    for (uint32_t x = 0; x < width; x += 2) {
        uint32_t off = y * stride + x * 2;
        int Cb = base[off] - 128;
        int Y0 = base[off + 1];
        int Cr = base[off + 2] - 128;
        int Y1 = base[off + 3];

        // BT.601 for pixel 0 and pixel 1 (same Cb, Cr)
        int r0 = Y0 + (int)(1.402f * Cr);
        int g0 = Y0 - (int)(0.344f * Cb) - (int)(0.714f * Cr);
        int b0 = Y0 + (int)(1.772f * Cb);
        // ... same for Y1
    }
}
```

### Why `videoSettings` Didn't Help
Setting `output.videoSettings` to force NV12 or BGRA was silently ignored by the FaceTime camera. macOS cameras sometimes only support their native pixel format. The robust solution is to **detect the actual format and handle it**, rather than fighting the driver.

### Supported Formats Now

| FourCC | Name | Handling |
|--------|------|----------|
| `BGRA` | 32BGRA | `vImageConvert_BGRA8888toRGB888` (Accelerate) |
| `420v` | NV12 video range | Manual BT.601 loop |
| `420f` | NV12 full range | Manual BT.601 loop |
| `2vuy` | UYVY 4:2:2 | Manual BT.601 loop (2 pixels per 4 bytes) |

---

## 10. Issue 7: NV12 — Planar Pixel Buffer Gotchas

### Symptom
When the camera delivered NV12 (`420v`/`420f`), `CVPixelBufferGetBaseAddress()` returned `NULL`.

### Root Cause
NV12 is a **bi-planar** format. The Y plane and CbCr plane are separate regions in memory, not a single contiguous buffer. `CVPixelBufferGetBaseAddress()` only works for non-planar (packed) formats like BGRA or 2vuy.

### Solution: Plane-Access Functions

```cpp
// For planar formats, use the plane-specific accessors:
uint8_t* y_plane = (uint8_t*)CVPixelBufferGetBaseAddressOfPlane(imageBuffer, 0);
uint8_t* cbcr_plane = (uint8_t*)CVPixelBufferGetBaseAddressOfPlane(imageBuffer, 1);
size_t y_stride = CVPixelBufferGetBytesPerRowOfPlane(imageBuffer, 0);
size_t cbcr_stride = CVPixelBufferGetBytesPerRowOfPlane(imageBuffer, 1);
```

Each pixel at (x, y) maps to:
- **Y**: `y_plane[y * y_stride + x]`
- **Cb, Cr**: `cbcr_plane[(y/2) * cbcr_stride + (x/2) * 2]` (interleaved Cb, Cr at half resolution)

### Key Learning
Always check `CVPixelBufferIsPlanar()` and branch accordingly. For planar formats, never use `CVPixelBufferGetBaseAddress()`.

---

## 11. Issue 8: Retina Displays — Framebuffer Size vs Window Size

### Symptom
The camera image was cropped or positioned incorrectly on Retina Macs.

### Root Cause
On Retina displays, `glfwGetWindowSize()` returns the size in **points** (logical pixels), but `glfwGetFramebufferSize()` returns the size in **physical pixels** (2× points on Retina). Using window size for `glViewport()` or `glBlitFramebuffer()` results in rendering only to the top-left quarter of the window.

### Solution
Always use `glfwGetFramebufferSize()` for all OpenGL operations:

```cpp
int fb_w, fb_h;
glfwGetFramebufferSize(m_window, &fb_w, &fb_h);
glViewport(0, 0, fb_w, fb_h);
glBlitFramebuffer(0, 0, fb_w, fb_h, 0, 0, fb_w, fb_h, ...);
```

This is also true for mouse coordinate → framebuffer coordinate mapping in UI interactions.

---

## 12. Issue 9: Code Signing & Camera Permission on macOS

### Symptom
Camera access dialog never appeared. The app launched but the camera remained inaccessible.

### Root Cause
macOS requires:
1. **`NSCameraUsageDescription`** in `Info.plist` for camera permission
2. **Code signing** or at least a valid `.app` bundle structure for the system to trust the permission dialog

Without `Info.plist`, `requestAccessForMediaType:` returns an error silently.

### Solution

**Info.plist** (embedded in the `.app` bundle):
```xml
<key>NSCameraUsageDescription</key>
<string>Camera access is required for live video capture</string>
```

**CMakeLists.txt** configured to build a macOS `.app` bundle:
```cmake
set_target_properties(cam_app PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/Info.plist
)
```

The camera permission flow:
1. Check `[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo]`
2. If `NotDetermined`, call `requestAccessForMediaType:completionHandler:` (blocks via dispatch semaphore)
3. If `Denied`/`Restricted`, print instructions to grant permission in System Settings

### On First Launch
The user sees a system dialog: *"cam_app wants to access the camera"*. The app blocks until the user responds. Without the `.app` bundle structure, the dialog may not appear at all.

---

## 13. Issue 10: GLSL Version on macOS

### Symptom
Shaders using `#version 420` or later failed to compile.

### Root Cause
macOS OpenGL 4.1 is the highest supported version (Apple deprecated OpenGL in 2018). GLSL version is limited to **4.10**:

```glsl
#version 410 core    ← maximum on macOS
```

Features not available in GLSL 4.10:
- Shader storage buffer objects (SSBO)
- Image load/store
- Separate shader objects
- Direct X11 compatibility (not relevant)

### Solution
Use `#version 410` for all shaders. The effects and display shaders only use basic features (texture lookups, arithmetic, uniforms) which are all available in 4.10.

```cpp
static const char* kVertSrc = R"(
#version 410 core
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
out vec2 v_uv;
void main() {
    gl_Position = vec4(a_pos, 0.0, 1.0);
    v_uv = a_uv;
})";
```

### Note
On modern macOS, OpenGL 4.1 is implemented on top of Metal (Apple's graphics framework). This adds some driver overhead but is transparent to the application.

---

## 14. Threading Architecture

### Thread Count: Up to 5

| Thread | Purpose | Lifetime |
|--------|---------|----------|
| **Main thread** | GLFW event loop, OpenGL rendering, ImGui UI | Entire app lifetime |
| **Camera thread** | OpenCV capture loop (`cam-app`) or AVFoundation serial dispatch queue (`cam-app-avf`) | While camera is open |
| **Recorder worker** | Pulls frames from `SafeQueue`, encodes to H.264 | While recording |
| **Snapshot worker** | (OpenCV only) Processes jobs from `SafeQueue` | Entire app lifetime |
| **Snapshot thread** | (AVFoundation only) Fire-and-forget for each PNG save | Per snapshot |

### Data Flow

```
           ┌──────────────────────────────────────────────┐
           │               Camera Thread                   │
           │  (cv::VideoCapture loop / AVFoundation queue) │
           │    → Convert pixel format (YUV/BGRA → RGB)   │
           │    → Frame{width, height, data[], timestamp} │
           └──────────────┬───────────────────────────────┘
                          │ mutex-protected swap
                          ▼
           ┌──────────────────────────────────────────────┐
           │               Main Thread                     │
           │  → upload Frame to OpenGL Texture            │
           │  → render FBO → effects shader               │
           │  → blit FBO to screen (with color adjust)    │
           │  → PBO async readback (if recording)         │
           └──┬───────────────┬───────────────────────────┘
              │               │
              │ SafeQueue     │ SafeQueue / detach thread
              ▼               ▼
     ┌────────────────┐  ┌────────────────┐
     │ Recorder Worker │  │ Snapshot Worker│
     │ (AVAssetWriter) │  │ (CGImage/OpenCV)│
     │   → MP4 file    │  │   → PNG file   │
     └────────────────┘  └────────────────┘
```

### SafeQueue

`SafeQueue<T>` is the central concurrency primitive:

```cpp
template <typename T>
class SafeQueue {
    void push(T item);         // Lock + notify_one
    T pop();                   // Block until item or done
    std::optional<T> try_pop();// Non-blocking
    void set_done();           // Signal all waiters to exit
    void clear();              // Discard pending items
};
```

Used for:
- **Recorder**: `SafeQueue<Frame>` — main thread pushes, worker thread pops
- **Snapshot (OpenCV)**: `SafeQueue<Job>` — main thread pushes, worker pops and writes to disk
- **Frame transfer (OpenCV camera)**: Mutex-protected single `Frame` swap (not a queue — only need latest frame)

### Thread Safety Considerations

| Component | Thread Safety Strategy |
|-----------|----------------------|
| Frame transfer (camera→main) | `std::mutex` protecting a single `Frame` swap |
| Frame upload to OpenGL | Main thread only (OpenGL context affinity) |
| Renderer (FBO, PBO, blit) | Main thread only |
| ImGui UI | Main thread only |
| Recorder queue | `SafeQueue` with mutex + condition variable |
| Snapshot queue (OpenCV) | `SafeQueue` with mutex + condition variable |
| Snapshot (AVFoundation) | Fire-and-forget thread (no shared state after creation) |
| Camera info (`AVCameraInfo`) | `std::mutex` for reads/writes across threads |

---

## 15. Current Status

### Working
- [x] Live camera display at 60 fps (both variants)
- [x] Recording (MP4/H.264) with no FPS drop (PBO async readback)
- [x] Snapshots (PNG)
- [x] 8 GLSL shader effects (grayscale, edge, blur, sharpen, sepia, invert, pixelate)
- [x] Display brightness/contrast/saturation shader (AVFoundation variant)
- [x] Auto exposure / focus / white balance toggles (AVFoundation variant)
- [x] Camera reconnection on disconnect
- [x] Permission handling (macOS camera authorization)
- [x] Retina display support

### Not Working / Future Work
- [ ] Manual ISO / exposure duration / focus position / WB temperature on macOS (API unavailable)
- [ ] Windows support (needs `opengl32.lib` in CMake, potential pixel format differences)
- [ ] Multiple camera support (currently hardcoded to device 0)
- [ ] Audio recording (currently video-only)

### Key File Map

```
cam-app/
├── CMakeLists.txt              — Build config, links OpenCV/GLFW/GLEW/ImGui
├── src/
│   ├── main.cpp                — Entry point
│   ├── App.h/.cpp              — Main loop, orchestration
│   ├── Camera/
│   │   └── CameraDevice.h/.cpp  — OpenCV capture thread
│   ├── Capture/
│   │   ├── Recorder.h/.cpp     — OpenCV VideoWriter recording
│   │   └── Snapshot.h/.cpp     — OpenCV imwrite snapshot
│   ├── Renderer/
│   │   ├── Renderer.h/.cpp     — FBO/PBO/blit pipeline
│   │   ├── Shader.h/.cpp       — GLSL compile/link helpers
│   │   ├── Texture.h/.cpp      — OpenGL texture upload
│   │   └── Effects.h/.cpp      — 8 shader effects manager
│   ├── UI/
│   │   └── UI.h/.cpp           — ImGui panels
│   └── Core/
│       ├── Frame.h             — RGB frame data struct
│       └── SafeQueue.h         — Thread-safe queue

cam-app-avf/
├── CMakeLists.txt              — Build config, macOS .app bundle
├── Info.plist                  — NSCameraUsageDescription
├── src/
│   ├── main.cpp                — Entry point
│   ├── App.h/.cpp              — Main loop, orchestration
│   ├── Camera/
│   │   └── AVCamera.h/.mm      — AVFoundation capture (ObjC++)
│   ├── Capture/
│   │   ├── AVRecorder.h/.mm    — AVAssetWriter H.264 recording
│   │   └── AVSnapshot.h/.mm    — Core Graphics PNG snapshot
│   ├── Renderer/               — (shared with cam-app)
│   ├── UI/                     — (shared with cam-app)
│   └── Core/                   — (shared with cam-app)
```

---

## Lessons Learned

1. **macOS AVFoundation hides formats in the bit bucket** — always log the actual `kCVPixelBufferPixelFormatTypeKey` before debugging color conversion
2. **`assign` + Objective-C delegates = trouble** — Apple's weak delegate pattern means you must have your own strong reference
3. **macOS cameras ignore `videoSettings`** — handle all common formats (NV12, UYVY, BGRA) rather than fighting the driver
4. **PBO double-buffering is essential** for non-blocking GPU readback; without it, recording halves the frame rate
5. **Throttle recording to camera FPS**, not render FPS, to avoid slow-motion video
6. **GLSL 4.10 is the ceiling on macOS** — verify before writing shaders
7. **Retina makes window size != framebuffer size** — always use `glfwGetFramebufferSize`
8. **Apply color adjustments in shaders** rather than camera hardware — works on all cameras, no hardware dependency
