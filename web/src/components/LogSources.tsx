import { useI18n } from "../i18n";

export function LogSources() {
  const { t } = useI18n();
  return (
    <div className="log-sources">
      <h3>{t("whereLogs")}</h3>
      <p className="muted small">{t("whereLogsText")}</p>
      <span className="inline">
        <a href="https://snowcrows.com/benchmarks" target="_blank" rel="noreferrer">{t("snowCrows")}</a>
        <a href="https://dps.report" target="_blank" rel="noreferrer">dps.report</a>
      </span>
    </div>
  );
}
