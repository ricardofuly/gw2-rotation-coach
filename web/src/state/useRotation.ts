import { useEffect, useState } from "react";
import type { Rotation, RotationMeta, Rule, Step } from "../model/rotation";
import { validateRotation } from "../model/validate";

export function emptyRotation(): Rotation {
  return {
    formatVersion: 1,
    meta: { name: "", profession: "Elementalist", eliteSpec: null, role: "power-dps", author: "",
      updated: new Date().toISOString().slice(0, 10) },
    opener: [], priority: [],
    phaseRules: { pauseAfterMs: 3000, restartOpenerOn: ["afterPause", "newTarget"] },
  };
}

const KEY = "gw2rc:draft";

function initial(): Rotation {
  try {
    const raw = localStorage.getItem(KEY);
    if (raw) {
      const v = validateRotation(JSON.parse(raw));
      if (v.ok) return v.rotation;
    }
  } catch { /* storage unavailable or bad draft */ }
  return emptyRotation();
}

function move<T>(list: T[], from: number, to: number): T[] {
  if (to < 0 || to >= list.length || from === to) return list;
  const copy = [...list];
  const [item] = copy.splice(from, 1);
  copy.splice(to, 0, item);
  return copy;
}

export function useRotation() {
  const [rotation, setRotation] = useState<Rotation>(initial);

  useEffect(() => {
    try { localStorage.setItem(KEY, JSON.stringify(rotation)); } catch { /* storage unavailable */ }
  }, [rotation]);

  const touch = (r: Rotation): Rotation => ({ ...r, meta: { ...r.meta, updated: new Date().toISOString().slice(0, 10) } });
  const edit = (f: (r: Rotation) => Rotation) => setRotation((r) => touch(f(r)));

  return {
    rotation,
    setMeta: (m: Partial<RotationMeta>) => edit((r) => ({ ...r, meta: { ...r.meta, ...m } })),
    setPhaseRules: (p: Partial<Rotation["phaseRules"]>) => edit((r) => ({ ...r, phaseRules: { ...r.phaseRules, ...p } })),
    addOpenerStep: (skill: number) => edit((r) => ({ ...r, opener: [...r.opener, { skill }] })),
    updateOpenerStep: (i: number, s: Step) => edit((r) => ({ ...r, opener: r.opener.map((x, j) => (j === i ? s : x)) })),
    moveOpenerStep: (from: number, to: number) => edit((r) => ({ ...r, opener: move(r.opener, from, to) })),
    removeOpenerStep: (i: number) => edit((r) => ({ ...r, opener: r.opener.filter((_, j) => j !== i) })),
    addRule: (skill: number) => edit((r) => ({ ...r, priority: [...r.priority, { skill }] })),
    moveRule: (from: number, to: number) => edit((r) => ({ ...r, priority: move(r.priority, from, to) })),
    updateRule: (i: number, rule: Rule) => edit((r) => ({ ...r, priority: r.priority.map((x, j) => (j === i ? rule : x)) })),
    removeRule: (i: number) => edit((r) => ({ ...r, priority: r.priority.filter((_, j) => j !== i) })),
    load: (r: Rotation) => setRotation(r),
  };
}

export type RotationApi = ReturnType<typeof useRotation>;
