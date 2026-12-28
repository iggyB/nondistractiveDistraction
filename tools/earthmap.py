#!/usr/bin/env python3
"""Makes src/earthmap.h from Natural Earth data (public domain, naturalearthdata.com).

Usage: earthmap.py DIR > src/earthmap.h
DIR holds ne_110m_land.geojson, ne_110m_lakes.geojson and
ne_110m_populated_places_simple.geojson from the "natural-earth-vector" repository.
"""
import json
import math
import sys

W, H = 360, 180


def rings(name):
    for feature in json.load(open(f"{sys.argv[1]}/{name}.geojson"))["features"]:
        shape = feature["geometry"]
        parts = [shape["coordinates"]] if shape["type"] == "Polygon" else shape["coordinates"]
        for part in parts:
            yield from part


def fill(name):
    """Share of every square degree that lies inside, from 3 x 3 samples."""
    grid = [[0] * W for _ in range(H)]
    shapes = list(rings(name))
    for row in range(3 * H):
        lat = 90 - (row + 0.5) / 3
        cuts = []
        for ring in shapes:
            for (x0, y0), (x1, y1) in zip(ring, ring[1:]):
                if (y0 > lat) != (y1 > lat):
                    cuts.append(x0 + (lat - y0) * (x1 - x0) / (y1 - y0))
        cuts.sort()
        for a, b in zip(cuts[::2], cuts[1::2]):
            for i in range(max(0, math.ceil((a + 180) * 3 - 0.5)), min(3 * W - 1, math.floor((b + 180) * 3 - 0.5)) + 1):
                grid[row // 3][i // 3] += 1
    return grid


land, lakes = fill("ne_110m_land"), fill("ne_110m_lakes")
print("/* Made by tools/earthmap.py from Natural Earth data, which is in the public domain. */")
print("#ifndef EARTHMAP_H\n#define EARTHMAP_H\n\n#include <stdint.h>\n")
print("/* One bit per square degree: 1 = land. From 90 N down, and from 180 W to the east. */")
print("static const uint32_t earth_map[180][12] = {")
for y in range(H):
    words = []
    for k in range(0, W, 32):
        word = 0
        for i in range(32):
            if k + i < W and land[y][k + i] - lakes[y][k + i] >= 5:
                word |= 1 << i
        words.append(f"{word:#x}")
    print("    { " + ", ".join(words) + " },")
print("};\n")
print("/* Cities: degrees east and north, and size from 1 to 9. */")
print("static const struct { int16_t lon; int8_t lat, size; } earth_city[] = {")
places = json.load(open(f"{sys.argv[1]}/ne_110m_populated_places_simple.geojson"))["features"]
line = "   "
for place in places:
    lon, lat = place["geometry"]["coordinates"]
    size = min(9, max(1, round(math.log10(max(place["properties"]["pop_max"], 1000)) * 2.2 - 7.5)))
    item = f" {{ {round(lon)}, {round(lat)}, {size} }},"
    if len(line) + len(item) > 96:
        print(line)
        line = "   "
    line += item
print(line + "\n};\n\n#endif")
