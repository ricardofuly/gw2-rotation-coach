// Validates community rotations and builds rotations/index.json.
// Usage: tsx scripts/rotations.ts check|index [dir]
import { readdirSync, readFileSync, statSync, writeFileSync } from "node:fs";
import { join, relative, resolve, sep } from "node:path";
import { validateRotation } from "../src/model/validate";
import type { Role } from "../src/model/rotation";

export interface RotationIndexEntry {
  path: string; name: string; profession: string; eliteSpec: number | null;
  role: Role; author: string; updated: string; buildCode?: string; source?: string;
}
export interface RotationIndex { generated: string; rotations: RotationIndexEntry[] }

function jsonFiles(dir: string): string[] {
  const out: string[] = [];
  for (const name of readdirSync(dir)) {
    const p = join(dir, name);
    if (statSync(p).isDirectory()) out.push(...jsonFiles(p));
    else if (name.endsWith(".json")) out.push(p);
  }
  return out;
}

function rel(dir: string, file: string): string {
  return relative(dir, file).split(sep).join("/");
}

function rotationFiles(dir: string): string[] {
  return jsonFiles(dir).filter((f) => !["index.json", "sources.json"].includes(rel(dir, f)));
}

export function checkRotations(dir: string): string[] {
  const errors: string[] = [];
  for (const file of rotationFiles(dir)) {
    const path = rel(dir, file);
    if (path.split("/").length !== 3) {
      errors.push(`${path}: must be at <profession>/<elite-spec>/<name>.json`);
      continue;
    }
    let data: unknown;
    try {
      data = JSON.parse(readFileSync(file, "utf8"));
    } catch (e) {
      errors.push(`${path}: invalid JSON (${(e as Error).message})`);
      continue;
    }
    const r = validateRotation(data);
    if (!r.ok) errors.push(...r.errors.map((e) => `${path}: ${e}`));
  }
  return errors;
}

export function buildIndex(dir: string): RotationIndex {
  const rotations: RotationIndexEntry[] = [];
  for (const file of rotationFiles(dir)) {
    const path = rel(dir, file);
    if (path.split("/").length !== 3) continue;
    const r = validateRotation(JSON.parse(readFileSync(file, "utf8")));
    if (!r.ok) continue;
    const m = r.rotation.meta;
    rotations.push({ path, name: m.name, profession: m.profession, eliteSpec: m.eliteSpec,
      role: m.role, author: m.author, updated: m.updated,
      ...(m.buildCode ? { buildCode: m.buildCode } : {}), ...(m.source ? { source: m.source } : {}) });
  }
  rotations.sort((a, b) => {
    const [pa, sa] = a.path.split("/");
    const [pb, sb] = b.path.split("/");
    return pa.localeCompare(pb) || sa.localeCompare(sb) || a.name.localeCompare(b.name);
  });
  // Deterministic: newest "updated" date, so regenerating without changes produces no diff.
  const generated = rotations.reduce((max, r) => (r.updated > max ? r.updated : max), "");
  return { generated, rotations };
}

const isMain = process.argv[1] && resolve(process.argv[1]) === resolve(import.meta.filename ?? "");
if (isMain) {
  const [cmd, dirArg] = process.argv.slice(2);
  const dir = resolve(dirArg ?? resolve(import.meta.dirname, "../../rotations"));
  if (cmd === "check") {
    const errs = checkRotations(dir);
    for (const e of errs) console.error(e);
    console.log(errs.length ? `${errs.length} error(s)` : "All rotations valid.");
    process.exit(errs.length ? 1 : 0);
  } else if (cmd === "index") {
    const idx = buildIndex(dir);
    writeFileSync(join(dir, "index.json"), JSON.stringify(idx, null, 2) + "\n");
    console.log(`Indexed ${idx.rotations.length} rotation(s).`);
  } else {
    console.error("Usage: rotations.ts check|index [dir]");
    process.exit(2);
  }
}
