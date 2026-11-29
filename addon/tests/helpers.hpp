#pragma once
#include <fstream>
#include <sstream>
#include <string>

inline std::string readFile(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}
inline std::string testdata(const char* name) { return readFile(std::string(RC_TESTDATA) + "/" + name); }
