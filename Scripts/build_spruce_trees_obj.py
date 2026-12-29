#!/usr/bin/env python3
"""
Frontier1755 — Procedural Full-Skirted Eastern Spruce Tree Generator (.obj)

Generates 3 distinct photorealistic conical spruce trees (Spruce_Hero_A/B/C.obj)
whose UVs map directly onto Poly Haven's CC0 2K photoscanned textures:
  - Material slot 0 ('bark'): pine_bark_diff_2k / nor_dx / arm
  - Material slot 1 ('twig'): fir_tree_01_twig_diff_2k / alpha / nor_dx / arm

Unlike plantation pole trees (bare for the first 12m), these match the iconic
1755 Eastern woodland spruces in Gemini_Generated_Image.jpeg: lush, layered,
gently drooping dark-green evergreen boughs sweeping from ~1.8m to 15m spire tip.
"""

from __future__ import annotations

import math
import random
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = PROJECT_ROOT / "Content" / "Frontier1755" / "Art" / "CC0_Source" / "GeneratedTrees"

# Exact UV bounding boxes of the 4 richest spruce-branch sprites inside fir_tree_01_twig_diff_2k.jpg
# (UV origin bottom-left in OBJ; verified directly from fir_tree_01_twig_alpha_2k.png!)
# Note: in PNG top-down Y, bottom-left OBJ V = 1.0 - y_png.
SPRUCE_BRANCH_UVS = [
    # Large bottom-center lush bough (png x: 0.30..0.64, png y: 0.48..0.84 -> v: 0.16..0.52)
    (0.30, 0.16, 0.64, 0.52),
    # Large bottom-right lush bough (png x: 0.63..0.96, png y: 0.53..0.85 -> v: 0.15..0.47)
    (0.63, 0.15, 0.96, 0.47),
    # Top-right forked bough (png x: 0.66..0.95, png y: 0.10..0.43 -> v: 0.57..0.90)
    (0.66, 0.57, 0.95, 0.90),
    # Top-left bough (png x: 0.19..0.43, png y: 0.12..0.41 -> v: 0.59..0.88)
    (0.19, 0.59, 0.43, 0.88),
]


