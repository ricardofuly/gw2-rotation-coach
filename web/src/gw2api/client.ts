import { GW2_API } from "../config";

export interface SkillInfo {
  id: number; name: string; icon: string; slot?: string; rechargeMs?: number;
  professions: string[]; weaponType?: string; attunement?: string;
}
export interface SpecInfo { id: number; name: string; profession: string; elite: boolean; icon: string }

const TTL_MS = 24 * 60 * 60 * 1000;
const memory = new Map<string, unknown>();

export function clearCache(): void { memory.clear(); }

function readStore(key: string): unknown {
  try {
    const raw = localStorage.getItem("gw2rc:" + key);
    if (!raw) return undefined;
    const { t, data } = JSON.parse(raw) as { t: number; data: unknown };
    return Date.now() - t < TTL_MS ? data : undefined;
  } catch { return undefined; }
}
function writeStore(key: string, data: unknown): void {
  try { localStorage.setItem("gw2rc:" + key, JSON.stringify({ t: Date.now(), data })); } catch { /* storage unavailable */ }
}

async function get<T>(path: string): Promise<T> {
  if (memory.has(path)) return memory.get(path) as T;
  const stored = readStore(path);
  if (stored !== undefined) { memory.set(path, stored); return stored as T; }
  let res: Response;
  try {
    res = await fetch(GW2_API + path);
  } catch {
    throw new Error("GW2 API is unreachable. Check your connection and try again.");
  }
  if (!res.ok) throw new Error(`GW2 API error (${res.status}). Try again in a moment.`);
  const data = (await res.json()) as T;
  memory.set(path, data);
  writeStore(path, data);
  return data;
}

interface ApiSkill {
  id: number; name: string; icon: string; slot?: string; professions?: string[];
  weapon_type?: string; attunement?: string; facts?: { type: string; value?: number }[];
}

function toSkillInfo(s: ApiSkill): SkillInfo {
  const recharge = s.facts?.find((f) => f.type === "Recharge")?.value;
  return {
    id: s.id, name: s.name, icon: s.icon, slot: s.slot,
    rechargeMs: typeof recharge === "number" ? recharge * 1000 : undefined,
    professions: s.professions ?? [], weaponType: s.weapon_type, attunement: s.attunement,
  };
}

export async function getSkills(ids: number[]): Promise<Map<number, SkillInfo>> {
  const unique = [...new Set(ids)].sort((a, b) => a - b);
  const out = new Map<number, SkillInfo>();
  for (let i = 0; i < unique.length; i += 200) {
    const chunk = unique.slice(i, i + 200);
    const list = await get<ApiSkill[]>(`/skills?ids=${chunk.join(",")}`);
    for (const s of list) out.set(s.id, toSkillInfo(s));
  }
  return out;
}

export async function getProfessions(): Promise<string[]> {
  return get<string[]>("/professions");
}

interface ApiProfession {
  specializations: number[];
  skills: { id: number }[];
  weapons: Record<string, { skills: { id: number }[] }>;
}

const SCHEMA = "v=2019-12-19T00:00:00.000Z";

export async function getEliteSpecs(profession: string): Promise<SpecInfo[]> {
  const p = await get<ApiProfession>(`/professions/${profession}?${SCHEMA}`);
  const specs = await get<SpecInfo[]>(`/specializations?ids=${p.specializations.join(",")}`);
  return specs.filter((s) => s.elite);
}

export async function getProfessionSkills(profession: string): Promise<SkillInfo[]> {
  const p = await get<ApiProfession>(`/professions/${profession}?${SCHEMA}`);
  const ids = [...p.skills.map((s) => s.id), ...Object.values(p.weapons).flatMap((w) => w.skills.map((s) => s.id))];
  return [...(await getSkills(ids)).values()];
}
