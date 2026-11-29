import { describe, it, expect, beforeEach } from "vitest";
import { mkdtempSync, mkdirSync, writeFileSync, readFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { checkRotations, buildIndex } from "./rotations";

const example = readFileSync(resolve(__dirname, "../../rotations/elementalist/weaver/example-demo-weaver.json"), "utf8");
let dir: string;

function put(rel: string, content: string) {
  const p = join(dir, rel);
  mkdirSync(join(p, ".."), { recursive: true });
  writeFileSync(p, content);
}
function rot(name: string, profession = "Elementalist") {
  const r = JSON.parse(example);
  r.meta.name = name;
  r.meta.profession = profession;
  return JSON.stringify(r);
}

beforeEach(() => { dir = mkdtempSync(join(tmpdir(), "rot-")); });

describe("rotations tooling", () => {
  it("check passes on valid tree", () => {
    put("elementalist/weaver/a.json", rot("A"));
    put("README.md", "# hi");
    expect(checkRotations(dir)).toEqual([]);
  });
  it("check reports file path and error for invalid file", () => {
    put("elementalist/weaver/bad.json", "{\"formatVersion\":1}");
    const errs = checkRotations(dir);
    expect(errs.length).toBeGreaterThan(0);
    expect(errs[0]).toContain("elementalist/weaver/bad.json");
  });
  it("check rejects file not under <profession>/<spec>/", () => {
    put("loose.json", rot("Loose"));
    expect(checkRotations(dir)[0]).toContain("loose.json");
  });
  it("index lists every rotation sorted by profession, spec, name", () => {
    put("elementalist/weaver/b.json", rot("B"));
    put("elementalist/weaver/a.json", rot("A"));
    put("guardian/firebrand/z.json", rot("Z", "Guardian"));
    put("index.json", "{}");
    put("README.md", "# hi");
    const idx = buildIndex(dir);
    expect(idx.rotations.map((r) => r.path)).toEqual([
      "elementalist/weaver/a.json",
      "elementalist/weaver/b.json",
      "guardian/firebrand/z.json",
    ]);
    expect(idx.rotations[0]).toMatchObject({ name: "A", profession: "Elementalist", eliteSpec: 56, role: "power-dps" });
  });
});
