import { describe, it, expect } from "vitest";
import { listPlayers, draftFromLog } from "./eiParser";
import { validateRotation } from "../model/validate";
import ei from "./fixtures/ei-small.json";

// API recharge for the Elementalist skills in the fixture (99999 is not an Elementalist skill).
const api = new Map<number, number | undefined>([
  [5492, 10000], [5494, 10000], [45313, 8000], [42271, 15000], [39964, undefined],
]);
const opts = { openerWindowMs: 10000, profession: "Elementalist" };

describe("Elite Insights import", () => {
  it("listPlayers marks player without rotation", () => {
    expect(listPlayers(ei)).toEqual([
      { index: 0, name: "Bench.1234", profession: "Weaver", hasRotation: true },
      { index: 1, name: "Healer.5678", profession: "Druid", hasRotation: false },
    ]);
  });
  it("opener contains casts inside window in order", () => {
    const r = draftFromLog(ei, 0, opts, api);
    expect(r.opener.map((s) => s.skill)).toEqual([5492, 45313, 42271, 5494, 39964]);
  });
  it("priority puts autoattack last and long cooldowns first", () => {
    const r = draftFromLog(ei, 0, opts, api);
    expect(r.priority.map((s) => s.skill)).toEqual([42271, 5492, 5494, 45313, 39964]);
  });
  it("writes recharge override only when shorter than API", () => {
    const r = draftFromLog(ei, 0, opts, api);
    // 45313: casts at 12000 and 18000 → 6000 < 0.95 * 8000
    expect(r.skills?.["45313"]?.rechargeMs).toBe(6000);
    // 5494: 12000 apart, API 10000 → no override
    expect(r.skills?.["5494"]).toBeUndefined();
    // autoattack without API recharge → no override
    expect(r.skills?.["39964"]).toBeUndefined();
  });
  it("draft passes validateRotation", () => {
    expect(validateRotation(draftFromLog(ei, 0, opts, api)).ok).toBe(true);
  });
  it("throws readable error for player without rotation", () => {
    expect(() => draftFromLog(ei, 1, opts, api)).toThrow(/no rotation/);
  });
});
