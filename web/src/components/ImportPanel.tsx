import { useState } from "react";
import type { SkillInfo } from "../gw2api/client";
import { useI18n } from "../i18n";
import { draftFromLog, listPlayers, type EiPlayerSummary } from "../importLog/eiParser";
import { fetchDpsReport } from "../importLog/dpsReport";
import type { Rotation } from "../model/rotation";
import { decodeShareCode } from "../model/shareCode";
import { validateRotation } from "../model/validate";
import { LogSources } from "./LogSources";

interface Props { current: Rotation; professionSkills: SkillInfo[]; onLoad: (r: Rotation) => void }

export function ImportPanel({ current, professionSkills, onLoad }: Props) {
  const { t } = useI18n();
  const [code, setCode] = useState("");
  const [link, setLink] = useState("");
  const [log, setLog] = useState<{ data: unknown; players: EiPlayerSummary[]; source?: string } | null>(null);
  const [player, setPlayer] = useState(0);
  const [windowSec, setWindowSec] = useState(10);
  const [error, setError] = useState<string[] | null>(null);
  const [status, setStatus] = useState<string | null>(null);

  const fail = (msgs: string[]) => { setStatus(null); setError(msgs); };
  const loaded = (r: Rotation) => { setError(null); setStatus(t("imported")); onLoad(r); };

  const useLog = (data: unknown, source?: string) => {
    const players = listPlayers(data);
    setLog({ data, players, source });
    setPlayer(players.find((p) => p.hasRotation)?.index ?? 0);
    setError(null);
  };

  const onCode = async () => {
    const r = await decodeShareCode(code);
    if (r.ok) loaded(r.rotation); else fail(r.errors);
  };

  const onFile = async (file: File | undefined) => {
    if (!file) return;
    try {
      const data = JSON.parse(await file.text());
      if (data && typeof data === "object" && "players" in data) { useLog(data); return; }
      const r = validateRotation(data);
      if (r.ok) loaded(r.rotation); else fail([t("invalidRotation"), ...r.errors]);
    } catch (e) {
      fail([(e as Error).message]);
    }
  };

  const onLink = async () => {
    try { useLog(await fetchDpsReport(link), link.trim()); } catch (e) { fail([(e as Error).message]); }
  };

  const onDraft = () => {
    if (!log) return;
    if (professionSkills.length === 0) { fail([t("draftNeedsProfession")]); return; }
    const recharge = new Map(professionSkills.map((s) => [s.id, s.rechargeMs] as const));
    try {
      const draft = draftFromLog(log.data, player,
        { openerWindowMs: Math.max(1, windowSec) * 1000, profession: current.meta.profession }, recharge, log.source);
      draft.meta.eliteSpec = current.meta.eliteSpec;
      loaded(draft);
    } catch (e) {
      fail([(e as Error).message]);
    }
  };

  return (
    <div className="panel import">
      <div className="import__block">
        <label htmlFor="share-code">{t("shareCode")}</label>
        <textarea id="share-code" rows={3} value={code} onChange={(e) => setCode(e.target.value)} spellCheck={false} />
        <button type="button" onClick={onCode} disabled={!code.trim()}>{t("importCode")}</button>
      </div>
      <div className="import__block">
        <label htmlFor="import-file">{t("rotationFile")}</label>
        <input id="import-file" type="file" accept=".json,application/json" onChange={(e) => onFile(e.target.files?.[0])} />
        <label htmlFor="dps-link">{t("dpsReportLink")}</label>
        <span className="inline">
          <input id="dps-link" type="url" placeholder="https://dps.report/…" value={link} onChange={(e) => setLink(e.target.value)} />
          <button type="button" onClick={onLink} disabled={!link.trim()}>{t("loadLog")}</button>
        </span>
        <LogSources />
        {log && (
          <div className="import__log">
            <label>
              <span>{t("player")}</span>
              <select value={player} onChange={(e) => setPlayer(Number(e.target.value))}>
                {log.players.map((p) => (
                  <option key={p.index} value={p.index} disabled={!p.hasRotation}>{p.name} ({p.profession})</option>
                ))}
              </select>
            </label>
            <label>
              <span>{t("openerWindow")}</span>
              <input type="number" min={1} max={60} value={windowSec} onChange={(e) => setWindowSec(Number(e.target.value))} />
            </label>
            <button type="button" onClick={onDraft}>{t("makeDraft")}</button>
          </div>
        )}
      </div>
      {error && <div className="error" role="alert">{error.map((m, i) => <p key={i}>{m}</p>)}</div>}
      {status && <p className="ok" role="status">{status}</p>}
    </div>
  );
}
