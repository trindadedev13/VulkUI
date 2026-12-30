#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Makes the site.

    python3 build.py PICTURES OUTPUT

PICTURES is what vulkui_pictures wrote, and WEB what docs/CMakeLists.txt makes with
Emscripten, for examples that run in the page. Nothing is written twice: the guide is
the README, the reference is the comments of the headers, and the components are
examples.h, which is also what draws their pictures. Needs only Python."""
import html
import json
import os
import re
import shutil
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
REPO = "https://github.com/trindadedev13/VulkUI"
HEADERS = [
    ("vulkui", "Core", "layout, text, drawing, themes, animations and simple widgets"),
    ("material", "Material", "the components of Material 3"),
    ("app", "App", "the windows and the loop, in every system"),
    ("vulkan", "Vulkan", "for who already has a Vulkan surface and a loop"),
    ("webgpu", "WebGPU", "the same, with a WebGPU surface"),
    ("surface", "Surface", "what is the same with both"),
]
# parts of the README that are not for who only uses the library, or that have a
# page of their own
NOT_IN_GUIDE = {"Components", "Code", "In a browser"}

esc = html.escape
names = {}  # each name of the library, and where it is explained
found = []  # for the search: name, what it is, where


def read(*path):
    with open(os.path.join(ROOT, *path), encoding="utf-8") as f:
        return f.read()


def slug(text):
    return re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")


# ---- C ----

KEYWORDS = set(
    "bool break case char const continue default do double else enum extern float"
    " for if int long return short signed size_t sizeof static struct switch"
    " typedef uint8_t uint32_t unsigned void while true false NULL nullptr".split()
)
TOKEN = re.compile(
    r"(?P<comment>/\*.*?\*/|//[^\n]*)|(?P<string>\"(?:\\.|[^\"\\])*\")"
    r"|(?P<pre>^#\s*\w+)|(?P<word>[A-Za-z_]\w*)|(?P<number>\b\d[\w.]*)",
    re.S | re.M,
)


def link(word, text=None):
    text = text or esc(word)
    return f'<a href="{names[word]}">{text}</a>' if word in names else text


def c_code(code):
    out, at = [], 0
    for m in TOKEN.finditer(code):
        out.append(esc(code[at : m.start()]))
        at, word = m.end(), m.group()
        if m.lastgroup != "word":
            out.append(f'<i class="{m.lastgroup}">{esc(word)}</i>')
        elif word in KEYWORDS:
            out.append(f"<b>{word}</b>")
        else:
            out.append(link(word))
    return "".join(out) + esc(code[at:])


def code_block(code, language="c"):
    body = c_code(code) if language == "c" else esc(code)
    return f"<pre><code>{body}</code></pre>"


# ---- comments of the headers ----


def comment_text(comment):
    lines = comment.strip()[2:-2].split("\n")
    return "\n".join(
        [lines[0].strip()] + [re.sub(r"^\s*\* ?", "", x).rstrip() for x in lines[1:]]
    ).strip("\n")


def comment_words(text):
    """the names of the library become links"""

    def name(m):
        return f"<code>{link(m.group(1), esc(m.group()))}</code>"

    return re.sub(r"\b((?:vulkui|m3|VulkUI|M3|VULKUI)_?\w+)(\(\))?", name, esc(text))


def comment_html(text):
    out, lines, i = [], text.split("\n"), 0
    while i < len(lines):
        start = i
        if not lines[i].strip():
            i += 1
        elif lines[i].startswith("     "):  # an example
            while i < len(lines) and (not lines[i].strip() or lines[i][0] == " "):
                i += 1
            code = lines[start:i]
            indent = min(len(x) - len(x.lstrip()) for x in code if x.strip())
            out.append(code_block("\n".join(x[indent:] for x in code).rstrip()))
        elif lines[i].startswith("- "):
            i += 1
            while i < len(lines) and re.match(r"  ? ?\S", lines[i]):
                i += 1
            item = " ".join(x.strip() for x in lines[start:i])[2:]
            out.append(f"<ul><li>{comment_words(item)}</li></ul>")
        else:
            while i < len(lines) and re.match(r"(?!- )\S", lines[i]):
                i += 1
            text = " ".join(lines[start:i])
            out.append(f"<p>{comment_words(text[:1].upper() + text[1:])}</p>")
    return "".join(out).replace("</ul><ul>", "")


def parse_header(name):
    """[(title, comment, [(comment, code, names)])], and the first comment"""
    text = read("include", "vulkui", name + ".h")
    about = [comment_text(m) for m in re.findall(r"/\*.*?\*/", text, re.S)[:2]]
    if "SPDX" in about[0]:
        about[0] = about[0].split("\n", 1)[1].strip("\n") if "\n" in about[0] else ""
    # what app.h and vulkan.h say is in a comment after the one of the license
    about = about[0] or about[1]
    body = text.split('extern "C" {\n#endif\n', 1)[1].split("#ifdef __cplusplus", 1)[0]

    sections, depth, block, comment = [("Basics", "", [])], 0, [], False
    blocks = []
    for line in body.split("\n") + [""]:
        if line.strip() or depth or comment:
            block.append(line)
        elif block:
            blocks.append("\n".join(block))
            block = []
        plain = re.sub(r"/\*.*?\*/", "", line)
        comment = "/*" in plain or (comment and "*/" not in line)
        if not comment:
            depth += plain.count("{") - plain.count("}")

    for block in blocks:
        m = re.match(r"/\* ---- (.*?) ?----(.*?)\*/\n?", block, re.S)
        if m:
            title = m.group(1).strip() or "The end, and the rest"
            text = comment_text("/*" + m.group(2) + "*/")
            sections.append((title[0].upper() + title[1:], text, []))
            block = block[m.end() :]
        if not block.strip():
            continue
        m = re.match(r"\s*/\*(.*?)\*/\n", block, re.S)
        about_it = comment_text(m.group()) if m else ""
        code = block[m.end() :] if m else block
        sections[-1][2].append((about_it, code.strip("\n"), declared(code)))
    return about, [s for s in sections if s[1] or s[2]]


def declared(code):
    """[(name, what it is)]; the first one is the most important"""
    plain = re.sub(r"/\*.*?\*/", "", code, flags=re.S)
    out = [(n, "type") for n in re.findall(r"^\} (\w+);", plain, re.M)]
    out += [(n, "type") for n in re.findall(r"^typedef [^{(]*?(\w+);", plain, re.M)]
    flat = re.sub(r"\{.*?\n\}|\{[^\n]*\}", "", plain, flags=re.S)
    out += [(n, "function") for n in re.findall(r"^\w[\w \*]*?(\w+)\(", flat, re.M)]
    out += [(n, "constant") for n in re.findall(r"^#define (\w+)", plain, re.M)]
    for values in re.findall(r"enum \w+ \{(.*?)\}", plain, re.S):
        out += [(n, "constant") for n in re.findall(r"(\w+)(?: = [^,]+)?(?:,|\s*$)", values)]
    return out


# ---- the README ----


def markdown_words(text):
    codes = []

    def keep(m):
        word = re.match(r"\w+", m.group(1))
        inside = esc(m.group(1))
        if word and word.group() in names and re.fullmatch(r"\w+(\(.*\))?", m.group(1)):
            inside = link(word.group(), inside)
        codes.append(f"<code>{inside}</code>")
        return f"\0{len(codes) - 1}\0"

    def go(m):
        header = re.fullmatch(r"include/vulkui/(\w+)\.h", m.group(2))
        url = m.group(2)
        if header:
            url = f"{header.group(1)}.html"
        elif not re.match(r"https?:|#", url):
            url = f"{REPO}/blob/main/{url}"
        inside = re.sub(r"</?a[^>]*>", "", re.sub("\0(\\d+)\0", lambda n: codes[int(n[1])], m[1]))
        return f'<a href="{url}">{inside}</a>'

    text = esc(re.sub(r"`([^`]+)`", keep, text), quote=False)
    text = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", go, text)
    text = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", text)
    return re.sub("\0(\\d+)\0", lambda m: codes[int(m.group(1))], text)


def markdown(text):
    """what the README uses: paragraphs, code, tables, lists and pictures"""
    out, lines, i = [], text.split("\n"), 0
    while i < len(lines):
        line = lines[i]
        start = i
        i += 1
        if not line.strip():
            continue
        if line.startswith("```"):
            while not lines[i].startswith("```"):
                i += 1
            out.append(code_block("\n".join(lines[start + 1 : i]), line[3:]))
            i += 1
        elif line.startswith("### "):
            title = line[4:]
            out.append(f'<h3 id="{slug(title)}">{esc(title)}</h3>')
        elif line.startswith("|"):
            while i < len(lines) and lines[i].startswith("|"):
                i += 1
            rows = [
                [markdown_words(c.strip()) for c in x.strip("|").split("|")]
                for x in lines[start:i]
            ]
            head = "".join(f"<th>{c}</th>" for c in rows[0])
            head = f"<tr>{head}</tr>" if any(rows[0]) else ""
            cells = "".join(
                "<tr>" + "".join(f"<td>{c}</td>" for c in r) + "</tr>" for r in rows[2:]
            )
            out.append(f'<div class="scroll"><table>{head}{cells}</table></div>')
        elif line.startswith("- "):
            while i < len(lines) and re.match(r"- |  \S", lines[i]):
                i += 1
            items = re.split(r"^- ", "\n".join(lines[start:i]), flags=re.M)[1:]
            items = [re.sub(r"\s*\n\s*", " ", x.strip()) for x in items]
            out.append("<ul>" + "".join(f"<li>{markdown_words(x)}</li>" for x in items) + "</ul>")
        elif line.startswith("<img"):
            out.append(line.replace('"docs/', '"img/'))
        else:
            while i < len(lines) and lines[i].strip() and not re.match(r"```|\||- ", lines[i]):
                i += 1
            out.append(f"<p>{markdown_words(' '.join(lines[start:i]))}</p>")
    return "".join(out)


# ---- pictures ----


def write_png(ppm, path):
    """returns the size"""
    with open(ppm, "rb") as f:
        data = f.read()
    m = re.match(rb"P6\n(\d+) (\d+)\n255\n", data)
    w, h = int(m.group(1)), int(m.group(2))
    row, rows, before = w * 3, [], bytes(w * 3)
    for y in range(h):  # each line as what changed from the one above
        line = data[m.end() + y * row : m.end() + (y + 1) * row]
        rows.append(b"\2" + bytes((a - b) & 255 for a, b in zip(line, before)))
        before = line

    def chunk(kind, body):
        crc = zlib.crc32(kind + body)
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", crc)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b""))
    return w, h


# ---- the pages ----

PAGES = [
    ("guide.html", "Guide"),
    ("components.html", "Components"),
    ("web.html", "Web"),
    ("vulkui.html", "Reference"),
    ("icons.html", "Icons"),
]


def page(file, title, body, about, side="", scripts=""):
    reference = file[:-5] in [h[0] for h in HEADERS]
    nav = "".join(
        f'<a href="{f}"{" aria-current=page" if f == file or (reference and t == "Reference") else ""}>{t}</a>'
        for f, t in PAGES
    )
    if side:
        side = f'<details class="side" open><summary>On this page</summary><nav aria-label="On this page">{side}</nav></details>'
        body = f'<div class="with-side">{side}<main id="main">{body}</main></div>'
    else:
        body = f'<main id="main">{body}</main>'
    whole = "VulkUI" if file == "index.html" else f"{title} · VulkUI"
    with open(os.path.join(OUT, file), "w", encoding="utf-8") as f:
        f.write(f"""<!DOCTYPE html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width">
