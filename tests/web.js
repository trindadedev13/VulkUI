// SPDX-License-Identifier: GPL-3.0-only
// node tests/web.js build-web: uses the examples and the docs in Chrome, that draws
// with SwiftShader if there is no GPU. Needs playwright; CHROME is the browser to
// use, if it is not the one of playwright.
"use strict";
const assert = require("assert");
const fs = require("fs");
const http = require("http");
const path = require("path");
let playwright;
try {
  playwright = require("playwright");
} catch {
  playwright = require("playwright-core");
}

const ROOT = process.argv[2];
const TYPES = { ".html": "text/html", ".js": "text/javascript", ".wasm": "application/wasm" };
const GPU = ["--enable-unsafe-webgpu", "--use-webgpu-adapter=swiftshader", "--enable-features=Vulkan",
             "--use-vulkan=swiftshader", "--use-angle=swiftshader", "--ignore-gpu-blocklist"];

const server = http.createServer((request, answer) => {
  const file = path.join(ROOT, path.normalize(new URL(request.url, "http://x").pathname));
  fs.readFile(file, (error, data) => {
    answer.writeHead(error ? 404 : 200, { "content-type": TYPES[path.extname(file)] || "text/plain" });
    answer.end(error ? "" : data);
  });
});

// tries until it is so, because the animations take a while
async function until(what, f) {
  for (let i = 0; i < 100; ++i) {
    if (await f()) return console.log("ok", what);
    await new Promise((r) => setTimeout(r, 100));
  }
  assert.fail(what);
}

// how many colors there are, and the one of a pixel, in what is seen
async function look(page, x = 0, y = 0) {
  const png = (await page.screenshot()).toString("base64");
  return page.evaluate(async ([png, x, y]) => {
    const bitmap = await createImageBitmap(await (await fetch("data:image/png;base64," + png)).blob());
    const canvas = new OffscreenCanvas(bitmap.width, bitmap.height);
    const context = canvas.getContext("2d");
    context.drawImage(bitmap, 0, 0);
    const pixels = new Uint32Array(context.getImageData(0, 0, canvas.width, canvas.height).data.buffer);
    return { colors: new Set(pixels).size, at: [...context.getImageData(x, y, 1, 1).data].slice(0, 3) };
  }, [png, x, y]);
}

async function open(url, args, problems, userAgent) {
  const browser = await playwright.chromium.launch({ args, executablePath: process.env.CHROME || undefined });
  const page = await browser.newPage({ viewport: { width: 392, height: 760 }, colorScheme: "light", userAgent });
  page.on("pageerror", (e) => problems.push(e.stack));
  page.on("console", (m) => /WebGPU|abort|rror/.test(m.text()) && problems.push(m.text()));
  page.setDefaultTimeout(10000);
  await page.goto(`http://localhost:${server.address().port}/${url}`);
  return { browser, page };
}

async function gallery() {
  const problems = [];
  const { browser, page } = await open("examples/gallery/gallery.html", GPU, problems);
  const typed = () => page.evaluate(() => document.activeElement.value);
  const brightness = async () => (await look(page, 200, 8)).at[0];

  await until("draws", async () => (await look(page)).colors > 50);
  await page.emulateMedia({ colorScheme: "dark" });
  await until("follows the dark theme", async () => (await brightness()) < 60);
  await page.emulateMedia({ colorScheme: "light" });
  await until("and the light one", async () => (await brightness()) > 200);

  await page.mouse.move(200, 500);
  await page.mouse.wheel(0, 500);
  await page.waitForTimeout(1500); // a click would stop it
  // where the field is depends on the font, so it looks for it
  await until("opens the keyboard in a field", async () => {
    for (let y = 240; y < 400; y += 40) {
      await page.mouse.click(300, y);
      await page.waitForTimeout(100);
      if ((await typed()) !== undefined) return true;
    }
  });
  await page.keyboard.type("Ação €");
  await page.keyboard.press("Backspace");
  await until("types", async () => (await typed()) === "Ação ");
  await page.keyboard.press("Escape");
  await until("closes the keyboard", async () => (await typed()) === undefined);

  await page.setViewportSize({ width: 900, height: 600 });
  await until("changes of size", () =>
    page.evaluate(() => document.getElementById("canvas").width === 900));
  await browser.close();
  assert.deepStrictEqual(problems, []);
}

