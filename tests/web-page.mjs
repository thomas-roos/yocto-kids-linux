// Test the page for GitHub Pages: start it with a click and play with mouse and keyboard.
// Usage: node tests/web-page.mjs [game] [address] [folder for the pictures]
// One game each time, as nobody may end the programs of the kids there. Several of these
// can run at the same time.
// The page must be served: scripts/serve.py of meta-unkernel, with the folder release/web
import { mkdirSync } from "node:fs";
import { open, sleep } from "./web.mjs";

const [game = "tuxpaint", url = "http://127.0.0.1:8081/", out = "test-results/web"] = process.argv.slice(2);
// Middle of each tile, in parts of the screen
const games = { tuxpaint: [0.30, 0.22], preschool: [0.50, 0.22], samegame: [0.695, 0.22], fifteen: [0.30, 0.62], pingus: [0.50, 0.62], supertux2: [0.695, 0.62] };
mkdirSync(out, { recursive: true });
const p = await open(url, { width: 1280, height: 760, port: 9334 + Object.keys(games).indexOf(game) });
let failed = 0;
const check = (ok, name) => { console.log(`${ok ? "PASS" : "FAIL"}: ${name}`); failed += !ok; };
let marks = 0;
/** Run a command in the console of the machine. */
const run = async (command) => {
  const n = ++marks;
  await p.js(`machine.vm.write(${JSON.stringify(`echo M''${n}; ${command}; echo E''${n}\r`)})`);
  for (let i = 0; i < 40; i++) {
    const m = (await p.js("machine.text")).match(new RegExp(`M${n}\\r?\\n([\\s\\S]*?)E${n}`));
    if (m) return m[1].trim();
    await sleep(250);
  }
  return "";
};
try {
  await sleep(2500); // the service worker loads the page again
  const start = Date.now();
  await p.js(`document.getElementById("start").click()`);
  for (let i = 0; i < 120 && await p.js(`document.getElementById("screen").hidden`); i++) await sleep(500);
  check(!await p.js(`document.getElementById("screen").hidden`), "the screen comes");
  for (let i = 0; i < 60 && !/\d/.test(await run("pidof kids-launcher")); i++) await sleep(500);
  console.log(`menu after ${Math.round((Date.now() - start) / 1000)} s`);
  await sleep(4000);
  await p.picture(`${out}/menu-${game}.png`);
  check(await p.js("document.activeElement.id") === "screen", "the picture has the keyboard from the start");
  // The first sound can be over before the picture is taken
  await p.js("setInterval(() => { window.heard ||= machine.sound.playing; }, 100); 0");
  await p.click(...games[game]);
  await sleep(game === "supertux2" ? 12000 : 7000);
  await p.picture(`${out}/${game}.png`);
  check(/\d/.test(await run(`pidof ${game} ${game}.bin`)), `${game} starts with a click`);
  // Same Game has no music, Fifteen has no sound at all
  if (["tuxpaint", "preschool", "pingus", "supertux2"].includes(game)) {
    for (let i = 0; i < 30 && !await p.js("window.heard === true"); i++) await sleep(500);
    check(await p.js("window.heard === true"), `sound of ${game} ${JSON.stringify(await p.js("machine.sound.stats()"))}`);
  }
  const errors = p.log.filter((l) => !/COOP\/COEP/.test(l));
  check(!errors.length, `no error in the page ${errors.slice(0, 3).join(" | ")}`);
} finally { await p.close(); }
process.exit(failed ? 1 : 0);
