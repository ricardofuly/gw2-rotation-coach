import { describe, it, expect, vi, beforeEach } from "vitest";
import { getSkills, clearCache } from "./client";

function mockFetch(handler: (url: string) => unknown, status = 200) {
  const fn = vi.fn(async (url: string) => ({
    ok: status >= 200 && status < 300,
    status,
    json: async () => handler(url),
  }));
  vi.stubGlobal("fetch", fn);
  return fn;
}

function apiSkill(id: number, recharge?: number) {
  return { id, name: `S${id}`, icon: `i${id}`, slot: "Weapon_1", professions: ["Elementalist"],
    facts: recharge === undefined ? [] : [{ type: "Recharge", value: recharge }] };
}

function idsOf(url: string): number[] {
  return new URL(url).searchParams.get("ids")!.split(",").map(Number);
}

beforeEach(() => { clearCache(); vi.unstubAllGlobals(); localStorage.clear(); });

describe("GW2 API client", () => {
  it("maps Recharge fact to rechargeMs", async () => {
    mockFetch((u) => idsOf(u).map((id) => apiSkill(id, 20)));
    const m = await getSkills([1]);
    expect(m.get(1)!.rechargeMs).toBe(20000);
  });
  it("skill without Recharge fact has rechargeMs undefined", async () => {
    mockFetch((u) => idsOf(u).map((id) => apiSkill(id)));
    expect((await getSkills([2])).get(2)!.rechargeMs).toBeUndefined();
  });
  it("batches ids in chunks of 200", async () => {
    const f = mockFetch((u) => idsOf(u).map((id) => apiSkill(id)));
    await getSkills(Array.from({ length: 450 }, (_, i) => i + 1));
    expect(f).toHaveBeenCalledTimes(3);
  });
  it("rejects with readable error when API fails", async () => {
    mockFetch(() => ({}), 503);
    await expect(getSkills([3])).rejects.toThrow(/GW2 API/);
  });
  it("works when localStorage throws", async () => {
    vi.spyOn(Storage.prototype, "getItem").mockImplementation(() => { throw new Error("blocked"); });
    vi.spyOn(Storage.prototype, "setItem").mockImplementation(() => { throw new Error("blocked"); });
    mockFetch((u) => idsOf(u).map((id) => apiSkill(id, 5)));
    expect((await getSkills([4])).get(4)!.rechargeMs).toBe(5000);
    vi.restoreAllMocks();
  });
});
