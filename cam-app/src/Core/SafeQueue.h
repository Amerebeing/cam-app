#pragma once
#include <queue>
#include <mutex>
#include <condition_variable>
#include <optional>

template<typename T>
class SafeQueue {
public:
  void push(T item) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_queue.push(std::move(item));
    m_cv.notify_one();
  }

  T pop() {
    std::unique_lock<std::mutex> lock(m_mutex);
    m_cv.wait(lock, [this] { return !m_queue.empty() || m_done; });
    if (m_queue.empty())
      return T{};
    T item = std::move(m_queue.front());
    m_queue.pop();
    return item;
  }

  std::optional<T> try_pop() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_queue.empty())
      return std::nullopt;
    T item = std::move(m_queue.front());
    m_queue.pop();
    return item;
  }

  void set_done() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_done = true;
    m_cv.notify_all();
  }

  bool empty() {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_queue.empty();
  }

  size_t size() {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_queue.size();
  }

  void clear() {
    std::lock_guard<std::mutex> lock(m_mutex);
    while (!m_queue.empty())
      m_queue.pop();
  }

private:
  std::queue<T> m_queue;
  std::mutex m_mutex;
  std::condition_variable m_cv;
  bool m_done = false;
};
