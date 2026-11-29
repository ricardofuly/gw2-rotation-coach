import { useI18n, type Key } from "../i18n";
import type { Condition } from "../model/rotation";

const KINDS: { type: Condition["type"]; label: Key; make: () => Condition }[] = [
  { type: "weaponSet", label: "condWeaponSet", make: () => ({ type: "weaponSet", set: 1 }) },
  { type: "buff", label: "condBuff", make: () => ({ type: "buff", buff: 1187, op: "present" }) },
  { type: "lastOf", label: "condLastOf", make: () => ({ type: "lastOf", skills: [1], is: 1 }) },
  { type: "sinceCast", label: "condSinceCast", make: () => ({ type: "sinceCast", skill: 1, minMs: 1000 }) },
];

const int = (v: string, min = 0) => Math.max(min, Math.floor(Number(v) || 0));

function Fields({ c, set }: { c: Condition; set: (c: Condition) => void }) {
  const { t } = useI18n();
  switch (c.type) {
    case "weaponSet":
      return (
        <select aria-label={t("condWeaponSet")} value={c.set} onChange={(e) => set({ ...c, set: Number(e.target.value) as 1 | 2 })}>
          <option value={1}>1</option><option value={2}>2</option>
        </select>
      );
    case "buff":
      return (
        <>
          <input type="number" min={1} aria-label={t("buffId")} placeholder={t("buffId")} value={c.buff}
            onChange={(e) => set({ ...c, buff: int(e.target.value, 1) })} />
          <select aria-label={t("condBuff")} value={c.op} onChange={(e) => set({ ...c, op: e.target.value as typeof c.op })}>
            <option value="present">present</option><option value="absent">absent</option>
            <option value=">=">≥</option><option value="<=">≤</option>
          </select>
          {(c.op === ">=" || c.op === "<=") && (
            <input type="number" min={0} aria-label={t("stacks")} placeholder={t("stacks")} value={c.stacks ?? 0}
              onChange={(e) => set({ ...c, stacks: int(e.target.value) })} />
          )}
        </>
      );
    case "lastOf":
      return (
        <>
          <input aria-label={t("groupSkills")} placeholder={t("groupSkills")} value={c.skills.join(", ")}
            onChange={(e) => {
              const ids = e.target.value.split(/[,\s]+/).map(Number).filter((n) => Number.isInteger(n) && n > 0);
              set({ ...c, skills: ids.length ? ids : c.skills });
            }} />
          <input type="number" min={1} aria-label={t("activeSkill")} placeholder={t("activeSkill")} value={c.is}
            onChange={(e) => set({ ...c, is: int(e.target.value, 1) })} />
        </>
      );
    case "sinceCast":
      return (
        <>
          <input type="number" min={1} aria-label={t("skillId")} placeholder={t("skillId")} value={c.skill}
            onChange={(e) => set({ ...c, skill: int(e.target.value, 1) })} />
          <input type="number" min={0} step={100} aria-label={t("minMs")} placeholder={t("minMs")} value={c.minMs}
            onChange={(e) => set({ ...c, minMs: int(e.target.value) })} />
        </>
      );
  }
}

export function ConditionEditor({ conditions, onChange }: { conditions: Condition[]; onChange: (c: Condition[]) => void }) {
  const { t } = useI18n();
  return (
    <div className="conditions">
      {conditions.map((c, i) => (
        <div key={i} className="conditions__row">
          <span className="conditions__kind">{t(KINDS.find((k) => k.type === c.type)!.label)}</span>
          <Fields c={c} set={(n) => onChange(conditions.map((x, j) => (j === i ? n : x)))} />
          <button type="button" aria-label={t("remove")} onClick={() => onChange(conditions.filter((_, j) => j !== i))}>✕</button>
        </div>
      ))}
      <select aria-label={t("addCondition")} value=""
        onChange={(e) => {
          const k = KINDS.find((x) => x.type === e.target.value);
          if (k) onChange([...conditions, k.make()]);
        }}>
        <option value="">+ {t("addCondition")}</option>
        {KINDS.map((k) => <option key={k.type} value={k.type}>{t(k.label)}</option>)}
      </select>
    </div>
  );
}
