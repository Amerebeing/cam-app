#include "CameraDevice.h"
#include <opencv2/imgproc.hpp>
#include <iostream>

CameraDevice::CameraDevice() = default;
CameraDevice::~CameraDevice() { close(); }

bool CameraDevice::open(int device_id) {
  close();
  m_device_id = device_id;

  if (!m_cap.open(device_id)) {
    std::cerr << "Failed to open camera " << device_id << std::endl;
    return false;
  }

  m_open = true;

  {
    std::lock_guard<std::mutex> lock(m_info_mutex);
    m_info.width = (int)m_cap.get(cv::CAP_PROP_FRAME_WIDTH);
    m_info.height = (int)m_cap.get(cv::CAP_PROP_FRAME_HEIGHT);
    m_info.fps = m_cap.get(cv::CAP_PROP_FPS);

    // Always show controls. OpenCV's property set/get is unreliable on macOS
    // for detecting actual hardware support — sliders will simply have no
    // effect if the camera doesn't support the property.
    m_caps.brightness = true;
    m_caps.contrast = true;
    m_caps.exposure = true;
    m_caps.gain = true;

    // Read initial values (may fail silently on unsupported properties)
    m_info.brightness = m_cap.get(cv::CAP_PROP_BRIGHTNESS);
    m_info.contrast = m_cap.get(cv::CAP_PROP_CONTRAST);
    m_info.exposure = m_cap.get(cv::CAP_PROP_EXPOSURE);
    m_info.gain = m_cap.get(cv::CAP_PROP_GAIN);
  }

  return true;
}

void CameraDevice::close() {
  stop_capture();
  if (m_open) {
    m_cap.release();
    m_open = false;
  }
}

bool CameraDevice::is_open() const { return m_open; }

void CameraDevice::set_frame_callback(FrameCallback cb) {
  m_callback = std::move(cb);
}

void CameraDevice::start_capture() {
  if (m_running) return;
  m_running = true;
  m_thread = std::thread(&CameraDevice::capture_loop, this);
}

void CameraDevice::stop_capture() {
  if (m_running) {
    m_running = false;
    if (m_thread.joinable())
      m_thread.join();
  }
}

void CameraDevice::capture_loop() {
  cv::Mat bgr;
  Frame frame;

  while (m_running && m_open) {
    if (!m_cap.read(bgr)) {
      std::cerr << "Frame read failed" << std::endl;
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      continue;
    }

    if (bgr.empty()) continue;

    cv::Mat rgb;
    cv::cvtColor(bgr, rgb, cv::COLOR_BGR2RGB);

    frame.width = rgb.cols;
    frame.height = rgb.rows;
    frame.channels = 3;
    frame.data.resize(rgb.total() * 3);
    std::memcpy(frame.data.data(), rgb.data, frame.data.size());
    frame.timestamp = std::chrono::steady_clock::now();

    if (m_callback) {
      m_callback(std::move(frame));
    }
  }
}

void CameraDevice::set_brightness(double val) {
  if (m_open) m_cap.set(cv::CAP_PROP_BRIGHTNESS, val);
  std::lock_guard<std::mutex> lock(m_info_mutex);
  m_info.brightness = val;
}

void CameraDevice::set_contrast(double val) {
  if (m_open) m_cap.set(cv::CAP_PROP_CONTRAST, val);
  std::lock_guard<std::mutex> lock(m_info_mutex);
  m_info.contrast = val;
}

void CameraDevice::set_exposure(double val) {
  if (m_open) m_cap.set(cv::CAP_PROP_EXPOSURE, val);
  std::lock_guard<std::mutex> lock(m_info_mutex);
  m_info.exposure = val;
}

void CameraDevice::set_gain(double val) {
  if (m_open) m_cap.set(cv::CAP_PROP_GAIN, val);
  std::lock_guard<std::mutex> lock(m_info_mutex);
  m_info.gain = val;
}

void CameraDevice::set_resolution(int w, int h) {
  if (m_open) {
    m_cap.set(cv::CAP_PROP_FRAME_WIDTH, w);
    m_cap.set(cv::CAP_PROP_FRAME_HEIGHT, h);
    std::lock_guard<std::mutex> lock(m_info_mutex);
    m_info.width = (int)m_cap.get(cv::CAP_PROP_FRAME_WIDTH);
    m_info.height = (int)m_cap.get(cv::CAP_PROP_FRAME_HEIGHT);
  }
}

void CameraDevice::set_fps(double val) {
  if (m_open) {
    m_cap.set(cv::CAP_PROP_FPS, val);
    std::lock_guard<std::mutex> lock(m_info_mutex);
    m_info.fps = m_cap.get(cv::CAP_PROP_FPS);
  }
}

CameraInfo CameraDevice::get_info() const {
  std::lock_guard<std::mutex> lock(m_info_mutex);
  return m_info;
}

CameraCapabilities CameraDevice::get_capabilities() const {
  std::lock_guard<std::mutex> lock(m_info_mutex);
  return m_caps;
}
