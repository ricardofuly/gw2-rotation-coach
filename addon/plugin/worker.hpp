#pragma once
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace rc::plugin {

/// Runs blocking jobs (disk, HTTP) off the game's threads. A throwing job is reported, never fatal.
class Worker {
 public:
  using OnError = std::function<void(const std::string&)>;
  explicit Worker(OnError onError);
  ~Worker();
  Worker(const Worker&) = delete;
  Worker& operator=(const Worker&) = delete;
  void post(std::function<void()> job);  // ignored after stop()
  void stop();                           // drops pending jobs, waits for the running one

 private:
  OnError onError_;
  std::mutex m_;
  std::condition_variable cv_;
  std::deque<std::function<void()>> jobs_;
  bool stop_ = false;
  std::thread thread_;
};

}  // namespace rc::plugin
