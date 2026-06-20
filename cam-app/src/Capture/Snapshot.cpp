#include "Snapshot.h"
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <iostream>

Snapshot::Snapshot() {
  m_worker = std::thread(&Snapshot::worker_loop, this);
}

Snapshot::~Snapshot() {
  m_running = false;
  m_queue.set_done();
  if (m_worker.joinable())
    m_worker.join();
}

void Snapshot::save(Frame frame, const std::string& dir) {
  m_queue.push({std::move(frame), dir});
}

void Snapshot::worker_loop() {
  namespace fs = std::filesystem;

  while (m_running) {
    Job job = m_queue.pop();
    if (!m_running || job.frame.empty()) break;

    try {
      fs::create_directories(job.dir);

      auto now = std::chrono::system_clock::now();
      auto t = std::chrono::system_clock::to_time_t(now);
      std::stringstream ss;
      ss << job.dir << "/snapshot_"
         << std::put_time(std::localtime(&t), "%Y%m%d_%H%M%S")
         << "_" << m_counter++ << ".png";

      cv::Mat mat(job.frame.height, job.frame.width, CV_8UC3,
                  job.frame.data.data());
      cv::Mat bgr;
      cv::cvtColor(mat, bgr, cv::COLOR_RGB2BGR);
      cv::imwrite(ss.str(), bgr);
      std::cout << "Saved: " << ss.str() << std::endl;
    } catch (const std::exception& e) {
      std::cerr << "Snapshot save failed: " << e.what() << std::endl;
    }
  }
}
