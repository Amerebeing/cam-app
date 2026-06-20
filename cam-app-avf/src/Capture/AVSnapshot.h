#pragma once
#include <string>
#include <thread>
#include "Core/Frame.h"

class AVSnapshot {
public:
  AVSnapshot();

  void save(Frame frame);
  std::string last_file() const { return m_last_file; }

private:
  void save_async(Frame frame);

  std::string m_last_file;
};
