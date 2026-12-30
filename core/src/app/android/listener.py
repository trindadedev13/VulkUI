#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Makes listener.h: the only class that is not from Android.

    python3 listener.py

Android tells about a touch by calling an object, and C cannot make one without a
class. This writes a .dex with it, byte by byte: no Java, no compiler of it, and no
code inside either, since all the methods are native (float.c has them).

    package vulkui;
    public final class Listener implements OnTouchListener, ComponentCallbacks {
            public long window;
            public native boolean onTouch(View, MotionEvent);
            public native void onConfigurationChanged(Configuration);
            public native void onLowMemory();
    }

The format: https://source.android.com/docs/core/runtime/dex-format"""
import hashlib
import os
import struct
import zlib

ME = "Lvulkui/Listener;"
OBJECT = "Ljava/lang/Object;"
INTERFACES = ["Landroid/content/ComponentCallbacks;",
              "Landroid/view/View$OnTouchListener;"]
FIELD = ("window", "J")
METHODS = [  # name, what it returns, what it takes
    ("onConfigurationChanged", "V", ("Landroid/content/res/Configuration;",)),
    ("onLowMemory", "V", ()),
    ("onTouch", "Z", ("Landroid/view/View;", "Landroid/view/MotionEvent;")),
]
PUBLIC, FINAL, NATIVE = 0x1, 0x10, 0x100
NO_INDEX = 0xFFFFFFFF
HEADER = 0x70


def shorty(returns, takes):
    return "".join(t if len(t) == 1 else "L" for t in (returns, *takes))


def uleb(n):
    out = b""
    while n > 0x7F:
        out += bytes([n & 0x7F | 0x80])
        n >>= 7
    return out + bytes([n])


# every table is sorted, and refers to the ones before it by index
types = {ME, OBJECT, FIELD[1], *INTERFACES}
for _, returns, takes in METHODS:
    types |= {returns, *takes}
strings = sorted(types | {FIELD[0]} | {m[0] for m in METHODS} |
                 {shorty(r, t) for _, r, t in METHODS})
string = {s: i for i, s in enumerate(strings)}
types = sorted(types)
type_ = {t: i for i, t in enumerate(types)}
protos = sorted({(r, t) for _, r, t in METHODS},
                key=lambda p: (type_[p[0]], [type_[t] for t in p[1]]))
METHODS.sort()

sizes = [("strings", len(strings), 4), ("types", len(types), 4),
         ("protos", len(protos), 12), ("fields", 1, 8),
         ("methods", len(METHODS), 8), ("classes", 1, 32)]
start, at = {}, HEADER
for name, count, size in sizes:
    start[name] = at
    at += count * size
data_start = at
data = b""


def add(b, align=1):
    """puts it in the data section and returns where"""
    global data
    data += bytes(-(data_start + len(data)) % align)
    where = data_start + len(data)
    data += b
    return where


def type_list(names):
    return add(struct.pack("<I", len(names)) +
               b"".join(struct.pack("<H", type_[n]) for n in names), 4)


lists = [type_list(INTERFACES)]
taken = {}
for p in protos:
    if p[1]:
        taken[p] = type_list(p[1])
        lists.append(taken[p])
string_data = [add(uleb(len(s)) + s.encode() + b"\0") for s in strings]
# no static fields, one of the instance, no direct methods, the virtual ones
class_data = uleb(0) + uleb(1) + uleb(0) + uleb(len(METHODS))
class_data += uleb(0) + uleb(PUBLIC)
for i in range(len(METHODS)):  # the index is a difference; 0: no code
    class_data += uleb(1 if i else 0) + uleb(PUBLIC | NATIVE) + uleb(0)
class_data = add(class_data)

items = [(0x0000, 1, 0), (0x0001, len(strings), start["strings"]),
         (0x0002, len(types), start["types"]),
         (0x0003, len(protos), start["protos"]), (0x0004, 1, start["fields"]),
         (0x0005, len(METHODS), start["methods"]),
         (0x0006, 1, start["classes"]), (0x1001, len(lists), lists[0]),
         (0x2002, len(strings), string_data[0]), (0x2000, 1, class_data)]
add(b"", 4)
items.append((0x1000, 1, data_start + len(data)))
map_list = add(struct.pack("<I", len(items)) +
               b"".join(struct.pack("<HHII", k, 0, n, o) for k, n, o in items))

tables = b"".join(struct.pack("<I", o) for o in string_data)
tables += b"".join(struct.pack("<I", string[t]) for t in types)
for p in protos:
    tables += struct.pack("<III", string[shorty(*p)], type_[p[0]],
                          taken.get(p, 0))
tables += struct.pack("<HHI", type_[ME], type_[FIELD[1]], string[FIELD[0]])
for name, returns, takes in METHODS:
    tables += struct.pack("<HHI", type_[ME], protos.index((returns, takes)),
                          string[name])
tables += struct.pack("<8I", type_[ME], PUBLIC | FINAL, type_[OBJECT], lists[0],
                      NO_INDEX, 0, class_data, 0)

body = struct.pack("<6I", HEADER + len(tables) + len(data), HEADER, 0x12345678,
                   0, 0, map_list)
for name, count, _ in sizes:
    body += struct.pack("<II", count, start[name])
body += struct.pack("<II", len(data), data_start) + tables + data
body = hashlib.sha1(body).digest() + body
dex = b"dex\n035\0" + struct.pack("<I", zlib.adler32(body)) + body

here = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(here, "listener.h"), "w") as f:
    f.write("/* SPDX-License-Identifier: GPL-3.0-only */\n"
            "/* Made by listener.py, which says what it is. */\n"
            "static const unsigned char listener_dex[] = {\n")
    for i in range(0, len(dex), 12):
        f.write("        " + " ".join("0x%02x," % b for b in dex[i:i + 12]) +
                "\n")
    f.write("};\n")
