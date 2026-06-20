#pragma once
#include <string>
#include <thread>
#include <atomic>
#include <functional>
#include <opencv2/videoio.hpp>
#include "Core/Frame.h"
#include "Core/SafeQueue.h"

struct CameraInfo {
  int width = 640;
  int height = 480;
  double fps = 30.0;
  double brightness = 0.0;
  double contrast = 0.0;
  double exposure = 0.0;
  double gain = 0.0;
};

struct CameraCapabilities {
  bool brightness = false;
  bool contrast = false;
  bool exposure = false;
  bool gain = false;
  bool resolution = false;
  bool fps = false;

  double min_brightness = 0.0, max_brightness = 1.0;
  double min_contrast = 0.0, max_contrast = 1.0;
  double min_exposure = -1.0, max_exposure = 1.0;
  double min_gain = 0.0, max_gain = 1.0;
};

class CameraDevice {
public:
  using FrameCallback = std::function<void(Frame)>;

  CameraDevice();
  ~CameraDevice();

  bool open(int device_id = 0);
  void close();
  bool is_open() const;

  void set_frame_callback(FrameCallback cb);

  void set_brightness(double val);
  void set_contrast(double val);
  void set_exposure(double val);
  void set_gain(double val);
  void set_resolution(int w, int h);
  void set_fps(double fps);

  CameraInfo get_info() const;
  CameraCapabilities get_capabilities() const;

  void start_capture();
  void stop_capture();

private:
  void capture_loop();

  cv::VideoCapture m_cap;
  std::thread m_thread;
  std::atomic<bool> m_running{false};
  std::atomic<bool> m_open{false};
  int m_device_id = 0;

  FrameCallback m_callback;

  CameraInfo m_info;
  CameraCapabilities m_caps;

  mutable std::mutex m_info_mutex;
};
