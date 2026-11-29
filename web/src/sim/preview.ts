import type { Condition, Rotation } from "../model/rotation";

export interface SimCast { skill: number; atMs: number; phase: "opener" | "priority" }

/**
 * Simplified version of the addon engine, used only for the editor preview.
 * Each cast takes castMs; buff and weaponSet conditions are assumed true.
 */
export function simulate(
  r: Rotation, apiRecharge: Map<number, number | undefined>,
  opts: { steps?: number; castMs?: number } = {},
): SimCast[] {
  const steps = opts.steps ?? 20;
  const castMs = opts.castMs ?? 1000;
  const recharge = (id: number) => r.skills?.[String(id)]?.rechargeMs ?? apiRecharge.get(id) ?? 0;
  const readyAt = new Map<number, number>();
  const lastCast = new Map<number, number>();
  const history: number[] = [];
  const out: SimCast[] = [];
  let now = 0;

  const cast = (skill: number, phase: SimCast["phase"]) => {
    out.push({ skill, atMs: now, phase });
    readyAt.set(skill, now + recharge(skill));
    lastCast.set(skill, now);
    history.push(skill);
    now += castMs;
  };

  const holds = (c: Condition): boolean => {
    switch (c.type) {
      case "lastOf": {
        for (let i = history.length - 1; i >= 0; i--) if (c.skills.includes(history[i])) return history[i] === c.is;
        return false;
      }
      case "sinceCast": {
        const t = lastCast.get(c.skill);
        return t === undefined || now - t >= c.minMs;
      }
      default:
        return true;
    }
  };

  for (const step of r.opener) {
    if (out.length >= steps) return out;
    cast(step.skill, "opener");
  }
  if (r.priority.length === 0) return out;

  while (out.length < steps) {
    const eligible = r.priority.filter((rule) => (rule.when ?? []).every(holds));
    const ready = eligible.find((rule) => (readyAt.get(rule.skill) ?? 0) <= now);
    if (ready) { cast(ready.skill, "priority"); continue; }
    const pending = (eligible.length ? eligible : r.priority).map((rule) => readyAt.get(rule.skill) ?? 0);
    const next = Math.min(...pending);
    if (!Number.isFinite(next) || next <= now) break; // nothing can ever become castable
    now = next;
  }
  return out;
}
