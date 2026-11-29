import { useEffect, useState } from "react";
import { useI18n } from "../i18n";
import type { Rotation } from "../model/rotation";
import { encodeShareCode } from "../model/shareCode";
import { validateRotation } from "../model/validate";

function fileName(r: Rotation): string {
  const base = r.meta.name.toLowerCase().replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "");
  return (base || "rotation") + ".json";
}

export function ExportPanel({ rotation }: { rotation: Rotation }) {
  const { t } = useI18n();
  const [code, setCode] = useState("");
  const [copied, setCopied] = useState(false);
  const check = validateRotation(rotation);

  useEffect(() => {
    let alive = true;
    setCopied(false);
    encodeShareCode(rotation).then((c) => { if (alive) setCode(c); });
    return () => { alive = false; };
  }, [rotation]);

  if (!check.ok) {
    return (
      <div className="panel error" role="alert">
        <p>{t("invalidRotation")}</p>
        <ul>{check.errors.map((e, i) => <li key={i}>{e}</li>)}</ul>
      </div>
    );
  }

  const copy = async () => {
    try { await navigator.clipboard.writeText(code); setCopied(true); } catch { setCopied(false); }
  };
  const download = () => {
    const url = URL.createObjectURL(new Blob([JSON.stringify(rotation, null, 2) + "\n"], { type: "application/json" }));
    const a = document.createElement("a");
    a.href = url; a.download = fileName(rotation); a.click();
    URL.revokeObjectURL(url);
  };

  return (
    <div className="panel export">
      <label htmlFor="export-code">{t("codeToCopy")}</label>
      <textarea id="export-code" rows={3} readOnly value={code} onFocus={(e) => e.currentTarget.select()} spellCheck={false} />
      <span className="inline">
        <button type="button" className="primary" onClick={copy} disabled={!code}>{t("copyCode")}</button>
        <button type="button" onClick={download}>{t("downloadJson")}</button>
        {copied && <span className="ok" role="status">{t("copied")}</span>}
      </span>
      <p className="muted small">{t("exportHint")}</p>
    </div>
  );
}
