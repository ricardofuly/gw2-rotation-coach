import { createContext, useContext, useState, type ReactNode } from "react";
import { en, type Strings } from "./en";
import { ptBR } from "./pt-BR";

export type Lang = "en" | "pt-BR";
const tables: Record<Lang, Strings> = { en, "pt-BR": ptBR };
export type Key = keyof typeof en;

function detect(): Lang {
  try {
    const saved = localStorage.getItem("gw2rc:lang");
    if (saved === "en" || saved === "pt-BR") return saved;
  } catch { /* storage unavailable */ }
  return typeof navigator !== "undefined" && navigator.language?.toLowerCase().startsWith("pt") ? "pt-BR" : "en";
}

interface I18n { lang: Lang; setLang: (l: Lang) => void; t: (k: Key, vars?: Record<string, string>) => string }
const Ctx = createContext<I18n | null>(null);

export function I18nProvider({ children }: { children: ReactNode }) {
  const [lang, setLangState] = useState<Lang>(detect);
  const setLang = (l: Lang) => {
    setLangState(l);
    try { localStorage.setItem("gw2rc:lang", l); } catch { /* storage unavailable */ }
  };
  const t = (k: Key, vars?: Record<string, string>) =>
    Object.entries(vars ?? {}).reduce((s, [n, v]) => s.replace(`{${n}}`, v), tables[lang][k]);
  return <Ctx.Provider value={{ lang, setLang, t }}>{children}</Ctx.Provider>;
}

export function useI18n(): I18n {
  const v = useContext(Ctx);
  if (!v) throw new Error("useI18n outside I18nProvider");
  return v;
}
