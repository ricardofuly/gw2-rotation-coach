#include "arc_adapter.hpp"

namespace rc::plugin {

std::vector<Event> ArcAdapter::translate(const ArcDPS::CombatEvent& ev, const ArcDPS::AgentShort* src,
                                         const ArcDPS::AgentShort* dst, Channel channel) {
  std::vector<Event> out;
  if (!src) return out;
  const bool srcSelf = src->IsSelf != 0;
  const bool dstSelf = dst && dst->IsSelf != 0;
  auto make = [&](EvKind k, uint32_t skill = 0, int32_t value = 0, uint64_t target = 0) {
    out.push_back(Event{k, ev.Time, skill, value, target});
  };

  if (channel == Channel::Local) {
    // From the chatbox channel: damage (it arrives first) and our own combat state (squad does not send it).
    if (ev.IsStatechange == ArcDPS::CBTS_ENTERCOMBAT || ev.IsStatechange == ArcDPS::CBTS_EXITCOMBAT) {
      if (srcSelf) make(ev.IsStatechange == ArcDPS::CBTS_ENTERCOMBAT ? EvKind::CombatEnter : EvKind::CombatExit);
      return out;
    }
    if (ev.IsStatechange != 0 || ev.IsActivation != 0 || ev.IsBuffRemove != 0) return out;
    if (!srcSelf || !dst || dstSelf || ev.IFF != ArcDPS::IFF_FOE) return out;
    if (ev.Buff == 0 && ev.Value != 0) make(EvKind::SkillHit, ev.SkillID, 0, dst->ID);
    else if (ev.Buff != 0 && ev.BuffDamage != 0) make(EvKind::DamageToTarget, ev.SkillID, 0, dst->ID);
    return out;
  }

  if (ev.IsStatechange == kCbtsBuffApply) {
    if (dstSelf) make(EvKind::BuffApply, ev.SkillID);
    return out;
  }
  if (ev.IsStatechange == kCbtsBuffRemoveSingle || ev.IsStatechange == kCbtsBuffRemoveAll) {
    if (srcSelf) make(EvKind::BuffRemove, ev.SkillID, ev.IsStatechange == kCbtsBuffRemoveAll ? 0 : 1);
    return out;
  }

  if (ev.IsStatechange != 0) {
    if (!srcSelf) return out;
    switch (ev.IsStatechange) {
      case ArcDPS::CBTS_ENTERCOMBAT: make(EvKind::CombatEnter); break;
      case ArcDPS::CBTS_EXITCOMBAT: make(EvKind::CombatExit); pending_.reset(); break;
      case ArcDPS::CBTS_WEAPSWAP: {
        const uint64_t set = ev.DestinationAgent;  // land: 4/5, water: 0/1
        if (set == 4 || set == 0) make(EvKind::WeaponSwap, 0, 1);
        else if (set == 5 || set == 1) make(EvKind::WeaponSwap, 0, 2);
        break;
      }
      default: break;
    }
    return out;
  }

  if (ev.IsActivation != 0) {
    if (!srcSelf) return out;
    switch (ev.IsActivation) {
      case ArcDPS::ACTV_START:
        // ArcDPS may not report the end of instant casts: an unfinished start counts as used.
        if (pending_) make(EvKind::CastFire, *pending_);
        pending_ = ev.SkillID;
        make(EvKind::CastStart, ev.SkillID);
        break;
      case ArcDPS::ACTV_CANCEL_FIRE:
      case ArcDPS::ACTV_RESET:
        if (pending_ == ev.SkillID) pending_.reset();
        make(EvKind::CastFire, ev.SkillID);
        break;
      case ArcDPS::ACTV_CANCEL_CANCEL:
        if (pending_ == ev.SkillID) pending_.reset();
        make(EvKind::CastCancel, ev.SkillID);
        break;
      default: break;
    }
    return out;
  }

  if (ev.IsBuffRemove != 0) {
    if (srcSelf) make(EvKind::BuffRemove, ev.SkillID, ev.IsBuffRemove == ArcDPS::CBTB_ALL ? 0 : 1);
    return out;
  }

  if (ev.Buff != 0 && ev.Value > 0 && ev.BuffDamage == 0) {  // buff application, Value = duration
    if (dstSelf) make(EvKind::BuffApply, ev.SkillID);
    return out;
  }

  return out;  // squad damage is ignored: it duplicates the local channel ~2 s later
}

}  // namespace rc::plugin
