import { useCallback, useEffect, useMemo, useState } from "react";
import { getSkills, type SkillInfo } from "./gw2api/client";
import { I18nProvider, useI18n, type Lang } from "./i18n";
import { emptyRotation, useRotation } from "./state/useRotation";
import { SpecPicker } from "./components/SpecPicker";
import { SkillPalette } from "./components/SkillPalette";
import { OpenerEditor } from "./components/OpenerEditor";
import { PriorityEditor } from "./components/PriorityEditor";
import { PreviewPanel } from "./components/PreviewPanel";
import { ImportPanel } from "./components/ImportPanel";
import { ExportPanel } from "./components/ExportPanel";
import { Gallery } from "./components/Gallery";
import type { Rotation } from "./model/rotation";
import "./styles.css";

type EditTab = "opener" | "priority";
type Panel = "import" | "export" | "gallery";

function rotationSkillIds(r: Rotation): number[] {
  return [...r.opener.map((s) => s.skill), ...r.priority.map((p) => p.skill)];
}

function Editor() {
  const { t, lang, setLang } = useI18n();
  const api = useRotation();
  const [professionSkills, setProfessionSkills] = useState<SkillInfo[]>([]);
  const [extra, setExtra] = useState<Map<number, SkillInfo>>(new Map());
  const [tab, setTab] = useState<EditTab>("opener");
  const [panel, setPanel] = useState<Panel | null>(null);

  const skills = useMemo(() => {
    const m = new Map(extra);
    for (const s of professionSkills) m.set(s.id, s);
    return m;
  }, [professionSkills, extra]);

  const onSkills = useCallback((list: SkillInfo[]) => setProfessionSkills(list), []);

  // Fetch names/icons for skills in the rotation that the profession list doesn't cover.
  useEffect(() => {
    const missing = rotationSkillIds(api.rotation).filter((id) => !skills.has(id));
    if (missing.length === 0) return;
    getSkills(missing).then((m) => setExtra((old) => new Map([...old, ...m]))).catch(() => { /* names fall back to IDs */ });
  }, [api.rotation, skills]);

  const load = (r: Rotation) => { api.load(r); setTab("opener"); };
  const pick = (id: number) => (tab === "opener" ? api.addOpenerStep(id) : api.addRule(id));
  const togglePanel = (p: Panel) => setPanel((cur) => (cur === p ? null : p));

  const restart = api.rotation.phaseRules.restartOpenerOn;
  const toggleRestart = (k: (typeof restart)[number]) =>
    api.setPhaseRules({ restartOpenerOn: restart.includes(k) ? restart.filter((x) => x !== k) : [...restart, k] });

  return (
    <div className="app">
      <header className="app__header">
        <div>
          <h1>{t("appTitle")}</h1>
          <p className="muted">{t("appSubtitle")}</p>
        </div>
        <div className="app__header-actions">
          <button type="button" onClick={() => load(emptyRotation())}>{t("newRotation")}</button>
          <label className="inline">
            <span className="sr-only">{t("language")}</span>
            <select aria-label={t("language")} value={lang} onChange={(e) => setLang(e.target.value as Lang)}>
              <option value="en">English</option>
              <option value="pt-BR">Português (BR)</option>
            </select>
          </label>
        </div>
      </header>

      <SpecPicker meta={api.rotation.meta} setMeta={api.setMeta} onSkills={onSkills} />

      <nav className="io" role="tablist" aria-label={`${t("import")} / ${t("export")}`}>
        {(["import", "export", "gallery"] as Panel[]).map((p) => (
          <button key={p} type="button" role="tab" aria-selected={panel === p} onClick={() => togglePanel(p)}>{t(p)}</button>
        ))}
      </nav>
      {panel === "import" && <ImportPanel current={api.rotation} professionSkills={professionSkills} onLoad={load} />}
      {panel === "export" && <ExportPanel rotation={api.rotation} />}
      {panel === "gallery" && <Gallery onLoad={load} />}

      <main className="workspace">
        <SkillPalette skills={professionSkills} targetLabel={t(tab)} onPick={pick} />
        <section className="editor">
          <div role="tablist" className="editor__tabs">
            {(["opener", "priority"] as EditTab[]).map((k) => (
              <button key={k} type="button" role="tab" aria-selected={tab === k} onClick={() => setTab(k)}>
                {t(k)} <span className="count">{k === "opener" ? api.rotation.opener.length : api.rotation.priority.length}</span>
              </button>
            ))}
          </div>
          {tab === "opener" ? <OpenerEditor api={api} skills={skills} /> : <PriorityEditor api={api} skills={skills} />}
          <fieldset className="phase">
            <label>
              <span>{t("pauseAfter")}</span>
              <input type="number" min={0} step={500} value={api.rotation.phaseRules.pauseAfterMs}
                onChange={(e) => api.setPhaseRules({ pauseAfterMs: Math.max(0, Math.floor(Number(e.target.value) || 0)) })} />
            </label>
            <span className="phase__restart">
              <span>{t("restartOn")}</span>
              {([["newTarget", "restartNewTarget"], ["afterPause", "restartAfterPause"], ["exitCombat", "restartExitCombat"]] as const).map(([k, label]) => (
                <label key={k} className="inline">
                  <input type="checkbox" checked={restart.includes(k)} onChange={() => toggleRestart(k)} /> {t(label)}
                </label>
              ))}
            </span>
          </fieldset>
        </section>
        <PreviewPanel rotation={api.rotation} skills={skills} />
      </main>
    </div>
  );
}

export default function App() {
  return <I18nProvider><Editor /></I18nProvider>;
}
