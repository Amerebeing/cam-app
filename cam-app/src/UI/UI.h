#pragma once
#include <string>
#include <functional>
#include "Camera/CameraDevice.h"
#include "Renderer/Effects.h"
#include "imgui.h"

struct UICallbacks {
  std::function<void(EffectType)> on_effect_change;
  std::function<void(const std::string&)> on_snapshot;
  std::function<void(bool)> on_record;
  std::function<void(double)> on_brightness;
  std::function<void(double)> on_contrast;
  std::function<void(double)> on_exposure;
  std::function<void(double)> on_gain;
  std::function<void(int, int)> on_resolution;
  std::function<void(double)> on_fps;
};

class UI {
public:
  UI() = default;

  void render(CameraDevice& camera, Effects& effects, bool recording,
              int frame_count, float fps, EffectType current_effect);

  bool snapshot_requested() const { return m_snapshot_requested; }
  void clear_snapshot_request() { m_snapshot_requested = false; }

  bool recording_requested() const { return m_recording_requested; }
  void clear_recording_request() { m_recording_requested = false; }

  void sync_effect_params(Effects& effects) const;

private:
  void render_control_panel(CameraDevice& camera, Effects& effects,
                            int frame_count, float fps);
  void render_effect_panel(Effects& effects, EffectType current);

  bool m_snapshot_requested = false;
  bool m_recording_requested = false;
  bool m_was_recording = false;

  int m_selected_fx = 0;

  float m_blur_amount = 1.0f;
  float m_sharpen_amount = 1.0f;
  float m_pixel_amount = 32.0f;
};
