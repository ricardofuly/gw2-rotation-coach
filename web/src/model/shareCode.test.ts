import { describe, it, expect } from "vitest";
import { readFileSync } from "node:fs";
import { resolve } from "node:path";
import { encodeShareCode, decodeShareCode } from "./shareCode";
import type { Rotation } from "./rotation";
import example from "../../../rotations/elementalist/weaver/example-demo-weaver.json";

const rot = () => structuredClone(example) as Rotation;
const testdata = resolve(__dirname, "../../../schema/testdata");

describe("share code", () => {
  it("round-trips example rotation", async () => {
    const r = await decodeShareCode(await encodeShareCode(rot()));
    expect(r.ok && r.rotation).toEqual(rot());
  });
  it("starts with prefix and is url-safe", async () => {
    expect(await encodeShareCode(rot())).toMatch(/^GW2RC1:[A-Za-z0-9_-]+$/);
  });
  it("tolerates surrounding whitespace and line breaks", async () => {
    const code = await encodeShareCode(rot());
    const messy = "  " + code.slice(0, 20) + "\n" + code.slice(20) + "\n";
    expect((await decodeShareCode(messy)).ok).toBe(true);
  });
  it("rejects missing prefix", async () => {
    const code = (await encodeShareCode(rot())).replace("GW2RC1:", "");
    const r = await decodeShareCode(code);
    expect(r.ok).toBe(false);
    if (!r.ok) expect(r.errors[0]).toContain("GW2RC1:");
  });
  it("rejects corrupted payload", async () => {
    const r = await decodeShareCode("GW2RC1:AAAA!!notvalid");
    expect(r.ok).toBe(false);
  });
  it("matches shared test vector", async () => {
    const code = readFileSync(resolve(testdata, "example.sharecode.txt"), "utf8");
    const json = JSON.parse(readFileSync(resolve(testdata, "example.json"), "utf8"));
    const r = await decodeShareCode(code);
    expect(r.ok && r.rotation).toEqual(json);
  });
});
