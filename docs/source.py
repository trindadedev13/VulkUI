#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Reads the README, the headers and examples.h, for content.py.

It turns them into simple HTML, with the names of the library as links. The place
of each thing is the name of a file and an id, but there are no such files: they
only say what is what."""
import html
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
REPO = "https://github.com/trindadedev13/VulkUI"
HEADERS = ["vulkui", "md3", "glass", "adaptive", "app", "vulkan", "webgpu", "surface"]
# parts of the README that are not for who only uses the library
NOT_IN_GUIDE = {"Components", "Code", "In a browser"}

esc = html.escape
names = {}  # each name of the library, and where it is explained


def read(*path):
    with open(os.path.join(ROOT, *path), encoding="utf-8") as f:
        return f.read()


def slug(text):
    return re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")


# ---- C ----

KEYWORDS = set(
    "bool break case char const continue default do double else enum extern float"
    " for if int long return short signed size_t sizeof static struct switch"
    " typedef uint8_t uint32_t unsigned void while true false NULL".split()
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
    text = read(name if name in ("md3", "glass", "adaptive") else "core", "include", "vulkui", name + ".h")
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
        if block.strip() in ("", "/* ---- */"):  # only the end of a part
            continue
        m = re.match(r"\s*/\*(.*?)\*/\n", block, re.S)
        about_it = comment_text(m.group()) if m else ""
        code = block[m.end() :] if m else block
        sections[-1][2].append((about_it, code.strip("\n"), declared(code)))
    return about, [s for s in sections if s[1] or s[2]]


def declared(code):
    """the names; the first one is the most important"""
    plain = re.sub(r"/\*.*?\*/", "", code, flags=re.S)
    out = re.findall(r"^\} (\w+);", plain, re.M)
    out += re.findall(r"^typedef [^{(]*?(\w+);", plain, re.M)
    flat = re.sub(r"\{.*?\n\}|\{[^\n]*\}", "", plain, flags=re.S)
    out += re.findall(r"^\w[\w \*]*?(\w+)\(", flat, re.M)
    out += re.findall(r"^#define (\w+)", plain, re.M)
    for values in re.findall(r"enum \w+ \{(.*?)\}", plain, re.S):
        out += re.findall(r"(\w+)(?: = [^,]+)?(?:,|\s*$)", values)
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
        header = re.fullmatch(r"\w+/include/vulkui/(\w+)\.h", m.group(2))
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
        elif line.startswith(("<img", "![")):
            pass  # the program has no pictures
        else:
            while i < len(lines) and lines[i].strip() and not re.match(r"```|\||- ", lines[i]):
                i += 1
            out.append(f"<p>{markdown_words(' '.join(lines[start:i]))}</p>")
    return "".join(out)


# ---- all of it ----


def make_reference():
    parsed = {name: parse_header(name) for name in HEADERS}
    for name, (_, sections) in parsed.items():  # first, where everything is
        for _, _, blocks in sections:
            for _, _, defined in blocks:
                for n in defined:
                    names.setdefault(n, f"{name}.html#{n}")
    for n in re.findall(r"#define (VULKUI_ICON_\w+)", read("core", "include", "vulkui", "icons.h")):
        names[n] = f"icons.html#icon-{n[12:].lower()}"
    return parsed


EXAMPLE = re.compile(
    r"/\* GROUP (?P<group>.*?) \*/|/\* (?P<title>[^\n]*)\n(?P<text>(?: \*[^\n]*\n)*? \*[^\n]*?) \*/\n"
    r"EXAMPLE\((?P<name>\w+), \d+\)\n\{\n(?P<code>.*?)\n\}\n",
    re.S,
)
