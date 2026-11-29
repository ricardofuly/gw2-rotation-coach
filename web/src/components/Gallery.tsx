import { useEffect, useState } from "react";
import { REPO_URL } from "../config";
import { useI18n } from "../i18n";
import type { Rotation } from "../model/rotation";
import { validateRotation } from "../model/validate";

interface Entry { path: string; name: string; profession: string; eliteSpec: number | null; role: string; author: string; updated: string }

const base = () => `${import.meta.env.BASE_URL ?? "/"}rotations/`;

export function Gallery({ onLoad }: { onLoad: (r: Rotation) => void }) {
  const { t } = useI18n();
  const [entries, setEntries] = useState<Entry[] | null>(null);
  const [error, setError] = useState<string | null>(null);
  const [prof, setProf] = useState("");
  const [role, setRole] = useState("");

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

  const shown = (entries ?? []).filter((e) => (!prof || e.profession === prof) && (!role || e.role === role));
  const professions = [...new Set((entries ?? []).map((e) => e.profession))].sort();
  const roles = [...new Set((entries ?? []).map((e) => e.role))].sort();

  return (
    <div className="panel gallery">
      <span className="inline">
        <select aria-label={t("profession")} value={prof} onChange={(e) => setProf(e.target.value)}>
          <option value="">{t("allProfessions")}</option>
          {professions.map((p) => <option key={p}>{p}</option>)}
        </select>
        <select aria-label={t("role")} value={role} onChange={(e) => setRole(e.target.value)}>
          <option value="">{t("allRoles")}</option>
          {roles.map((r) => <option key={r}>{r}</option>)}
        </select>
        <a href={`${REPO_URL}/blob/main/rotations/README.md`} target="_blank" rel="noreferrer">{t("submit")}</a>
      </span>
      {error && <p className="error" role="alert">{error}</p>}
      {entries && shown.length === 0 && <p className="muted">{t("galleryEmpty")}</p>}
      <ul className="gallery__list">
        {shown.map((e) => (
          <li key={e.path}>
            <span className="gallery__name">{e.name}</span>
            <span className="muted small">{e.profession} / {e.role} / {e.author} / {e.updated}</span>
            <button type="button" onClick={() => open(e)}>{t("open")}</button>
          </li>
        ))}
      </ul>
    </div>
  );
}
