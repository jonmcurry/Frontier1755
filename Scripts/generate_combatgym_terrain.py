#!/usr/bin/env python3
"""
Frontier1755 — Procedural 16-bit UE5 Landscape Heightmap & Weightmap Generator

Generates UE5-ready Landscape import files matching the terrain topology of
Gemini_Generated_Image.jpeg and Map_CombatGym.umap (200m x 200m clearing):
  - 505x505 16-bit grayscale PNG heightmap (exact UE5 8x8 components, 63x63 quads)
  - Four 505x505 8-bit grayscale PNG layer weightmaps:
      * Weight_ForestFloor.png  (pine needles & forest soil)
      * Weight_LeafLitter.png   (fallen leaves & twigs near trees/clearing)
      * Weight_MudBank.png      (damp mud along creek banks & campfire clearing)
      * Weight_CreekBed.png     (river pebbles inside the shallow carved creek)

Zero third-party dependencies (pure Python stdlib).
"""

from __future__ import annotations

import math
import struct
import zlib
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
TERRAIN_DIR = PROJECT_ROOT / "Content" / "Frontier1755" / "Art" / "Terrain"

SIZE = 505  # Exact UE5 Landscape resolution: (8 components * 63 quads) + 1


def write_png_gray(path: Path, width: int, height: int, bit_depth: int, rows_bytes: list[bytes]) -> None:
    """Write a compliant 8-bit or 16-bit grayscale PNG using only Python stdlib."""
    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    raw = b"".join(b"\x00" + row for row in rows_bytes)
    ihdr = struct.pack(">IIBBBBB", width, height, bit_depth, 0, 0, 0, 0)
    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", zlib.compress(raw, level=6))
        + chunk(b"IEND", b"")
    )
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png)


def hash2(ix: int, iy: int) -> float:
    n = (ix * 374761393 + iy * 668265263) ^ (ix * 1274126177)
    n = (n ^ (n >> 13)) * 1274126177
    n = n ^ (n >> 16)
    return (n & 0x7FFFFFFF) / 2147483647.0


def smoothstep(t: float) -> float:
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)


def value_noise(x: float, y: float) -> float:
    ix = math.floor(x)
    iy = math.floor(y)
    fx = smoothstep(x - ix)
    fy = smoothstep(y - iy)
    v00 = hash2(ix, iy)
    v10 = hash2(ix + 1, iy)
    v01 = hash2(ix, iy + 1)
    v11 = hash2(ix + 1, iy + 1)
    vx0 = v00 + (v10 - v00) * fx
    vx1 = v01 + (v11 - v01) * fx
    return vx0 + (vx1 - vx0) * fy


def fbm(x: float, y: float, octaves: int = 5) -> float:
    val = 0.0
    amp = 0.5
    freq = 1.0
    norm = 0.0
    for _ in range(octaves):
        val += value_noise(x * freq, y * freq) * amp
        norm += amp
        amp *= 0.5
        freq *= 2.03
    return val / norm


def creek_center_y(nx: float) -> float:
    """Normalized Y [-1, 1] of the shallow winding woodland creek behind the campfire."""
    # Runs gently from left-foreground toward upper-right across the clearing (y ~ 0.14)
    return 0.14 + 0.09 * math.sin(nx * 2.6 + 0.4) + 0.035 * math.cos(nx * 5.3 - 0.8)


