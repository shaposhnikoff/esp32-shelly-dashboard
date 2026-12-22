// Bundles the page and copies the firmware next to it.
//   node build.mjs [folder with bootloader.bin, partitions.bin, firmware.bin]
import { execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import { cpSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { build } from "esbuild";

const root = resolve(import.meta.dirname, "..");
const firmware = resolve(process.argv[2] ?? join(root, ".pio/build/shelly-dashboard"));
const out = join(root, "dist/web");

const header = readFileSync(join(root, ".pio/generated/dash_config.h"), "utf8");
if (!header.includes("#define DASH_WEB_BUILD 1")) {
  // A normal build contains the Wi-Fi password and must never be put on a site.
  throw new Error("The last build is not a web build. Run: make web-firmware");
}

rmSync(out, { recursive: true, force: true });
mkdirSync(join(out, "firmware"), { recursive: true });
await build({
  entryPoints: [join(import.meta.dirname, "app.js")],
  bundle: true,
  minify: true,
  format: "esm",
  target: "es2022",
  outdir: out,
  loader: { ".woff": "empty", ".woff2": "file" },
  assetNames: "fonts/[name]-[hash]",
  legalComments: "linked",
});
cpSync(join(import.meta.dirname, "index.html"), join(out, "index.html"));

const parts = [
  ["bootloader.bin", 0x0],
  ["partitions.bin", 0x8000],
  ["firmware.bin", 0x10000],
].map(([name, address]) => {
  const data = readFileSync(join(firmware, name));
  writeFileSync(join(out, "firmware", name), data);
  return {
    path: `firmware/${name}`,
    address,
    size: data.length,
    sha256: createHash("sha256").update(data).digest("hex"),
  };
});
const version = execFileSync("git", ["rev-parse", "--short", "HEAD"], { cwd: root }).toString().trim();
const date = new Date().toISOString().slice(0, 10);
writeFileSync(join(out, "firmware.json"), `${JSON.stringify({ version, date, parts }, null, 2)}\n`);
console.log(`Site ready: ${out}, build ${version}`);
