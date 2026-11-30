export const FORMAT_VERSION = 1;

export type Slot =
  | "weapon1" | "weapon2" | "weapon3" | "weapon4" | "weapon5" | "heal"
  | "utility1" | "utility2" | "utility3" | "elite"
  | "profession1" | "profession2" | "profession3" | "profession4" | "profession5";

export type Role = "power-dps" | "condi-dps" | "quick-dps" | "alac-dps" | "heal-quick" | "heal-alac";

export type Condition =
  | { type: "weaponSet"; set: 1 | 2 }
  | { type: "buff"; buff: number; op: "present" | "absent" | ">=" | "<="; stacks?: number }
  | { type: "lastOf"; skills: number[]; is: number }
  | { type: "sinceCast"; skill: number; minMs: number };

export interface Step { skill: number; note?: string; optional?: boolean }
export interface Rule { skill: number; when?: Condition[]; note?: string }
export interface SkillOverride { rechargeMs?: number; slot?: Slot; label?: string }
export type RestartOn = "newTarget" | "afterPause" | "exitCombat";
export interface PhaseRules { pauseAfterMs: number; restartOpenerOn: RestartOn[] }

export interface RotationMeta {
  name: string;
  profession: string;
  eliteSpec: number | null;
  role: Role;
  author: string;
  source?: string;
  gameBuild?: number;
  buildCode?: string;  // GW2 build template chat code [&...]
  updated: string;
}

export interface Rotation {
  formatVersion: 1;
  meta: RotationMeta;
  skills?: Record<string, SkillOverride>;
  opener: Step[];
  priority: Rule[];
  phaseRules: PhaseRules;
}
