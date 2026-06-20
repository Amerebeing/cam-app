#include "Effects.h"
#include <iostream>

const std::string Effects::s_vertex_src = R"(
#version 410 core
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
out vec2 v_uv;
void main() {
  gl_Position = vec4(a_pos, 0.0, 1.0);
  v_uv = vec2(a_uv.x, 1.0 - a_uv.y);
}
)";

static const char* s_fragment_srcs[] = {
  // Passthrough
  R"(
#version 410 core
in vec2 v_uv;
out vec4 frag_color;
uniform sampler2D u_texture;
void main() {
  frag_color = texture(u_texture, v_uv);
}
)",
  // Grayscale
  R"(
#version 410 core
in vec2 v_uv;
out vec4 frag_color;
uniform sampler2D u_texture;
void main() {
  vec4 c = texture(u_texture, v_uv);
  float gray = dot(c.rgb, vec3(0.299, 0.587, 0.114));
  frag_color = vec4(gray, gray, gray, c.a);
}
)",
  // Edge detection (Sobel)
  R"(
#version 410 core
in vec2 v_uv;
out vec4 frag_color;
uniform sampler2D u_texture;
uniform vec2 u_texel;
void main() {
  vec2 off = u_texel;
  float tl = dot(texture(u_texture, v_uv + vec2(-off.x,  off.y)).rgb, vec3(0.299,0.587,0.114));
  float t  = dot(texture(u_texture, v_uv + vec2( 0.0,    off.y)).rgb, vec3(0.299,0.587,0.114));
  float tr = dot(texture(u_texture, v_uv + vec2( off.x,  off.y)).rgb, vec3(0.299,0.587,0.114));
  float l  = dot(texture(u_texture, v_uv + vec2(-off.x,  0.0)).rgb,  vec3(0.299,0.587,0.114));
  float r  = dot(texture(u_texture, v_uv + vec2( off.x,  0.0)).rgb,  vec3(0.299,0.587,0.114));
  float bl = dot(texture(u_texture, v_uv + vec2(-off.x, -off.y)).rgb, vec3(0.299,0.587,0.114));
  float b  = dot(texture(u_texture, v_uv + vec2( 0.0,   -off.y)).rgb, vec3(0.299,0.587,0.114));
  float br = dot(texture(u_texture, v_uv + vec2( off.x, -off.y)).rgb, vec3(0.299,0.587,0.114));
  float gx = -tl - 2.0*l - bl + tr + 2.0*r + br;
  float gy = -tl - 2.0*t - tr + bl + 2.0*b + br;
  float e = sqrt(gx*gx + gy*gy);
  frag_color = vec4(e, e, e, 1.0);
}
)",
  // Blur (Gaussian 5x5)
  R"(
#version 410 core
in vec2 v_uv;
out vec4 frag_color;
uniform sampler2D u_texture;
uniform vec2 u_texel;
uniform float u_amount;
void main() {
  vec2 off = u_texel * u_amount;
  vec4 c = vec4(0.0);
  float w[5] = float[](0.0625, 0.25, 0.375, 0.25, 0.0625);
  for (int x = -2; x <= 2; x++)
    for (int y = -2; y <= 2; y++)
      c += texture(u_texture, v_uv + vec2(x,y)*off) * w[x+2] * w[y+2];
  frag_color = c;
}
)",
  // Sharpen
  R"(
#version 410 core
in vec2 v_uv;
out vec4 frag_color;
uniform sampler2D u_texture;
uniform vec2 u_texel;
uniform float u_amount;
void main() {
  vec4 orig = texture(u_texture, v_uv);
  vec2 off = u_texel;
  vec4 blur = (
    texture(u_texture, v_uv + vec2(-off.x, -off.y)) +
    texture(u_texture, v_uv + vec2( 0.0,   -off.y)) +
    texture(u_texture, v_uv + vec2( off.x, -off.y)) +
    texture(u_texture, v_uv + vec2(-off.x,  0.0))   +
    texture(u_texture, v_uv + vec2( 0.0,    0.0))   +
    texture(u_texture, v_uv + vec2( off.x,  0.0))   +
    texture(u_texture, v_uv + vec2(-off.x,  off.y)) +
    texture(u_texture, v_uv + vec2( 0.0,    off.y)) +
    texture(u_texture, v_uv + vec2( off.x,  off.y))
  ) / 9.0;
  frag_color = orig + (orig - blur) * u_amount;
}
)",
  // Sepia
  R"(
#version 410 core
in vec2 v_uv;
out vec4 frag_color;
uniform sampler2D u_texture;
void main() {
  vec4 c = texture(u_texture, v_uv);
  float r = dot(c.rgb, vec3(0.393, 0.769, 0.189));
  float g = dot(c.rgb, vec3(0.349, 0.686, 0.168));
  float b = dot(c.rgb, vec3(0.272, 0.534, 0.131));
  frag_color = vec4(min(r,1.0), min(g,1.0), min(b,1.0), c.a);
}
)",
  // Invert
  R"(
#version 410 core
in vec2 v_uv;
out vec4 frag_color;
uniform sampler2D u_texture;
void main() {
  vec4 c = texture(u_texture, v_uv);
  frag_color = vec4(1.0 - c.rgb, c.a);
}
)",
  // Pixelate
  R"(
#version 410 core
in vec2 v_uv;
out vec4 frag_color;
uniform sampler2D u_texture;
uniform float u_amount;
void main() {
  float pixels = max(u_amount, 1.0);
  vec2 uv = floor(v_uv * pixels) / pixels;
  frag_color = texture(u_texture, uv);
}
)"
};

const std::vector<EffectInfo>& Effects::effect_list() {
  static const std::vector<EffectInfo> list = {
    {EffectType::Passthrough,   "None (Passthrough)"},
    {EffectType::Grayscale,     "Grayscale"},
    {EffectType::EdgeDetection, "Edge Detection"},
    {EffectType::Blur,          "Gaussian Blur"},
    {EffectType::Sharpen,       "Sharpen"},
    {EffectType::Sepia,         "Sepia"},
    {EffectType::Invert,        "Invert"},
    {EffectType::Pixelate,      "Pixelate"},
  };
  return list;
}

Effects::Effects() {
  m_shaders.resize((int)EffectType::COUNT);
}

bool Effects::load_all() {
  for (int i = 0; i < (int)EffectType::COUNT; i++) {
    if (!load_effect((EffectType)i)) {
      std::cerr << "Failed to load shader " << i << std::endl;
      return false;
    }
  }
  return true;
}

bool Effects::load_effect(EffectType type) {
  int idx = (int)type;
  m_shaders[idx] = Shader();
  return m_shaders[idx].load(s_vertex_src, s_fragment_srcs[idx]);
}

void Effects::select(EffectType type) {
  m_current = type;
}

void Effects::apply_uniforms(float time) const {
  const Shader& s = m_shaders[(int)m_current];
  s.set_uniform("u_texture", 0);
  s.set_uniform("u_time", time);

  switch (m_current) {
    case EffectType::EdgeDetection:
    case EffectType::Blur:
    case EffectType::Sharpen:
      s.set_uniform("u_texel", 1.0f / 1280.0f, 1.0f / 720.0f);
      s.set_uniform("u_amount", m_param1);
      break;
    case EffectType::Pixelate:
      s.set_uniform("u_amount", m_param1);
      break;
    default:
      break;
  }
}
