import { defineConfig, type Plugin } from "vite";
import react from "@vitejs/plugin-react";
import { createReadStream, existsSync, statSync } from "node:fs";
import { resolve, normalize, sep } from "node:path";

const BASE = "/gw2-rotation-coach/";
const ROTATIONS = resolve(import.meta.dirname, "../rotations");

/** Serves ../rotations at <base>rotations/ in dev (production copies it into dist in CI). */
function serveRotations(): Plugin {
  return {
    name: "serve-rotations",
    configureServer(server) {
      server.middlewares.use(`${BASE}rotations/`, (req, res, next) => {
        const rel = decodeURIComponent((req.url ?? "/").split("?")[0]);
        const file = normalize(resolve(ROTATIONS, "." + rel));
        if (!file.startsWith(ROTATIONS + sep) || !existsSync(file) || !statSync(file).isFile()) return next();
        res.setHeader("Content-Type", file.endsWith(".json") ? "application/json" : "text/plain");
        createReadStream(file).pipe(res);
      });
    },
  };
}

export default defineConfig({
  base: BASE,
  plugins: [react(), serveRotations()],
});
