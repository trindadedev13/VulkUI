// SPDX-License-Identifier: GPL-3.0-only
// node tests/pictures/web.js BUILD FOLDER: as take.sh, for the gallery in Chrome.
// Needs the same as tests/web.js.
"use strict";
const fs = require("fs");
const http = require("http");
const path = require("path");
const playwright = require("playwright-core");

const [, , ROOT, OUT] = process.argv;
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

server.listen(0, async () => {
  let news = Date.now(), last = "", taken = 0;

  fs.mkdirSync(OUT, { recursive: true });
  const browser = await playwright.chromium.launch({ args: GPU, executablePath: process.env.CHROME || undefined });
  const page = await browser.newPage({ viewport: { width: 392, height: 800 } });
  page.on("pageerror", (e) => console.log(e.stack));
  page.on("console", async (message) => {
    const view = message.text();

    if (!view.startsWith("view ")) return console.log(view);
    news = Date.now();
    last = view;
    if (view === "view end") {
      console.log(taken, "pictures");
      process.exit(0);
    }
    await page.screenshot({ path: path.join(OUT, view.slice(5) + ".png") });
    if (last !== view) {
      console.log("FAIL it was gone before its picture:", view);
      process.exit(1);
    }
    ++taken;
    console.log("ok", view.slice(5));
  });
  setInterval(() => {
    if (Date.now() - news < 60000) return;
    console.log("FAIL the gallery stopped after", last || "nothing");
    process.exit(1);
  }, 1000);
  await page.goto(`http://localhost:${server.address().port}/gallery.html`);
});
