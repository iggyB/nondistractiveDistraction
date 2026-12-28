# The website

One page, with the themes running in it: they are compiled to WebAssembly from the
same source as the program.

```sh
site/build.py --serve     # build site/public and show it at http://127.0.0.1:8000
site/shots.py             # draw the pictures in site/shots again (needs Chrome too)
```

Both need [Emscripten](https://emscripten.org)'s `emcc` on the `PATH`.
`.github/workflows/site.yml` publishes the page to GitHub Pages from `main`.

- `index.html`, `style.css`, `page.js`: the page. `build.py` fills in the `{{...}}`
  parts: what is said about the themes comes from `src/themes.c` and `src/help.c`
  (through `themes_json.c`), and the version from `src/version.h`.
- `web.c`: takes the place of `main.c`, `term.c` and `stats.c` in the browser.
- `screen.js`: draws the characters on a canvas.
- `shot.html`: what `shots.py` takes its pictures of.
