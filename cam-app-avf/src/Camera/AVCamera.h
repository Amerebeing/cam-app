#pragma once
#include <string>
#include <thread>
#include <atomic>
#include <functional>
#include <mutex>
#include "Core/Frame.h"

struct AVCameraInfo {
  int width = 640;
  int height = 480;
  double fps = 30.0;
};

class AVCamera {
public:
  using FrameCallback = std::function<void(Frame)>;

  AVCamera();
  ~AVCamera();

  bool open(int device_id = 0);
  void close();
  bool is_open() const;

  void set_frame_callback(FrameCallback cb);

  void start_capture();
  void stop_capture();

  // AVFoundation controls
  bool has_exposure() const;
  bool has_focus() const;
  bool has_white_balance() const;

  // Exposure — auto or manual (ISO + duration)
  void set_exposure_auto(bool auto_mode);
  bool exposure_auto() const;
  void set_iso(float iso);
  float iso() const;
  float min_iso() const;
  float max_iso() const;
  void set_exposure_duration_sec(float sec);
  float exposure_duration_sec() const;

  // Focus — auto or manual (lens position 0–1)
  void set_focus_auto(bool auto_mode);
  bool focus_auto() const;
  void set_focus_position(float norm);
  float focus_position() const;

  // White balance — auto or manual (temperature)
  void set_white_balance_auto(bool auto_mode);
  bool white_balance_auto() const;
  void set_white_balance_temp(float temp);
  float white_balance_temp() const;

  AVCameraInfo get_info() const;

private:
  void* m_session = nullptr;        // AVCaptureSession*
  void* m_device = nullptr;         // AVCaptureDevice*
  void* m_output = nullptr;         // AVCaptureVideoDataOutput*
  void* m_delegate = nullptr;       // CameraDelegate* (retained, weak-ref by output)

  FrameCallback m_callback;
  AVCameraInfo m_info;
  mutable std::mutex m_info_mutex;
  bool m_open = false;
};
