// SPDX-License-Identifier: GPL-3.0-only
// node tests/pictures/web.js BUILD FOLDER COMMAND...: as take.sh, for the page
// of BUILD in Chrome, that needs a screen: see desktop.sh.
// Needs the same as tests/web.js.
"use strict";
const { execFileSync } = require("child_process");
const fs = require("fs");
const http = require("http");
const path = require("path");
const playwright = require("playwright-core");

const [, , ROOT, OUT, ...COMMAND] = process.argv;
const TYPES = { ".html": "text/html", ".js": "text/javascript", ".wasm": "application/wasm" };
const GPU = ["--enable-unsafe-webgpu", "--use-webgpu-adapter=swiftshader", "--enable-features=Vulkan",
             "--use-vulkan=swiftshader", "--use-angle=swiftshader", "--ignore-gpu-blocklist"];

const html = fs.readdirSync(ROOT).find((name) => name.endsWith(".html"));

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
  const browser = await playwright.chromium.launch({
    headless: false,
    args: [...GPU, "--window-position=0,30", "--window-size=500,820", "--test-type"],
    executablePath: process.env.CHROME || undefined,
  });
  const page = await browser.newPage({ viewport: null });
  page.on("pageerror", (e) => console.log(e.stack));
  page.on("console", (message) => {
    const view = message.text();

    if (!view.startsWith("view ")) return console.log(view);
    news = Date.now();
    last = view;
    if (view === "view end") {
      console.log(taken, "pictures");
      process.exit(0);
    }
    execFileSync(COMMAND[0], [...COMMAND.slice(1), path.join(OUT, view.slice(5) + ".png")], { stdio: "inherit" });
    ++taken;
    console.log("ok", view.slice(5));
  });
  setInterval(() => {
    if (Date.now() - news < 60000) return;
    console.log("FAIL it stopped after", last || "nothing");
    process.exit(1);
  }, 1000);
  await page.goto(`http://localhost:${server.address().port}/${html}`);
});
