import { useEffect, useMemo, useState } from "react";
import { REPO_URL } from "../config";
import { useI18n } from "../i18n";
import type { Rotation } from "../model/rotation";
import { validateRotation } from "../model/validate";
import { LogSources } from "./LogSources";

interface Entry {
  path: string; name: string; profession: string; eliteSpec: number | null; role: string; author: string;
  updated: string; buildCode?: string; source?: string;
}

const base = () => `${import.meta.env.BASE_URL ?? "/"}rotations/`;
const isDraft = (e: Entry) => e.author.startsWith("Benchmark draft");

export function Gallery({ onLoad }: { onLoad: (r: Rotation) => void }) {
  const { t } = useI18n();
  const [entries, setEntries] = useState<Entry[] | null>(null);
  const [error, setError] = useState<string | null>(null);
  const [prof, setProf] = useState("");
  const [role, setRole] = useState("");
  const [query, setQuery] = useState("");
  const [copied, setCopied] = useState<string | null>(null);

  useEffect(() => {
    fetch(base() + "index.json")
      .then((r) => (r.ok ? r.json() : Promise.reject(new Error(String(r.status)))))
      .then((idx: { rotations: Entry[] }) => setEntries(idx.rotations ?? []))
      .catch(() => setError(t("galleryLoadError")));
  }, [t]);

  const open = async (e: Entry) => {
    try {
      const res = await fetch(base() + e.path);
      const v = validateRotation(await res.json());
      if (v.ok) onLoad(v.rotation); else setError([t("invalidRotation"), ...v.errors].join(" "));
    } catch {
      setError(t("galleryLoadError"));
    }
  };

  const copyCode = async (e: Entry) => {
    if (!e.buildCode) return;
    try { await navigator.clipboard.writeText(e.buildCode); setCopied(e.path); } catch { setCopied(null); }
  };

  const shown = useMemo(() => {
    const q = query.trim().toLowerCase();
    return (entries ?? []).filter((e) =>
      (!prof || e.profession === prof) && (!role || e.role === role) &&
      (!q || `${e.name} ${e.profession}`.toLowerCase().includes(q)));
  }, [entries, prof, role, query]);
  const professions = [...new Set((entries ?? []).map((e) => e.profession))].sort();
  const roles = [...new Set((entries ?? []).map((e) => e.role))].sort();

  return (
    <div className="panel gallery">
      <div className="gallery__filters">
        <input type="search" aria-label={t("search")} placeholder={t("search")} value={query}
          onChange={(e) => setQuery(e.target.value)} />
        <select aria-label={t("profession")} value={prof} onChange={(e) => setProf(e.target.value)}>
          <option value="">{t("allProfessions")}</option>
          {professions.map((p) => <option key={p}>{p}</option>)}
        </select>
        <select aria-label={t("role")} value={role} onChange={(e) => setRole(e.target.value)}>
          <option value="">{t("allRoles")}</option>
          {roles.map((r) => <option key={r}>{r}</option>)}
        </select>
        {entries && <span className="muted small">{t("galleryCount", { n: String(shown.length) })}</span>}
      </div>
      <p className="muted small">{t("galleryCredit")}</p>
      {error && <p className="error" role="alert">{error}</p>}
      {entries && shown.length === 0 && <p className="muted">{t("galleryEmpty")}</p>}
      <ul className="gallery__list">
        {shown.map((e) => (
          <li key={e.path}>
            <div className="gallery__info">
              <span className="gallery__name">{e.name}</span>
              <span className="muted small">
                {e.profession} / {e.role} / {e.updated}
                {isDraft(e) && <span className="badge">{t("benchmarkDraft")}</span>}
              </span>
            </div>
            <div className="gallery__actions">
              {e.source && <a href={e.source} target="_blank" rel="noreferrer">{t("viewLog")}</a>}
              {e.buildCode && (
                <button type="button" onClick={() => copyCode(e)}>
                  {copied === e.path ? t("copied") : t("copyBuildCode")}
                </button>
              )}
              <button type="button" className="primary" onClick={() => open(e)}>{t("open")}</button>
            </div>
          </li>
        ))}
      </ul>
      <div className="gallery__footer">
        <LogSources />
        <a href={`${REPO_URL}/blob/master/rotations/README.md`} target="_blank" rel="noreferrer">{t("submit")}</a>
      </div>
    </div>
  );
}
