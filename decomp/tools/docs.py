"""The documentation site: build it, check it, count what is left.

    python decomp/tools/docs.py --setup              # once: fetches Doxygen and its theme into build/docs-tools
    python decomp/tools/docs.py                      # builds build/docs/index.html and checks it, 35 seconds
    python decomp/tools/docs.py --open               # the same, then opens it in the browser
    python decomp/tools/docs.py --left               # what is described, file by file
    python decomp/tools/docs.py --check judge.h      # only these files, without building the site, 2 seconds
    python decomp/tools/docs.py --who judge.h        # their functions with address, status and callers in the original

The site has two parts. The first is the decompiled game, decomp/src. The second, in build/docs/port, is everything
else: port, the tests, and the Python tools. Name its files with their folder, such as
port/flow/main.cpp. Tests need a description of each thing, but not of parameters. Python needs a docstring for every
function and type.

The main guides also exist in Japanese, in build/docs/ja: docs/guide/*.ja.md and README.ja.md. They link to the English
description of the code. Who changes a number, a name in `code` or a link in English has to change it there too.

Doxygen reads copies of decomp/src, to which this adds every function's original address and match status. What a
header declares is described there. A .cpp file describes only what no header has: its own functions, variables, types
and macros. It is a fault when

  - a function, parameter, return value, field, variable, enum value, type or macro has no description
  - a described parameter does not exist, or Doxygen warns about anything else
  - a function named under @callers does not refer to it in the original (needs game471.exe and build/scan.json)
  - with --check: the code itself, or the line under an address note, is not the same as in Git
  - a Japanese page lacks a chapter, number, name in `code` or link to the code that the English one has
  - a link leads nowhere, a page needs the internet, or a page shows source code or a path of this computer

Files in UNFINISHED may still miss descriptions. The rules for writing are in docs/guide/style.md.
"""
import argparse
import ast
import collections
import concurrent.futures
import csv
import hashlib
import html
import html.parser
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.parse
import urllib.request
import webbrowser
import xml.etree.ElementTree as ET
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = pathlib.Path(os.environ.get("GC_SOURCES", ROOT / "decomp/src"))
OTHERS = pathlib.Path(os.environ.get("GC_OTHERS", ROOT))        # where the folders of REST are
GUIDE = pathlib.Path(os.environ.get("GC_GUIDE", ROOT / "docs/guide"))
SITE = pathlib.Path(os.environ.get("GC_DOCS", ROOT / "build/docs"))
WORK = SITE.parent / (SITE.name + "-work")
KIT = ROOT / "build/docs-tools"

REST = ["port", "port/flow", "decomp/tests", "decomp/tools"]
TESTS = "decomp/tests/"     # no need to describe parameters there
UNFINISHED = set()                     # files that may still miss descriptions, by their names here

DOXYGEN = KIT / "doxygen-1.18.0/doxygen.exe"
THEME = KIT / "doxygen-awesome-2.5.0/doxygen-awesome-css-2.5.0"
DOWNLOADS = [                          # address, SHA-256, folder
    ("https://github.com/doxygen/doxygen/releases/download/Release_1_18_0/doxygen-1.18.0.windows.x64.bin.zip",
     "e84f54cfd49ef06b0b16536056dbec0c496323de28abcce53a4269463de35eaf", DOXYGEN.parent),
    ("https://github.com/jothepro/doxygen-awesome-css/archive/refs/tags/v2.5.0.zip",
     "853d5939f724fd3b388b8a33f5459ba8a50a7972df3e721d7d66da05d82eea33", THEME.parent),
]
# The pages that exist in Japanese: the name of the file, and of its page on the site.
JAPANESE = {"main": "index", "setup": "guide_setup", "gamefiles": "guide_gamefiles", "controls": "guide_controls",
            "gameplay": "guide_gameplay", "game": "guide_game", "judging": "guide_judging"}
HEADINGS = {"setup": ("Setup", "セットアップ"), "controls": ("Controls", "操作方法")}      # chapters of README.md and README.ja.md
SCRIPTS = ["darkmode-toggle", "fragment-copy-button", "paragraph-link", "interactive-toc"]

NOTE = re.compile(r"\s*// (FUNCTION|FOLDED|EXTERN): GC471 0x([0-9a-f]{8})(?:\s+(\S+))?")


def setup():
    """Downloads what is missing of Doxygen and its theme. Ends the program when a file is not the expected one."""
    for address, expected, folder in DOWNLOADS:
        if folder.is_dir() and any(folder.iterdir()):
            print(f"{folder.name} is there")
            continue
        print(f"Fetching {address}")
        data = urllib.request.urlopen(address).read()
        if hashlib.sha256(data).hexdigest() != expected:
            raise SystemExit("The file is not the expected one. Nothing was unpacked")
        KIT.mkdir(parents=True, exist_ok=True)
        packed = KIT / "download.zip"
        packed.write_bytes(data)
        with zipfile.ZipFile(packed) as z:
            z.extractall(folder)
        packed.unlink()


# ---- the functions of the original

def types(params):
    """'const Note* note, int now' as ('const Note*', 'int'), to tell functions of one name apart."""
    out = []
    for p in re.split(r",(?![^<]*>)", params):
        p = re.sub(r"\s*=.*", "", p).strip()
        m = re.fullmatch(r"(.*[\s*&])\w+", p)
        if m and (m[1].strip() not in ("unsigned", "const", "struct", "class") or re.fullmatch(r"unsigned (?!int$|char$|short$|long$)\w+", p)):
            p = m[1]
        p = re.sub(r"\(([&*])\w+\)", r"(\1)", p)
        if p and p != "void":
            out.append(re.sub(r"\s+", "", p))
    return tuple(out)


def files():
    """The files of decomp/src, sorted."""
    return sorted([*SOURCE.glob("*.h"), *SOURCE.glob("*.cpp")])


def other_files():
    """The files of the second part, sorted."""
    return sorted(p for d in REST for p in (OTHERS / d).glob("*") if p.suffix in (".h", ".hpp", ".cpp", ".py"))


def key(path):
    """How a file is named here: decomp/src without its folder, the others with it."""
    return path.name if path.parent == SOURCE else path.relative_to(OTHERS).as_posix()


def place(name):
    """The path of a file named as in key()."""
    return SOURCE / name if (SOURCE / name).exists() else OTHERS / name


def defined():
    """{qualified name: [(address, types, file)]} of every function with a body in decomp/src."""
    found = collections.defaultdict(list)
    for file in sorted(SOURCE.glob("*.cpp")):
        lines = file.read_text(encoding="utf-8").split("\n")
        for i, line in enumerate(lines):
            m = NOTE.match(line)
            if not m or m[1] == "EXTERN":
                continue
            if m[3] and re.match(r"\?\?_[A-Z]", m[3]):       # written by the compiler
                continue
            text = " ".join(x for x in lines[i + 1:i + 8] if not x.lstrip().startswith(("//", "#")))
            head = re.match(r"[^;{]*?([\w:]*operator[^\s(]+|[\w:~]+)\s*\(((?:[^()]|\([^()]*\))*)\)", text)
            if head:
                found[head[1]].append((m[2], types(head[2]), file.name))
    return found


