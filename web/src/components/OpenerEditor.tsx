import type { SkillInfo } from "../gw2api/client";
import { useI18n } from "../i18n";
import type { RotationApi } from "../state/useRotation";
import { ListControls, dragProps } from "./ListControls";
import { SkillIcon } from "./SkillIcon";

export function OpenerEditor({ api, skills }: { api: RotationApi; skills: Map<number, SkillInfo> }) {
  const { t } = useI18n();
  const steps = api.rotation.opener;
  if (steps.length === 0) return <p className="muted empty">{t("openerEmpty")}</p>;
  return (
    <ol className="steps">
      {steps.map((s, i) => (
        <li key={i} className="steps__row" {...dragProps(i, api.moveOpenerStep)}>
          <span className="steps__num">{i + 1}</span>
          <SkillIcon id={s.skill} info={skills.get(s.skill)} />
          <span className="steps__name">{skills.get(s.skill)?.name ?? `#${s.skill}`}</span>
          <input className="steps__note" placeholder={t("note")} aria-label={t("note")} value={s.note ?? ""} maxLength={200}
            onChange={(e) => api.updateOpenerStep(i, { ...s, note: e.target.value || undefined })} />
          <label className="steps__optional">
            <input type="checkbox" checked={s.optional ?? false}
              onChange={(e) => api.updateOpenerStep(i, { ...s, optional: e.target.checked || undefined })} />
            {t("optional")}
          </label>
          <ListControls index={i} length={steps.length} onMove={api.moveOpenerStep} onRemove={api.removeOpenerStep} />
        </li>
      ))}
    </ol>
  );
}
