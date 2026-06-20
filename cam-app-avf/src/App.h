#pragma once
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <string>
#include <atomic>
#include <mutex>
#include <chrono>
#include "Camera/AVCamera.h"
#include "Renderer/Renderer.h"
#include "Renderer/Texture.h"
#include "UI/UI.h"
#include "Capture/AVRecorder.h"
#include "Capture/AVSnapshot.h"
#include "Core/Frame.h"

class App {
public:
  App();
  ~App();

  bool init(int width = 1280, int height = 720, const char* title = "Camera App");
  void run();
  void shutdown();

private:
  void frame_callback(Frame frame);
  void update_texture();
  void handle_ui();
  void apply_color_adjustments();
  bool open_camera();

  static void glfw_error_callback(int error, const char* desc);
  static void glfw_resize_callback(GLFWwindow* win, int w, int h);

  GLFWwindow* m_window = nullptr;
  Renderer m_renderer;
  AVCamera m_camera;
  UI m_ui;
  AVRecorder m_recorder;
  AVSnapshot m_snapshot;

  Texture m_texture;
  Frame m_latest_frame;
  std::mutex m_frame_mutex;

  bool m_camera_active = false;
  int m_frame_count = 0;
  float m_display_fps = 0.0f;

  bool m_recording = false;
  bool m_has_frame = false;

  // Recording frame throttling
  std::chrono::steady_clock::time_point m_last_record_time;
  double m_record_fps = 30.0;
};