class Functions:
    """The functions of the original by address: name, size, status from functions.csv, body in decomp/src."""

    def __init__(self):
        """Reads functions.csv and all .cpp files of decomp/src."""
        with (ROOT / "decomp/functions.csv").open(encoding="utf-8") as f:
            self.rows = {r["address"]: r for r in csv.DictReader(f)}
        self.defined = defined()
        self.names = {a: name for name, all_ in self.defined.items() for a, _, _ in all_}

    def address(self, file, lines, at, name, params):
        """Where the function at line `at` of a file is in the original, or None."""
        k = at - 1
        while k >= 0 and lines[k].lstrip().startswith("//"):
            if m := NOTE.match(lines[k]):
                return m[2]
            k -= 1
        choices = self.defined.get(name, [])
        choices = [c for c in choices if c[2] == file] or choices
        fit = [c for c in choices if c[1] == types(params)] or (choices if len(choices) == 1 else [])
        return fit[0][0] if fit else None

    def name(self, address):
        """The name in our source, else the one in functions.csv, else the address itself."""
        return self.names.get(address) or (self.rows.get(address) or {}).get("name") or address

    def text(self, address):
        """The line that the site shows for an address: size, status, and the proof when it does not match."""
        row = self.rows.get(address)
        if not row:
            return f"`{address}`"
        out = f"<span class=\"address\">{address}</span>, {row['size']} bytes, <span class=\"status {row['status']}\">{row['status']}</span>"
        if row["status"] not in ("matched", "library", "unknown") and row["proof"]:
            out += ": " + re.sub(r"([\\@<>#*_`%\"])", r"\\\1", row["proof"])
        return out


# ---- running Doxygen

def doxygen(folder, inputs, extra):
    """Runs Doxygen on some files in a folder of its own. `extra` are more lines of settings.
    Returns the warnings. Ends the program when Doxygen fails."""
    folder.mkdir(parents=True, exist_ok=True)
    settings = [(GUIDE / "Doxyfile").read_text(encoding="utf-8"), f'OUTPUT_DIRECTORY = "{folder.as_posix()}"',
                "INPUT = " + " ".join(f'"{pathlib.Path(p).as_posix()}"' for p in inputs),
                f'WARN_LOGFILE = "{(folder / "warnings.txt").as_posix()}"', *extra]
    (folder / "Doxyfile").write_text("\n".join(settings), encoding="utf-8")
    done = subprocess.run([str(DOXYGEN), "Doxyfile"], cwd=folder, capture_output=True, text=True, errors="replace")
    if done.returncode:
        raise SystemExit(f"Doxygen failed: {done.stderr or done.stdout}")
    return (folder / "warnings.txt").read_text(encoding="utf-8", errors="replace").splitlines()


def members(folder):
    """Every type and member in Doxygen's XML: (type element, member element or None, its file, line)."""
    for file in sorted((folder / "xml").glob("*.xml")):
        if not file.name.startswith(("class", "struct", "union", "namespace")) and not re.search(r"_8(h|hpp|cpp)\.xml$", file.name):
            continue
        for compound in ET.parse(file).getroot().iter("compounddef"):
            place = compound.find("location")
            if compound.get("kind") in ("class", "struct", "union"):
                yield compound, None, pathlib.Path(place.get("file")).name, int(place.get("line") or 0)
            for m in compound.iter("memberdef"):
                place = m.find("location")
                yield compound, m, pathlib.Path(place.get("file")).name, int(place.get("line") or 0)


class Entry:
    """Something that needs a description."""

    def __init__(self, file, line, kind, name, compound, member, params=""):
        """`compound` is the XML of the type or file it stands in, `member` its own, None for a type.
        `address` comes later."""
        self.file, self.line, self.kind, self.name = file, line, kind, name
        self.compound, self.member, self.params = compound, member, params
        self.element = compound if member is None else member
        self.address = None


class PythonEntry:
    """A Python function or type. Its docstring describes it."""

    def __init__(self, file, node, name):
        """`node` is the function or type in the parsed file, `name` its name with those around it."""
        self.file, self.line, self.name, self.address = file, node.lineno, name, None
        self.kind = "type" if isinstance(node, ast.ClassDef) else "function"
        self.text = ast.get_docstring(node) or ""


def python(name, text):
    """[PythonEntry] of a file, functions inside functions too."""
    out = []

    def walk(node, inside):
        """Collects everything inside of `node`. `inside` is the name in front, with its dot."""
        for child in ast.iter_child_nodes(node):
            if isinstance(child, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)):
                out.append(PythonEntry(name, child, inside + child.name))
                walk(child, inside + child.name + ".")
            else:
                walk(child, inside)
    walk(ast.parse(text), "")
    return out


def bare_python(text):
    """The program without docstrings and comments."""
    tree = ast.parse(text)
    for node in ast.walk(tree):
        if isinstance(node, (ast.Module, ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)) and ast.get_docstring(node) is not None:
            node.body = node.body[1:] or [ast.Pass()]
    return ast.dump(tree)


def read(paths, folder, functions):
    """{file name: [Entry]}. Every file is read alone, so that types of one name in two files are both seen."""
    def one(path):
        """The name of one file and its entries."""
        name = key(path)
        if path.suffix == ".py":
            return name, python(name, path.read_text(encoding="utf-8"))
        work = folder / re.sub(r"[./]", "_", name)
        doxygen(work, [path], ["GENERATE_HTML = NO", "WARNINGS = NO"])
        lines, out, seen = path.read_text(encoding="utf-8").split("\n"), [], set()
        for compound, m, where, line in members(work):
            if where != path.name:         # taken in with #include
                continue
            ident = compound.get("id") if m is None else m.get("id")
            if ident in seen:
                continue
            seen.add(ident)
            if m is None:
                out.append(Entry(name, line, "type", compound.findtext("compoundname"), compound, None))
                continue
            kind = {"function": "function", "define": "macro", "variable": "variable" if compound.get("kind") in ("file", "namespace") else "field"}.get(m.get("kind"), "type")
            params = (m.findtext("argsstring") or "").strip()
            e = Entry(name, line, kind, qualified(compound, m), compound, m, params[1:params.rindex(")")] if ")" in params else "")
            if kind == "function" and path.parent == SOURCE:
                e.address = functions.address(path.name, lines, line - 1, e.name, e.params)
            out.append(e)
        return name, out
    # What a header declares is described there, not where it is defined. So all headers are needed to judge a .cpp file.
    headers = [*SOURCE.glob("*.h"), *(p for p in other_files() if p.suffix in (".h", ".hpp"))]
    paths = list(paths)
    more = [h for h in headers if h not in paths] if any(p.suffix == ".cpp" for p in paths) else []
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        found = dict(pool.map(one, [*paths, *more]))

    def shared(e):
        """Whether something could be declared in one file and defined in another: not inside a class or private to a file."""
        name = e.compound.findtext("compoundname")
        return (e.compound.get("kind") in ("file", "namespace") and e.kind in ("function", "variable")
                and e.member.get("static") != "yes" and "@" not in name and "anonymous_namespace" not in name)

    def signature(e):
        """What makes a declaration and a definition the same thing."""
        # song.hpp takes the game's headers into the namespace `original`. A type can be written with or without its namespace.
        plain = tuple(re.sub(r"\b(?:struct|class)(?=[A-Z])|\b\w+::", "", x) for x in types(e.params))
        return e.name.removeprefix("original::"), plain if e.kind == "function" else None
    game = {key(p) for p in files()}
    declared = {of_game: {signature(e) for h in headers for e in found.get(key(h), []) if shared(e) and (key(h) in game or not of_game)}
                for of_game in (True, False)}
    for name, entries in found.items():
        if name.endswith(".cpp"):
            entries[:] = [e for e in entries if not (shared(e) and signature(e) in declared[name in game])]
    found = {key(p): found[key(p)] for p in paths}
    return found


