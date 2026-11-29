import type { SkillInfo } from "../gw2api/client";
import { useI18n } from "../i18n";
import type { RotationApi } from "../state/useRotation";
import { ConditionEditor } from "./ConditionEditor";
import { ListControls, dragProps } from "./ListControls";
import { SkillIcon } from "./SkillIcon";

export function PriorityEditor({ api, skills }: { api: RotationApi; skills: Map<number, SkillInfo> }) {
  const { t } = useI18n();
  const rules = api.rotation.priority;
  if (rules.length === 0) return <p className="muted empty">{t("priorityEmpty")}</p>;
  return (
    <ol className="steps">
      {rules.map((r, i) => (
        <li key={i} className="steps__row steps__row--rule" {...dragProps(i, api.moveRule)}>
          <span className="steps__num">{i + 1}</span>
          <SkillIcon id={r.skill} info={skills.get(r.skill)} />
          <span className="steps__name">{skills.get(r.skill)?.name ?? `#${r.skill}`}</span>
          <input className="steps__note" placeholder={t("note")} aria-label={t("note")} value={r.note ?? ""} maxLength={200}
            onChange={(e) => api.updateRule(i, { ...r, note: e.target.value || undefined })} />
          <ListControls index={i} length={rules.length} onMove={api.moveRule} onRemove={api.removeRule} />
          <ConditionEditor conditions={r.when ?? []}
            onChange={(when) => api.updateRule(i, { ...r, when: when.length ? when : undefined })} />
        </li>
      ))}
    </ol>
  );
}
