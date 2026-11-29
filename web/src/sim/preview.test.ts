import { describe, it, expect } from "vitest";
import { simulate } from "./preview";
import type { Rotation } from "../model/rotation";

function rot(partial: Partial<Rotation>): Rotation {
  return {
    formatVersion: 1,
    meta: { name: "t", profession: "Elementalist", eliteSpec: null, role: "power-dps", author: "", updated: "2026-11-29" },
    opener: [], priority: [], phaseRules: { pauseAfterMs: 3000, restartOpenerOn: [] }, ...partial,
  };
}

describe("simulate", () => {
  it("plays opener in order then priority", () => {
    const r = rot({ opener: [{ skill: 1 }, { skill: 2 }], priority: [{ skill: 3 }] });
    const out = simulate(r, new Map(), { steps: 4 });
    expect(out.map((c) => [c.skill, c.phase])).toEqual([[1, "opener"], [2, "opener"], [3, "priority"], [3, "priority"]]);
  });
  it("respects cooldowns", () => {
    const r = rot({ priority: [{ skill: 10 }, { skill: 11 }] });
    const out = simulate(r, new Map([[10, 5000]]), { steps: 8 });
    const tens = out.filter((c) => c.skill === 10).map((c) => c.atMs);
    expect(tens.length).toBeGreaterThan(1);
    for (let i = 1; i < tens.length; i++) expect(tens[i] - tens[i - 1]).toBeGreaterThanOrEqual(5000);
  });
  it("skill without recharge is treated as no cooldown", () => {
    const r = rot({ priority: [{ skill: 7 }] });
    const out = simulate(r, new Map([[7, undefined]]), { steps: 3 });
    expect(out.map((c) => c.atMs)).toEqual([0, 1000, 2000]);
    expect(out.every((c) => Number.isFinite(c.atMs))).toBe(true);
  });
  it("lastOf condition follows simulated casts", () => {
    const r = rot({
      opener: [{ skill: 100 }],
      priority: [
        { skill: 200, when: [{ type: "lastOf", skills: [100, 101], is: 101 }] },
        { skill: 101 },
      ],
    });
    const out = simulate(r, new Map([[101, 10000]]), { steps: 3 });
    expect(out.map((c) => c.skill)).toEqual([100, 101, 200]);
  });
  it("advances time when everything is on cooldown", () => {
    const r = rot({ priority: [{ skill: 1 }] });
    const out = simulate(r, new Map([[1, 4000]]), { steps: 2 });
    expect(out.map((c) => c.atMs)).toEqual([0, 4000]);
  });
});
