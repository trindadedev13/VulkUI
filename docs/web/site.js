// SPDX-License-Identifier: GPL-3.0-only
{
  // a button to copy each piece of code
  for (const pre of document.querySelectorAll("pre")) {
    const box = document.createElement("div");
    const button = document.createElement("button");
    box.className = "code";
    button.className = "copy";
    button.textContent = "Copy";
    button.onclick = async () => {
      await navigator.clipboard.writeText(pre.textContent);
      button.textContent = "Copied";
      setTimeout(() => (button.textContent = "Copy"), 1500);
    };
    pre.replaceWith(box);
    box.append(pre, button);
    pre.tabIndex = 0; // it scrolls
  }

  // the programs in the page of the web
  for (const button of document.querySelectorAll(".run"))
    button.onclick = () => {
      const frame = document.createElement("iframe");
      const stage = button.parentElement;
      frame.src = stage.dataset.src;
      frame.title = stage.dataset.title;
      stage.replaceChildren(frame);
      frame.focus();
    };

  // on a phone the list of what is in the page starts closed
  const side = document.querySelector(".side");
  if (side && matchMedia("(max-width:860px)").matches) side.open = false;

  // and shows where the reader is
  const links = side ? [...side.querySelectorAll("a")] : [];
  const places = links.map((a) => document.getElementById(a.hash.slice(1)));
  let waiting = false;
  const mark = () => {
    waiting = false;
    let now = 0;
    places.forEach((p, i) => p.getBoundingClientRect().top < 140 && (now = i));
    links.forEach((a, i) => a.classList.toggle("now", i === now));
    const box = side.getBoundingClientRect();
    const at = links[now].getBoundingClientRect();
    if (at.top < box.top || at.bottom > box.bottom)
      side.scrollTop += at.top - box.top - box.height / 3;
  };
  if (links.length) {
    addEventListener("scroll", () => {
      if (!waiting) requestAnimationFrame(mark);
      waiting = true;
    });
    mark();
  }

  // the search
  const input = document.getElementById("site-search");
  const list = document.getElementById("results");
  let chosen = 0;
  const plain = (s) => s.toLowerCase().replace(/[^a-z0-9]/g, "");
  const index = FOUND.map(([name, kind, url]) => ({ name, kind, url, key: plain(name) }));
  // the closest to the beginning first, and then the shortest
  const search = (text) => {
    const key = plain(text);
    if (!key) return [];
    const score = (x) => {
      const at = x.key.replace(/^(vulkui|m3)(icon)?/, "").indexOf(key);
      const whole = x.key.indexOf(key);
      const best = at >= 0 ? at : whole;
      return best < 0 ? -1 : best * 4 + x.key.length + (x.kind === "icon" ? 60 : 0);
    };
    return index
      .map((x) => [score(x), x])
      .filter(([s]) => s >= 0)
      .sort((a, b) => a[0] - b[0])
      .slice(0, 12)
      .map(([, x]) => x);
  };
  const select = (i) => {
    const items = list.querySelectorAll("li");
    if (!items.length) return;
    chosen = (i + items.length) % items.length;
    items.forEach((li, j) => li.setAttribute("aria-selected", j === chosen));
    items[chosen].scrollIntoView({ block: "nearest" });
    input.setAttribute("aria-activedescendant", items[chosen].id);
  };
  const show = () => {
    const text = input.value.trim();
    list.replaceChildren(
      ...search(text).map((x, i) => {
        const li = document.createElement("li");
        const a = document.createElement("a");
        const kind = document.createElement("span");
        li.id = "result" + i;
        li.setAttribute("role", "option");
        a.href = x.url;
        a.tabIndex = -1;
        a.textContent = x.name;
        kind.textContent = x.kind;
        a.append(kind);
        li.append(a);
        return li;
      })
    );
    if (text && !list.children.length) {
      const p = document.createElement("p");
      p.textContent = "Nothing with that name";
      list.append(p);
    }
    list.hidden = !text;
    input.setAttribute("aria-expanded", String(!list.hidden));
    select(0);
  };
  const close = () => {
    list.hidden = true;
    input.setAttribute("aria-expanded", "false");
  };
  input.oninput = input.onfocus = show;
  input.onkeydown = (e) => {
    if (e.key === "ArrowDown") select(chosen + 1);
    else if (e.key === "ArrowUp") select(chosen - 1);
    else if (e.key === "Escape") close();
    else return;
    e.preventDefault();
  };
  input.form.onsubmit = (e) => {
    e.preventDefault();
    list.querySelectorAll("a")[chosen]?.click();
  };
  list.onclick = close;
  addEventListener("pointerdown", (e) => input.form.contains(e.target) || close());
  addEventListener("keydown", (e) => {
    if (e.key !== "/" || /INPUT|TEXTAREA/.test(document.activeElement.tagName)) return;
    e.preventDefault();
    input.focus();
  });
}
