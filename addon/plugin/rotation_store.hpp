#pragma once
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>
#include "core/rotation.hpp"
#include "http.hpp"

namespace rc::plugin {

struct StoredRotation {
  std::filesystem::path file;
  Rotation rotation;
};

struct UpdateReport {
  int added = 0, updated = 0, failed = 0;
  std::string error;
};

/// Rotation files under <addon dir>/rotations/ (imported/, community/, or anything the player drops in).
class RotationStore {
 public:
  RotationStore(std::filesystem::path dir, HttpGet get);
  std::vector<StoredRotation> list() const;
  std::vector<StoredRotation> forSpec(const std::string& profession, std::optional<uint32_t> eliteSpec) const;
  Result<StoredRotation> importCode(std::string_view code);
  UpdateReport updateFromIndex(const std::string& baseUrl);
  std::vector<std::string> lastErrors() const;
  const std::filesystem::path& dir() const { return dir_; }

 private:
  std::filesystem::path dir_;
  HttpGet get_;
  mutable std::mutex mutex_;
  mutable std::vector<std::string> errors_;
};

}  // namespace rc::plugin
