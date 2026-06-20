#include "Shader.h"
#include <vector>
#include <iostream>

Shader::~Shader() {
  if (m_program)
    glDeleteProgram(m_program);
}

GLuint Shader::compile(GLenum type, const std::string& src) {
  GLuint shader = glCreateShader(type);
  const char* src_ptr = src.c_str();
  glShaderSource(shader, 1, &src_ptr, nullptr);
  glCompileShader(shader);

  GLint success = 0;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
  if (!success) {
    char log[1024];
    glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
    std::cerr << "Shader compile error: " << log << std::endl;
    glDeleteShader(shader);
    return 0;
  }
  return shader;
}

bool Shader::load(const std::string& vertex_src, const std::string& fragment_src) {
  if (m_program) {
    glDeleteProgram(m_program);
    m_program = 0;
  }

  GLuint vs = compile(GL_VERTEX_SHADER, vertex_src);
  GLuint fs = compile(GL_FRAGMENT_SHADER, fragment_src);
  if (!vs || !fs) {
    glDeleteShader(vs);
    glDeleteShader(fs);
    return false;
  }

  m_program = glCreateProgram();
  glAttachShader(m_program, vs);
  glAttachShader(m_program, fs);
  glLinkProgram(m_program);

  GLint success = 0;
  glGetProgramiv(m_program, GL_LINK_STATUS, &success);
  if (!success) {
    char log[1024];
    glGetProgramInfoLog(m_program, sizeof(log), nullptr, log);
    std::cerr << "Shader link error: " << log << std::endl;
    glDeleteProgram(m_program);
    m_program = 0;
  }

  glDeleteShader(vs);
  glDeleteShader(fs);
  m_uniform_cache.clear();

  return valid();
}

void Shader::use() const {
  glUseProgram(m_program);
}

void Shader::unuse() const {
  glUseProgram(0);
}

GLint Shader::uniform_location(const std::string& name) const {
  auto it = m_uniform_cache.find(name);
  if (it != m_uniform_cache.end())
    return it->second;
  GLint loc = glGetUniformLocation(m_program, name.c_str());
  m_uniform_cache[name] = loc;
  return loc;
}

void Shader::set_uniform(const std::string& name, int val) const {
  glUniform1i(uniform_location(name), val);
}

void Shader::set_uniform(const std::string& name, float val) const {
  glUniform1f(uniform_location(name), val);
}

void Shader::set_uniform(const std::string& name, float v0, float v1) const {
  glUniform2f(uniform_location(name), v0, v1);
}

void Shader::set_uniform(const std::string& name, float v0, float v1, float v2) const {
  glUniform3f(uniform_location(name), v0, v1, v2);
}

void Shader::set_uniform(const std::string& name, float v0, float v1, float v2, float v3) const {
  glUniform4f(uniform_location(name), v0, v1, v2, v3);
}
