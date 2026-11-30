import { describe, it, expect } from "vitest";
import { validateRotation } from "./validate";
import example from "../../../rotations/elementalist/weaver/example-demo-weaver.json";

const clone = () => structuredClone(example) as any;

describe("validateRotation", () => {
  it("accepts example rotation", () => {
    const r = validateRotation(clone());
    expect(r.ok).toBe(true);
  });
  it("rejects newer formatVersion", () => {
    const d = clone(); d.formatVersion = 2;
    const r = validateRotation(d);
    expect(r.ok).toBe(false);
    if (!r.ok) expect(r.errors[0]).toContain("newer version");
  });
  it("rejects unknown condition type", () => {
    const d = clone(); d.priority[0].when = [{ type: "foo" }];
    expect(validateRotation(d).ok).toBe(false);
  });
  it("rejects missing opener and priority", () => {
    const d = clone(); delete d.opener; delete d.priority;
    expect(validateRotation(d).ok).toBe(false);
  });
  it("requires pauseAfterMs >= 0", () => {
    const d = clone(); d.phaseRules.pauseAfterMs = -1;
    expect(validateRotation(d).ok).toBe(false);
  });
});

describe("buildCode", () => {
  it("accepts a GW2 build template chat code", () => {
    const d = clone(); d.meta.buildCode = "[&DQgnNi0VKh4mDwAAhQAAAKYBAAA=]";
    expect(validateRotation(d).ok).toBe(true);
  });
  it("rejects text that is not a chat code", () => {
    const d = clone(); d.meta.buildCode = "my build";
    expect(validateRotation(d).ok).toBe(false);
  });
});
