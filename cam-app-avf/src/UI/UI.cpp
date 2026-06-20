#include "UI.h"
#include <cstdio>

void UI::render(AVCamera& camera, Renderer& renderer, bool recording,
                int frame_count, float fps, EffectType current_effect) {
  // --- Camera Controls Panel ---
  ImGui::Begin("Camera Controls");

  auto info = camera.get_info();

  if (camera.is_open()) {
    ImGui::TextColored(ImVec4(0,1,0,1), "Camera connected");
    ImGui::Text("Resolution: %dx%d", info.width, info.height);
    ImGui::Text("FPS: %.1f", info.fps);
    ImGui::Separator();

    // Exposure
    if (camera.has_exposure()) {
      bool auto_exp = camera.exposure_auto();
      if (ImGui::Checkbox("Auto Exposure", &auto_exp)) {
        camera.set_exposure_auto(auto_exp);
      }
    }

    // Focus
    if (camera.has_focus()) {
      bool auto_focus = camera.focus_auto();
      if (ImGui::Checkbox("Auto Focus", &auto_focus)) {
        camera.set_focus_auto(auto_focus);
      }
    }

    // White balance
    if (camera.has_white_balance()) {
      bool auto_wb = camera.white_balance_auto();
      if (ImGui::Checkbox("Auto White Balance", &auto_wb)) {
        camera.set_white_balance_auto(auto_wb);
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

  // --- Color Adjustments Panel ---
  ImGui::Begin("Color Adjustments");
  ImGui::SliderFloat("Brightness", &m_color.brightness, -0.5f, 0.5f);
  ImGui::SliderFloat("Contrast", &m_color.contrast, 0.0f, 3.0f);
  ImGui::SliderFloat("Saturation", &m_color.saturation, 0.0f, 3.0f);
  ImGui::End();

  // --- Effects Panel ---
  ImGui::Begin("Effects");
  auto effects_list = Effects::effect_list();
  const char* preview = effects_list[m_selected_fx].name.c_str();
  if (ImGui::BeginCombo("Effect", preview)) {
    for (int i = 0; i < (int)effects_list.size(); i++) {
      bool selected = (m_selected_fx == i);
      if (ImGui::Selectable(effects_list[i].name.c_str(), selected)) {
        m_selected_fx = i;
        renderer.effects().select(effects_list[i].type);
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
