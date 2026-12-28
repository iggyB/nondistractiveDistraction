# nondistractiveDistraction

[![Check](https://github.com/iggyB/nondistractiveDistraction/actions/workflows/check.yml/badge.svg)](https://github.com/iggyB/nondistractiveDistraction/actions/workflows/check.yml)
[![Release](https://img.shields.io/github/v/release/iggyB/nondistractiveDistraction)](https://github.com/iggyB/nondistractiveDistraction/releases/latest)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

A screensaver for the Linux terminal, drawn by what your computer is doing: CPU load, memory,
disk and network traffic shape the scene. Fourteen themes, each in plain ASCII and in a detailed
Unicode version.

**[Try it in your browser](https://iggyb.github.io/nondistractiveDistraction/)**

![An erupting volcano on an island at dusk, drawn with Unicode characters](site/shots/volcano.webp)

| | |
|---|---|
| ![City](site/shots/city.webp) | ![Aquarium](site/shots/aquarium.webp) |
| ![Earth](site/shots/earth.webp) | ![Kart](site/shots/kart.webp) |

The command is `ndd`. It is plain C, with no libraries beyond libc and libm, and needs a terminal
with 256 colours.

## Install

A single file for Linux on x86_64. For arm64, use `aarch64` in the first line.

```sh
f=ndd-v0.2.1-x86_64-linux
u=https://github.com/iggyB/nondistractiveDistraction
curl -L --remote-name-all $u/releases/download/v0.2.1/$f.tar.gz{,.sha256}
sha256sum -c $f.tar.gz.sha256
tar xzf $f.tar.gz
install -D $f/ndd ~/.local/bin/ndd
install -Dm644 $f/idle.bash ~/.local/share/ndd/idle.bash
```

Or build it, with a C compiler and `make`:

```sh
make
make install              # to ~/.local/bin; PREFIX=/usr/local for everyone
```

If your shell can't find `ndd`, log out and back in, or run `~/.local/bin/ndd`.

## Run

```sh
ndd                       # random themes, a new one every ten minutes
ndd -t city               # a specific theme
ndd -a                    # plain ASCII version, works with any theme
```

| Option | Meaning |
|---|---|
| `-t`, `--theme NAME` | `city`, `mountains`, `shooter`, `plasma`, `kart`, `aquarium`, `world`, `dungeon`, `dream`, `station`, `volcano`, `earth`, `desktop` or `dna` (default: random, changing now and then) |
| `--every MIN` | minutes per theme, 0 = never change (default: 10, or 0 with `--theme`) |
| `-u`, `--unicode` | detailed version: Unicode graphics in full colour. The default where `COLORTERM` says that the terminal has full colour and the locale is UTF-8 |
| `-a`, `--ascii` | plain version: ASCII characters in 256 colours. The default elsewhere |
| `-l`, `--list` | list themes |
| `-n`, `--no-status` | start with the status line hidden |
| `--iface NAME` | network interface to watch (default: the one with the default route) |
| `--demo` | made-up, cycling load, to see everything a theme can do |
| `-h`, `--help` | help |
| `-V`, `--version` | the version |

| Key | |
|---|---|
| `?` | explain the theme: what everything on screen stands for, next to the readings of the moment |
| `i` | show or hide the status line |
| `n` | next theme; an open explanation moves on with it |
| any other | exit, or close the explanation if it is open; `q` and Ctrl-C always exit |

The explanation changes places every 20 seconds, and closes by itself after two minutes.

While its window does not have the focus, it draws only one frame per second. This needs a
terminal that reports focus, as most do; in tmux, `set -g focus-events on`.

## Start it when the terminal is idle

A small script for bash comes with it. Add this to `~/.bashrc`:

```sh
NDD_IDLE=300                  # seconds, default 600
NDD_ARGS=(--every 5)          # options, if any
source ~/.local/share/ndd/idle.bash
```

ndd then starts when a prompt has been left alone for that long: no key pressed and
nothing printed. It never starts while a command is running, and a command that is typed but not
yet entered is still there afterwards. `ndd_idle_off` turns it off for the current shell.
The clock of a terminal is coarse, so it can be up to 8 seconds early.

## What the scenes mean

The `?` key shows this for the current theme.

| Theme | CPU load | Memory in use | Disk traffic | Download | Upload |
|---|---|---|---|---|---|
| `city` | each building is a core, and its lit windows are that core's load; a red beacon blinks above 90% | lit windows in the distance | trains | cars driving right | cars driving left |
| `mountains` | clear night, then clouds and wind, then lightning | level of the lake | boats | snow, or rain when the CPU is busy | birds |
| `shooter` | speed of the game | asteroids | freighters | enemies | the ship's fire rate |
| `plasma` | colour, from blue to red, and turbulence | how fine the pattern is | drops | ripples from the left | ripples from the right |
| `kart` | speed of the race | how much stands beside the road | balloons | coins, gifts and boost pads on the road | shots fired at the karts ahead |
| `aquarium` | each fish is a core, and swims faster under load | how much grows on the sea floor | crabs digging | food | bubbles |
| `world` | how fast history goes, and the glow of the planet's core | population | building work | trade by land and sea | explorers |
| `dungeon` | how many monsters there are | how full the backpack is | doors opening | treasure | spells |
| `dream` | how restless the sleep is; at high load come the nightmares | how crowded the dream is | rapid eye movement | new dreams | words mumbled |
| `station` | each module is a core: its load brings light and work into it | cargo on the truss | robots on the hull | ships docking | launches |
| `volcano` | from a wisp of smoke to a full eruption; each stream of lava is a group of cores | the tide | lava reaching the sea | rain | seabirds |
| `earth` | each satellite is a core: load makes it fly faster and talk to the ground. Storms and polar lights follow the load as a whole | the ring of small satellites | shooting stars | capsules coming home | rockets |
| `desktop` | how fast everything is typed and moved around; the monitor shows every core | how many windows are open | the compiler | the dump that scrolls by | picking locks |
| `dna` | how fast the strand is unzipped and read | how many loose bases float around | DNA wound on spools for storage | fuel for the motor | ions leaving through the pore |

- In a narrow terminal, neighbouring cores share a building or a fish that shows their average.
  Core numbers appear only when every core has its own building.
- Network and disk traffic use a logarithmic scale from 1 KB/s to 1 GB/s. Below 1 KB/s counts
  as quiet. Disk traffic is what the physical disks read and write, so on a RAID array it is
  more than what programs write.
- Low-priority (`nice`) work counts as load. Waiting for disks does not.
- Outside `city`, CPU load is mostly the total, plus a part for the busiest core, so that one
  busy core shows as well.
- Low CPU load and low memory use are exaggerated a little so that they are visible. The status
  line has the true numbers.

### The numbers in the DNA

The strand in `dna` is not random: it spells the readings at the time it came into view, and
the labels under the graph are read back from it. It repeats `ATG`, as at the start of real genes,
and then CPU, memory, disk, download and upload, in four bases each. The bases are digits, A=0, C=1,
G=2 and T=3, worth 64, 16, 4 and 1: `CGAT` is 64 + 32 + 0 + 3 = 99.

CPU and memory are in percent. For the rates, 0 means nothing, and any other number *n* means
10^((*n* - 1) / 25.4) bytes per second, from 1 B/s to 10 GB/s, so they are right to about 5%.

## Unicode version

The meaning of each scene stays the same, with much more in it:

- **city**: eight kinds of roof, five window styles, eleven kinds of vehicle, a sky that glows
  with total load, steam from busy buildings, aircraft, and the moon in its real phase.
- **mountains**: the light follows your local time, from dawn to night. Forest, cabins, a lake
  with reflections, flocks of birds, and northern lights on nights when the CPU is quiet.
- **shooter**: nine kinds of enemy, including a boss during heavy downloads. More upload means
  better weapons: twin guns, then homing missiles and spread shots. Planets drift past.
- **plasma**: four patterns that blend into each other.
- **kart**: seven courses, a new one every lap: meadow, desert, snow, neon city, beach, lava and
  a road of light among the stars. Eight drivers, each with their own kart.
- **aquarium**: eight kinds of fish, swaying kelp and corals, shafts of light that follow your
  local time, and now and then a turtle, a shark or a submarine.
- **world**: the history of a small planet. A people with a name and a style of its own goes from
  its first fires to the stars, in about 45 minutes on an idle computer and 4 on a busy one. Then
  it ends, in one of four ways, and the next one builds on top of what it left in the ground.
- **dungeon**: a hero explores by torchlight, level after level, and remembers the way. Six kinds
  of dungeon, eight kinds of monsters. A hero who falls gets a stone, and the next one starts.
- **dream**: a sculpted face, lit by what it dreams of. The specks above it take the shape of one
  thing after another: a whale, a staircase, a clock that keeps turning.
- **station**: cutaway modules with a crew that sleeps when a core has nothing to do, above a
  planet with its own continents, clouds, and towns that light up when your clock says night.
- **volcano**: an island with a village, seen from a boat. The sky follows your local time. Lava
  that reaches the sea adds new land; ash covers the woods, and rain washes it off again.
- **earth**: the real one. Coasts and the lights of real cities, night and day where they are
  now, and the moon with its current phase, though much closer. Rockets start from real spaceports,
  and some of them go to the moon. The map is made by `tools/earthmap.py` from
  [Natural Earth](https://www.naturalearthdata.com) data, which is in the public domain.
- **desktop**: windows that open, close, tile, float and shrink to the task bar, full of code,
  builds, dumps and a coding agent at work. The script is made up, but consistent: the same word
  always means the same thing. The meters, graphs and the clock are real, in its own digits.
  Needs a font with APL symbols, such as DejaVu Sans Mono.
- **dna**: a nanopore sequencer, a real way of reading DNA. A motor protein unzips the double helix
  and pulls one strand through a pore in a membrane, where every base changes the current in its own way.
  The helix has the proportions, the two grooves and the right-handed turn of the real one.

The status line also shows a small bar for every core.

It needs a UTF-8 terminal and looks best with truecolor, which is detected from `COLORTERM`;
otherwise the nearest of the 256 colours are used. It uses more CPU than the ASCII version and
sends the terminal far more data, so prefer ASCII over a slow connection.

## Nothing stands still

A screensaver should not burn an image into the screen, so everything keeps moving, even when
the computer is idle: cameras pan and tilt, the sun and moon cross the sky, and the status line
wanders about.

## Tests

`make -j check` takes about half a minute and runs:

- **still**: five simulated minutes of every theme. No visible detail may stay the same for more
  than 30 seconds, or 45 in the explanations.
- **stress**: every theme in windows from 1x1 to 500 columns, from idle to full load, with theme
  changes, checked for memory errors and undefined behaviour.
- **terminal**: the real program in a terminal of its own: keys, focus, resizing, and whether the
  terminal is left as it was found.
- **idle**: the bash script in a real shell (needs tmux).

## Adding a theme

1. Create `src/theme_NAME.c` with a `const Theme theme_NAME` (see `src/theme.h`). Draw with
   `put()` and `put_str()`, which ignore anything off screen.
2. Create `src/uni_NAME.c` for the Unicode version. It draws pixels, dots and text with the
   functions in `src/gfx.h`.
3. Declare both in `src/theme.h` and add them to `themes[]` in `src/themes.c`.
4. Explain it in `src/help.c`, for the `?` key.
5. Add them to `themes[]` in `tests/still.c` and `tests/stress.c`, and to `THEMES` in the
   `Makefile`, then run `make -j check`.
6. Give it a scene in `site/shots.py` and draw its picture, for the website
   ([site/README.md](site/README.md)).

`make debug` builds `ndd-debug`, which checks for memory errors and undefined
behaviour while it runs.

## License

[MIT](LICENSE). What comes from others, in the binaries and on the website, is listed in
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
