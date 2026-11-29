#include <doctest/doctest.h>
#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>
#include "worker.hpp"

using namespace rc::plugin;

TEST_CASE("worker survives a throwing job and keeps running") {
  std::atomic<bool> ran{false};
  std::atomic<int> errors{0};
  {
    Worker w([&](const std::string&) { ++errors; });
    w.post([] { throw std::runtime_error("boom"); });
    w.post([&] { ran = true; });
    for (int i = 0; i < 200 && !ran; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  CHECK(ran);
  CHECK(errors == 1);
}

TEST_CASE("stop joins and drops pending jobs") {
  std::atomic<int> count{0};
  Worker w([](const std::string&) {});
  w.post([&] { std::this_thread::sleep_for(std::chrono::milliseconds(50)); ++count; });
  w.post([&] { ++count; });
  w.stop();
  int after = count;
  w.post([&] { ++count; });  // ignored after stop
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  CHECK(count == after);
}