async function floating() {
  const problems = [];
  const { browser, page } = await open("examples/floating/floating.html", GPU, problems);
  const boxes = () => page.evaluate(() =>
    [...document.querySelectorAll(".vulkui-window")].map((w) => w.getBoundingClientRect().toJSON()));

  await page.setViewportSize({ width: 800, height: 760 });
  await until("draws", async () => (await look(page)).colors > 20);
  await page.mouse.click(196, 516); // Float over the others
  await until("opens a window", async () => (await boxes()).length === 1);
  await until("that shows itself", async () => (await look(page, 40, 196)).at[0] < (await look(page, 5, 5)).at[0]);
  await page.mouse.move(60, 196);
  await page.mouse.down();
  await page.mouse.move(100, 100, { steps: 5 });
  await page.mouse.move(500, 60, { steps: 5 });
  await page.mouse.up();
  await until("that moves", async () => (await boxes())[0].x === 464);
  await page.mouse.click(500, 60);
  await until("and grows", async () => (await boxes())[0].width === 280);
  await page.mouse.click(196, 576); // Open another window
  await until("opens another", async () => (await boxes()).length === 2);
  await page.click(".vulkui-window button");
  await until("closes it", async () => (await boxes()).length === 1);
  await browser.close();
  assert.deepStrictEqual(problems, []);
}

async function glass() {
  const problems = [];
  const { browser, page } = await open("examples/glass/glass.html", GPU, problems);

  await until("draws the glass", async () => (await look(page)).colors > 1000);
  await page.mouse.click(120, 720); // Controls
  await until("goes to another tab", async () => (await look(page, 5, 400)).at[0] > 230);
  await page.mouse.move(80, 720); // the lens, that goes with the finger
  await page.mouse.down();
  await page.mouse.move(200, 720, { steps: 5 });
  await page.waitForTimeout(1000);
  if (process.env.PICTURE) await page.screenshot({ path: process.env.PICTURE });
  await page.mouse.up();
  await browser.close();
  assert.deepStrictEqual(problems, []);
}

async function adaptive() {
  const problems = [];
  const { browser, page } = await open("examples/adaptive/adaptive.html", GPU, problems);

  // the one of the system, by what is behind the page
  await until("is of Material", async () => (await look(page, 5, 300)).at.join() === "254,247,255");
  await browser.close();

  const iphone = "Mozilla/5.0 (iPhone; CPU iPhone OS 18_5 like Mac OS X) AppleWebKit/605.1.15 "
    + "(KHTML, like Gecko) Version/18.5 Mobile/15E148 Safari/604.1";
  const other = await open("examples/adaptive/adaptive.html", GPU, problems, iphone);

  await until("is of glass in the browser of an iPhone",
              async () => (await look(other.page, 5, 300)).at.join() === "242,242,247");
  if (process.env.PICTURE_IPHONE) await other.page.screenshot({ path: process.env.PICTURE_IPHONE });
  await other.browser.close();
  assert.deepStrictEqual(problems, []);
}

async function docs() {
  const problems = [];
  const { browser, page } = await open("docs/index.html", GPU, problems);
  const copied = () => page.evaluate(() => navigator.clipboard.readText());

  await page.context().grantPermissions(["clipboard-read", "clipboard-write"]);
  await until("draws the docs", async () => (await look(page)).colors > 50);
  const at = () => page.evaluate(() => location.hash);
  await page.mouse.click(300, 32); // the search, at the top
  await until("types in the search", () => page.evaluate(() => document.activeElement.value === ""));
  await page.keyboard.type("VULKUI_ICON_ALARM");
  await until("goes to what was found", async () => {
    await page.mouse.click(200, 100);
    return (await at()) === "#VULKUI_ICON_ALARM";
  });
  await until("copies the name of an icon", async () => {
    await page.mouse.click(100, 470);
    return (await copied()) === "VULKUI_ICON_ALARM";
  });
  await page.evaluate(() => (location.hash = "examples/menu"));
  await until("finds the closest address", async () => (await at()) === "#components/menu");
  await page.mouse.click(40, 82); // Guide
  await until("has an address", async () => (await at()) === "#guide");
  await page.goBack();
  await until("and goes back", async () => (await at()) === "#components/menu");
  await browser.close();
  assert.deepStrictEqual(problems, []);
}

async function without() {
  const { browser, page } = await open("examples/gallery/gallery.html", ["--disable-features=WebGPU", "--disable-gpu"], []);

  await page.addInitScript(() => delete Navigator.prototype.gpu);
  await page.reload();
  await until("says when there is no WebGPU", () => page.isVisible("#why"));
  await browser.close();
}

server.listen(0, async () => {
  try {
    await Promise.all([gallery(), floating(), glass(), adaptive(), docs(), without()]);
  } catch (e) {
    console.error(e);
    process.exitCode = 1;
  }
  process.exit();
});
