#include "UI.h"
#include <cstdio>

void UI::render(CameraDevice& camera, Effects& effects, bool recording,
                int frame_count, float fps, EffectType current_effect) {
  ImGui::Begin("Camera Controls");

  auto info = camera.get_info();
  auto caps = camera.get_capabilities();

  if (camera.is_open()) {
    ImGui::TextColored(ImVec4(0,1,0,1), "Camera connected");
    ImGui::Text("Resolution: %dx%d", info.width, info.height);
    ImGui::Text("FPS: %.1f", info.fps);
    ImGui::Separator();

    if (caps.brightness) {
      float v = (float)info.brightness;
      if (ImGui::SliderFloat("Brightness", &v,
          (float)caps.min_brightness, (float)caps.max_brightness)) {
        camera.set_brightness(v);
      }
    }
    if (caps.contrast) {
      float v = (float)info.contrast;
      if (ImGui::SliderFloat("Contrast", &v,
          (float)caps.min_contrast, (float)caps.max_contrast)) {
        camera.set_contrast(v);
      }
    }
    if (caps.exposure) {
      float v = (float)info.exposure;
      if (ImGui::SliderFloat("Exposure", &v,
          (float)caps.min_exposure, (float)caps.max_exposure)) {
        camera.set_exposure(v);
      }
    }
    if (caps.gain) {
      float v = (float)info.gain;
      if (ImGui::SliderFloat("Gain", &v,
          (float)caps.min_gain, (float)caps.max_gain)) {
        camera.set_gain(v);
      }
    }

    ImGui::Separator();
    ImGui::Text("Display FPS: %.1f", fps);

    if (ImGui::Button(m_snapshot_requested ? "Snapping..." : "Take Snapshot")) {
      m_snapshot_requested = true;
    }

    ImGui::SameLine();
    if (ImGui::Button(recording ? "Stop Recording" : "Start Recording")) {
      m_recording_requested = true;
      m_was_recording = recording;
    }
    if (recording) {
      ImGui::SameLine();
      ImGui::TextColored(ImVec4(1,0,0,1), "REC");
    }
  } else {
    ImGui::TextColored(ImVec4(1,0,0,1), "No camera");
    ImGui::Text("Frames captured: %d", frame_count);

    if (ImGui::Button("Reconnect Camera")) {
      camera.open(0);
    }
  }

  ImGui::End();

  ImGui::Begin("Effects");
  auto effects_list = Effects::effect_list();
  const char* preview = effects_list[m_selected_fx].name.c_str();
  if (ImGui::BeginCombo("Effect", preview)) {
    for (int i = 0; i < (int)effects_list.size(); i++) {
      bool selected = (m_selected_fx == i);
      if (ImGui::Selectable(effects_list[i].name.c_str(), selected)) {
        m_selected_fx = i;
        effects.select(effects_list[i].type);
      }
      if (selected) ImGui::SetItemDefaultFocus();
    }
    ImGui::EndCombo();
  }

  EffectType cur = (EffectType)m_selected_fx;
  if (cur == EffectType::Blur) {
    ImGui::SliderFloat("Blur Strength", &m_blur_amount, 0.0f, 5.0f);
  } else if (cur == EffectType::Sharpen) {
    ImGui::SliderFloat("Sharpen Strength", &m_sharpen_amount, 0.0f, 3.0f);
  } else if (cur == EffectType::Pixelate) {
    ImGui::SliderFloat("Pixel Size", &m_pixel_amount, 2.0f, 128.0f);
  }

  ImGui::End();
}

void UI::sync_effect_params(Effects& effects) const {
  EffectType cur = (EffectType)m_selected_fx;
  switch (cur) {
    case EffectType::Blur:       effects.set_param1(m_blur_amount); break;
    case EffectType::Sharpen:    effects.set_param1(m_sharpen_amount); break;
    case EffectType::Pixelate:   effects.set_param1(m_pixel_amount); break;
    case EffectType::EdgeDetection: effects.set_param1(1.0f); break;
    default: effects.set_param1(0.0f); break;
  }
}