def said(element):
    """The description, without what this program added."""
    text = ""
    for part in ("briefdescription", "detaileddescription"):
        part = element.find(part)
        for sect in list(part.iter("simplesect")):
            if (sect.findtext("title") or "").strip() == "Original":
                sect.clear()
        text += "".join(part.itertext())
    return text.strip()


def qualified(compound, m):
    """The name of a member with its type or namespace in front."""
    name = m.findtext("name") or ""
    if not name or name.startswith("@"):
        name = "(enum without a name)"
    return f"{compound.findtext('compoundname')}::{name}" if compound.get("kind") != "file" else name


def copies(functions, found):
    """Copies of the source with address and status in front of each function. No line moves."""
    folder = WORK / "source"
    folder.mkdir(parents=True, exist_ok=True)
    for path in files():
        lines = path.read_text(encoding="utf-8").split("\n")
        for e in found[path.name]:
            if e.address and e.line:
                text = lines[e.line - 1]
                indent = re.match(r"\s*", text)[0]
                lines[e.line - 1] = f"{indent}/** @original {functions.text(e.address)} */ {text.lstrip()}"
        if path.name in UNFINISHED:        # the short notes of a file that nobody has described yet
            for i, text in enumerate(lines):
                if m := re.match(r"((?:struct|class) \w+[^;]*\{)\s+// (.+)$", text):
                    lines[i] = f"/** {plain_text(m[2])} */ {m[1]}"
                elif path.suffix == ".h" and (m := re.match(r"(\s+[\w:<].*;)\s+// (.+)$", text)):
                    lines[i] = f"{m[1]} ///< {plain_text(m[2])}"
        (folder / path.name).write_text("\n".join(lines), encoding="utf-8", newline="\n")
    return folder


def plain_text(text):
    """A text in which Doxygen finds no commands."""
    return re.sub(r"([\\@<>#*_`%])", r"\\\1", text).replace("*/", "")


def pages(functions, found, counts, places):
    """The pages that are made from tables and from the README. `places` says where the site describes an address."""
    folder = WORK / "pages"
    folder.mkdir(parents=True, exist_ok=True)
    inside = {a: file for all_ in functions.defined.values() for a, _, file in all_}
    all_ = {e.address for es in found.values() for e in es if e.address} | set(inside)
    rows = []
    for address in sorted(all_):
        row = functions.rows.get(address)
        if not row:
            continue
        names = html.escape(functions.name(address))
        if address in places:
            names = f'<a href="{places[address]}">{names}</a>'
        rows.append(f'<tr><td class="address">{address}</td><td>{names}</td><td>{inside.get(address, "")}</td><td>{row["size"]}</td>'
                    f'<td><span class="status {row["status"]}">{row["status"]}</span></td></tr>')
    kinds = collections.Counter(functions.rows[a]["status"] for a in all_ if a in functions.rows)
    (folder / "addresses.md").write_text(
        "# Original addresses {#addresses}\n\n"
        f"The {len(rows):,} functions that `decomp/src` contains or calls by name: "
        + ", ".join(f"{n:,} {k}" for k, n in kinds.most_common())
        + ". A name without a link is a copy of another function or made by the compiler. The other functions of the program, such as the engine and the test menu, "
        "are only in `decomp/functions.csv`.\n\n" + STATUSES + "\n@htmlonly\n"
        '<p><input id="filter" type="search" placeholder="Address, name, file or status" aria-label="Filter" autocomplete="off"> <span id="shown"></span></p>\n'
        '<table class="doxtable" id="functions"><tbody><tr class="top"><th>Address</th><th>Function</th><th>Body in</th><th>Bytes</th><th>Status</th></tr>\n'
        + "\n".join(rows) + "\n</tbody></table>\n<script>\n" + FILTER + "</script>\n@endhtmlonly\n", encoding="utf-8")

    for name in HEADINGS:
        (folder / f"{name}.md").write_text(from_readme(name), encoding="utf-8")
    (folder / "coverage.md").write_text(coverage(counts, "A .cpp file counts only what no header declares."), encoding="utf-8")
    return folder


def from_readme(name, japanese=False):
    """A page made from one chapter of README.md or README.ja.md, such as "setup", so that both always say the same."""
    heading = HEADINGS[name][japanese]
    text = (ROOT / ("README.ja.md" if japanese else "README.md")).read_text(encoding="utf-8")
    text = re.search(rf"^## {heading}\n(.*?)(?=^## )", text, re.M | re.S)[1]
    text = re.sub(r"^###", "##", text, flags=re.M)
    text = re.sub(r"!\[([^\]]*)\]\(docs/images/([^)]*)\)", rf'<img src="{"../" * japanese}\2" alt="\1">', text)
    pages = {names[japanese].lower(): f"guide_{page}" for page, names in HEADINGS.items()}
    text = re.sub(r"\[([^\]]+)\]\(#(\w+)\)", lambda m: f'@ref {pages.get(m[2], m[2])} "{m[1]}"', text)
    text = re.sub(r"\[([^\]]+)\]\(docs/guide/(\w+)(?:\.ja)?\.md\)", r'@ref guide_\2 "\1"', text)
    text = re.sub(r"\[([^\]]+)\]\((?!https?:)[^)]*\)", r"\1", text)     # links to files of the project lead nowhere on the site
    return f"# {heading} {{#guide_{name}}}\n\n[TOC]\n" + text


STATUSES = """
| Status | Meaning |
|---|---|
| `matched` | Compiles to the same instructions as the original, apart from addresses |
| `equivalent` | Not the same instructions, but compared with the original in an emulator |
| `stubbed` | Replaced on purpose, with a reason: hardware, network, or part of Windows |
| `drafted` | Written, not proven |
| `library` | Belongs to the engine, middleware or the C++ runtime |
| `unknown` | Not analyzed |
"""