<title>{whole}</title>
<meta name="description" content="{esc(about)}">
<link rel="icon" href="icon.svg">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Roboto+Flex:wght@400..700&family=Roboto+Mono&display=swap">
<link rel="stylesheet" href="theme.css">
<link rel="stylesheet" href="style.css">
<a class="skip" href="#main">Skip to the content</a>
<header class="top"><a class="name" href="index.html">VulkUI</a><nav aria-label="Pages">{nav}</nav>
<form class="search" role="search"><input id="site-search" type="search" placeholder="Search" aria-label="Search the documentation" autocomplete="off" role="combobox" aria-expanded="false" aria-controls="results"><ul id="results" role="listbox" hidden></ul></form></header>
{body}
<footer><p>VulkUI {VERSION}, under the <a href="{REPO}/blob/main/LICENSE">GPLv3</a>. <a href="{REPO}">Source code</a>. This site is made from the README, the headers and the examples of the repository.</p></footer>
<script src="search.js"></script><script src="site.js"></script>{scripts}
</html>
""")


def make_reference():
    parsed = {name: parse_header(name) for name, _, _ in HEADERS}
    for name, (_, sections) in parsed.items():  # first, where everything is
        for title, _, blocks in sections:
            found.append((title, "section", f"{name}.html#{slug(title)}"))
            for _, _, defined in blocks:
                for n, kind in defined:
                    if n not in names:
                        names[n] = f"{name}.html#{n}"
                        found.append((n, kind, names[n]))
    for n in re.findall(r"#define (VULKUI_ICON_\w+)", read("include", "vulkui", "icons.h")):
        names[n] = f"icons.html#icon-{n[12:].lower()}"
        found.append((n, "icon", names[n]))
    return parsed


def write_reference(parsed):
    for name, title, what in HEADERS:
        about, sections = parsed[name]
        tabs = "".join(
            f'<a href="{n}.html"{" aria-current=page" if n == name else ""}>{t}</a>'
            for n, t, _ in HEADERS
        )
        body = [
            f'<nav class="tabs" aria-label="Headers">{tabs}</nav>',
            f"<h1>vulkui/{name}.h</h1><div class=intro>{comment_html(about)}</div>",
        ]
        side = []
        for heading, text, blocks in sections:
            at = slug(heading)
            side.append(f'<a href="#{at}">{esc(heading)}</a>')
            body.append(f'<section><h2 id="{at}">{esc(heading)}</h2>{comment_html(text)}')
            for about_it, code, defined in blocks:
                mine = [n for n, _ in defined if names.get(n) == f"{name}.html#{n}"]
                anchors = "".join(f'<span id="{n}"></span>' for n in mine)
                body.append(f'<div class="item">{anchors}{comment_html(about_it)}{code_block(code)}</div>')
            body.append("</section>")
        page(f"{name}.html", title, "".join(body), f"The reference of vulkui/{name}.h: {what}.", "".join(side))


def readme():
    """where a link to a part of it is one to a page of its own, it goes there"""
    return read("README.md").replace("](#in-a-browser)", "](web.html)")


def write_guide():
    body, side = ["<h1>Guide</h1>"], []
    for part in re.split(r"^## ", readme(), flags=re.M)[1:]:
        title, text = part.split("\n", 1)
        if title in NOT_IN_GUIDE:
            continue
        at = slug(title)
        side.append(f'<a href="#{at}">{esc(title)}</a>')
        found.append((title, "guide", f"guide.html#{at}"))
        for sub in re.findall(r"^### (.*)", text, re.M):
            side.append(f'<a class="sub" href="#{slug(sub)}">{esc(sub)}</a>')
            found.append((sub, "guide", f"guide.html#{slug(sub)}"))
        body.append(f'<section><h2 id="{at}">{esc(title)}</h2>{markdown(text)}</section>')
    page("guide.html", "Guide", "".join(body), "How to add VulkUI to a project and use it.", "".join(side))


def demo(folder, title, what, picture, w, h):
    """it only starts when asked: it is large, and takes the wheel for itself"""
    return (
        f'<figure class="demo"><div class="stage" data-src="{folder}/index.html" data-title="{title}" style="max-width:{w}px;aspect-ratio:{w}/{h}">'
        f'<img src="img/{picture}" width="{w}" height="{h}" alt=""><button class="run">Run it here</button></div>'
        f'<figcaption><b>{title}</b><br>{what} <a href="{folder}/index.html">Open it alone</a></figcaption></figure>'
    )


def write_web():
    text = re.search(r"^## In a browser\n(.*?)^## ", readme(), re.M | re.S).group(1)
    first, *rest = re.split(r"^### ", text, flags=re.M)
    demos = ""
    if WEB:
        for picture in "floating_web.png", "app_web.png":
            shutil.copy(os.path.join(HERE, picture), f"{OUT}/img")
        demos = (
            '<div class="demos">'
            + demo("gallery", "The gallery", "All the components.", "phone0.png", 392, 800)
            + demo("app", "These docs, in VulkUI", "The guide, the components, the reference and a search.", "app_web.png", 392, 800)
            + demo("floating", "More windows", "A bubble and a window over the page.", "floating_web.png", 392, 800)
            + "</div>"
        )
    body, side = [f"<h1>In a browser</h1><div class=intro>{markdown(first)}</div>{demos}"], []
    found.append(("In a browser", "guide", "web.html"))
    for part in rest:
        title, text = part.split("\n", 1)
        at = slug(title)
        side.append(f'<a href="#{at}">{esc(title)}</a>')
        found.append((title, "guide", f"web.html#{at}"))
        body.append(f'<section><h2 id="{at}">{esc(title)}</h2>{markdown(text)}</section>')
    page("web.html", "In a browser", "".join(body), "How to run a program made with VulkUI in a web page.", "".join(side))


EXAMPLE = re.compile(
    r"/\* GROUP (?P<group>.*?) \*/|/\* (?P<title>[^\n]*)\n(?P<text>(?: \*[^\n]*\n)*? \*[^\n]*?) \*/\n"
    r"EXAMPLE\((?P<name>\w+), \d+\)\n\{\n(?P<code>.*?)\n\}\n",
    re.S,
)


def write_components():
    body = [
        "<h1>Components</h1><div class=intro><p>Each picture was drawn by VulkUI with the code next to it."
        ' It is C23, but the library does not ask for it: <a href="guide.html#adding-it-to-a-project">see the guide</a>.'
        " In that code <code>page</code> is a "
        + f"<code>{link('VulkUIColumn')}</code>, <code>area</code> is the whole picture, and the variables are"
        " static so that each example is complete: in a program, they go in your own struct.</p>"
        "<p id=live-note hidden>This browser has WebGPU, so they are not only pictures: that same code is running here.</p></div>"
    ]
    side = []
    count = 0
    for m in EXAMPLE.finditer(read("docs", "examples.h")):
        if m["group"]:
            side.append(f'<a href="#group-{slug(m["group"])}">{m["group"]}</a>')
            body.append(f'<h2 id="group-{slug(m["group"])}">{m["group"]}</h2>')
            continue
        count += 1
        name, title = m["name"], m["title"]
        text = " ".join(x.strip(" *") for x in m["text"].split("\n"))
        code = "\n".join(x[8:] for x in m["code"].split("\n"))
        uses = [n for n in dict.fromkeys(re.findall(r"\bm3_\w+(?=\()", code)) if n in names]
        see = ", ".join(f"<code>{link(n)}</code>" for n in uses)
        see = f"<p class=see>{see}</p>" if see else ""
        w, h = write_png(f"{PICTURES}/{name}.ppm", f"{OUT}/img/{name}.png")
        write_png(f"{PICTURES}/{name}_dark.ppm", f"{OUT}/img/{name}_dark.png")
        side.append(f'<a class="sub" href="#{name}">{esc(title)}</a>')
        found.append((title, "component", f"components.html#{name}"))
        body.append(
            f'<section class="example"><div><h3 id="{name}">{esc(title)}</h3><p>{markdown_words(text)}</p>{see}'
            f'<div class="live"><picture><source srcset="img/{name}_dark.png" media="(prefers-color-scheme:dark)">'
            f'<img src="img/{name}.png" width="{w // 2}" height="{h // 2}" alt="{esc(title)}, drawn by the code" loading="lazy"></picture>'
            f'<canvas data-vulkui-window="{count}" data-vulkui-scroll="page" aria-label="{esc(title)}" hidden></canvas></div>'
            f"</div>{code_block(code)}</section>"
        )
    page("components.html", "Components", "".join(body), "All the components of VulkUI, with their code.", "".join(side),
         '<script src="live.js"></script>' if WEB else "")


def web_font(font):
    """with the tables that browsers ask for and the library does not need"""
    tables = {}
    for i in range(struct.unpack_from(">H", font, 4)[0]):
        tag, _, at, size = struct.unpack_from(">4sLLL", font, 12 + i * 16)
        tables[tag] = font[at : at + size]
    tables[b"OS/2"] = struct.pack(
        ">HhHHH11h10s4L4s3H3h2H2L2h3H", 4, 960, 400, 5, 0, *[0] * 11, bytes(10), 0, 0, 0, 0,
        b"none", 64, 0xE000, 0xFFFF, 960, 0, 0, 960, 0, 0, 0, 0, 0, 0, 32, 0,
    )
    tables[b"post"] = struct.pack(">LLhhLLLLL", 0x30000, 0, 0, 0, 1, 0, 0, 0, 0)
    texts = [(1, "Icons"), (2, "Regular"), (4, "Icons"), (6, "Icons")]
    text = b"".join(t.encode("utf-16-be") for _, t in texts)
    name, at = struct.pack(">HHH", 0, len(texts), 6 + 12 * len(texts)), 0
    for i, t in texts:
        name += struct.pack(">6H", 3, 1, 0x409, i, 2 * len(t), at)
        at += 2 * len(t)
    tables[b"name"] = name + text

    n = len(tables)
    power = n.bit_length() - 1
    out = struct.pack(">L4H", 0x10000, n, 16 << power, power, 16 * n - (16 << power))
    body, at = b"", 12 + 16 * n
    for tag in sorted(tables):
        data = tables[tag]
        padded = data + bytes(-len(data) % 4)
        total = sum(struct.unpack(f">{len(padded) // 4}L", padded)) & 0xFFFFFFFF
        out += struct.pack(">4sLLL", tag, total, at + len(body), len(data))
        body += padded
    return out + body


def characters(font):
    """the code points that a font has, from its table for all of Unicode"""
    out = set()
    for i in range(struct.unpack_from(">H", font, 4)[0]):
        tag, _, cmap, _ = struct.unpack_from(">4sLLL", font, 12 + i * 16)
        if tag != b"cmap":
            continue
        for j in range(struct.unpack_from(">H", font, cmap + 2)[0]):
            at = cmap + struct.unpack_from(">HHL", font, cmap + 4 + j * 8)[2]
            if struct.unpack_from(">H", font, at)[0] == 12:
                for k in range(struct.unpack_from(">L", font, at + 12)[0]):
                    first, last, _ = struct.unpack_from(">LLL", font, at + 16 + k * 12)
                    out.update(range(first, last + 1))
    return out


def write_icons():
    data = read("src", "icons_data.h").split("= {", 1)[1].split("}", 1)[0]
    font = bytes(int(x) for x in data.split(",") if x.strip())
    with open(f"{OUT}/icons.ttf", "wb") as f:
        f.write(web_font(font))
    have = characters(font)
    icons = re.findall(r"#define (VULKUI_ICON_\w+) 0x(\w+)", read("include", "vulkui", "icons.h"))
    # a filled one that looks the same is not in the font: see icons/build.py
    cells = "".join(
        f'<button id="icon-{n[12:].lower()}" data-name="{n}"{" data-filled" if int(c, 16) + 0x100000 in have else ""}><span aria-hidden="true">&#x{c};</span>{n[12:].lower().replace("_", " ")}</button>'
        for n, c in icons
    )
    page(
        "icons.html",
        "Icons",
        f"<h1>Icons</h1><div class=intro><p>The {len(icons)} that come with the library, from Material Symbols. Click one to copy"
        f" its name, for {comment_words('vulkui_icon()')} or any <code>.icon</code>; add {comment_words('VULKUI_ICON_FILLED')} to have it filled.</p></div>"
        '<div class="tools"><input id="filter" type="search" placeholder="Filter the icons" aria-label="Filter the icons" autocomplete="off">'
        '<label><input id="filled" type="checkbox"> Filled</label><output id="copied" role="status"></output></div>'
        f'<div class="icons">{cells}</div>',
        "The icons that come with VulkUI.",
        scripts='<script src="icons.js"></script>',
    )


def write_index():
    alts = [
        "Buttons and the menu of a floating button",
        "Checkboxes, radio buttons and sliders, in a dark theme",
        "A carousel, cards and tabs",
        "A clock to choose the time",
        "Progress, loading and a snackbar",
    ]
    phones = ""
    for i, alt in enumerate(alts):
        w, h = write_png(f"{PICTURES}/phone{i}.ppm", f"{OUT}/img/phone{i}.png")
        phones += f'<img src="img/phone{i}.png" width="{w // 2}" height="{h // 2}" alt="{alt}">'
    text = readme()
    program = re.search(r"## A whole program\n\n```c\n(.*?)\n```\n\n(.*?)\n\n\[", text, re.S)
    features = re.search(r"^((?:- .*\n(?:  .*\n)*)+)", text, re.M).group(1)
    try_it = '<a class="button quiet" href="web.html">Run it here</a>' if WEB else ""
    systems = re.search(r"(\| System .*?)\n\n", text, re.S).group(1).replace("](#", "](guide.html#")
    page(
        "index.html",
        "VulkUI",
        f"""<div class="hero"><div><h1>Material 3 interfaces in&nbsp;C, drawn with Vulkan or WebGPU</h1>
