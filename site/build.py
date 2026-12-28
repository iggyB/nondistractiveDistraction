#!/usr/bin/env python3
"""Build the website into site/public.

    site/build.py [--serve]

Needs a C compiler and Emscripten's emcc (https://emscripten.org). The themes are
compiled to WebAssembly from the same source as the program, and what the page says
about them comes from src/themes.c and src/help.c. Python 3.8 or later; no packages.
"""

import argparse
import functools
import html
import http.server
import json
import os
import shutil
import subprocess
import sys
import tempfile

SITE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(SITE)
OUT = os.path.join(SITE, "public")
REPO = "https://github.com/iggyB/nondistractiveDistraction"
URL = "https://iggyb.github.io/nondistractiveDistraction/"
ROWS = ["CPU", "Memory", "Disk", "Download", "Upload"]
TITLES = {"dna": "DNA"}         # names that are not just a word with a capital
COPY = ["style.css", "screen.js", "page.js", "favicon.svg", "fonts", "shots"]


def sources(*leave_out):
    src = os.path.join(ROOT, "src")
    return [os.path.join(src, f) for f in sorted(os.listdir(src)) if f.endswith(".c") and f not in leave_out]


def theme_data():
    with tempfile.TemporaryDirectory() as tmp:
        exe = os.path.join(tmp, "themes_json")
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-D_GNU_SOURCE", "-o", exe,
                        os.path.join(SITE, "themes_json.c"), *sources("main.c"), "-lm"], check=True)
        return json.loads(subprocess.run([exe], stdout=subprocess.PIPE, check=True).stdout.decode())


def compile_wasm():
    if not shutil.which("emcc"):
        sys.exit("emcc not found: install Emscripten (https://emscripten.org) and activate it")
    subprocess.run(["emcc", "-O2", "-std=c11", "-D_GNU_SOURCE", "-Wall", "-Wextra",
                    os.path.join(SITE, "web.c"), *sources("main.c", "term.c", "stats.c"),
                    "-o", os.path.join(OUT, "ndd.mjs"),
                    "-sMODULARIZE", "-sEXPORT_ES6", "-sENVIRONMENT=web", "-sALLOW_MEMORY_GROWTH",
                    "-sEXPORTED_RUNTIME_METHODS=HEAPU32", "-lm"], check=True)


def sentence(text):
    return text[0].upper() + text[1:]


def fill(page, data):
    e = html.escape
    themes = data["themes"]
    picker = "".join(f'<button data-theme="{t["name"]}" aria-pressed="false">{t["name"]}</button>' for t in themes)
    loads = "".join(
        f'<label class="load" style="--c: var(--{r})"><span class="name">{r}<output id="value-{r}"></output></span>'
        f'<input type="range" id="load-{r}" min="0" max="1" step="0.01" value="0.4" aria-describedby="means-{r}">'
        f'<span class="means" id="means-{r}">{e(themes[0][r])}</span></label>' for r in ROWS)
    gallery = ""
    for t in themes:
        rows = "".join(f'<dt style="--c: var(--{r})">{r}</dt><dd>{e(t[r])}</dd>' for r in ROWS)
        notes = "".join(f"<p>{e(t[k])}</p>" for k in ("note", "unicode") if t[k])
        gallery += (
            f'<article><button data-theme="{t["name"]}" data-up>'
            f'<img src="shots/{t["name"]}.webp" width="1440" height="720" loading="lazy" alt="">'
            f'<h3>{TITLES.get(t["name"], t["name"].capitalize())}</h3></button><p>{e(sentence(t["desc"]))}.</p>'
            f"<details><summary>How to read it</summary><dl>{rows}</dl>{notes}</details></article>\n")
    values = {"PICKER": picker, "LOADS": loads, "GALLERY": gallery, "VERSION": data["version"], "REPO": REPO,
              "URL": URL, "DATA": json.dumps(themes, ensure_ascii=False).replace("</", "<\\/")}
    for key, value in values.items():
        page = page.replace("{{" + key + "}}", value)
    if "{{" in page:
        sys.exit("index.html has a placeholder that build.py does not know")
    return page


def main():
    p = argparse.ArgumentParser(description="Build the website into site/public.")
    p.add_argument("--serve", action="store_true", help="show it at http://127.0.0.1:8000 afterwards")
    args = p.parse_args()

    data = theme_data()
    missing = [t["name"] for t in data["themes"] if not os.path.exists(os.path.join(SITE, "shots", t["name"] + ".webp"))]
    if missing:
        sys.exit("no picture of " + ", ".join(missing) + ": run site/shots.py")
    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT)
    for name in COPY:
        src, dst = os.path.join(SITE, name), os.path.join(OUT, name)
        shutil.copytree(src, dst) if os.path.isdir(src) else shutil.copy(src, dst)
    compile_wasm()
    with open(os.path.join(SITE, "index.html"), encoding="utf-8") as f:
        page = fill(f.read(), data)
    with open(os.path.join(OUT, "index.html"), "w", encoding="utf-8") as f:
        f.write(page)
    print(f"built version {data['version']} with {len(data['themes'])} themes in {OUT}")
    if args.serve:
        handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=OUT)
        http.server.ThreadingHTTPServer(("127.0.0.1", 8000), handler).serve_forever()


if __name__ == "__main__":
    main()
