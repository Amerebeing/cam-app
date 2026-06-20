#pragma once
#include <string>
#include <thread>
#include <atomic>
#include "Core/Frame.h"
#include "Core/SafeQueue.h"

class Snapshot {
public:
  Snapshot();
  ~Snapshot();

  void save(Frame frame, const std::string& dir = "snapshots");

private:
  void worker_loop();
  struct Job {
    Frame frame;
    std::string dir;
  };

  SafeQueue<Job> m_queue;
  std::thread m_worker;
  std::atomic<bool> m_running{true};
  int m_counter = 0;
};
