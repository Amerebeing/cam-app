#include "Recorder.h"
#include <opencv2/imgproc.hpp>
#include <iostream>

Recorder::Recorder() = default;

Recorder::~Recorder() {
  stop();
}

bool Recorder::start(const std::string& filename, int width, int height, double fps) {
  stop();

  m_filename = filename;
  m_width = width;
  m_height = height;
  m_fps = fps;
  m_recording = true;

  m_worker = std::thread(&Recorder::worker_loop, this);
  return true;
}

void Recorder::stop() {
  if (m_recording) {
    m_recording = false;
    m_queue.set_done();
    if (m_worker.joinable())
      m_worker.join();
  }
}

void Recorder::push_frame(Frame frame) {
  if (m_recording) {
    m_queue.push(std::move(frame));
  }
}

void Recorder::worker_loop() {
  cv::VideoWriter writer;
  int fourcc = cv::VideoWriter::fourcc('m', 'p', '4', 'v');

  if (!writer.open(m_filename, fourcc, m_fps,
                    cv::Size(m_width, m_height))) {
    std::cerr << "Failed to open video writer: " << m_filename << std::endl;
    m_recording = false;
    return;
  }

  std::cout << "Recording started: " << m_filename << std::endl;

  while (m_recording) {
    Frame frame = m_queue.pop();
    if (!m_recording || frame.empty()) break;

    cv::Mat mat(frame.height, frame.width, CV_8UC3, frame.data.data());
    cv::Mat bgr;
    cv::cvtColor(mat, bgr, cv::COLOR_RGB2BGR);
    writer.write(bgr);
  }

  writer.release();
  std::cout << "Recording finished: " << m_filename << std::endl;
}