def generate_spruce_obj(out_path: Path, seed: int, height_cm: float, base_radius_cm: float) -> None:
    rng = random.Random(seed)
    verts: list[tuple[float, float, float]] = []
    uvs: list[tuple[float, float]] = []
    faces_bark: list[tuple[tuple[int, int], ...]] = []
    faces_twig: list[tuple[tuple[int, int], ...]] = []

    def add_v(x: float, y: float, z: float) -> int:
        verts.append((x, y, z))
        return len(verts)

    def add_uv(u: float, v: float) -> int:
        uvs.append((u, v))
        return len(uvs)

    # 1. Tapering, organically curved trunk (Z-up in OBJ -> UE5 Z-up)
    rings = 14
    segs = 10
    lean_x = rng.uniform(-18.0, 18.0)
    lean_y = rng.uniform(-18.0, 18.0)

    ring_v_idx: list[list[int]] = []
    ring_uv_idx: list[list[int]] = []

    for r in range(rings + 1):
        t = r / rings
        z = -25.0 + t * (height_cm + 25.0)
        # Flared root collar at bottom, smooth taper to spire tip
        flare = 1.45 if t < 0.08 else 1.0
        rad = max(2.2, base_radius_cm * flare * ((1.0 - t) ** 0.88))
        cx = lean_x * (t * t)
        cy = lean_y * (t * t)

        rv = []
        ruv = []
        for s in range(segs + 1):
            ang = (s / segs) * math.tau
            jitter = 1.0 + 0.08 * math.sin(ang * 3.0 + r * 1.7)
            vx = cx + math.cos(ang) * rad * jitter
            vy = cy + math.sin(ang) * rad * jitter
            rv.append(add_v(vx, vy, z))
            ruv.append(add_uv((s / segs) * 2.0, t * 8.0))
        ring_v_idx.append(rv)
        ring_uv_idx.append(ruv)

    for r in range(rings):
        for s in range(segs):
            v00 = (ring_v_idx[r][s], ring_uv_idx[r][s])
            v10 = (ring_v_idx[r][s + 1], ring_uv_idx[r][s + 1])
            v11 = (ring_v_idx[r + 1][s + 1], ring_uv_idx[r + 1][s + 1])
            v01 = (ring_v_idx[r + 1][s], ring_uv_idx[r + 1][s])
            faces_bark.append((v00, v10, v11))
            faces_bark.append((v00, v11, v01))

    # 2. Dense layered conical whorls of curved, drooping spruce bough cards
    # Sweeps from 13% height (~1.9m) all the way to 99% spire tip!
    num_tiers = 22
    for tier in range(num_tiers):
        u_tier = tier / (num_tiers - 1)  # 0 at lower skirt -> 1 at top spire
        t_height = 0.13 + u_tier * 0.85
        z_base = t_height * height_cm
        cx = lean_x * (t_height * t_height)
        cy = lean_y * (t_height * t_height)

        # Classic conical spruce silhouette: wide lush lower skirt tapering gracefully to a pointed crown
        # Slight fullness bulge at lower-mid canopy + irregular organic variation
        crown_profile = ((1.0 - u_tier) ** 0.82) * (1.0 + 0.14 * math.sin(u_tier * math.pi))
        bough_len = max(48.0, height_cm * 0.26 * crown_profile)
        bough_width = bough_len * rng.uniform(0.72, 0.92)

        # More boughs per tier in lower/mid canopy for rich, non-transparent conical silhouette
        boughs_in_tier = max(4, int(round(10 - u_tier * 5)))
        tier_angle_offset = tier * 0.73 + rng.uniform(-0.2, 0.2)

        for b_idx in range(boughs_in_tier):
            ang = tier_angle_offset + (b_idx / boughs_in_tier) * math.tau + rng.uniform(-0.18, 0.18)
            dir_x = math.cos(ang)
            dir_y = math.sin(ang)
            side_x = -dir_y
            side_y = dir_x

            # Droop angle: lower boughs droop downward gently (-22°), upper boughs lift slightly (+12°)
            droop_z = bough_len * (-0.34 * (1.0 - u_tier) + 0.18 * u_tier + rng.uniform(-0.06, 0.06))
            # Mid-rib arch & tip curl (curved 3x2 bough card instead of flat quad!)
            u0, v0, u1, v1 = SPRUCE_BRANCH_UVS[(tier + b_idx) % len(SPRUCE_BRANCH_UVS)]
            um = 0.5 * (u0 + u1)
            vm = 0.5 * (v0 + v1)

            z0 = z_base + rng.uniform(-22.0, 22.0)
            # Create TWO crossed curved cards per bough (horizontal fan + pitched V-ridge) for 3D volume from every angle!
            for card_tilt in (0.0, 0.55):
                # 3 rows along length (base, mid, tip) x 3 cols across width (left, center, right)
                grid_v: list[list[int]] = []
                grid_uv: list[list[int]] = []
                len_fracs = (0.0, 0.52, 1.0)
                v_coords = (v0, vm, v1)
                w_fracs = (-0.5, 0.0, 0.5)
                u_coords = (u0, um, u1)

                for li, lf in enumerate(len_fracs):
                    row_v = []
                    row_uv = []
                    dist = 8.0 + lf * bough_len
                    # Natural sag in middle, gentle upturn at tip like real Eastern spruce
                    sag = droop_z * (lf ** 1.15) + (14.0 if li == 2 else 0.0) * (1.0 - u_tier * 0.5)
                    # Width tapers slightly at base and tip
                    w_local = bough_width * (0.45 if li == 0 else (1.05 if li == 1 else 0.65))
                    for wi, wf in enumerate(w_fracs):
                        lateral = wf * w_local
                        # V-cupping for 3D bough volume + cross-card tilt
                        z_cup = (abs(wf) * -18.0) if card_tilt == 0.0 else (wf * w_local * 0.58)
                        lat_scale = 1.0 if card_tilt == 0.0 else 0.72
                        px = cx + dir_x * dist + side_x * (lateral * lat_scale)
                        py = cy + dir_y * dist + side_y * (lateral * lat_scale)
                        pz = z0 + sag + z_cup
                        row_v.append(add_v(px, py, pz))
                        row_uv.append(add_uv(u_coords[wi], v_coords[li]))
                    grid_v.append(row_v)
                    grid_uv.append(row_uv)

                for li in range(2):
                    for wi in range(2):
                        p00 = (grid_v[li][wi], grid_uv[li][wi])
                        p10 = (grid_v[li][wi + 1], grid_uv[li][wi + 1])
                        p11 = (grid_v[li + 1][wi + 1], grid_uv[li + 1][wi + 1])
                        p01 = (grid_v[li + 1][wi], grid_uv[li + 1][wi])
                        faces_twig.append((p00, p10, p11))
                        faces_twig.append((p00, p11, p01))

    # Write Wavefront OBJ in direct UE5 Z-up coordinates (UE5 Interchange OBJ importer preserves Z-up!)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    lines = [
        f"# Frontier1755 Full-Skirted Eastern Spruce ({out_path.stem})",
        f"o {out_path.stem}",
    ]
    for x, y, z in verts:
        lines.append(f"v {x:.2f} {y:.2f} {z:.2f}")
    for u, v in uvs:
        lines.append(f"vt {u:.4f} {v:.4f}")

    lines.append("usemtl spruce_bark")
    for a, b, c in faces_bark:
        lines.append(f"f {a[0]}/{a[1]} {b[0]}/{b[1]} {c[0]}/{c[1]}")

    lines.append("usemtl spruce_twig")
    for a, b, c in faces_twig:
        lines.append(f"f {a[0]}/{a[1]} {b[0]}/{b[1]} {c[0]}/{c[1]}")

    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Generated {out_path.name}: {len(verts)} verts, {len(faces_bark) + len(faces_twig)} tris")


def main() -> int:
    generate_spruce_obj(OUT_DIR / "SM_Frontier_Spruce_A.obj", seed=1755, height_cm=1450.0, base_radius_cm=26.0)
    generate_spruce_obj(OUT_DIR / "SM_Frontier_Spruce_B.obj", seed=1756, height_cm=1650.0, base_radius_cm=30.0)
    generate_spruce_obj(OUT_DIR / "SM_Frontier_Spruce_C.obj", seed=1757, height_cm=1250.0, base_radius_cm=22.0)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