FILTER = """
const box = document.getElementById("filter"), rows = [...document.querySelectorAll("#functions tr:not(.top)")];
const texts = rows.map(r => r.textContent.toLowerCase());
function show() {
    const words = box.value.toLowerCase().trim().split(/\\s+/).map(w => w.replace(/^0x(?=[0-9a-f]+$)/, ""));
    let n = 0;
    rows.forEach((r, i) => { const fits = words.every(w => texts[i].includes(w)); r.hidden = !fits; n += fits; });
    document.getElementById("shown").textContent = n + " functions";
}
box.addEventListener("input", show);
show();
"""

KINDS = ("function", "field", "variable", "enum value", "type", "macro")


def coverage(counts, note):
    """The page that counts what is described, file by file."""
    total, lines = collections.Counter(), []
    for file in sorted(counts, key=lambda f: (f.endswith(".cpp") and "/" not in f, f)):
        c = counts[file]
        total.update(c)
        lines.append(f"| {file} | {'' if file in UNFINISHED else 'complete'} | " + " | ".join(share(c, k) for k in KINDS) + " |")
    return ("# Documentation progress {#coverage}\n\nCounted by `docs.py`. A file is complete when everything in it is described and "
            f"checked. {note}\n\n| File | | " + " | ".join(k.capitalize() + "s" for k in KINDS)
            + " |\n|---|---|" + "--:|" * len(KINDS) + f"\n| **All {len(counts)}** | {sum(f not in UNFINISHED for f in counts)} complete | "
            + " | ".join(f"**{share(total, k)}**" for k in KINDS) + " |\n" + "\n".join(lines) + "\n")


def share(c, kind):
    """The described ones of a kind, such as "3 of 4". Empty when there are none of it."""
    n = c[kind, True] + c[kind, False]
    return f"{c[kind, True]} of {n}" if n else ""


def count(found, finished):
    """{file: {(kind, described): number}} and what is missing in finished files."""
    counts, missing = collections.defaultdict(collections.Counter), []
    for file, entries in found.items():
        for e in entries:
            text, place = e.text if file.endswith(".py") else said(e.element), f"{file}:{e.line}: {e.name}"
            counts[file][e.kind, bool(text) and finished(file)] += 1
            if finished(file):
                if not text:
                    missing.append(f"{place} is not described")
                elif file.endswith(".py"):
                    pass
                elif file.startswith(TESTS):
                    missing += [f for f in parameters(e.member, place) if ": there is no parameter " in f] if e.kind in ("function", "macro") else []
                elif e.kind in ("function", "macro"):
                    missing += parameters(e.member, place)
            for value in e.element.iter("enumvalue") if e.kind == "type" and not file.endswith(".py") and e.member is not None else ():
                good = bool(said(value))
                counts[file]["enum value", good and finished(file)] += 1
                if not good and finished(file):
                    missing.append(f"{file}:{e.line}: {value.findtext('name')} is not described")
    return counts, missing


def parameters(m, place):
    """Parameters and return value. A single line is enough for a function without parameters, for one that a screen's
    script calls (its only parameter is the script), and for a macro."""
    out = []
    real = [p.findtext("declname") or p.findtext("defname") for p in m.findall("param")]
    real = [p for p in real if p]
    told = {}
    for item in m.find("detaileddescription").iter("parameteritem"):
        for n in item.iter("parametername"):
            told["".join(n.itertext())] = "".join(item.find("parameterdescription").itertext()).strip()
    kinds = ["".join(p.find("type").itertext()).replace(" ", "") for p in m.findall("param") if p.find("type") is not None]
    short = m.get("kind") == "define" or kinds == ["CSeq_Base*"]
    out += [f"{place}: parameter {p} is not described" for p in real if not told.get(p) and not short]
    out += [f"{place}: there is no parameter {p}" for p in told if p not in real]
    kind = "".join(m.find("type").itertext()).strip() if m.find("type") is not None else ""
    returns = any(s.get("kind") == "return" for s in m.find("detaileddescription").iter("simplesect"))
    nothing = not re.sub(r"\b(virtual|static|inline|constexpr|consteval|explicit|friend|__cdecl|__stdcall|_stdcall|void)\b", "", kind).strip()
    if m.get("kind") == "function" and not nothing and real and not returns and not short:
        out.append(f"{place}: the return value is not described")
    if returns and kind and nothing:
        out.append(f"{place}: returns nothing, but a return value is described")
    return out


# ---- the pages in Japanese

def japanese(known, text):
    """A Japanese page as Doxygen needs it. Doxygen takes a name or ** that touches a Japanese letter for a part of a word.
    So this writes the links to the code and the bold text out. `known` are all names that the site describes."""
    def link(m):
        """A name as a link, when it is one of ours. Everything else that the pattern finds stays."""
        name = m[2] and m[2].removeprefix("#").removesuffix("()")
        return f'@ref {name} "{m[2].removeprefix("#")}"' if name in known else m[0]
    out = []
    for i, part in enumerate(re.split(r"(^```.*?^```$)", text, flags=re.M | re.S)):
        if i % 2 == 0:
            part = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", part)
            part = re.sub(r"(?<!\*)\*([^\s*][^*\n]*)\*", r"<i>\1</i>", part)
            part = re.sub(r"(^#.*$|`[^`\n]*`|\[[^\]]*\]\([^)]*\)|<[^>]*>|@\w+ \w+(?: \"[^\"\n]*\")?)|((?<!\w)#?[A-Z]\w*(?:::\w+)*(?:\(\))?)",
                          link, part, flags=re.M | re.A)
        out.append(part)
    return "".join(out)


def build_japanese():
    """The Japanese pages, which link to the first part of the site. It must be finished. Returns Doxygen's warnings."""
    folder = WORK / "pages-ja"
    folder.mkdir()
    # What the first part has. The pages that exist in Japanese are left out, or the search would find both.
    tags = re.sub(r'  <compound kind="page">.*?</compound>\n', lambda m: "" if any(f"<filename>{p}.html<" in m[0] or f"<filename>{p}<" in m[0] for p in JAPANESE.values()) else m[0],
                  (WORK / "site.tag").read_text(encoding="utf-8"), flags=re.S)
    (WORK / "ja.tag").write_text(tags, encoding="utf-8")
    names = set()
    for compound in ET.fromstring(tags).iter("compound"):
        inside = "" if compound.get("kind") == "file" else compound.findtext("name") + "::"
        names |= {inside[:-2]} | {inside + m.findtext("name") for m in compound.iter("member")}
    for name in JAPANESE:
        text = from_readme(name, True) if name in HEADINGS else (GUIDE / f"{name}.ja.md").read_text(encoding="utf-8")
        (folder / f"ja_{name}.md").write_text(japanese(names, text), encoding="utf-8")
    texts = [folder / f"ja_{name}.md" for name in JAPANESE]
    return site(WORK / "ja", texts[0], texts[1:], None, [
        "OUTPUT_LANGUAGE = Japanese", 'PROJECT_BRIEF = "デコンパイルしたソースコード"', "GENERATE_XML = NO", "EXTERNAL_PAGES = NO", "SHOW_FILES = NO",
        f'TAGFILES = "{(WORK / "ja.tag").as_posix()}=.."', f'LAYOUT_FILE = "{(WORK / "layout.ja.xml").as_posix()}"'])


