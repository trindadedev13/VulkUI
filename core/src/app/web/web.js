// SPDX-License-Identifier: GPL-3.0-only
/* What the page does for web.c, as a library of Emscripten (--js-library).
 *
 * The window of vulkui_main() is drawn in Module.canvas, in the element with the
 * id "canvas", or in one over the whole page. The others are drawn in a canvas
 * that has data-vulkui-window="ID", if there is one, or float over the page.
 *
 * A canvas with data-vulkui-scroll="page" leaves the wheel, and the fingers that
 * go up or down, to the page. */
addToLibrary({
  $VulkUIWeb__deps: ["$UTF8ToString", "$stringToUTF8", "$stringToNewUTF8",
                     "vulkui_web_run", "vulkui_web_touch", "vulkui_web_text",
                     "vulkui_web_key", "vulkui_web_event", "vulkui_web_size",
                     "vulkui_web_visible", "vulkui_web_close",
                     "vulkui_wake_all"],
  $VulkUIWeb: {
    DOWN: 1, PRESSED: 2, RELEASED: 4, CANCELLED: 8, HOVER: 16, RIGHT: 32, MOUSE: 64, // as in web.c
    KEYS: ["Enter", "ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", "Home", "End",
           "Delete", "Tab", "Backspace", "Escape", "PageUp", "PageDown"], // the same
    BACK: 0, KEYBOARD_CLOSED: 1, SETTINGS: 2, LEAVE: 3,
    DRAG_SLOP: 6, // CSS pixels, that a finger moves without meaning it

    windows: new Map(), // by the address of the one of web.c
    count: 0,
    top: 1000, // z-index
    frame: 0,
    timer: 0,
    dark: null,
    still: null,

    // once, when the first window opens
    listen() {
      const V = VulkUIWeb;
      const all = (what) => {
        for (const app of V.windows.keys()) _vulkui_web_event(app, what);
        _vulkui_web_run(false);
      };
      const wake = () => {
        for (const w of V.windows.values()) V.update(w);
        _vulkui_wake_all(0);
      };
      V.dark = matchMedia("(prefers-color-scheme: dark)");
      V.still = matchMedia("(prefers-reduced-motion: reduce)");
      V.solid = matchMedia("(prefers-reduced-transparency: reduce)");
      V.dark.addEventListener("change", wake);
      V.solid.addEventListener("change", wake);
      addEventListener("languagechange", () => all(V.SETTINGS));
      addEventListener("pagehide", () => all(V.LEAVE));
      document.addEventListener("visibilitychange", () => {
        if (document.hidden) all(V.LEAVE);
        for (const w of V.windows.values()) V.show(w);
        _vulkui_web_run(false);
      });
      window.visualViewport?.addEventListener("resize", () => {
        for (const w of V.windows.values()) V.update(w);
        _vulkui_web_run(false);
      });
    },

    // ---- where it is, and if it can be seen ----

    show(w) {
      const visible = w.seen && !document.hidden;

      if (visible !== w.visible) _vulkui_web_visible(w.app, visible);
      w.visible = visible;
    },

    // entry: of the ResizeObserver
    update(w, entry) {
      const density = devicePixelRatio || 1;
      const exact = entry?.devicePixelContentBoxSize?.[0];
      const box = w.canvas.getBoundingClientRect();
      const view = window.visualViewport;

      if (exact) w.exact = [exact.inlineSize, exact.blockSize, density];
      // without it, or after a zoom that did not come yet
      const known = w.exact && w.exact[2] === density &&
                    // Chromium forgets the density when it pretends to be a phone
                    Math.abs(w.exact[0] - w.canvas.clientWidth * density) < 2;
      const width = known ? w.exact[0] : Math.round(w.canvas.clientWidth * density);
      const height = known ? w.exact[1] : Math.round(w.canvas.clientHeight * density);
      // only a keyboard covers this much; not the bar of the address
      const hidden = view ? innerHeight - view.height * view.scale : 0;
      const covered = view && hidden > 120 ? Math.max(0, box.bottom - view.offsetTop - view.height) : 0;

      w.scale = [width / (w.canvas.clientWidth || 1), height / (w.canvas.clientHeight || 1)];
      _vulkui_web_size(w.app, width, height, density, Math.round(covered * density));
    },

    // ---- the mouse and the fingers ----

    // VulkUIMods; in macOS, Ctrl is the command key
    mods(e) {
      const mac = /Mac|iPhone|iPad/.test(navigator.platform);

      return (e.shiftKey ? 1 : 0) | ((mac ? e.metaKey : e.ctrlKey) ? 2 : 0) | (e.altKey ? 4 : 0);
    },

    touch(w, e, what, sx = 0, sy = 0) {
      const V = VulkUIWeb;
      const box = w.canvas.getBoundingClientRect();

      if (e.pointerType === "mouse" || e.type === "wheel") what |= V.MOUSE;
      _vulkui_web_touch(w.app, (e.clientX - box.left - w.canvas.clientLeft) * w.scale[0],
                        (e.clientY - box.top - w.canvas.clientTop) * w.scale[1], what, V.mods(e), sx, sy);
      _vulkui_web_run(false);
    },

    listenTo(w) {
      const V = VulkUIWeb;
      const c = w.canvas;
      const on = (name, f, options) => c.addEventListener(name, f, { signal: w.gone.signal, ...options });
      const page = c.dataset.vulkuiScroll === "page";

      if (!c.style.touchAction) c.style.touchAction = page ? "pan-y" : "none";
      if (!c.hasAttribute("tabindex")) c.tabIndex = 0;
      c.style.outline = "none"; // the widgets show what is in use

      on("pointerdown", (e) => {
        if (e.button === 2 && e.pointerType === "mouse" && !w.down) V.touch(w, e, V.HOVER | V.RIGHT);
        if (!e.isPrimary || e.button !== 0) return;
        const box = c.getBoundingClientRect();
        const x = (e.clientX - box.left) * w.scale[0];
        const y = (e.clientY - box.top) * w.scale[1];
        const [hx, hy, hw, hh] = w.handle;

        c.setPointerCapture(e.pointerId);
        w.down = true;
        if (w.box) {
          V.raise(w);
          if (x >= hx && x < hx + hw && y >= hy && y < hy + hh) V.startDrag(w, e);
        }
        V.touch(w, e, V.DOWN | V.PRESSED);
      });
      on("pointermove", (e) => {
        if (!e.isPrimary) return;
        if (w.drag && V.drag(w, e)) {
          if (w.down) V.touch(w, e, V.CANCELLED);
          w.down = false;
        } else if (w.down) V.touch(w, e, V.DOWN);
        else if (e.pointerType === "mouse") V.touch(w, e, V.HOVER);
      });
      on("pointerup", (e) => {
        if (!e.isPrimary || e.button !== 0) return;
        w.drag = null;
        if (w.down) V.touch(w, e, V.RELEASED);
        w.down = false;
      });
      on("pointercancel", (e) => {
        if (w.down) V.touch(w, e, V.CANCELLED);
        w.drag = null;
        w.down = false;
      });
      on("pointerleave", (e) => {
        if (e.pointerType !== "mouse" || w.down) return;
        _vulkui_web_touch(w.app, -1, -1, V.HOVER | V.MOUSE, 0, 0, 0);
        _vulkui_web_run(false);
      });
      on("wheel", (e) => {
        const unit = [1, 20, 400][e.deltaMode] * w.scale[1];

        if (page || e.ctrlKey) return;
        e.preventDefault();
        V.touch(w, e, V.HOVER, e.deltaX * unit, e.deltaY * unit);
      }, { passive: false });
      // the focus stays in the field that is being edited
      on("mousedown", (e) => {
        e.preventDefault();
        if (document.activeElement !== w.field) c.focus({ preventScroll: true });
      });
      on("contextmenu", (e) => e.preventDefault());
      on("keydown", (e) => {
        if (e.key !== "Escape") return;
        _vulkui_web_event(w.app, V.BACK);
        _vulkui_web_run(false);
      });
    },

    // ---- windows that float over the page ----

    raise(w) {
      w.box.style.zIndex = (w.onTop ? 1e6 : 0) + ++VulkUIWeb.top;
    },

    startDrag(w, e) {
      const box = w.box.getBoundingClientRect();

      w.drag = { x: e.clientX, y: e.clientY, left: box.left, top: box.top, moved: false };
    },

    // true if it is moving the window
    drag(w, e) {
      const d = w.drag;
      const dx = e.clientX - d.x;
      const dy = e.clientY - d.y;

      if (!d.moved && Math.hypot(dx, dy) < VulkUIWeb.DRAG_SLOP) return false;
      d.moved = true;
      VulkUIWeb.move(w, d.left + dx, d.top + dy);
      return true;
    },

    // part of it always stays where it can be reached
    move(w, x, y) {
      const edge = 40;

      x = Math.min(Math.max(x, edge - w.box.offsetWidth), innerWidth - edge);
      y = Math.min(Math.max(y, 0), innerHeight - edge);
      w.box.style.left = x + "px";
      w.box.style.top = y + "px";
    },

    makeWindow(w, title, x, y, width, height, frameless) {
      const V = VulkUIWeb;
      const box = document.createElement("div");
      const c = document.createElement("canvas");

      width = Math.min(width || 420, innerWidth);
      height = Math.min(height || 640, innerHeight);
      box.className = "vulkui-window";
      box.setAttribute("role", "dialog");
      box.setAttribute("aria-label", title);
      box.style.cssText = "position:fixed;display:flex;flex-direction:column;margin:0;padding:0;border:0";
      c.style.cssText = `display:block;width:${width}px;height:${height}px;min-height:0`;
      w.box = box;
      if (!frameless) {
        const bar = document.createElement("div");
        const name = document.createElement("span");
        const close = document.createElement("button");

        box.style.cssText += ";border-radius:10px;overflow:hidden;background:Canvas;color:CanvasText;box-shadow:0 0 0 1px #8886,0 10px 32px #0005";
        bar.style.cssText = "display:flex;align-items:center;height:36px;padding-left:14px;font:500 14px system-ui,sans-serif;touch-action:none;user-select:none;-webkit-user-select:none;cursor:default";
        name.style.cssText = "flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap";
        name.textContent = title;
        w.name = name;
        close.style.cssText = "width:44px;height:36px;border:0;background:none;color:inherit;font:20px/1 system-ui,sans-serif;cursor:pointer";
        close.textContent = "×";
        close.setAttribute("aria-label", "Close");
        close.onclick = () => {
          _vulkui_web_close(w.app);
          _vulkui_web_run(false);
        };
        bar.onpointerdown = (e) => {
          if (e.target === close || !e.isPrimary) return;
          bar.setPointerCapture(e.pointerId);
          V.raise(w);
          V.startDrag(w, e);
        };
        bar.onpointermove = (e) => w.drag && V.drag(w, e);
        bar.onpointerup = bar.onpointercancel = () => (w.drag = null);
        bar.append(name, close);
        box.append(bar);
      }
      box.append(c);
      document.body.append(box);
      V.raise(w);
      if (x || y) V.move(w, x, y);
      else V.move(w, (innerWidth - box.offsetWidth) / 2, (innerHeight - box.offsetHeight) / 3);
      return c;
    },

    // ---- the keyboard: a field that is not seen, with the same text ----

    makeField(w) {
      const V = VulkUIWeb;
      const f = document.createElement("textarea");
      const send = () => {
        if (document.activeElement !== f || f.value + f.selectionEnd === w.sent) return;
        w.sent = f.value + f.selectionEnd;
        const before = new TextEncoder().encode(f.value.slice(0, f.selectionEnd)).length;
        _vulkui_web_text(w.app, stringToNewUTF8(f.value), before);
        _vulkui_web_run(false);
      };

      // 16px: with less, iOS makes the page larger
      f.style.cssText = "position:fixed;width:1px;height:1em;padding:0;border:0;opacity:0;font-size:16px;resize:none;pointer-events:none";
      f.setAttribute("aria-hidden", "true");
      f.tabIndex = -1;
      f.oninput = send;
      document.addEventListener("selectionchange", send, { signal: w.gone.signal });
      // Tab too: only what is made with vulkui_typing() gets it
      f.onkeydown = (e) => {
        const key = V.KEYS.indexOf(e.key);
        const mods = V.mods(e);

        if (e.isComposing) return;
        if (w.own) {
          const code = e.key.toUpperCase().charCodeAt(0);

          if (key >= 0) _vulkui_web_key(w.app, 256 + key, mods);
          // what is pasted comes as if it was typed
          else if (e.key.length === 1 && code < 127 && !(mods & 2) !== !(mods & 4) &&
                   !(mods === 2 && code === 86)) _vulkui_web_key(w.app, code, mods);
          else return;
        } else if (key >= 0 && key < 3) _vulkui_web_key(w.app, 256 + key, mods);
        else if (e.key === "Escape") _vulkui_web_event(w.app, V.KEYBOARD_CLOSED);
        else return;
        e.preventDefault();
        _vulkui_web_run(false);
      };
      f.onblur = () => {
        if (w.closing) return;
        _vulkui_web_event(w.app, V.KEYBOARD_CLOSED);
        _vulkui_web_run(false);
      };
      (w.box || document.body).append(f);
      w.field = f;
    },
  },

  vulkui_js_open__deps: ["$VulkUIWeb"],
  vulkui_js_open: (app, id, isMain, title, x, y, width, height, transparent, frameless, onTop, selector, size) => {
    const V = VulkUIWeb;
    const w = { app, isMain, handle: [0, 0, 0, 0], scale: [1, 1], seen: true, visible: false, onTop: !!onTop, gone: new AbortController() };
    const name = UTF8ToString(title);
    if (!V.dark) V.listen();
    let c = isMain ? Module["canvas"] || document.getElementById("canvas") :
                     document.querySelector(`canvas[data-vulkui-window="${id >>> 0}"]`);

    if (!c && isMain) {
      c = w.made = document.createElement("canvas");
      c.style.cssText = "position:fixed;inset:0;width:100%;height:100%;display:block";
      document.body.append(c);
    }
    c ||= V.makeWindow(w, name, x, y, width, height, frameless);
    if (isMain && !Module["vulkuiKeepTitle"]) document.title = name;
    if (!c.id) c.id = "vulkui-canvas-" + ++V.count;
    if (!c.hasAttribute("aria-label")) c.setAttribute("aria-label", name);
    w.canvas = c;
    V.windows.set(app, w);
    stringToUTF8("#" + CSS.escape(c.id), selector, size);
    V.listenTo(w);
    V.update(w);
    V.show(w);

    w.sizes = new ResizeObserver(([entry]) => {
      V.update(w, entry);
      _vulkui_web_run(false);
    });
    try {
      w.sizes.observe(c, { box: "device-pixel-content-box" });
    } catch {
      w.sizes.observe(c);
    }
    // what is out of the screen does not have to be drawn
    w.sight = new IntersectionObserver(([entry]) => {
      w.seen = entry.isIntersecting;
      V.show(w);
      _vulkui_web_run(false);
    });
    w.sight.observe(c);
  },

  vulkui_js_close__deps: ["$VulkUIWeb"],
  vulkui_js_close: (app) => {
    const w = VulkUIWeb.windows.get(app);

    w.closing = true;
    VulkUIWeb.windows.delete(app);
    w.gone.abort();
    w.sizes.disconnect();
    w.sight.disconnect();
    w.field?.remove();
    (w.box || w.made)?.remove();
  },

  vulkui_js_move__deps: ["$VulkUIWeb"],
  vulkui_js_move: (app, x, y) => {
    const w = VulkUIWeb.windows.get(app);

    if (w?.box) VulkUIWeb.move(w, x, y);
  },

  vulkui_js_resize__deps: ["$VulkUIWeb"],
  vulkui_js_resize: (app, width, height) => {
    const w = VulkUIWeb.windows.get(app);

    if (!w?.box) return;
    w.canvas.style.width = Math.min(width, innerWidth) + "px";
    w.canvas.style.height = Math.min(height, innerHeight) + "px";
  },

  vulkui_js_handle__deps: ["$VulkUIWeb"],
  vulkui_js_handle: (app, x, y, w, h) => {
    const win = VulkUIWeb.windows.get(app);

    if (win) win.handle = [x, y, w, h];
  },

  vulkui_js_blur__deps: ["$VulkUIWeb"],
  vulkui_js_blur: (app, radius, corner) => {
    const V = VulkUIWeb;
    const w = V.windows.get(app);
    const prefix = CSS.supports("backdrop-filter", "blur(1px)") ? "" : "-webkit-";
    const on = !!w?.box && radius > 0 && !V.solid.matches &&
      CSS.supports(prefix + "backdrop-filter", "blur(1px)");
    const wanted = on ? `${radius} ${corner}` : "";

    if (!w || (w.blur || "") === wanted) return on;
    w.blur = wanted;
    // it is only inside of the corners
    w.canvas.style.borderRadius = on ? corner + "px" : "";
    w.canvas.style.setProperty(prefix + "backdrop-filter", on ? `blur(${radius}px)` : "");
    return on;
  },

  vulkui_js_focus__deps: ["$VulkUIWeb"],
  vulkui_js_focus: (app) => {
    const c = VulkUIWeb.windows.get(app)?.canvas;

    c?.scrollIntoView({ block: "nearest" });
    c?.focus();
  },

  vulkui_js_keyboard__deps: ["$VulkUIWeb"],
  vulkui_js_keyboard: (app, text, cursor, isCode, own) => {
    const w = VulkUIWeb.windows.get(app);

    if (!w) return;
    w.own = own;
    if (!text) {
      if (document.activeElement === w.field) w.canvas.focus({ preventScroll: true });
      return;
    }
    if (!w.field) VulkUIWeb.makeField(w);
    const f = w.field;
    const box = w.canvas.getBoundingClientRect();
    const value = UTF8ToString(text);
    const at = UTF8ToString(text, cursor).length;

    f.style.left = Math.max(0, box.left) + "px";
    f.style.top = Math.max(0, box.top) + "px";
    f.autocapitalize = isCode ? "off" : "sentences";
    f.setAttribute("autocorrect", isCode ? "off" : "on");
    f.autocomplete = "off";
    f.spellcheck = !isCode;
    w.sent = value + at;
    f.value = value;
    if (document.activeElement !== f) f.focus({ preventScroll: true });
    f.setSelectionRange(at, at);
  },

  vulkui_js_title__deps: ["$VulkUIWeb", "$UTF8ToString"],
  vulkui_js_title: (app, title) => {
    const w = VulkUIWeb.windows.get(app);
    const name = UTF8ToString(title);

    if (w?.name) w.name.textContent = name;
    else if (w?.isMain && !Module["vulkuiKeepTitle"]) document.title = name;
  },

  vulkui_js_copy__deps: ["$UTF8ToString"],
  vulkui_js_copy: (text) => {
    navigator.clipboard?.writeText(UTF8ToString(text)).catch((e) => err("VulkUI: " + e));
  },

  vulkui_js_is_dark__deps: ["$VulkUIWeb"],
  vulkui_js_is_dark: () => VulkUIWeb.dark.matches,
  vulkui_js_is_still__deps: ["$VulkUIWeb"],
  vulkui_js_is_still: () => VulkUIWeb.still.matches,

  vulkui_js_schedule__deps: ["$VulkUIWeb"],
  vulkui_js_schedule: (frame, seconds) => {
    const V = VulkUIWeb;

    if (frame && !V.frame)
      V.frame = requestAnimationFrame(() => {
        V.frame = 0;
        _vulkui_web_run(true);
      });
    if (seconds >= 0) {
      clearTimeout(V.timer);
      V.timer = setTimeout(() => _vulkui_web_run(false), seconds * 1000 + 1);
    }
  },

  vulkui_js_fail: (why) => {
    const text = UTF8ToString(why);

    err("VulkUI: " + text);
    Module["onVulkUIFail"]?.(text);
  },
  vulkui_js_fail__deps: ["$UTF8ToString"],
});
