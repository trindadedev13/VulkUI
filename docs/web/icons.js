// SPDX-License-Identifier: GPL-3.0-only
{
  const FILLED = 0x100000; // the same as in icons/build.py
  const buttons = [...document.querySelectorAll(".icons button")];
  const codes = buttons.map((b) => b.firstChild.textContent.codePointAt(0));
  const filter = document.getElementById("filter");
  const filled = document.getElementById("filled");
  const copied = document.getElementById("copied");
  const show = () => {
    const text = filter.value.trim().toLowerCase();
    for (const b of buttons) b.hidden = !b.lastChild.textContent.includes(text);
  };

  filter.oninput = show;
  filled.onchange = () =>
    buttons.forEach((b, i) => {
      const other = filled.checked && "filled" in b.dataset;
      b.firstChild.textContent = String.fromCodePoint(codes[i] + (other ? FILLED : 0));
    });
  for (const b of buttons)
    b.onclick = async () => {
      const name = b.dataset.name + (filled.checked ? " | VULKUI_ICON_FILLED" : "");
      await navigator.clipboard.writeText(name);
      copied.textContent = "Copied " + name;
    };
  // from a link to one of them
  const start = () => {
    if (!location.hash.startsWith("#icon-")) return;
    filter.value = location.hash.replace("#icon-", "").replaceAll("_", " ");
    show();
  };
  addEventListener("hashchange", start);
  start();
}