def facts(text):
    """[(heading, what a translation must have too)] of every chapter: numbers, names in `code` and pages it refers to."""
    text = re.sub(r"^```\{\.unparsed\}.*?^```$", "", text, flags=re.M | re.S)
    out = []
    for part in re.split(r"^(?=##+ )", text, flags=re.M):
        found = collections.Counter(re.findall(r"`([^`\n]+)`", part)) + collections.Counter(a or b for a, b in re.findall(r"@(?:ref|subpage) (\w+)|\]\((?:\.\./)?([\w/]+)\.html\)", part))
        found += collections.Counter(re.findall(r"(?<![\w.])\d+(?:[.,]\d+)*", part))
        out.append((part.split("\n")[0].strip("# "), found))
    return out


def translated():
    """What the Japanese pages lack that the English ones have."""
    pairs = [("README.ja.md", (ROOT / "README.md").read_text(encoding="utf-8"), (ROOT / "README.ja.md").read_text(encoding="utf-8"))]
    pairs += [(f"{n}.ja.md", *((GUIDE / f"{n}{x}.md").read_text(encoding="utf-8") for x in ("", ".ja"))) for n in JAPANESE if n not in HEADINGS]
    out = []
    for name, english, other in pairs:
        ours, theirs = facts(english), facts(other)
        if len(ours) != len(theirs):
            out.append(f"{name}: has {len(theirs)} chapters, the English page has {len(ours)}")
            continue
        for (heading, a), (_, b) in zip(ours, theirs):
            out += [f"{name}: \"{heading}\" lacks {x}, which the English page has" for x in a - b]
    for page in JAPANESE.values():       # the links that Doxygen made of names
        both = [dict(re.findall(r'<a class="el(?:Ref)?" href="(?:\.\./)?((?:class|struct|\w+_8)[^"]*)"[^>]*>([^<]*)</a>',
                                (SITE / f / f"{page}.html").read_text(encoding="utf-8"))) for f in ("", "ja")]
        # Doxygen also links words such as "Note" and "Avatar", because types have these names.
        out += [f"{page}.html in Japanese lacks the link to {name}" for x, name in both[0].items() if x not in both[1] and not re.fullmatch("[A-Z][a-z]+", name)]
    return out


def languages():
    """Puts the choice of language on every page. It leads to the same page, or to the first one where there is no other."""
    def one(path):
        """Changes one page."""
        name, here = path.relative_to(SITE).as_posix(), path.parent.name == "ja"
        if here:
            english, other = "../" + path.name, path.name
        else:
            english = path.name
            other = "../" * name.count("/") + "ja/" + (name if name.removesuffix(".html") in JAPANESE.values() else "index.html")
        now = ' aria-current="true"'
        text = path.read_text(encoding="utf-8")
        path.write_text(text.replace("<!--languages-->", f'<div id="languages"><a href="{english}" lang="en"{"" if here else now}>English</a>'
                                     f'<a href="{other}" lang="ja"{now if here else ""}>日本語</a></div>'), encoding="utf-8", newline="\n")
    with concurrent.futures.ThreadPoolExecutor(16) as pool:
        list(pool.map(one, [p for p in SITE.rglob("*.html") if p.name not in ("doxygen_crawl.html",)]))


# ---- making the site

TOP = "</div>\n<!--END TITLEAREA-->"      # the end of the block with the title, in Doxygen's page header


def header():
    """Doxygen's own page header with the scripts of the theme."""
    subprocess.run([str(DOXYGEN), "-w", "html", "header.html", "footer.html", "unused.css"], cwd=WORK, check=True, capture_output=True)
    names = {"darkmode-toggle": "DarkModeToggle", "fragment-copy-button": "FragmentCopyButton", "paragraph-link": "ParagraphLink",
             "interactive-toc": "InteractiveToc"}
    scripts = "".join(f'<script type="text/javascript" src="$relpath^doxygen-awesome-{s}.js"></script>\n'
                      f'<script type="text/javascript">DoxygenAwesome{names[s]}.init()</script>\n' for s in SCRIPTS)
    text = (WORK / "header.html").read_text(encoding="utf-8").replace("</head>", scripts + "</head>")
    assert text.count(TOP) == 1, "Doxygen's page header is not as expected"
    text = text.replace(TOP, "<!--languages-->" + TOP)
    (WORK / "header.html").write_text(text, encoding="utf-8")
    subprocess.run([str(DOXYGEN), "-l", "layout.xml"], cwd=WORK, check=True, capture_output=True)
    text = (WORK / "layout.xml").read_text(encoding="utf-8")
    text = re.sub(r'(<tab type="pages" [^>]*title=)""', r'\1"Guides"', text)
    # The lists of all members from A to Z repeat the search, and Doxygen's links between them are broken.
    for kind in ("classmembers", "globals", "namespacemembers"):
        text = re.sub(rf'(<tab type="{kind}" visible=)"yes"', r'\1"no"', text)
    (WORK / "layout.xml").write_text(text, encoding="utf-8")
    english = [("annotated.html", "クラス（英語）"), ("files.html", "ファイル（英語）"), ("addresses.html", "元のアドレス（英語）"), ("port/index.html", "移植、テスト、ツール（英語）")]
    tabs = "".join(f'<tab type="user" url="../{page}" title="{title}"/>' for page, title in english)
    (WORK / "layout.ja.xml").write_text(re.sub(r"<navindex>.*?</navindex>", f'<navindex><tab type="mainpage" visible="yes" title=""/>'
                                               f'<tab type="pages" visible="yes" title="" intro=""/>{tabs}</navindex>', text, flags=re.S), encoding="utf-8")


def search(functions, places, folder):
    """Doxygen's search finds names only. This adds the addresses, as 005d0e00, 5d0e00, 0x005d0e00 and 0x5d0e00."""
    data = folder / "search/searchdata.js"
    text = data.read_text(encoding="utf-8")
    add = collections.defaultdict(list)
    for address, place in sorted(places.items()):
        for key in (address, address.lstrip("0"), "0x" + address, "0x" + address.lstrip("0")):
            add[key[0]].append([f"{key}_{len(add[key[0]])}", [f"{key} {functions.name(address)}", [f"../{place}", 1, ""]]])
    m = re.search(r"indexSectionsWithContent\s*=\s*\{\s*0: \"([^\"]*)\"", text)
    letters = m[1]
    for letter in sorted(add):
        entries = [json.dumps(e) for e in add[letter]]
        if letter in letters:
            file = folder / f"search/all_{letters.index(letter):x}.js"
            old = file.read_text(encoding="utf-8").rstrip()
            assert old.endswith("];"), file
            file.write_text(old[:-2].rstrip() + ",\n" + ",\n".join(entries) + "\n];\n", encoding="utf-8")
        else:
            (folder / f"search/all_{len(letters):x}.js").write_text("var searchData=\n[\n" + ",\n".join(entries) + "\n];\n", encoding="utf-8")
            letters += letter
    data.write_text(text[:m.start(1)] + letters + text[m.end(1):], encoding="utf-8")


