#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""content.py OUT FONT: writes in the folder OUT what the app shows, as C.

It is what source.py reads from the README, the headers and examples.h, taken
apart into blocks. FONT is the one for the code."""
import html.parser
import os
import re
import sys

sys.dont_write_bytecode = True
import source  # noqa: E402

# before a part of a text with another look: must match text.c
PLAIN, CODE, BOLD, LINK, END, COMMENT, STRING, KEYWORD = map(chr, range(1, 9))
LOOKS = {"code": CODE, "strong": BOLD, "b": KEYWORD, "comment": COMMENT, "string": STRING}

pages = []  # (tab, group, title, blocks, address)
places = {}  # "file.html#id" or "file.html": (page, block)
links = [None]  # the addresses; 0 is none


class Blocks(html.parser.HTMLParser):
    """turns the HTML of a page into (kind, text, more)"""

    def __init__(self, file):
        super().__init__()
        self.file, self.out, self.text, self.looks = file, [], "", []
        self.cells, self.anchors = [], []

    def read(self, text):
        self.feed(text)
        return self.out

    def handle_starttag(self, tag, attributes):
        a = dict(attributes)
        if "id" in a:
            self.anchors.append((a["id"], len(self.out)))
        if tag in ("p", "li", "pre", "h3", "td", "th"):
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

    def handle_endtag(self, tag):
        kinds = {"p": "TEXT", "li": "ITEM", "h3": "HEADING", "pre": "CODE"}
        if tag == "a":
            self.text += END
        elif tag in ("code", "strong", "b", "i") and self.looks:
            self.looks.pop()
            self.text += self.looks[-1] if self.looks else PLAIN
        elif tag in kinds:
            if tag == "pre":  # what is around it is all code
                self.text = self.text.replace(CODE, PLAIN)
            self.out.append((f"BLOCK_{kinds[tag]}", self.text.strip("\n "), ""))
        elif tag == "td":
            self.cells.append(self.text)
        elif tag == "tr":
            if self.cells:
                self.out.append(("BLOCK_ROW", self.cells[0], " ".join(self.cells[1:])))
            self.cells = []

    def handle_data(self, data):
        self.text += data


def add_page(tab, group, title, file, text, at=""):
    """at: the id of the page in the site"""
    blocks = Blocks(file)
    out = blocks.read(text)
    number = len(pages)
    # what goes after the # in a browser; the one of a part of a header has its name
    address = [tab.lower()] + ([file[:-5]] if tab == "REFERENCE" else []) + [at or "about"]
    pages.append((f"TAB_{tab}", group, title, out, "/".join(address)))
    places.setdefault(f"{file}#{at}" if at else file, (number, 0))
    for name, block in blocks.anchors:
        places[f"{file}#{name}"] = (number, block)
    return number


def add_guide():
    about, *parts = re.split(r"^## ", source.read("README.md"), flags=re.M)
    # without the title, nor the link to here
    about = re.sub(r"^# .*\n|^\*\*\[Documentation\](?:.+\n)+", "", about, flags=re.M)
    add_page("GUIDE", "", "What it is", "guide.html", source.markdown(about), "what-it-is")
    for part in parts:
        title, text = part.split("\n", 1)
        if title not in source.NOT_IN_GUIDE:
            add_page("GUIDE", "", title, "guide.html", source.markdown(text), source.slug(title))


def add_components():
    group, i = "", 0
    for m in source.EXAMPLE.finditer(source.read("examples", "docs", "examples.h")):
        if m["group"]:
            group = m["group"]
            continue
        text = " ".join(x.strip(" *") for x in m["text"].split("\n"))
        code = "\n".join(x[8:] for x in m["code"].split("\n"))
        body = f"<p>{source.markdown_words(text)}</p>"
        number = add_page("EXAMPLES", group, m["title"], "examples.html", body, m["name"])
        # one that covers the whole window waits for a click
        waits = "asking = true" in code
        pages[number][3].append(("BLOCK_EXAMPLE", "Run it" if waits else "", i))
        pages[number][3].extend(Blocks("examples.html").read(source.code_block(code)))
        places.setdefault("examples.html", (number, 0))
        i += 1


def add_reference(parsed):
    for name in source.HEADERS:
        file, group = f"{name}.html", f"vulkui/{name}.h"
        about, sections = parsed[name]
        add_page("REFERENCE", group, f"About {name}.h", file, source.comment_html(about))
        for heading, text, blocks in sections:
            body = source.comment_html(text)
            for about_it, code, defined in blocks:
                body += "".join(f'<i id="{n}"></i>' for n in defined if source.names.get(n) == f"{file}#{n}")
                body += source.comment_html(about_it) + source.code_block(code)
            add_page("REFERENCE", group, heading, file, body, source.slug(heading))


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


def write_content(f):
    print("/* written by content.py */", file=f)
    first = 0
    print("const Block docs_blocks[] = {", file=f)
    for _, _, _, blocks, _ in pages:
        for kind, text, more in blocks:
            n = more if kind == "BLOCK_EXAMPLE" else 0
            more = c_string(more) if kind == "BLOCK_ROW" else "NULL"
            print(f"{{ {kind}, {c_string(text)}, {more}, {n} }},", file=f)
    print("};\nconst Page docs_pages[] = {", file=f)
    for tab, group, title, blocks, address in pages:
        print(f"{{ {tab}, {c_string(group)}, {c_string(title)}, {first}, {len(blocks)}, {c_string(address)} }},", file=f)
        first += len(blocks)
    print("};\nconst Link docs_links[] = {", file=f)
    for url in links:
        page, block = places.get(url or "", (-1, 0))
        # without a page nor an address: the icons
        outside = page < 0 and url and not url.startswith("icons.html")
        if outside and not url.startswith("http"):
            sys.exit(f"nothing at {url}")
        print(f"{{ {c_string(url) if outside else 'NULL'}, {page}, {block} }},", file=f)

    print("};\nconst Entry docs_entries[] = {", file=f)
    for i, (tab, group, title, _, _) in enumerate(pages):
        where = group or tab[4:].capitalize()
        print(entry(title, title, where, i, 0), file=f)
    for name, url in source.names.items():
        if url.startswith("icons.html"):
            continue
        page, block = places[url]
        print(entry(re.sub(r"(?i)^(vulkui|m3)_?", "", name), name, f"{pages[page][1]}, {pages[page][2]}", page, block), file=f)
    icons = re.findall(r"#define VULKUI_ICON_(\w+) 0x", source.read("include", "vulkui", "icons.h"))
    for icon in icons:
        if icon != "FILLED":
            print(entry(icon, f"VULKUI_ICON_{icon}", "Icons", -1, 0), file=f)
    print("};\nconst Named docs_icons[] = {", file=f)
    for icon in icons:
        if icon != "FILLED":
            print(f'{{ VULKUI_ICON_{icon}, "VULKUI_ICON_{icon}", "{icon.lower().replace("_", " ")}" }},', file=f)
    print("};", file=f)


def entry(key, name, where, page, block):
    key = re.sub(r"[^a-z0-9]", "", key.lower())
    return f"{{ {c_string(key)}, {c_string(name)}, {c_string(where)}, {page}, {block} }},"


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    out, font = sys.argv[1:]
    parsed = source.make_reference()
    add_guide()
    add_components()
    add_reference(parsed)
    with open(os.path.join(out, "content.h"), "w", encoding="ascii", newline="\n") as f:
        write_content(f)
    with open(os.path.join(out, "examples_list.h"), "w", newline="\n") as f:
        for m in source.EXAMPLE.finditer(source.read("examples", "docs", "examples.h")):
            if m["name"]:
                print(f"EXAMPLE_ROW({m['name']})", file=f)
    with open(font, "rb") as f:
        data = f.read()
    with open(os.path.join(out, "mono.h"), "w", newline="\n") as f:
        print("const unsigned char docs_mono[] = {", file=f)
        for i in range(0, len(data), 24):
            print(",".join(map(str, data[i : i + 24])) + ",", file=f)
        print("};", file=f)


main()
