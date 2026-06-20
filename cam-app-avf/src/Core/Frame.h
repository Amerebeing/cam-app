#pragma once
#include <cstdint>
#include <vector>
#include <chrono>

struct Frame {
  int width = 0;
  int height = 0;
  int channels = 3;
  std::vector<uint8_t> data;
  std::chrono::steady_clock::time_point timestamp;

  bool empty() const { return data.empty(); }

  uint8_t* ptr() { return data.data(); }
  const uint8_t* ptr() const { return data.data(); }
  size_t size() const { return data.size(); }
};
