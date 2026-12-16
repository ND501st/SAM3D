"""Check mapped joins and measure route relief on the current 125 m surface.

Run after tools/atlas/sample.cpp. Pass the old country JSON as an optional
argument to compare both alignments against exactly the same elevation grid.
"""
import itertools
import json
from pathlib import Path
import sys

import numpy as np


def crossings(a, b):
    """Return transverse crossings, including joins that fall on vertices."""
    p, q = a[:-1, None], b[None, :-1]
    r, s = np.diff(a, axis=0)[:, None], np.diff(b, axis=0)[None, :]

    def cross(u, v):
        return u[..., 0] * v[..., 1] - u[..., 1] * v[..., 0]

    det = cross(r, s)
    with np.errstate(divide='ignore', invalid='ignore'):
        t, u = cross(q - p, s) / det, cross(q - p, r) / det
    i, j = np.where((t >= -1e-9) & (t <= 1 + 1e-9) & (u >= -1e-9) & (u <= 1 + 1e-9))
    return a[i] + r[i, 0] * t[i, j, None]


def check_joins(country):
    lines = country['rivers']
    total = 0
    for river in lines:
        stages = river['stage_m']
        if len(stages) != len(river['points']) or not np.all(np.diff(stages) <= 0):
            raise ValueError(f"Invalid downstream profile on {river['id']}")
        total += np.linalg.norm(np.diff(river['points'], axis=0), axis=1).sum()
    for left, right in itertools.combinations(lines, 2):
        a, b = (np.array(line['points'], dtype=float) for line in (left, right))
        for x in crossings(a, b):
            if min(np.linalg.norm(x - a[-1]), np.linalg.norm(x - b[-1])) > .0001:
                raise ValueError(f"Interior crossing at {x} on {left['id']} and {right['id']}")
    print(f"{len(lines)} watercourses, {total:,.1f} km. No unmapped transverse intersections.")


def survey(grid, points):
    # Equal intervals along the whole route avoid giving extra weight to bends
    # inserted by the new layout. Bilinear heights at the sample cell centres.
    line = np.array(points)
    distance = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    stations = np.linspace(0, distance[-1], int(np.ceil(distance[-1] / .2)) + 1)
    e, n = [np.interp(stations, distance, axis) for axis in line.T]
    x = np.clip((180 + e) * 8 - .5, 0, grid.shape[1] - 1.00001)
    y = np.clip((140 - n) * 8 - .5, 0, grid.shape[0] - 1.00001)
    i, j = y.astype(int), x.astype(int)
    u, v = x - j, y - i
    z = ((1 - v) * ((1 - u) * grid[i, j] + u * grid[i, j + 1]) +
         v * ((1 - u) * grid[i + 1, j] + u * grid[i + 1, j + 1]))
    return np.abs(np.diff(z)).sum(), z.max()


def compare(country, old):
    grid = np.memmap('out/relief.bin', dtype='f', mode='r', shape=(2560, 2640, 4))[:, :, 0]
    for category in ['roads', 'railways']:
        earlier = {r['id']: r['points'] for r in old[category]}
        moved = 0
        before = after = 0
        for route in country[category]:
            a, b = earlier[route['id']], route['points']
            if a == b:
                continue
            if a[0] != b[0] or a[-1] != b[-1]:
                raise ValueError(f"Moved endpoint on {route['id']}")
            moved += 1
            previous, peak = survey(grid, a)
            revised, top = survey(grid, b)
            before += previous
            after += revised
            if route['id'] == 'r_southwest':
                print(f"Southwest rail high point {peak:.0f} -> {top:.0f} m")
        if before:
            print(f"{moved} changed {category}, cumulative rise and fall "
                  f"{before:.0f} -> {after:.0f} m ({100 * (after/before - 1):+.1f}%)")


if __name__ == '__main__':
    current = json.loads(Path('data/maps/pannonia.json').read_text(encoding='utf8'))
    check_joins(current)
    if len(sys.argv) > 1:
        compare(current, json.loads(Path(sys.argv[1]).read_text(encoding='utf8')))
