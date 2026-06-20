# Camera App

Real-time camera viewer with GLSL shader effects, recording, and snapshots.

## Build

```sh
brew install glfw glew opencv
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/cam_app
```

## Project Structure

```
src/
  App.h/.cpp          — Main loop, camera reconnect, recording orchestration
  Camera/
    CameraDevice.h/.cpp — OpenCV capture thread + property control
  Renderer/
    Renderer.h/.cpp    — FBO pipeline, PBO async readback for recording
    Shader.h/.cpp      — GLSL compile/link/uniform helpers
    Texture.h/.cpp     — OpenGL texture upload from CPU frames
    Effects.h/.cpp     — 8 shader effects (passthrough, grayscale, edge,
                         blur, sharpen, sepia, invert, pixelate)
  UI/
    UI.h/.cpp          — ImGui panels (camera controls, effects, record)
  Capture/
    Snapshot.h/.cpp    — Async PNG save worker
    Recorder.h/.cpp    — Async MP4 save via OpenCV VideoWriter
  Core/
    Frame.h            — RGB frame data struct
    SafeQueue.h        — Thread-safe producer-consumer queue
third_party/imgui/     — Dear ImGui v1.91.8 (compiled in-tree)
shaders/               — Optional external GLSL sources (embedded strings used)
```

## Architecture

```mermaid
flowchart LR
  Camera -->|Frame| MainThread
  MainThread -->|upload| Texture
  Texture -->|FBO pass| Effects
  Effects -->|blit| Screen
  Effects -->|PBO async read| Recorder
  Effects -->|glReadPixels| Snapshot
```

- **Camera thread** captures frames via OpenCV `videocapture`, pushes them to the main thread via mutex-protected swap.
- **Main thread** uploads to OpenGL texture, renders effects to FBO, blits to screen.
- **Recording** uses double-buffered PBOs for non-blocking GPU→CPU readback. Frames are pushed to a `SafeQueue` and written by a worker thread.
- **Snapshot** uses blocking `glReadPixels` (instant, single frame).
- **Display** uses `glBlitFramebuffer` (zero-copy GPU → screen).

## Key Design Decisions

| Decision | Rationale |
|---|---|
| GLSL 4.10 | macOS OpenGL 4.1 limit; Apple deprecated OpenGL |
| GLSL embedded as C++ raw strings | No runtime file I/O for shaders |
| FBO for effects pipeline | GPU-only processing; readback only for recording/snapshot |
| PBO double-buffering | Async readback eliminates FPS drop during recording |
| Frame throttling on push | Matches recorder frame rate to camera rate (avoids slow-motion) |
| Camera controls always shown | macOS AVFoundation property detection unreliable |
| Retina framebuffer size | `glfwGetFramebufferSize` returns 2× window size on Retina; must use for viewport/blit |

## Shader Effects

1. **Passthrough** — raw camera
2. **Grayscale** — luminance weights
3. **Edge Detection** — Sobel-like kernel
4. **Blur** — box blur (3×3)
5. **Sharpen** — sharpening kernel
6. **Sepia** — sepia tone matrix
7. **Invert** — color inversion
8. **Pixelate** — downsampled block effect

## Controls

- **Effect selector** — dropdown to switch shader
- **Camera controls** — brightness, contrast, gain, exposure, focus (if supported by driver)
- **Snapshot** — saves PNG to `snapshots/`
- **Record** — saves MP4 to `recordings/`

## macOS Notes

- OpenCV `CAP_PROP_BRIGHTNESS` etc. often succeed silently without effect on macOS AVFoundation. Direct AVFoundation integration (deferred) would provide real camera control.
- Retina displays: framebuffer size is 2× window size. Always use `glfwGetFramebufferSize`.
- `glReadPixels` reads bottom-left origin; Y-flip applied for image/video files (top-left origin).

## Known Issues

- Camera property controls may not work on built-in FaceTime cameras (need AVFoundation path).
- Only tested on macOS; Windows build requires adding `opengl32.lib` in CMake.
