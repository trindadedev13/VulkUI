// SPDX-License-Identifier: GPL-3.0-only
// Runs the examples over their pictures, that stay if the browser can not.
(async () => {
  const adapter = await navigator.gpu?.requestAdapter().catch(() => null);
  if (!adapter) return;
  const note = document.getElementById("live-note");

  window.Module = {
    canvas: null,
    vulkuiKeepTitle: true,
    ready() {
      const near = new IntersectionObserver(
        (entries) => {
          for (const e of entries) {
            const id = +e.target.dataset.vulkuiWindow;
            if (e.isIntersecting) Module._live_open(id);
            else Module._live_close(id);
          }
        },
        { rootMargin: "50%" }
      );
      document.querySelectorAll("canvas[data-vulkui-window]").forEach((c) => {
        c.hidden = false;
        near.observe(c);
      });
      note.hidden = false;
    },
  };
  const script = document.createElement("script");
  script.src = "live/vulkui_live.js";
  document.body.append(script);
})();
