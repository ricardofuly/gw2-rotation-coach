import type { Rotation } from "./rotation";
import { validateRotation, type ValidationResult } from "./validate";

export const SHARE_PREFIX = "GW2RC1:";

function toBase64Url(bytes: Uint8Array): string {
  let bin = "";
  for (const b of bytes) bin += String.fromCharCode(b);
  return btoa(bin).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
}

function fromBase64Url(s: string): Uint8Array {
  if (!/^[A-Za-z0-9_-]*$/.test(s)) throw new Error("invalid characters");
  const b64 = s.replace(/-/g, "+").replace(/_/g, "/") + "===".slice((s.length + 3) % 4);
  const bin = atob(b64);
  const out = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
  return out;
}

async function pipe(bytes: Uint8Array, stream: CompressionStream | DecompressionStream): Promise<Uint8Array> {
  const source = new ReadableStream<Uint8Array>({
    start(c) { c.enqueue(bytes); c.close(); },
  });
  const reader = source.pipeThrough(stream as unknown as TransformStream<Uint8Array, Uint8Array>).getReader();
  const chunks: Uint8Array[] = [];
  let total = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    chunks.push(value);
    total += value.length;
  }
  const out = new Uint8Array(total);
  let off = 0;
  for (const c of chunks) { out.set(c, off); off += c.length; }
  return out;
}

export async function encodeShareCode(r: Rotation): Promise<string> {
  const json = new TextEncoder().encode(JSON.stringify(r));
  return SHARE_PREFIX + toBase64Url(await pipe(json, new CompressionStream("deflate-raw")));
}

export async function decodeShareCode(code: string): Promise<ValidationResult> {
  const clean = code.replace(/\s+/g, "");
  if (!clean.startsWith(SHARE_PREFIX)) {
    return { ok: false, errors: [`Share code must start with ${SHARE_PREFIX}`] };
  }
  let data: unknown;
  try {
    const raw = await pipe(fromBase64Url(clean.slice(SHARE_PREFIX.length)), new DecompressionStream("deflate-raw"));
    data = JSON.parse(new TextDecoder().decode(raw));
  } catch {
    return { ok: false, errors: ["Share code is corrupted or incomplete."] };
  }
  return validateRotation(data);
}
