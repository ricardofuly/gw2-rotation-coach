// Generates community rotation drafts from public benchmark logs (dps.report / Elite Insights JSON).
// Usage: tsx scripts/benchmarks.ts [--force] [--only <text>]
//   Reads rotations/sources.json and writes rotations/<profession>/<spec>/<build>-<weapons>.json.
//   Existing files are kept unless --force (so reviewed rotations are not overwritten).
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, resolve } from "node:path";
import { draftFromLog, listPlayers } from "../src/importLog/eiParser";
import { getProfessionSkills } from "../src/gw2api/client";
import { GW2_API } from "../src/config";
import type { Role, Rotation } from "../src/model/rotation";

export interface BenchmarkSource {
  profession: string;
  build: string;      // e.g. "Power Quickness Harbinger"
  spec: string;       // elite spec name, or "Core"
  weapons: string;    // e.g. "Greatsword / Spear"
  dps: number | null;
  log: string;        // dps.report permalink
  page: string | null; // guide page (credited, not copied)
}

export function roleFromBuild(build: string): Role {
  const b = build.toLowerCase();
  if (b.includes("quickness") || b.includes("boon")) return "quick-dps";
  if (b.includes("alacrity")) return "alac-dps";
  if (b.startsWith("condition") || b.startsWith("inferno")) return "condi-dps";
  return "power-dps";
}

const slug = (s: string) => s.toLowerCase().replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "");

export function rotationPath(src: BenchmarkSource): string {
  return `${slug(src.profession)}/${slug(src.spec)}/${slug(src.build)}-${slug(src.weapons)}.json`;
}

export function fromBenchmark(
  src: BenchmarkSource, ei: unknown, recharge: Map<number, number | undefined>, eliteSpec: number | null,
): Rotation {
  const player = listPlayers(ei).find((p) => p.hasRotation);
  if (!player) throw new Error("log has no player with a rotation");
  const r = draftFromLog(ei, player.index, { openerWindowMs: 10000, profession: src.profession }, recharge, src.log);
  r.meta.name = `${src.build} (${src.weapons})`.slice(0, 120);
  r.meta.eliteSpec = eliteSpec;
  r.meta.role = roleFromBuild(src.build);
  r.meta.author = "Benchmark draft (Snow Crows log)";
  const build = (ei as { gW2Build?: unknown }).gW2Build;
  if (typeof build === "number" && Number.isInteger(build) && build >= 0) r.meta.gameBuild = build;
  return r;
}

const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));

async function main() {
  const args = process.argv.slice(2);
  const force = args.includes("--force");
  const only = args.includes("--only") ? args[args.indexOf("--only") + 1]?.toLowerCase() : undefined;
  const root = resolve(import.meta.dirname, "../../rotations");
  const sources = JSON.parse(readFileSync(resolve(root, "sources.json"), "utf8")) as BenchmarkSource[];

  const specs = (await (await fetch(`${GW2_API}/specializations?ids=all`)).json()) as { id: number; name: string; elite: boolean }[];
  const specId = (name: string) => specs.find((s) => s.elite && s.name.toLowerCase() === name.toLowerCase())?.id ?? null;
  const rechargeByProfession = new Map<string, Map<number, number | undefined>>();

  let written = 0, skipped = 0;
  const failed: string[] = [];
  for (const src of sources) {
    if (only && !`${src.build} ${src.weapons}`.toLowerCase().includes(only)) continue;
    const path = rotationPath(src);
    const file = resolve(root, path);
    if (existsSync(file) && !force) { skipped++; continue; }
    try {
      if (!rechargeByProfession.has(src.profession)) {
        const skills = await getProfessionSkills(src.profession);
        rechargeByProfession.set(src.profession, new Map(skills.map((s) => [s.id, s.rechargeMs] as const)));
      }
      const res = await fetch(`https://dps.report/getJson?permalink=${encodeURIComponent(src.log)}`);
      if (!res.ok) throw new Error(`dps.report ${res.status}`);
      const ei = await res.json();
      const spec = src.spec === "Core" ? null : specId(src.spec);
      if (src.spec !== "Core" && spec === null) throw new Error(`unknown spec ${src.spec}`);
      const rotation = fromBenchmark(src, ei, rechargeByProfession.get(src.profession)!, spec);
      mkdirSync(dirname(file), { recursive: true });
      writeFileSync(file, JSON.stringify(rotation, null, 2) + "\n");
      written++;
      console.log(`ok   ${path}`);
    } catch (e) {
      failed.push(`${path}: ${(e as Error).message}`);
      console.log(`FAIL ${path}: ${(e as Error).message}`);
    }
    await sleep(400);  // be gentle with dps.report
  }
  console.log(`\n${written} written, ${skipped} kept, ${failed.length} failed`);
  for (const f of failed) console.log("  " + f);
}

const isMain = process.argv[1] && resolve(process.argv[1]) === resolve(import.meta.filename ?? "");
if (isMain) await main();
