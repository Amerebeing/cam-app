#pragma once
#include "Shader.h"
#include <string>
#include <vector>
#include <functional>

enum class EffectType {
  Passthrough,
  Grayscale,
  EdgeDetection,
  Blur,
  Sharpen,
  Sepia,
  Invert,
  Pixelate,
  COUNT
};

struct EffectInfo {
  EffectType type;
  std::string name;
};

class Effects {
public:
  Effects();
  ~Effects() = default;

  bool load_all();
  void select(EffectType type);
  EffectType current() const { return m_current; }

  const Shader& shader() const { return m_shaders[(int)m_current]; }

  void apply_uniforms(float time) const;

  void set_param1(float v) { m_param1 = v; }
  void set_param2(float v) { m_param2 = v; }
  float param1() const { return m_param1; }
  float param2() const { return m_param2; }

  static const std::vector<EffectInfo>& effect_list();

private:
  bool load_effect(EffectType type);

  std::vector<Shader> m_shaders;
  EffectType m_current = EffectType::Passthrough;
  float m_param1 = 0.0f;
  float m_param2 = 0.0f;

  static const std::string s_vertex_src;
};