<p>A small immediate-mode library. The same program runs on Android, Linux, Windows, macOS and in a browser.</p>
<p class="actions"><a class="button" href="guide.html">Read the guide</a><a class="button quiet" href="components.html">See the components</a>{try_it}</p></div>
<div class="phones">{phones}</div></div>
<section class="band split"><div><h2>A whole program</h2>{markdown(program.group(2))}</div>{code_block(program.group(1))}</section>
<section class="band tint"><h2>What it has</h2><div class="features">{markdown(features)}</div></section>
<section class="band"><h2>Where it runs</h2>{markdown(systems)}</section>""",
        "A small immediate-mode UI library in C, drawn with Vulkan or WebGPU, with the components of Material 3.",
    )


def main():
    for folder in ("", "img"):
        os.makedirs(os.path.join(OUT, folder), exist_ok=True)
    parsed = make_reference()
    write_reference(parsed)
    write_guide()
    write_components()
    write_icons()
    write_index()
    write_web()
    for file in "style.css", "site.js", "live.js", "icons.js", "icon.svg":
        shutil.copy(os.path.join(HERE, "web", file), OUT)
    shutil.copy(f"{PICTURES}/theme.css", OUT)
    shutil.copy(os.path.join(HERE, "floating.png"), f"{OUT}/img")
    if WEB:
        for folder in "live", "gallery", "floating", "app":
            shutil.copytree(os.path.join(WEB, folder), f"{OUT}/{folder}", dirs_exist_ok=True)
    with open(f"{OUT}/search.js", "w", encoding="utf-8") as f:
        f.write("const FOUND = " + json.dumps(found, separators=(",", ":")) + ";\n")
    check()


def check():
    """no link of the site may go nowhere"""
    pages = {f: open(f"{OUT}/{f}", encoding="utf-8").read() for f in os.listdir(OUT) if f.endswith(".html")}
    ids = {f: re.findall(r'\bid="([^"]+)"', text) for f, text in pages.items()}
    bad = [f"{f}: the id {i} is repeated" for f, x in ids.items() for i in set(x) if x.count(i) > 1]
    links = [(f, u) for f, t in pages.items() for u in re.findall(r'(?:href|src|srcset)="([^"]+)"', t)]
    links += [("search.js", u) for _, _, u in found]
    for f, url in links:
        if re.match(r"https?:", url):
            continue
        file, _, at = url.partition("#")
        file = file or f
        if not os.path.exists(f"{OUT}/{file}") or (at and at not in ids[file]):
            bad.append(f"{f}: nothing at {url}")
    if bad:
        sys.exit("\n".join(sorted(set(bad))))
    print(f"{len(pages)} pages, {len(links)} links, {len(names)} names")


VERSION = ".".join(re.findall(r"VERSION_M\w+ (\d+)", read("include", "vulkui", "vulkui.h")))
if __name__ == "__main__": # examples/docs/content.py uses the rest
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    PICTURES, OUT = sys.argv[1], sys.argv[2]
    WEB = sys.argv[3] if len(sys.argv) > 3 else ""
    main()
