#include "App.h"
#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"
#include <sstream>
#include <iomanip>
#include <ctime>
#include <iostream>
#include <filesystem>

App::App() = default;

App::~App() {
  shutdown();
}

bool App::open_camera() {
  if (m_camera.open(0)) {
    m_camera.set_frame_callback([this](Frame f) { frame_callback(std::move(f)); });
    m_camera.start_capture();
    auto info = m_camera.get_info();
    std::cout << "Camera opened: " << info.width << "x"
              << info.height << std::endl;
    return true;
  }
  return false;
}

bool App::init(int width, int height, const char* title) {
  glfwSetErrorCallback(glfw_error_callback);

  if (!glfwInit()) {
    std::cerr << "GLFW init failed" << std::endl;
    return false;
  }

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

  m_window = glfwCreateWindow(width, height, title, nullptr, nullptr);
  if (!m_window) {
    std::cerr << "Window creation failed" << std::endl;
    glfwTerminate();
    return false;
  }

  glfwMakeContextCurrent(m_window);
  glfwSwapInterval(1);
  glfwSetWindowUserPointer(m_window, this);
  glfwSetFramebufferSizeCallback(m_window, glfw_resize_callback);

  if (glewInit() != GLEW_OK) {
    std::cerr << "GLEW init failed" << std::endl;
    return false;
  }

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::StyleColorsDark();
  ImGui_ImplGlfw_InitForOpenGL(m_window, true);
  ImGui_ImplOpenGL3_Init("#version 410");

  if (!m_renderer.init()) {
    std::cerr << "Renderer init failed" << std::endl;
    return false;
  }

  m_texture.create();

  m_camera_active = open_camera();

  return true;
}

void App::run() {
  auto last_time = std::chrono::steady_clock::now();
  int frame_count = 0;
  float time = 0.0f;

  while (!glfwWindowShouldClose(m_window)) {
    auto now = std::chrono::steady_clock::now();
    float dt = std::chrono::duration<float>(now - last_time).count();
    last_time = now;
    time += dt;
    frame_count++;

    if (dt > 0.0f) {
      m_display_fps = 1.0f / dt;
    }

    glfwPollEvents();

    update_texture();
    handle_ui();
    apply_color_adjustments();

    int fb_w, fb_h;
    glfwGetFramebufferSize(m_window, &fb_w, &fb_h);
    glViewport(0, 0, fb_w, fb_h);

    if (m_has_frame) {
      m_renderer.render_effects_to_fbo(m_texture, time);
      m_renderer.blit_fbo_to_screen(fb_w, fb_h);

      if (m_recording) {
        Frame prev = m_renderer.retrieve_async_readback();
        m_renderer.trigger_async_readback();
        if (!prev.empty()) {
          auto now = std::chrono::steady_clock::now();
          float elapsed = std::chrono::duration<float>(now - m_last_record_time).count();
          if (elapsed >= 1.0f / m_record_fps) {
            m_recorder.push_frame(std::move(prev));
            m_last_record_time = now;
          }
        }
      }
    } else {
      glClear(GL_COLOR_BUFFER_BIT);
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    glfwSwapBuffers(m_window);

    if (m_camera_active && !m_camera.is_open()) {
      std::cerr << "Camera disconnected!" << std::endl;
      m_camera_active = false;
      if (m_recording) {
        m_recorder.stop();
        m_recording = false;
      }
    }

    if (!m_camera_active && !m_camera.is_open()) {
      static auto reconnect_time = std::chrono::steady_clock::now();
      auto elapsed = std::chrono::duration<float>(
          std::chrono::steady_clock::now() - reconnect_time).count();
      if (elapsed > 2.0f) {
        if (open_camera()) {
          m_camera_active = true;
          std::cout << "Camera reconnected" << std::endl;
        }
        reconnect_time = std::chrono::steady_clock::now();
      }
    }
  }
}

void App::shutdown() {
  m_recorder.stop();
  m_camera.stop_capture();
  m_camera.close();

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();

  if (m_window) {
    glfwDestroyWindow(m_window);
    m_window = nullptr;
  }
  glfwTerminate();
}

void App::frame_callback(Frame frame) {
  if (frame.empty()) {
    static bool warned = false;
    if (!warned) { std::cerr << "Empty frame received!" << std::endl; warned = true; }
    return;
  }
  std::lock_guard<std::mutex> lock(m_frame_mutex);
  m_latest_frame = std::move(frame);
}

void App::update_texture() {
  Frame latest;
  {
    std::lock_guard<std::mutex> lock(m_frame_mutex);
    if (m_latest_frame.empty()) return;
    latest = std::move(m_latest_frame);
    m_latest_frame = {};
  }

  static int dbg = 0;
  if (++dbg % 60 == 0)
    std::cout << "Frames processed: " << dbg << " (" << latest.width << "x" << latest.height << ")"
              << std::endl;

  m_texture.upload(latest);
  m_has_frame = true;
  m_frame_count++;
}

void App::apply_color_adjustments() {
  auto ca = m_ui.color_adjustments();
  m_renderer.set_brightness(ca.brightness);
  m_renderer.set_contrast(ca.contrast);
  m_renderer.set_saturation(ca.saturation);
}

void App::handle_ui() {
  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplGlfw_NewFrame();
  ImGui::NewFrame();

  m_ui.render(m_camera, m_renderer, m_recording,
              m_frame_count, m_display_fps,
              m_renderer.effects().current());

  m_ui.sync_effect_params(m_renderer.effects());

  if (m_ui.snapshot_requested()) {
    m_ui.clear_snapshot_request();
    Frame frame = m_renderer.read_fbo_pixels();
    if (!frame.empty()) {
      m_snapshot.save(std::move(frame));
    }
  }

  if (m_ui.recording_requested()) {
    m_ui.clear_recording_request();
    if (m_recording) {
      m_recorder.stop();
      m_recording = false;
    } else {
      auto now = std::chrono::system_clock::now();
      auto t = std::chrono::system_clock::to_time_t(now);
      std::stringstream ss;
      ss << "recordings/rec_"
         << std::put_time(std::localtime(&t), "%Y%m%d_%H%M%S")
         << ".mp4";
      namespace fs = std::filesystem;
      fs::create_directories("recordings");

      auto info = m_camera.get_info();
      m_record_fps = std::max(info.fps, 15.0);
      m_recorder.start(ss.str(), info.width, info.height, m_record_fps);
      m_recording = true;
      m_last_record_time = std::chrono::steady_clock::now();
    }
  }
}

void App::glfw_error_callback(int error, const char* desc) {
  std::cerr << "GLFW error " << error << ": " << desc << std::endl;
}

void App::glfw_resize_callback(GLFWwindow* win, int w, int h) {
  auto* app = (App*)glfwGetWindowUserPointer(win);
  if (app) {
    glViewport(0, 0, w, h);
  }
}