def remove(folder):
    """Deletes a folder of ours. Windows can hold a file for a moment after its last use, so this tries for 5 seconds."""
    for _ in range(50):
        shutil.rmtree(folder, ignore_errors=True)
        if not folder.exists():
            return
        time.sleep(0.1)
    raise SystemExit(f"{folder} cannot be deleted. Does another program use it, or does another docs.py run?")


def build():
    """Builds all parts of the site and puts them in the place of the old one.
    Returns the functions, the entries of decomp/src, {address: its place on the site}, the counts of both parts,
    what is not described, and Doxygen's warnings."""
    if not DOXYGEN.exists() or not THEME.exists():
        raise SystemExit("Doxygen is missing. Run: python decomp/tools/docs.py --setup")
    if SITE.exists() and any(SITE.iterdir()) and not (SITE / "doxygen.css").exists():
        raise SystemExit(f"{SITE} is not a site made by this program. Nothing was deleted")
    remove(WORK)
    WORK.mkdir(parents=True)
    functions = Functions()
    header()
    beside = concurrent.futures.ThreadPoolExecutor(1)
    rest = beside.submit(build_rest, functions)
    found = read(files(), WORK / "single", functions)
    counts, missing = count(found, lambda f: f not in UNFINISHED)
    source = copies(functions, found)
    made = pages(functions, found, counts, {})
    warnings = site(WORK / "site", "main.md", [made / "setup.md", GUIDE / "gamefiles.md", made / "controls.md", GUIDE / "gameplay.md", GUIDE / "game.md", GUIDE / "judging.md", GUIDE / "quirks.md", made / "addresses.md",
                                                    GUIDE / "working.md", GUIDE / "style.md", made / "coverage.md"], source,
                    [f'HTML_EXTRA_FILES += "{p.as_posix()}"' for p in sorted((ROOT / "docs/images").iterdir())]
                    + [f'GENERATE_TAGFILE = "{(WORK / "site.tag").as_posix()}"'])
    warnings += build_japanese()
    # Now that Doxygen has chosen the pages, link the addresses to them.
    at = {(e.file, e.line): e.address for es in found.values() for e in es if e.address}
    places = {}
    for _, m, file, line in members(WORK / "site"):
        if m is not None and (file, line) in at:
            page, anchor = m.get("id").rsplit("_1", 1)
            places.setdefault(at[file, line], f"{page}.html#{anchor}")
    table = (pages(functions, found, counts, places) / "addresses.md").read_text(encoding="utf-8")
    page = WORK / "site/html/addresses.html"
    text = page.read_text(encoding="utf-8")
    old = text.index('<table class="doxtable" id="functions">')
    text = text[:old] + table[table.index('<table class="doxtable" id="functions">'):table.index("</table>") ] + text[text.index("</table>", old):]
    page.write_text(text, encoding="utf-8")
    search(functions, places, WORK / "site/html")
    others, there = rest.result()
    more, lacking = count(others, lambda f: f not in UNFINISHED)
    counts.update(more)
    remove(SITE)
    (WORK / "site/html").replace(SITE)
    (WORK / "port/html").replace(SITE / "port")
    (WORK / "ja/html").replace(SITE / "ja")
    languages()
    return functions, found, places, counts, missing + lacking + translated(), warnings + there


def build_rest(functions):
    """The second part of the site: everything but the decompiled source."""
    found = read(other_files(), WORK / "single-rest", functions)
    source, made = WORK / "rest", WORK / "pages-rest"
    for path in other_files():
        text = path.read_text(encoding="utf-8")
        # Some files take the decompiled source into a namespace. It has its own part.
        text = re.sub(r'^#include "[./]*decomp/src/[^"]*"', "", text, flags=re.M)
        (source / key(path)).parent.mkdir(parents=True, exist_ok=True)
        (source / key(path)).write_text(text, encoding="utf-8", newline="\n")
    counts, _ = count(found, lambda f: f not in UNFINISHED)
    made.mkdir()
    (made / "coverage.md").write_text(coverage(counts, "Python is counted by docstrings. In tests, parameters need no description."), encoding="utf-8")
    return found, site(WORK / "port", "port.md", [made / "coverage.md"], source, [
        'PROJECT_BRIEF = "Port, tests and tools"', "PYTHON_DOCSTRING = NO", "RECURSIVE = YES", "FILE_PATTERNS = *.h *.hpp *.cpp *.py *.md",
        "FULL_PATH_NAMES = YES", "GENERATE_XML = NO"])


def site(folder, first, texts, source, extra):
    """One part of the site. `source` is the folder with the code, None for a part without. Returns Doxygen's warnings."""
    css = ["doxygen-awesome.css", "doxygen-awesome-sidebar-only.css", "doxygen-awesome-sidebar-only-darkmode-toggle.css"]
    warnings = doxygen(folder, [GUIDE / first, *texts, *([source] if source else [])], [
        f'USE_MDFILE_AS_MAINPAGE = "{(GUIDE / first).as_posix()}"',
        "STRIP_FROM_PATH = " + " ".join(sorted({f'"{p.as_posix()}"' for p in [source, GUIDE, *(p.parent for p in texts)] if p})),
        f'HTML_HEADER = "{(WORK / "header.html").as_posix()}"', f'LAYOUT_FILE = "{(WORK / "layout.xml").as_posix()}"',
        "HTML_EXTRA_STYLESHEET = " + " ".join(f'"{(THEME / c).as_posix()}"' for c in css) + f' "{(GUIDE / "site.css").as_posix()}"',
        "HTML_EXTRA_FILES = " + " ".join(f'"{(THEME / f"doxygen-awesome-{s}.js").as_posix()}"' for s in SCRIPTS), *extra])
    for file in (folder / "html").iterdir():         # written although they are not shown, see header()
        if re.fullmatch(r"((functions|globals|namespacemembers)(_(?!8).*)?|doxygen_crawl)\.(html|js)", file.name):
            file.unlink()
    page = folder / "html/index.html"
    page.write_text(re.sub(r'<a href="doxygen_crawl.html"\s*(/>|></a>)', "", page.read_text(encoding="utf-8")), encoding="utf-8")
    return warnings


# ---- checking it

class Page(html.parser.HTMLParser):
    """Reads one page of the site: `links` it leads to, `loads` it needs itself, `names` a link can point at."""

    def __init__(self, text):
        """Reads the whole page at once."""
        super().__init__()
        self.links, self.loads, self.names = [], [], set()
        self.feed(text)

    def handle_starttag(self, tag, attrs):
        """Called for each tag with its attributes."""
        a = dict(attrs)
        self.names |= {a[k] for k in ("id", "name") if a.get(k)}
        if tag in ("a", "area") and a.get("href"):
            self.links.append(a["href"])
        for k in ("src", "href"):
            if a.get(k) and tag in ("script", "img", "link", "iframe", "source"):
                self.loads.append(a[k])


