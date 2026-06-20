#pragma once
#include <string>
#include <functional>
#include "Camera/AVCamera.h"
#include "Renderer/Renderer.h"
#include "Renderer/Effects.h"
#include "imgui.h"

struct ColorAdjustments {
  float brightness = 0.0f;
  float contrast = 1.0f;
  float saturation = 1.0f;
};

class UI {
public:
  UI() = default;

  void render(AVCamera& camera, Renderer& renderer, bool recording,
              int frame_count, float fps, EffectType current_effect);

  bool snapshot_requested() const { return m_snapshot_requested; }
  void clear_snapshot_request() { m_snapshot_requested = false; }

  bool recording_requested() const { return m_recording_requested; }
  void clear_recording_request() { m_recording_requested = false; }

  void sync_effect_params(Effects& effects) const;

  ColorAdjustments color_adjustments() const { return m_color; }

private:
  bool m_snapshot_requested = false;
  bool m_recording_requested = false;
  bool m_was_recording = false;

  int m_selected_fx = 0;

  float m_blur_amount = 1.0f;
  float m_sharpen_amount = 1.0f;
  float m_pixel_amount = 32.0f;

  ColorAdjustments m_color;
};
