import { useMemo, useState } from "react";
import type { SkillInfo } from "../gw2api/client";
import { useI18n } from "../i18n";
import { SkillIcon } from "./SkillIcon";

const SLOT_ORDER = ["Weapon_1", "Weapon_2", "Weapon_3", "Weapon_4", "Weapon_5", "Profession_1", "Profession_2",
  "Profession_3", "Profession_4", "Profession_5", "Heal", "Utility", "Elite"];

function groupName(s: SkillInfo): string {
  if (s.weaponType && s.weaponType !== "None") return s.weaponType + (s.attunement ? ` · ${s.attunement}` : "");
  return (s.slot ?? "Other").replace(/_\d$/, "").replace("_", " ");
}

export function SkillPalette({ skills, targetLabel, onPick }: { skills: SkillInfo[]; targetLabel: string; onPick: (id: number) => void }) {
  const { t } = useI18n();
  const [filter, setFilter] = useState("");
  const groups = useMemo(() => {
    const f = filter.trim().toLowerCase();
    const list = skills.filter((s) => !f || s.name.toLowerCase().includes(f) || String(s.id) === f);
    const map = new Map<string, SkillInfo[]>();
    for (const s of list) map.set(groupName(s), [...(map.get(groupName(s)) ?? []), s]);
    for (const g of map.values()) g.sort((a, b) => SLOT_ORDER.indexOf(a.slot ?? "") - SLOT_ORDER.indexOf(b.slot ?? ""));
    return [...map.entries()].sort(([a], [b]) => a.localeCompare(b));
  }, [skills, filter]);

  return (
    <section className="palette" aria-label={t("skills")}>
      <h2>{t("skills")}</h2>
      {skills.length === 0 ? (
        <p className="muted">{t("skillsEmpty")}</p>
      ) : (
        <>
          <p className="muted small">{t("addTo", { tab: targetLabel })}</p>
          <input className="palette__filter" placeholder={t("skillsFilter")} aria-label={t("skillsFilter")}
            value={filter} onChange={(e) => setFilter(e.target.value)} />
          {groups.map(([name, list]) => (
            <div key={name} className="palette__group">
              <h3>{name}</h3>
              <div className="palette__grid">
                {list.map((s) => (
                  <button key={s.id} type="button" className="palette__skill" onClick={() => onPick(s.id)}
                    aria-label={`${s.name} (${s.id})`}>
                    <SkillIcon id={s.id} info={s} size={36} />
                  </button>
                ))}
              </div>
            </div>
          ))}
        </>
      )}
    </section>
  );
}