def links():
    """Every link, picture, script and search result of the site must exist on disk."""
    out = []
    files = {p.relative_to(SITE).as_posix() for p in SITE.rglob("*") if p.is_file()}
    # A virus scanner looks at every new file when it is opened. Side by side the waiting is short.
    wanted = [f for f in files if f.endswith((".html", ".js", ".css"))]
    with concurrent.futures.ThreadPoolExecutor(16) as pool:
        read = dict(zip(wanted, pool.map(lambda f: (SITE / f).read_text(encoding="utf-8", errors="replace"), wanted)))
    texts = {f: t for f, t in read.items() if f.endswith(".html")}
    parsed = {name: Page(t) for name, t in texts.items()}

    def follow(name, link, needed):
        """Notes a link that leads nowhere.
        `needed` is for files that the page loads: they must not be in the internet."""
        parts = urllib.parse.urlsplit(link)
        if parts.scheme in ("javascript", "data", "mailto"):
            return
        if parts.scheme or parts.netloc:
            if needed:
                out.append(f"{name}: needs {link} from the internet")
            return
        path = urllib.parse.unquote(parts.path)
        goal = os.path.normpath(os.path.join(os.path.dirname(name), path)).replace("\\", "/") if path else name
        if goal not in files:
            out.append(f"{name}: broken link to {link}")
        elif parts.fragment and goal in parsed and urllib.parse.unquote(parts.fragment) not in parsed[goal].names:
            out.append(f"{name}: broken link to {link}, no such place on the page")
    for name, page in parsed.items():
        for link in page.links:
            follow(name, link, False)
        for link in page.loads:
            follow(name, link, True)
    for name, text in read.items():
        if "/search/" in "/" + name and name.endswith(".js"):
            for link in re.findall(r"['\"](\.\./[^'\"]+\.html[^'\"]*)['\"]", text):
                follow(name, html.unescape(link), False)
        elif name.endswith(".js") and "doxygen-awesome" not in name:       # the tree on the left
            for link in re.findall(r"['\"]([\w~-]+\.html(?:#[\w~-]*)?)['\"]", text):
                follow(name, link, False)
        elif name.endswith(".css"):
            for link in re.findall(r"url\(['\"]?(https?:[^)'\"]+)|@import\s+['\"](https?:[^'\"]+)", text):
                out.append(f"{name}: needs {''.join(link)} from the internet")
    out += [f"{n}: a page with source code" for n in files if re.search(r"_source\.html$", n)]
    private = [str(ROOT), ROOT.as_posix(), str(pathlib.Path.home()), pathlib.Path.home().as_posix()]
    out += [f"{n}: contains a path of this computer" for n, t in texts.items() if any(p.lower() in t.lower() for p in private)]
    return sorted(set(out)), len(texts), sum(len(p.links) for p in parsed.values())


def references():
    """{address: [who calls it or takes its address]}, plus functions in virtual tables. From the original program."""
    kept = KIT / "references.json"
    scan = ROOT / "build/scan.json"
    if not kept.exists() or kept.stat().st_mtime < scan.stat().st_mtime:
        sys.path.insert(0, str(ROOT / "decomp/tools"))
        from capstone import CS_ARCH_X86, CS_MODE_32, Cs
        from image import Image, in_text, readable
        image, md = Image(), Cs(CS_ARCH_X86, CS_MODE_32)
        md.skipdata = True
        spans = {f[0]: f[1] for f in json.loads(scan.read_text())["functions"]}
        by, virtual = collections.defaultdict(set), collections.defaultdict(set)
        for a, end in spans.items():
            for i in md.disasm(image.bytes(a, min(end - a, 60000)), a):
                for x in re.findall(r"0x[0-9a-f]{6}\b", i.op_str):
                    if int(x, 16) in spans and int(x, 16) != a:
                        by[int(x, 16)].add(a)
        for table, (name, _) in image.vtables().items():
            while in_text(goal := image.u32(table)):
                virtual[goal].add(readable(name))
                table += 4
        kept.parent.mkdir(parents=True, exist_ok=True)
        kept.write_text(json.dumps({"by": {f"{k:08x}": sorted(f"{a:08x}" for a in v) for k, v in by.items()},
                                    "virtual": {f"{k:08x}": sorted(v) for k, v in virtual.items()}}))
    data = json.loads(kept.read_text())
    return data["by"], data["virtual"]


def callers(functions, entries):
    """Whoever is named under @callers must refer to the function in the original. Virtual calls cannot be seen there."""
    claims, out = [], []
    decompiled = {p.name for p in files()}
    for e in entries:
        if e.kind != "function" or e.file not in decompiled:
            continue
        owner = e.compound.findtext("compoundname") + "::" if e.compound.get("kind") != "file" else ""
        for sect in e.member.find("detaileddescription").iter("simplesect"):
            if (sect.findtext("title") or "").strip() != "Called by":
                continue
            for name in re.findall(r"([\w:~]+)\(\)", "".join(sect.itertext()).replace("Called by", "", 1)):
                choices = functions.defined.get(owner + name) if "::" not in name else None
                choices = choices or functions.defined.get(name)
                if not choices:
                    out.append(f"{e.file}:{e.line}: {e.name}: no function {name}() exists")
                elif e.address:
                    claims.append((f"{e.file}:{e.line}: {e.name}", name, {c[0] for c in choices}, e.address))
    try:
        by, virtual = references()
    except (ImportError, OSError, KeyError) as error:
        print(f"Callers were not compared with the original: {type(error).__name__} {error}")
        return out, 0
    for text, name, addresses, goal in claims:
        if goal not in virtual and not addresses & {goal, *by.get(goal, [])}:
            out.append(f"{text}: {name}() does not call it in the original")
    return out, len(claims)


def who(functions, found):
    """What somebody who describes a file needs to know about its functions."""
    by, virtual = references()
    for file, entries in found.items():
        print(f"\n{file}")
        for e in entries:
            if e.kind != "function":
                continue
            if not e.address:
                print(f"{e.line:5} {e.name}: no address, inline or made by the compiler")
                continue
            row = functions.rows.get(e.address, {})
            names = [("(startup)" if functions.rows[a]["scope"] == "initializer" else functions.name(a)) if a in functions.rows else a for a in by.get(e.address, [])]
            names = [n for n in dict.fromkeys(names) if not n.startswith("??") or len(names) < 4]
            more = f" and {len(names) - 14} more" if len(names) > 14 else ""
            print(f"{e.line:5} {e.name} {e.address} {row.get('status', '')} <- {', '.join(names[:14])}{more}"
                  + (f" [virtual table of {', '.join(virtual[e.address][:4])}]" if e.address in virtual else ""))


# ---- the code itself must stay as it is

