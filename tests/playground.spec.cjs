/* Run with Node and Playwright installed. Optionally set CHROMIUM_EXECUTABLE. */
const assert = require("node:assert/strict");
const {spawnSync} = require("node:child_process");
const fs = require("node:fs");
const http = require("node:http");
const os = require("node:os");
const path = require("node:path");
const {chromium} = require("playwright");

const root = path.resolve(__dirname, "..");
const html = fs.readFileSync(path.join(root, "docs/index.html"));
const base = "https://cdn.jsdelivr.net/pyodide/v0.27.7/full/";
const assets = ["pyodide.js", "pyodide.asm.js", "pyodide.asm.wasm", "python_stdlib.zip", "pyodide-lock.json"]
  .map(name => base + name);

function terminal(file, cwd = root) {
  const result = spawnSync("python3", [path.join(root, "qx_probe.py"), "--format", "json", file],
    {cwd, encoding: "utf8"});
  assert.ok([0, 1].includes(result.status), result.stderr);
  return JSON.parse(result.stdout).findings;
}

async function findings(page) {
  return page.locator("[data-finding]").evaluateAll(items =>
    items.map(item => {
      const row = JSON.parse(item.dataset.finding);
      if (item.querySelector("p").textContent !== row.message ||
          item.querySelector("h3").textContent !== `${row.level} · ${row.code}` ||
          item.querySelector("code").textContent !== `${row.file} · line ${row.line}` ||
          !item.querySelector("blockquote").textContent ||
          !item.querySelector("a").href.startsWith("https://www.qnx.com/developers/docs/8.0/")) {
        throw new Error("Finding markup differs from its data");
      }
      return row;
    }));
}

async function run() {
  const server = http.createServer((request, response) => {
    if (request.url !== "/") {
      response.writeHead(404).end();
      return;
    }
    response.writeHead(200, {"Content-Type": "text/html; charset=utf-8", "Cache-Control": "no-store"});
    response.end(html);
  });
  const scratch = fs.mkdtempSync(path.join(os.tmpdir(), "qx-playground-"));
  let browser;
  try {
    await new Promise(resolve => server.listen(0, "127.0.0.1", resolve));
    const url = `http://127.0.0.1:${server.address().port}/`;
    browser = await chromium.launch({args: ["--no-sandbox"], executablePath: process.env.CHROMIUM_EXECUTABLE});
    const context = await browser.newContext({
      viewport: {width: 1920, height: 1080},
      deviceScaleFactor: 1,
      colorScheme: "light",
      permissions: ["clipboard-read", "clipboard-write"]
    });
    const page = await context.newPage();
    const seen = [];
    const errors = [];
    page.on("pageerror", error => errors.push(error.message));
    page.on("request", request => {
      seen.push([request.method(), request.url(), request.postData()]);
    });
    page.on("requestfailed", request => console.error("Request failed", request.url(), request.failure()?.errorText));
    page.on("console", message => {
      if (["error", "warning"].includes(message.type())) console.error(message.text());
    });
    const start = performance.now();
    await page.goto(url, {waitUntil: "domcontentloaded"});
    const domReady = performance.now() - start;
    await page.locator("#runtime").getByText("Python ready", {exact: false}).waitFor({timeout: 30000});
    const pythonReady = performance.now() - start;
    await page.evaluate(() => document.fonts.ready.then(() => undefined));
    const gallery = process.env.PLAYGROUND_GALLERY;
    if (gallery) fs.mkdirSync(gallery, {recursive: true});
    async function capture(name) {
      if (gallery) await page.screenshot({path: path.join(gallery, name + ".png")});
    }
    await capture("qx-playground-home");

    const examples = [
      ["Faulty handler", "tests/fixtures/qnx80_resmgr_qx004_no_gate.c"],
      ["Official example", "examples/qnx80_resmgr_official_example.c"],
      ["Case to fix", "examples/qnx80_resmgr_relative_path.c"]
    ];
    for (const [label, file] of examples) {
      await page.getByRole("button", {name: label, exact: true}).click();
      assert.match(await page.locator("#result-status").innerText(), /Live analysis/);
      assert.deepEqual(await findings(page), terminal(file));
      if (label === "Faulty handler") await capture("qx-playground-finding");
    }

    const paste = fs.readFileSync(path.join(root, examples[0][1]), "utf8") + "\n/* Clipboard parity check. */\n";
    fs.writeFileSync(path.join(scratch, "pasted.c"), paste);
    await page.locator("#source").fill("");
    await page.evaluate(value => navigator.clipboard.writeText(value), paste);
    await page.locator("#source").press("Control+V");
    assert.equal(await page.locator("#source").inputValue(), paste);
    await page.getByRole("button", {name: "Analyse code"}).click();
    assert.deepEqual(await findings(page), terminal("pasted.c", scratch));

    await page.getByRole("tab", {name: "Playground"}).focus();
    await page.keyboard.press("ArrowRight");
    assert.equal(await page.getByRole("tab", {name: "Proven on QNX 8.0"}).getAttribute("aria-selected"), "true");
    assert.equal(await page.locator("#captures tbody tr").count(), 2);
    assert.match(await page.locator("#captures").innerText(), /ret=-1 errno=22[\s\S]*ret=1 errno=0/);
    assert.equal(await page.locator("#matrix > .table tbody tr").count(), 11);
    assert.equal(await page.locator("#matrix details tbody tr").count(), 110);
    await capture("qx-playground-proofs");
    const background = () => page.locator("body").evaluate(node => getComputedStyle(node).backgroundColor);
    const light = await background();
    await page.emulateMedia({colorScheme: "dark"});
    assert.notEqual(await background(), light);
    await page.setViewportSize({width: 390, height: 844});
    assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth));

    const expected = [url, ...assets].sort().map(address => ["GET", address, null]);
    assert.deepEqual(seen.sort((a, b) => a[1].localeCompare(b[1])), expected.sort((a, b) => a[1].localeCompare(b[1])));
    assert.deepEqual(errors, []);
    console.log(JSON.stringify({domReadyMs: Math.round(domReady), pythonReadyMs: Math.round(pythonReady), requests: seen}, null, 2));
    await context.close();

    // A changed CDN script must be rejected before it executes.
    const degraded = await browser.newPage();
    await degraded.route(base + "pyodide.js", route => route.fulfill({
      contentType: "application/javascript",
      headers: {"Access-Control-Allow-Origin": "*"},
      body: "window.unverifiedScriptExecuted = true;"
    }));
    await degraded.goto(url, {waitUntil: "domcontentloaded"});
    await degraded.getByText("Python could not load", {exact: false}).waitFor();
    assert.equal(await degraded.evaluate(() => window.unverifiedScriptExecuted), undefined);
    for (const [label, file] of examples) {
      await degraded.getByRole("button", {name: label, exact: true}).click();
      assert.match(await degraded.locator("#result-status").innerText(), /Saved example result/);
      assert.deepEqual(await findings(degraded), terminal(file));
    }
    assert.ok(await degraded.getByRole("button", {name: "Analyse code"}).isDisabled());
    console.log("PASS: live example and clipboard parity, proof tables, keyboard, dark mode and narrow viewport, request allowlist, altered-script fallback.");
  } finally {
    await browser?.close();
    await new Promise(resolve => server.close(resolve));
    fs.rmSync(scratch, {recursive: true, force: true});
  }
}

run().catch(error => {
  console.error(error);
  process.exitCode = 1;
});