def main() -> int:
    TERRAIN_DIR.mkdir(parents=True, exist_ok=True)

    height_rows: list[bytes] = []
    w_floor_rows: list[bytes] = []
    w_leaf_rows: list[bytes] = []
    w_mud_rows: list[bytes] = []
    w_creek_rows: list[bytes] = []

    # UE5 Landscape Z=0 sits at 16-bit midpoint 32768.
    # With Landscape Z scale = 12.0 (range +/- 30.72m), 1 meter = ~1066.7 uint16 units.
    MID = 32768.0
    UNITS_PER_M = 1066.6667

    for py in range(SIZE):
        ny = (py / (SIZE - 1)) * 2.0 - 1.0  # -1..+1 (200m span => 100m per unit)
        h_row = bytearray()
        wf_row = bytearray()
        wl_row = bytearray()
        wm_row = bytearray()
        wc_row = bytearray()

        for px in range(SIZE):
            nx = (px / (SIZE - 1)) * 2.0 - 1.0

            # Distance from center combat clearing (campfire & player spawn)
            dist_center = math.hypot(nx, ny)
            # Keep central 28m radius almost level so campfire, vault logs, and NavMesh sit flush
            clearing_flat = 1.0 - smoothstep((dist_center - 0.18) / 0.22)

            # Organic multi-octave woodland undulations
            n_macro = fbm(nx * 3.2 + 11.4, ny * 3.2 + 7.1, 4) - 0.5
            n_micro = fbm(nx * 14.0 + 3.7, ny * 14.0 + 19.2, 3) - 0.5
            n_detail = fbm(nx * 32.0 + 21.0, ny * 32.0 + 5.5, 2) - 0.5

            # Perimeter woodland bowl rising gently to frame the pine canopy
            rim = smoothstep((dist_center - 0.50) / 0.48)
            elevation_m = (
                rim * (4.2 + 2.4 * n_macro)
                + (1.0 - clearing_flat) * (1.15 * n_macro + 0.25 * n_micro)
                + clearing_flat * (0.06 * n_micro + 0.025 * n_detail)
            )

            # Carve shallow winding rocky creek bed (~6m wide, ~0.48m deep)
            cy = creek_center_y(nx)
            creek_dist = abs(ny - cy)
            creek_width = 0.042 + 0.012 * (fbm(nx * 7.5 + 1.1, ny * 7.5, 2) - 0.5)
            creek_mask = 1.0 - smoothstep((creek_dist - creek_width * 0.45) / (creek_width * 0.95))
            bank_mask = 1.0 - smoothstep((creek_dist - creek_width * 0.9) / (creek_width * 1.8))

            # Depress riverbed smoothly
            elevation_m -= creek_mask * (0.52 + 0.08 * n_detail)

            # Campfire clearing subtle worn earth patch around (0, -0.04)
            campfire_dist = math.hypot(nx - 0.0, ny + 0.04)
            campfire_patch = 1.0 - smoothstep((campfire_dist - 0.03) / 0.09)

            h_u16 = max(0, min(65535, int(round(MID + elevation_m * UNITS_PER_M))))
            h_row.extend(struct.pack(">H", h_u16))

            # Compute normalized 4-layer splat weights
            w_creek = creek_mask
            w_mud = max(0.0, (bank_mask - creek_mask) * 0.92 + campfire_patch * 0.55)
            leaf_noise = smoothstep((fbm(nx * 9.5 + 4.2, ny * 9.5 + 8.8, 3) - 0.36) / 0.32)
            w_leaf = max(0.0, (1.0 - max(w_creek, w_mud)) * (0.28 + 0.58 * leaf_noise))
            w_floor = max(0.0, 1.0 - min(1.0, w_creek + w_mud + w_leaf))

            total = w_creek + w_mud + w_leaf + w_floor
            if total <= 1e-6:
                w_floor, total = 1.0, 1.0

            wf_row.append(max(0, min(255, int(round((w_floor / total) * 255.0)))))
            wl_row.append(max(0, min(255, int(round((w_leaf / total) * 255.0)))))
            wm_row.append(max(0, min(255, int(round((w_mud / total) * 255.0)))))
            wc_row.append(max(0, min(255, int(round((w_creek / total) * 255.0)))))

        height_rows.append(bytes(h_row))
        w_floor_rows.append(bytes(wf_row))
        w_leaf_rows.append(bytes(wl_row))
        w_mud_rows.append(bytes(wm_row))
        w_creek_rows.append(bytes(wc_row))

    write_png_gray(TERRAIN_DIR / "Map_CombatGym_Heightmap.png", SIZE, SIZE, 16, height_rows)
    write_png_gray(TERRAIN_DIR / "Weight_ForestFloor.png", SIZE, SIZE, 8, w_floor_rows)
    write_png_gray(TERRAIN_DIR / "Weight_LeafLitter.png", SIZE, SIZE, 8, w_leaf_rows)
    write_png_gray(TERRAIN_DIR / "Weight_MudBank.png", SIZE, SIZE, 8, w_mud_rows)
    write_png_gray(TERRAIN_DIR / "Weight_CreekBed.png", SIZE, SIZE, 8, w_creek_rows)

    print(f"Generated 505x505 16-bit heightmap + 4 weightmaps in: {TERRAIN_DIR}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
