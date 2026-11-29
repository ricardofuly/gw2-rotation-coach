import { useMemo } from "react";
import type { SkillInfo } from "../gw2api/client";
import { useI18n } from "../i18n";
import type { Rotation } from "../model/rotation";
import { simulate } from "../sim/preview";
import { SkillIcon } from "./SkillIcon";

export function PreviewPanel({ rotation, skills }: { rotation: Rotation; skills: Map<number, SkillInfo> }) {
  const { t } = useI18n();
  const casts = useMemo(() => {
    const recharge = new Map<number, number | undefined>();
    for (const [id, s] of skills) recharge.set(id, s.rechargeMs);
    return simulate(rotation, recharge, { steps: 16 });
  }, [rotation, skills]);

  return (
    <section className="preview" aria-label={t("preview")}>
      <h2>{t("preview")}</h2>
      {casts.length === 0 ? (
        <p className="muted">{t("previewEmpty")}</p>
      ) : (
        <>
          <div className="queue" aria-label={t("next")}>
            {casts.slice(0, 4).map((c, i) => (
              <SkillIcon key={i} id={c.skill} info={skills.get(c.skill)} size={i === 0 ? 64 : 44} ring={i === 0} />
            ))}
          </div>
          <p className="muted small">{t("previewHint")}</p>
          <ol className="timeline">
            {casts.map((c, i) => (
              <li key={i} className={c.phase === "opener" ? "timeline__opener" : ""}>
                <span className="timeline__t">{(c.atMs / 1000).toFixed(0)}s</span>
                <SkillIcon id={c.skill} info={skills.get(c.skill)} size={24} />
                <span>{skills.get(c.skill)?.name ?? `#${c.skill}`}</span>
              </li>
            ))}
          </ol>
        </>
      )}
    </section>
  );
}
