import { describe, it, expect } from "vitest";
import { roleFromBuild, rotationPath, fromBenchmark, type BenchmarkSource } from "./benchmarks";
import { validateRotation } from "../src/model/validate";
import ei from "../src/importLog/fixtures/ei-small.json";

const src: BenchmarkSource = {
  profession: "Elementalist", build: "Power Weaver", spec: "Weaver", weapons: "Sword & Dagger",
  dps: 42000, log: "https://dps.report/abcd-20261111-000000_golem", page: "https://snowcrows.com/builds/x",
};
const recharge = new Map<number, number | undefined>([
  [5492, 10000], [5494, 10000], [45313, 8000], [42271, 15000], [39964, undefined],
]);

describe("benchmark import", () => {
  it("derives the role from the build name", () => {
    expect(roleFromBuild("Power Harbinger")).toBe("power-dps");
    expect(roleFromBuild("Condition Firebrand")).toBe("condi-dps");
    expect(roleFromBuild("Inferno Tempest")).toBe("condi-dps");
    expect(roleFromBuild("Power Quickness Harbinger")).toBe("quick-dps");
    expect(roleFromBuild("Condition Alacrity Scourge")).toBe("alac-dps");
    expect(roleFromBuild("Power Boon Chronomancer")).toBe("quick-dps");
  });

  it("builds a stable file path from profession, spec, build and weapons", () => {
    expect(rotationPath(src)).toBe("elementalist/weaver/power-weaver-sword-dagger.json");
    expect(rotationPath({ ...src, spec: "Core", build: "Power Warrior", profession: "Warrior", weapons: "Mace & Axe / Dagger & Mace" }))
      .toBe("warrior/core/power-warrior-mace-axe-dagger-mace.json");
  });

  it("turns a benchmark log into a valid, credited draft", () => {
    const r = fromBenchmark(src, ei, recharge, 56);
    expect(validateRotation(r).ok).toBe(true);
    expect(r.meta.name).toBe("Power Weaver (Sword & Dagger)");
    expect(r.meta.eliteSpec).toBe(56);
    expect(r.meta.role).toBe("power-dps");
    expect(r.meta.source).toBe(src.log);
    expect(r.meta.author).toBe("Benchmark draft (Snow Crows log)");
    expect(r.meta.buildCode).toBeUndefined();
    expect(r.opener.length).toBeGreaterThan(0);
  });
});
