import type { SkillInfo } from "../gw2api/client";

export function SkillIcon({ id, info, size = 40, ring = false }: { id: number; info?: SkillInfo; size?: number; ring?: boolean }) {
  const label = info?.name ?? `#${id}`;
  return (
    <span className={"skill-icon" + (ring ? " skill-icon--next" : "")} style={{ width: size, height: size }} title={label}>
      {info?.icon ? <img src={info.icon} alt={label} width={size} height={size} /> : <span className="skill-icon__fallback">{id}</span>}
    </span>
  );
}
