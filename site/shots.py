#!/usr/bin/env python3
"""Draw the pictures of the themes in site/shots, for the website and the README.

    site/shots.py [NAME...]

Needs emcc, like build.py, and Google Chrome or Chromium. Run it before a release in
which a theme looks different.
"""

import base64
import concurrent.futures
import functools
import http.server
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import urllib.parse

import build

# Per picture: load (CPU, memory, disk, download, upload), time of day, seconds into the
# scene, and the seed of the random numbers.
SCENES = {
    "city": ("0.55,0.6,0.7,0.7,0.6", 21, 40, 3),
    "mountains": ("0.1,0.6,0.6,0.55,0.6", 12, 40, 5),
    "shooter": ("0.6,0.4,0.5,0.9,0.95", 12, 60, 6),
    "plasma": ("0.6,0.5,0.4,0.5,0.5", 12, 30, 4),
    "kart": ("0.6,0.7,0.6,0.7,0.6", 12, 30, 7),
    "aquarium": ("0.4,0.8,0.6,0.6,0.6", 13, 60, 2),
    "world": ("0.7,0.7,0.6,0.6,0.6", 12, 260, 3),
    "dungeon": ("0.8,0.7,0.5,0.8,0.8", 12, 120, 12),
    "dream": ("0.35,0.7,0.5,0.7,0.5", 12, 45, 6),
    "station": ("0.6,0.7,0.6,0.7,0.6", 12, 60, 3),
    "volcano": ("0.85,0.4,0.6,0.2,0.5", 19.4, 60, 2),
    "desktop": ("0.7,0.8,0.7,0.7,0.6", 12, 50, 5),
    "earth": ("0.5,0.6,0.7,0.6,0.8", 12, 50, 3),
    "dna": ("0.42,0.6,0.6,0.7,0.6", 12, 46, 4),
}
ASCII = ["volcano"]             # these in the ASCII version as well


def main():
    chrome = next(filter(None, map(shutil.which, ("google-chrome", "chromium", "chromium-browser"))), None)
    if not chrome:
        sys.exit("needs Google Chrome or Chromium")
    names = [t["name"] for t in build.theme_data()["themes"]]
    jobs = [(n, 1) for n in names] + [(n, 0) for n in ASCII]
    if sys.argv[1:]:
        jobs = [j for j in jobs if j[0] in sys.argv[1:]]

    with tempfile.TemporaryDirectory() as tmp:
        build.OUT = tmp
        build.compile_wasm()
        for name in ("screen.js", "shot.html"):
            shutil.copy(os.path.join(build.SITE, name), tmp)
        shutil.copytree(os.path.join(build.SITE, "fonts"), os.path.join(tmp, "fonts"))

        class Quiet(http.server.SimpleHTTPRequestHandler):
            def log_message(self, *args):
                pass
        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=tmp))
        threading.Thread(target=server.serve_forever, daemon=True).start()

        def shoot(job):
            name, unicode = job
            load, hour, seconds, seed = SCENES[name]
            query = urllib.parse.urlencode(dict(theme=names.index(name), unicode=unicode, load=load,
                                                hour=hour, seconds=seconds, seed=seed))
            with tempfile.TemporaryDirectory() as profile:
                dom = subprocess.run(
                    [chrome, "--headless=new", "--disable-gpu", f"--user-data-dir={profile}",
                     "--virtual-time-budget=60000", "--dump-dom",
                     f"http://127.0.0.1:{server.server_address[1]}/shot.html?{query}"],
                    stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=120, check=True).stdout.decode()
            found = re.search(r"data:image/webp;base64,([A-Za-z0-9+/=]+)", dom)
            if not found:
                return f"FAILED {name}"
            path = os.path.join(build.SITE, "shots", name + ("" if unicode else "-ascii") + ".webp")
            with open(path, "wb") as f:
                f.write(base64.b64decode(found.group(1)))
            return f"{os.path.getsize(path) // 1024:4d} KB  {os.path.relpath(path, build.ROOT)}"

        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            results = list(pool.map(shoot, jobs))
    print("\n".join(results))
    return any(r.startswith("FAILED") for r in results)


if __name__ == "__main__":
    sys.exit(main())
