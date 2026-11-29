import { useI18n } from "../i18n";

export function ListControls({ index, length, onMove, onRemove }: {
  index: number; length: number; onMove: (from: number, to: number) => void; onRemove: (i: number) => void;
}) {
  const { t } = useI18n();
  return (
    <span className="row-controls">
      <button type="button" aria-label={t("moveUp")} disabled={index === 0} onClick={() => onMove(index, index - 1)}>↑</button>
      <button type="button" aria-label={t("moveDown")} disabled={index === length - 1} onClick={() => onMove(index, index + 1)}>↓</button>
      <button type="button" aria-label={t("remove")} onClick={() => onRemove(index)}>✕</button>
    </span>
  );
}

/** Native HTML5 drag-and-drop helpers for reorderable lists. */
export function dragProps(index: number, onMove: (from: number, to: number) => void) {
  return {
    draggable: true,
    onDragStart: (e: React.DragEvent) => { e.dataTransfer.setData("text/plain", String(index)); e.dataTransfer.effectAllowed = "move"; },
    onDragOver: (e: React.DragEvent) => { e.preventDefault(); e.dataTransfer.dropEffect = "move"; },
    onDrop: (e: React.DragEvent) => {
      e.preventDefault();
      const from = Number(e.dataTransfer.getData("text/plain"));
      if (Number.isInteger(from)) onMove(from, index);
    },
  };
}
