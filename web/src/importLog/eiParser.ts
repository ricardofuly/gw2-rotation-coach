import type { Rotation, Rule, SkillOverride, Step } from "../model/rotation";

export interface EiPlayerSummary { index: number; name: string; profession: string; hasRotation: boolean }

interface EiCast { castTime: number; duration?: number }
interface EiRotationEntry { id: number; skills: EiCast[] }
interface EiPlayer { name?: string; profession?: string; rotation?: EiRotationEntry[] }
interface EiLog { players?: EiPlayer[]; skillMap?: Record<string, { name?: string; autoAttack?: boolean }> }

function players(ei: unknown): EiPlayer[] {
  const p = (ei as EiLog | null)?.players;
  if (!Array.isArray(p)) throw new Error("This file is not an Elite Insights JSON log (no players).");
  return p;
}

export function listPlayers(ei: unknown): EiPlayerSummary[] {
  return players(ei).map((p, index) => ({
    index, name: p.name ?? `Player ${index + 1}`, profession: p.profession ?? "?",
    hasRotation: Array.isArray(p.rotation) && p.rotation.length > 0,
  }));
}

export interface DraftOptions { openerWindowMs: number; profession: string }

/**
 * Builds a draft rotation from one player's casts.
 * apiRecharge: recharge per skill of the chosen profession (undefined = no recharge).
 * Skills absent from apiRecharge are treated as not belonging to the profession and dropped.
 */
export function draftFromLog(
  ei: unknown, playerIndex: number, opts: DraftOptions,
  apiRecharge: Map<number, number | undefined>, source?: string,
): Rotation {
  const player = players(ei)[playerIndex];
  if (!player || !Array.isArray(player.rotation) || player.rotation.length === 0) {
    throw new Error("This player has no rotation in the log.");
  }
  const skillMap = (ei as EiLog).skillMap ?? {};
  const isAuto = (id: number) => skillMap[`s${id}`]?.autoAttack === true;

  const casts = player.rotation
    .filter((e) => e.id > 0 && apiRecharge.has(e.id))
    .flatMap((e) => e.skills.map((c) => ({ skill: e.id, t: c.castTime })))
    .sort((a, b) => a.t - b.t);
  if (casts.length === 0) throw new Error("This player has no rotation in the log for the chosen profession.");

  const start = casts[0].t;
  const opener: Step[] = casts.filter((c) => c.t - start < opts.openerWindowMs).map((c) => ({ skill: c.skill }));
  const after = casts.filter((c) => c.t - start >= opts.openerWindowMs);

  const times = new Map<number, number[]>();
  for (const c of casts) times.set(c.skill, [...(times.get(c.skill) ?? []), c.t]);

  const skills: Record<string, SkillOverride> = {};
  const effective = new Map<number, number>();
  for (const [id, ts] of times) {
    const api = apiRecharge.get(id);
    let minGap = Infinity;
    for (let i = 1; i < ts.length; i++) minGap = Math.min(minGap, ts[i] - ts[i - 1]);
    if (api !== undefined && minGap < 0.95 * api) {
      skills[String(id)] = { rechargeMs: Math.round(minGap) };
      effective.set(id, Math.round(minGap));
    } else {
      effective.set(id, api ?? 0);
    }
  }

  const used = [...new Set(after.map((c) => c.skill))];
  used.sort((a, b) =>
    Number(isAuto(a)) - Number(isAuto(b)) ||
    (effective.get(b) ?? 0) - (effective.get(a) ?? 0) ||
    (times.get(b)?.length ?? 0) - (times.get(a)?.length ?? 0) ||
    a - b);
  const priority: Rule[] = used.map((skill) => (isAuto(skill) ? { skill, note: "Auto-attack" } : { skill }));

  return {
    formatVersion: 1,
    meta: {
      name: `${player.profession ?? opts.profession} draft from log`,
      profession: opts.profession,
      eliteSpec: null,
      role: "power-dps",
      author: player.name ?? "",
      ...(source ? { source } : {}),
      updated: new Date().toISOString().slice(0, 10),
    },
    ...(Object.keys(skills).length ? { skills } : {}),
    opener,
    priority,
    phaseRules: { pauseAfterMs: 3000, restartOpenerOn: ["afterPause", "newTarget"] },
  };
}
