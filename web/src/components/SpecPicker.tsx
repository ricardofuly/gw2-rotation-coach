import { useCallback, useEffect, useState } from "react";
import { getEliteSpecs, getProfessions, getProfessionSkills, type SkillInfo, type SpecInfo } from "../gw2api/client";
import { useI18n } from "../i18n";
import type { RotationMeta, Role } from "../model/rotation";

const ROLES: Role[] = ["power-dps", "condi-dps", "quick-dps", "alac-dps", "heal-quick", "heal-alac"];

interface Props {
  meta: RotationMeta;
  setMeta: (m: Partial<RotationMeta>) => void;
  onSkills: (skills: SkillInfo[]) => void;
}

export function SpecPicker({ meta, setMeta, onSkills }: Props) {
  const { t } = useI18n();
  const [professions, setProfessions] = useState<string[]>([]);
  const [specs, setSpecs] = useState<SpecInfo[]>([]);
  const [error, setError] = useState<string | null>(null);
  const [loading, setLoading] = useState(false);
  const [attempt, setAttempt] = useState(0);

  const retry = useCallback(() => { setError(null); setAttempt((a) => a + 1); }, []);

  useEffect(() => {
    let alive = true;
    setLoading(true);
    (async () => {
      try {
        const list = await getProfessions();
        if (!alive) return;
        setProfessions(list);
        const [sp, sk] = await Promise.all([getEliteSpecs(meta.profession), getProfessionSkills(meta.profession)]);
        if (!alive) return;
        setSpecs(sp);
        onSkills(sk);
      } catch (e) {
        if (alive) setError((e as Error).message);
      } finally {
        if (alive) setLoading(false);
      }
    })();
    return () => { alive = false; };
  }, [meta.profession, attempt, onSkills]);

  const professionOptions = professions.length ? professions : [meta.profession];

  return (
    <section className="spec-picker" aria-label={t("profession")}>
      <label>
        <span>{t("profession")}</span>
        <select value={meta.profession} onChange={(e) => setMeta({ profession: e.target.value, eliteSpec: null })}>
          {professionOptions.map((p) => <option key={p} value={p}>{p}</option>)}
        </select>
      </label>
      <label>
        <span>{t("eliteSpec")}</span>
        <select value={meta.eliteSpec ?? ""} onChange={(e) => setMeta({ eliteSpec: e.target.value ? Number(e.target.value) : null })}>
          <option value="">{t("core")}</option>
          {specs.map((s) => <option key={s.id} value={s.id}>{s.name}</option>)}
          {meta.eliteSpec !== null && !specs.some((s) => s.id === meta.eliteSpec) && (
            <option value={meta.eliteSpec}>#{meta.eliteSpec}</option>
          )}
        </select>
      </label>
      <label className="spec-picker__wide">
        <span>{t("rotationName")}</span>
        <input value={meta.name} maxLength={120} onChange={(e) => setMeta({ name: e.target.value })} />
      </label>
      <label>
        <span>{t("role")}</span>
        <select value={meta.role} onChange={(e) => setMeta({ role: e.target.value as Role })}>
          {ROLES.map((r) => <option key={r} value={r}>{r}</option>)}
        </select>
      </label>
      <label>
        <span>{t("author")}</span>
        <input value={meta.author} maxLength={120} onChange={(e) => setMeta({ author: e.target.value })} />
      </label>
      <label className="spec-picker__wide">
        <span>{t("source")}</span>
        <input value={meta.source ?? ""} maxLength={500}
          onChange={(e) => setMeta({ source: e.target.value || undefined })} />
      </label>
      <label className="spec-picker__wide">
        <span>{t("buildCode")}</span>
        <input value={meta.buildCode ?? ""} maxLength={400} placeholder={t("buildCodePlaceholder")} spellCheck={false}
          onChange={(e) => setMeta({ buildCode: e.target.value.trim() || undefined })} />
      </label>
      {loading && <p className="muted" role="status">{t("loadingApi")}</p>}
      {error && (
        <p className="error" role="alert">
          {error} <button type="button" onClick={retry}>{t("retry")}</button>
        </p>
      )}
    </section>
  );
}
