#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""content.py OUT FONT: writes in the folder OUT what the app shows, as C.

It is what source.py reads from the README, the headers and examples.h, taken
apart into blocks. FONT is the one for the code."""
import html.parser
import os
import re
import struct
import sys
import zlib

sys.dont_write_bytecode = True
import source  # noqa: E402

# before a part of a text with another look: must match text.c
PLAIN, CODE, BOLD, LINK, END, COMMENT, STRING, KEYWORD = map(chr, range(1, 9))
LOOKS = {"code": CODE, "strong": BOLD, "b": KEYWORD, "pre": KEYWORD, "number": STRING, "comment": COMMENT, "string": STRING}

pages = []  # (tab, address, title, blocks)
sections = []  # (page, block, title, address, if it is inside of another)
places = {}  # "file.html#id" or "file.html": (address, page, block)
links = [""]  # what is asked for, as "file.html#id" or "https:..."; 0 is none
entries = []  # (key, name, where, address), for the search


class Blocks(html.parser.HTMLParser):
    """turns the HTML of a page into (kind, text, more, number)"""

    KINDS = {"p": "TEXT", "li": "ITEM", "h1": "TITLE", "h2": "SECTION", "h3": "HEADING", "pre": "CODE", "small": "SMALL"}

    def __init__(self, file):
        super().__init__()
        self.file, self.out, self.text, self.looks = file, [], "", []
        self.cells, self.anchors = [], []

    def add(self, kind, text="", more="", number=0):
        self.out.append((f"BLOCK_{kind}", text.strip("\n "), more, number))

    def handle_starttag(self, tag, attributes):
        a = dict(attributes)
        if "id" in a:
            self.anchors.append((a["id"], len(self.out)))
        if tag in self.KINDS or tag in ("td", "th"):
            self.text, self.looks = "", []
        elif tag == "a":
            url = a["href"]
            url = self.file + url if url.startswith("#") else url
            if url not in links:
                links.append(url)
            self.text += f"{LINK}{links.index(url)};"
        elif tag in ("code", "strong", "b", "i"):
            look = LOOKS.get(a.get("class") if tag == "i" else tag, PLAIN)
            self.looks.append(look)
            self.text += look
        elif tag == "split":  # what comes is at the side of its code, if there is room
            self.add("SPLIT", a["line"])
        elif tag == "example":
            self.add("EXAMPLE", number=int(a["n"]))
        elif tag in ("tabs", "demos", "icons"):
            self.add(tag.upper())

    def handle_endtag(self, tag):
        if tag == "a":
            self.text += END
        elif tag in ("code", "strong", "b", "i") and self.looks:
            self.looks.pop()
            self.text += self.looks[-1] if self.looks else PLAIN
        elif tag in self.KINDS:
            if tag == "pre":  # what is around it is all code
                self.text = self.text.replace(CODE, PLAIN)
            self.add(self.KINDS[tag], self.text)
        elif tag in ("td", "th"):
            self.cells.append((BOLD if tag == "th" else "") + self.text)
        elif tag == "tr":
            self.add("ROW", self.cells[0], " ".join(self.cells[1:]))
            self.cells = []

    def handle_data(self, data):
        self.text += data


def add_page(tab, file, title, text):
    parser = Blocks(file)
    parser.feed(text)
    name, number = file[:-5], len(pages)
    address = f"reference/{name}" if tab == "REFERENCE" else name
    pages.append((f"TAB_{tab}", address, title, parser.out))
    places[file] = (address, number, 0)
    if tab != "HOME":
        entries.append((title, title, "Page", address))
    group = ""
    for at, block in parser.anchors:
        kind, words = parser.out[block][:2]
        if source.names.get(at) == f"{file}#{at}":
            places[f"{file}#{at}"] = (at, number, block)
            entries.append((re.sub(r"(?i)^(vulkui|m3)_?", "", at), at, f"vulkui/{name}.h, {group}", at))
            continue
        assert kind in ("BLOCK_SECTION", "BLOCK_HEADING"), at
        places[f"{file}#{at}"] = (f"{address}/{at}", number, block)
        sections.append((number, block, words, f"{address}/{at}", kind == "BLOCK_HEADING"))
        group = words
        entries.append((words, words, f"vulkui/{name}.h" if tab == "REFERENCE" else title, f"{address}/{at}"))


def h2(title):
    return f'<h2 id="{source.slug(title)}">{html.escape(title)}</h2>'


def readme_parts():
    """{title: text}; "" is what comes before the first title"""
    about, *parts = re.split(r"^## ", source.read("README.md"), flags=re.M)
    return {"": about, **dict(x.split("\n", 1) for x in parts)}


def add_home(parts):
    code, about = re.search(r"```c\n(.*?)\n```\n\n(.*?)\n\n\[", parts["A whole program"], re.S).groups()
    features = re.search(r"^((?:- .*\n(?:  .*\n)*)+)", parts[""], re.M).group(1)
    systems = re.search(r"\| System .*?\n\n", "\n".join(parts.values()), re.S).group()
    text = source.markdown(about) + source.code_block(code) + source.markdown(features) + source.markdown(systems)
    add_page("HOME", "home.html", "VulkUI", text)


def add_guide(parts):
    body = "<h1>Guide</h1>"
    for title, text in parts.items():
        if title and title not in source.NOT_IN_GUIDE:
            body += h2(title) + source.markdown(text)
    add_page("GUIDE", "guide.html", "Guide", body)


def add_components():
    body = "<h1>Components</h1>" + source.markdown(
        "Each one is running here, with the code next to it. In that code `page` is a `VulkUIColumn`, `area` is the"
        " whole box, and the variables are static so that each example is complete: in a program, they go in your own"
        " struct."
    )
    i, line = 0, ""
    for m in source.EXAMPLE.finditer(source.read("docs", "examples.h")):
        if m["group"]:
            body += h2(m["group"])
            line = ""
            continue
        text = " ".join(x.strip(" *") for x in m["text"].split("\n"))
        code = "\n".join(x[8:] for x in m["code"].split("\n"))
        uses = [n for n in dict.fromkeys(re.findall(r"\bm3_\w+(?=\()", code)) if n in source.names]
        body += f'<split line="{line}"><h3 id="{m["name"].replace("_", "-")}">{html.escape(m["title"])}</h3>'
        body += f"<p>{source.markdown_words(text)}</p>"
        if uses:
            body += "<small>" + ", ".join(f"<code>{source.link(n)}</code>" for n in uses) + "</small>"
        body += f'<example n="{i}">' + source.code_block(code)
        i, line = i + 1, "line"
    add_page("COMPONENTS", "components.html", "Components", body)


def add_web(parts):
    first, *rest = re.split(r"^### ", parts["In a browser"], flags=re.M)
    body = f"<h1>In a browser</h1>{source.markdown(first)}<demos>"
    for part in rest:
        title, text = part.split("\n", 1)
        body += h2(title) + source.markdown(text)
    add_page("WEB", "web.html", "In a browser", body)
    places["guide.html#in-a-browser"] = places["web.html"]


def add_reference(parsed):
    for name in source.HEADERS:
        file = f"{name}.html"
        about, parts = parsed[name]
        body = f"<tabs><h1>vulkui/{name}.h</h1>" + source.comment_html(about)
        for heading, text, blocks in parts:
            body += h2(heading) + source.comment_html(text)
            for about_it, code, defined in blocks:
                body += "".join(f'<i id="{n}"></i>' for n in defined if source.names.get(n) == f"{file}#{n}")
                body += source.comment_html(about_it) + source.code_block(code)
        add_page("REFERENCE", file, f"vulkui/{name}.h", body)


def add_icons():
    icons = [x for x in re.findall(r"#define VULKUI_ICON_(\w+) 0x", source.read("core", "include", "vulkui", "icons.h")) if x != "FILLED"]
    about = source.markdown_words(
        f"The {len(icons)} that come with the library, from Material Symbols. Click one to copy its name, for"
        " `vulkui_icon()` or any `.icon`; add `VULKUI_ICON_FILLED` to have it filled."
    )
    add_page("ICONS", "icons.html", "Icons", f"<h1>Icons</h1><p>{about}</p><icons>")
    for x in icons:
        places[f"icons.html#icon-{x.lower()}"] = (f"VULKUI_ICON_{x}", len(pages) - 1, 0)
        entries.append((x, f"VULKUI_ICON_{x}", "Icon", f"VULKUI_ICON_{x}"))
    places["icons.html#icon-filled"] = places["icons.html"]
    return icons


# ---- C ----


def c_string(text):
    """in lines, because a compiler may not accept a long one"""
    out = []
    for line in re.findall(r"[^\n]*\n|[^\n]+", text) or [""]:
        s = ""
        for b in line.encode():
            c = chr(b)
            if c == "\n":
                s += "\\n"
            elif c in '"\\?':
                s += "\\" + c
            else:
                s += c if 32 <= b < 127 else f"\\{b:03o}"
        out.append(f'"{s}"')
    return "\n        ".join(out)


def write_content(f, icons):
    print("/* written by content.py */", file=f)
    print("const Block docs_blocks[] = {", file=f)
    for _, _, _, blocks in pages:
        for kind, text, more, number in blocks:
            print(f"{{ {kind}, {c_string(text)}, {c_string(more)}, {number} }},", file=f)
    print("};\nconst Page docs_pages[] = {", file=f)
    first = 0
    for tab, address, title, blocks in pages:
        print(f"{{ {tab}, {c_string(address)}, {c_string(title)}, {first}, {len(blocks)} }},", file=f)
        first += len(blocks)
    print("};\nconst Section docs_sections[] = {", file=f)
    for page, block, title, address, inside in sections:
        print(f"{{ {page}, {block}, {c_string(title)}, {c_string(address)}, {str(inside).lower()} }},", file=f)
    print("};\nconst Place docs_places[] = {", file=f)
    for address, page, block in dict.fromkeys(places.values()):
        print(f"{{ {c_string(address)}, {page}, {block} }},", file=f)
    print("};\nconst char *const docs_links[] = {", file=f)
    for url in links:
        if url and not url.startswith("http"):
            # the README is in two pages here
            file, _, at = url.partition("#")
            found = [x for x in (url, f"guide.html#{at}", f"web.html#{at}") if x in places]
            if not found:
                sys.exit(f"nothing at {url}")
            url = places[found[0]][0]
        print(f"{c_string(url)},", file=f)
    print("};\nconst Entry docs_entries[] = {", file=f)
    for key, name, where, address in entries:
        key = re.sub(r"[^a-z0-9]", "", key.lower())
        print(f"{{ {c_string(key)}, {c_string(name)}, {c_string(where)}, {c_string(address)} }},", file=f)
    print("};\nconst Named docs_icons[] = {", file=f)
    for x in icons:
        print(f'{{ VULKUI_ICON_{x}, "VULKUI_ICON_{x}", "{x.lower().replace("_", " ")}" }},', file=f)
    print("};", file=f)


def write_bytes(f, name, data):
    print(f"const unsigned char {name}[] = {{", file=f)
    for i in range(0, len(data), 24):
        print(",".join(map(str, data[i : i + 24])) + ",", file=f)
    print("};", file=f)


def write_pictures(f):
    """Each one as its 256 colors, and then how many pixels have one of them, and
    which. The files are PNG of the simplest kind, not to need a library: 8 bits
    with a palette, and no filters."""
    folder, sizes = os.path.join(source.HERE, "pictures"), []
    for i in range(8):
        with open(os.path.join(folder, f"{i}.png"), "rb") as png:
            data = png.read()
        at, parts = 8, {}
        while at < len(data):
            size, kind = struct.unpack_from(">I4s", data, at)
            parts[kind] = parts.get(kind, b"") + data[at + 8 : at + 8 + size]  # IDAT may be many
            at += size + 12
        width, height, *how = struct.unpack(">IIBBBBB", parts[b"IHDR"])
        rows = zlib.decompress(parts[b"IDAT"])
        if how != [8, 3, 0, 0, 0] or any(rows[:: width + 1]):
            sys.exit(f"pictures/{i}.png: save it with 8 bits, a palette and no filters")
        pixels = b"".join(rows[y * (width + 1) + 1 : (y + 1) * (width + 1)] for y in range(height))
        out = bytearray(parts[b"PLTE"].ljust(768, b"\0"))
        for run in re.finditer(rb"(.)\1{0,254}", pixels, re.S):
            out += bytes((len(run.group()), run.group()[0]))
        write_bytes(f, f"picture{i}", out)
        sizes.append((width, height))
    print("const Picture docs_pictures[] = {", file=f)
    for i, (width, height) in enumerate(sizes):
        print(f"{{ picture{i}, sizeof picture{i}, {width}, {height} }},", file=f)
    print("};", file=f)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    out, font = sys.argv[1:]
    parsed, parts = source.make_reference(), readme_parts()
    add_home(parts)
    add_guide(parts)
    add_components()
    add_web(parts)
    add_reference(parsed)
    icons = add_icons()

    def write(name):
        return open(os.path.join(out, name), "w", encoding="ascii", newline="\n")

    with write("content.h") as f:
        write_content(f, icons)
    with write("examples_list.h") as f:
        for m in source.EXAMPLE.finditer(source.read("docs", "examples.h")):
            if m["name"]:
                print(f"EXAMPLE_ROW({m['name']})", file=f)
    with write("data.h") as f, open(font, "rb") as font:
        write_bytes(f, "docs_mono", font.read())
        write_pictures(f)


main()
