import { describe, it, expect, vi, beforeEach } from "vitest";
import { render, screen, fireEvent, waitFor, cleanup } from "@testing-library/react";
import { readFileSync } from "node:fs";
import { resolve } from "node:path";
import App from "./App";
import { en } from "./i18n/en";
import { ptBR } from "./i18n/pt-BR";
import { decodeShareCode } from "./model/shareCode";
import { clearCache } from "./gw2api/client";

const code = readFileSync(resolve(__dirname, "../../schema/testdata/example.sharecode.txt"), "utf8").trim();

function okFetch() {
  vi.stubGlobal("fetch", vi.fn(async (url: string) => ({
    ok: true, status: 200,
    json: async () => (url.endsWith("/professions") ? ["Elementalist"] : []),
  })));
}

beforeEach(() => {
  cleanup(); clearCache(); vi.unstubAllGlobals();
  try { localStorage.clear(); } catch { /* ignore */ }
  Object.defineProperty(navigator, "language", { value: "en-US", configurable: true });
});

describe("App", () => {
  it("en and pt-BR have the same keys", () => {
    expect(Object.keys(ptBR).sort()).toEqual(Object.keys(en).sort());
  });

  it("importing a share code loads the rotation into the editor", async () => {
    okFetch();
    render(<App />);
    fireEvent.click(screen.getByRole("tab", { name: en.import }));
    fireEvent.change(screen.getByLabelText(en.shareCode), { target: { value: code } });
    fireEvent.click(screen.getByRole("button", { name: en.importCode }));
    await waitFor(() => expect(screen.getByDisplayValue("Example demo (not a benchmark)")).toBeTruthy());
  });

  it("invalid share code shows error message", async () => {
    okFetch();
    render(<App />);
    fireEvent.click(screen.getByRole("tab", { name: en.import }));
    fireEvent.change(screen.getByLabelText(en.shareCode), { target: { value: "nope" } });
    fireEvent.click(screen.getByRole("button", { name: en.importCode }));
    await waitFor(() => expect(screen.getAllByRole("alert").some((a) => a.textContent?.includes("GW2RC1:"))).toBe(true));
  });

  it("export produces a code that decodes to the current rotation", async () => {
    okFetch();
    render(<App />);
    fireEvent.click(screen.getByRole("tab", { name: en.import }));
    fireEvent.change(screen.getByLabelText(en.shareCode), { target: { value: code } });
    fireEvent.click(screen.getByRole("button", { name: en.importCode }));
    await waitFor(() => screen.getByDisplayValue("Example demo (not a benchmark)"));
    fireEvent.click(screen.getByRole("tab", { name: en.export }));
    const box = (await screen.findByLabelText(en.codeToCopy)) as HTMLTextAreaElement;
    await waitFor(() => expect(box.value.startsWith("GW2RC1:")).toBe(true));
    const decoded = await decodeShareCode(box.value);
    expect(decoded.ok && decoded.rotation.meta.name).toBe("Example demo (not a benchmark)");
  });

  it("API failure shows retry button", async () => {
    vi.stubGlobal("fetch", vi.fn(async () => { throw new Error("offline"); }));
    render(<App />);
    expect(await screen.findByRole("button", { name: en.retry })).toBeTruthy();
  });
});
