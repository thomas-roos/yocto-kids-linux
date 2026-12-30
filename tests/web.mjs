// Drive the unkernel web page in a headless Chrome of its own.
// Used by the tests: open(), text(), type(), click(), picture(), close().
import { spawn } from "node:child_process";
import { mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { homedir } from "node:os";
import { join } from "node:path";

const CHROME = (process.env.KIDS_CHROME ?? "flatpak run --command=/app/bin/chrome com.google.Chrome").split(" ");
export const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

export async function open(url, { width = 1300, height = 1250, port = 9333 } = {}) {
  // Below ~/.var/app the Chrome of Flatpak may write. KIDS_PROFILES: another folder, such as in memory
  const profile = mkdtempSync(join(process.env.KIDS_PROFILES ?? join(homedir(), ".var/app/com.google.Chrome/cache"), "kids-test-"));
  const chrome = spawn(CHROME[0], [...CHROME.slice(1), "--headless=new", `--remote-debugging-port=${port}`,
    `--user-data-dir=${profile}`, "--no-first-run", "--mute-audio", `--window-size=${width},${height}`, "about:blank"],
    { stdio: "ignore", detached: true });
  let page;
  for (let i = 0; i < 300 && !page; i++) {
    await sleep(200);
    page = await fetch(`http://127.0.0.1:${port}/json`).then((r) => r.json(), () => [])
      .then((l) => l.find((t) => t.type === "page"));
  }
  if (!page) throw new Error("Chrome did not start");
  const ws = new WebSocket(page.webSocketDebuggerUrl);
  await new Promise((ok, no) => { ws.onopen = ok; ws.onerror = no; });
  let id = 0; const waiting = new Map(), log = [];
  ws.onmessage = ({ data }) => {
    const m = JSON.parse(data);
    if (m.id) { waiting.get(m.id)?.(m); waiting.delete(m.id); }
    if (m.method === "Runtime.exceptionThrown") log.push(m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text);
    if (m.method === "Runtime.consoleAPICalled") log.push(m.params.args.map((a) => a.value ?? a.description).join(" "));
  };
  const send = (method, params = {}) => new Promise((ok, no) => {
    waiting.set(++id, (m) => m.error ? no(new Error(m.error.message)) : ok(m.result));
    ws.send(JSON.stringify({ id, method, params }));
  });
  await send("Runtime.enable"); await send("Page.enable");
  await send("Emulation.setDeviceMetricsOverride", { width, height, deviceScaleFactor: 1, mobile: false });
  await send("Page.navigate", { url });
  const js = async (expression) => (await send("Runtime.evaluate", { expression, awaitPromise: true, returnByValue: true })).result.value;
  return {
    log, js,
    /** The text of the terminal. */
    text: () => js(`[...document.querySelectorAll(".xterm-rows > div")].map((d) => d.textContent.trimEnd()).join("\\n").trimEnd()`),
    status: () => js(`document.getElementById("status")?.textContent`),
    async type(text) {
      await js(`document.querySelector(".xterm-helper-textarea").focus()`);
      await send("Input.insertText", { text });
    },
    async key(key, code, windowsVirtualKeyCode, text) {
      for (const type of ["keyDown", "keyUp"]) await send("Input.dispatchKeyEvent", { type, key, code, windowsVirtualKeyCode, text });
    },
    /** Click on the screen of the machine, in parts of its size (0 to 1). */
    async click(x, y, { button = "left", hold = 100 } = {}) {
      const r = await js(`(({x, y, width, height}) => ({x, y, width, height}))(document.getElementById("screen").getBoundingClientRect())`);
      const at = { x: r.x + x * r.width, y: r.y + y * r.height };
      await send("Input.dispatchMouseEvent", { type: "mouseMoved", ...at });
      await sleep(200);
      await send("Input.dispatchMouseEvent", { type: "mousePressed", button, clickCount: 1, ...at });
      await sleep(hold);
      await send("Input.dispatchMouseEvent", { type: "mouseReleased", button, clickCount: 1, ...at });
    },
    async picture(file) { writeFileSync(file, Buffer.from((await send("Page.captureScreenshot")).data, "base64")); },
    async close() {
      await send("Browser.close").catch(() => {});
      ws.close(); await sleep(500);
      try { process.kill(-chrome.pid); } catch { /* gone */ }
      rmSync(profile, { recursive: true, force: true, maxRetries: 10, retryDelay: 300 });
    },
  };
}
