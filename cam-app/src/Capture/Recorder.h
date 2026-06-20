#pragma once
#include <string>
#include <thread>
#include <atomic>
#include <opencv2/videoio.hpp>
#include "Core/Frame.h"
#include "Core/SafeQueue.h"

class Recorder {
public:
  Recorder();
  ~Recorder();

  bool start(const std::string& filename, int width, int height, double fps);
  void stop();
  bool is_recording() const { return m_recording; }
  void push_frame(Frame frame);

  std::string current_file() const { return m_filename; }

private:
  void worker_loop();

  SafeQueue<Frame> m_queue;
  std::thread m_worker;
  std::atomic<bool> m_recording{false};
  std::string m_filename;
  int m_width = 0;
  int m_height = 0;
  double m_fps = 30.0;
};
