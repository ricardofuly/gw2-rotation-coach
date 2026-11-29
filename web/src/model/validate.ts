import Ajv2020 from "ajv/dist/2020";
import schema from "../../../schema/rotation.schema.json";
import { FORMAT_VERSION, type Rotation } from "./rotation";

const ajv = new Ajv2020({ allErrors: true, strict: false });
const check = ajv.compile(schema);

export type ValidationResult = { ok: true; rotation: Rotation } | { ok: false; errors: string[] };

export function validateRotation(data: unknown): ValidationResult {
  if (data && typeof data === "object" && "formatVersion" in data) {
    const v = (data as { formatVersion: unknown }).formatVersion;
    if (typeof v === "number" && v > FORMAT_VERSION) {
      return { ok: false, errors: [`Rotation was made with a newer version (formatVersion ${v}).`] };
    }
  }
  if (check(data)) return { ok: true, rotation: data as unknown as Rotation };
  const errors = (check.errors ?? []).map((e) => `${e.instancePath || "/"} ${e.message ?? "is invalid"}`);
  return { ok: false, errors: errors.length ? errors : ["Invalid rotation."] };
}
