#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

namespace rc {

constexpr int kFormatVersion = 1;

enum class CondType { WeaponSet, Buff, LastOf, SinceCast };
enum class BuffOp { Present, Absent, Gte, Lte };

struct Condition {
  CondType type{};
  int set = 0;                     // WeaponSet
  uint32_t buff = 0;               // Buff
  BuffOp op{};                     // Buff
  int stacks = 0;                  // Buff (>= / <=)
  std::vector<uint32_t> skills;    // LastOf group
  uint32_t is = 0;                 // LastOf
  uint32_t skill = 0;              // SinceCast
  uint32_t minMs = 0;              // SinceCast
};

struct Step { uint32_t skill = 0; std::string note; bool optional = false; };
struct Rule { uint32_t skill = 0; std::vector<Condition> when; std::string note; };
struct SkillOverride { std::optional<uint32_t> rechargeMs; std::string slot; std::string label; };
enum class RestartOn { NewTarget, AfterPause, ExitCombat };

struct Rotation {
  std::string name, profession, role, author;
  std::string buildCode;  // GW2 build template chat code, may be empty
  std::optional<uint32_t> eliteSpec;
  std::unordered_map<uint32_t, SkillOverride> skills;
  std::vector<Step> opener;
  std::vector<Rule> priority;
  uint32_t pauseAfterMs = 3000;
  std::vector<RestartOn> restartOn;

  std::unordered_set<uint32_t> allSkills() const;
  bool restarts(RestartOn r) const;
};

/// Either a value or a readable error message.
template <class T> using Result = std::variant<T, std::string>;

Result<Rotation> parseRotation(std::string_view json);
Result<Rotation> decodeShareCode(std::string_view code);

}  // namespace rc
