// Boot the image in Chrome, start every game with the mouse and take pictures.
// Usage: node tests/unkernel-games.mjs <folder for the pictures> [image]
// The page must be served: scripts/serve.py of meta-unkernel, with the deploy folder
import { mkdirSync } from "node:fs";
import { open, sleep } from "./web.mjs";

const [out = "test-results/unkernel", image = "kids-image-dev"] = process.argv.slice(2);
mkdirSync(out, { recursive: true });
const p = await open(`http://127.0.0.1:8080/unkernel-web/?image=../${image}-unkernel-wasm32.rootfs.erofs&boot=1&display=1280x720&persist=0&net=0`);
const root = async (command, ms = 1500) => {
  await p.type(`clear; ${command}`); await p.key("Enter", "Enter", 13, "\r"); await sleep(ms);
  return p.text();
};
// Middle of each tile, in parts of the screen
const games = { tuxpaint: [0.30, 0.22], preschool: [0.50, 0.22], samegame: [0.695, 0.22], fifteen: [0.30, 0.62], pingus: [0.50, 0.62], supertux2: [0.695, 0.62] };
let failed = 0;
const check = (ok, name) => { console.log(`${ok ? "PASS" : "FAIL"}: ${name}`); failed += !ok; };
try {
  for (let i = 0; i < 40 && !/Booted/.test(await p.status() ?? ""); i++) await sleep(500);
  await sleep(6000);
  await p.picture(`${out}/menu.png`);
  await p.type("su -"); await p.key("Enter", "Enter", 13, "\r"); await sleep(1500);
  check(/run:1/.test(await root("echo run:$(pidof kids-launcher | wc -w)")), "the start menu runs");
  for (const [game, [x, y]] of Object.entries(games)) {
    await p.click(x, y);
    await sleep(game === "supertux2" ? 10000 : 5000);
    await p.picture(`${out}/${game}.png`);
    const text = await root(`echo run:$(ps | grep -v grep | grep -c '[ /]${game}')`);
    check(/run:[1-9]/.test(text), `${game} starts with a click`);
    await root(`killall -9 ${game} ${game}.bin 2>/dev/null; echo`, 2500);
  }
  check(/run:1/.test(await root("echo run:$(pidof kids-launcher | wc -w)")), "the start menu still runs");
  await p.picture(`${out}/end.png`);
} finally { await p.close(); }
process.exit(failed ? 1 : 0);