def code(text):
    """The text without comments and white space, and every address note with the line under it."""
    bare = re.sub(r"R\"(\w*)\(.*?\)\1\"", lambda m: json.dumps(m[0]), text, flags=re.S)
    bare = re.sub(r"\"(?:\\.|[^\"\\\n])*\"|'(?:\\.|[^'\\\n])*'|//[^\n]*|/\*.*?\*/", lambda m: m[0] if m[0][0] in "\"'" else " ", bare, flags=re.S)
    tokens = [re.sub(r"\s+", " ", x.strip()) for x in re.findall(r"^\s*#.*$|\"(?:\\.|[^\"\\\n])*\"|\w+|[^\w\s]", bare, re.M)]
    notes, waiting = [], None
    for line in text.split("\n"):
        line = line.strip()
        if re.match(r"//\s*(FUNCTION|GLOBAL|EXTERN|FOLDED):", line):
            notes.append(line)
            waiting = True
        elif waiting and line and not line.startswith("//"):
            notes.append(re.sub(r"\s*(//.*|/\*.*?\*/)", "", line))
            waiting = False
    return tokens, notes


def offsets(text):
    """[(field, its offset)] of the notes that the source had before it was described."""
    return [(m[1], int(m[2], 16)) for m in re.finditer(r"([A-Za-z_]\w*)(?:\s*\[[^\]]*\])*;\s*//[/<]*\s*\+([0-9A-Fa-f]{2,4})\b", text)]


def unchanged(names, revision, found):
    """What is not the same as in Git: the code, the lines under address notes, the offsets of fields.
    Also reports new lines that are too long or not ASCII."""
    out = []
    for name in names:
        text = place(name).read_text(encoding="utf-8")
        there = "decomp/src/" + name if place(name).parent == SOURCE else name
        before = subprocess.run(["git", "show", f"{revision}:{there}"], cwd=ROOT, capture_output=True).stdout.decode("utf-8")
        if name.endswith(".py"):
            if bare_python(before) != bare_python(text):
                out.append(f"{name}: the code is not the same as in Git ({revision})")
            continue
        for what, a, b in zip(("code", "line under an address note"), code(before), code(text)):
            if a != b:
                k = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
                out.append(f"{name}: the {what} is not the same as in Git ({revision}), near: {' '.join(b[max(0, k - 6):k + 6])}")
        now = collections.Counter()
        for e in found[name]:
            if e.kind == "field" and (m := re.match(r"\+([0-9A-Fa-f]{2,4})\b", said(e.element))):
                now[e.name.split("::")[-1], int(m[1], 16)] += 1
        was = collections.Counter(offsets(before))
        out += [f"{name}: field {n} was at +{at:02X}, its description does not say so" for n, at in (was - now)]
        if not re.search(r"///<\s*\+[0-9A-F]|/\*\* \+[0-9A-F]", before):
            out += [f"{name}: field {n} is said to be at +{at:02X}, the source did not say so" for n, at in (now - was)]
        for i, line in enumerate(text.split("\n"), 1):
            if not line.isascii() and line not in before:
                out.append(f"{name}:{i}: not ASCII")
            if len(line) > 125 and line not in before:
                out.append(f"{name}:{i}: longer than 125 characters")
        for block in re.findall(r"/\*\*.*?\*/", text, re.S):
            if re.search(r"^(struct|class) ", block, re.M):
                out.append(f"{name}: a line of a comment begins with struct or class")
    return out


def main():
    """Does what the command line asks for. Returns 1 when there are faults, else 0."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for option in ("setup", "left", "open"):
        parser.add_argument("--" + option, action="store_true")
    for option in ("check", "who"):
        parser.add_argument("--" + option, nargs="+", metavar="FILE")
    parser.add_argument("--since", default="HEAD", help="what --check compares the code with")
    args = parser.parse_args()
    sys.stdout.reconfigure(errors="backslashreplace")       # Japanese in a window that does not know it
    if args.setup:
        return setup()
    if not DOXYGEN.exists() or not THEME.exists():
        raise SystemExit("Doxygen is missing. Run: python decomp/tools/docs.py --setup")
    if args.check or args.who:
        names = args.check or args.who
        names = [key(p) for p in [*files(), *other_files()]] if names == ["all"] else names
        functions = Functions()
        with tempfile.TemporaryDirectory(prefix="docs-", dir=ROOT / "build", ignore_cleanup_errors=True) as folder:
            found = read([place(n) for n in names], pathlib.Path(folder), functions)
        if args.who:
            return who(functions, found)
        counts, missing = count(found, lambda f: True)
        wrong, claims = callers(functions, [e for es in found.values() for e in es])
        faults = missing + wrong + unchanged(names, args.since, found)
        print("\n".join(faults))
        for name in names if len(names) < 20 else ():
            print(f"{name}: " + ", ".join(f"{share(counts[name], k)} {k}s" for k in KINDS if share(counts[name], k)))
        print(f"{claims} named callers, {len(faults)} faults")
        return 1 if faults else 0

    functions, found, places, counts, missing, warnings = build()
    if args.left:
        print(f"{'':32}" + "".join(f"{k + 's':>16}" for k in KINDS))
        for file in counts:
            print(f"{file:32}" + "".join(f"{share(counts[file], k):>16}" for k in KINDS))
    ours = {f.split("/")[-1] for f in counts if f not in UNFINISHED} - {f.split("/")[-1] for f in UNFINISHED} | {p.name for p in GUIDE.glob("*.md")} | {"addresses.md", "coverage.md"} | {f"{x}{n}.md" for n in JAPANESE for x in ("", "ja_")}
    mine = []
    for w in warnings:
        m = re.match(r"(?:.*[/\\])?([\w.-]+\.(?:h|hpp|cpp|py|md)):(\d+: .*)", w)
        # Doxygen puts declarations of one function in several files together, and then compares the parameters of one with
        # the names of another. parameters() looks at each by itself. Library functions named in notes are no concern either.
        if m and m[1] in ours and not re.search(r"no (uniquely )?matching (class|file) member|parsing initializer list|(multiple|too many) @param|"
                                                r"command @param is not found|documented symbol .* was not declared", m[2]):
            mine.append(f"{m[1]}:{m[2]}")
    finished = [e for f, es in found.items() if f not in UNFINISHED for e in es]
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        asked, linked = pool.submit(callers, functions, finished), links()
        wrong, claims = asked.result()
    broken, sites, number = linked
    faults = missing + mine + wrong + broken
    for f in faults:
        print(f)
    all_ = collections.Counter()
    for c in counts.values():
        all_.update(c)
    print(f"{sites} pages, {number:,} links, {claims:,} named callers, {len(places):,} functions with an address")
    print("Described: " + ", ".join(f"{share(all_, k)} {k}s" for k in KINDS) + f", {len(counts) - len(UNFINISHED & set(counts))} of {len(counts)} files")
    print(f"{len(faults)} faults" + ("" if faults else f". Open {SITE / 'index.html'}"))
    if args.open:
        webbrowser.open((SITE / "index.html").as_uri())
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
