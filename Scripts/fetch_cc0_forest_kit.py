#!/usr/bin/env python3
"""
Frontier1755 — Curated CC0 Forest Asset Kit Fetcher (Poly Haven API)

Downloads 100% CC0 (Public Domain) photoscanned 3D models (.fbx + 2K PBR maps),
seamless 2K PBR terrain/material textures (DirectX normal maps for UE5), and a
2K forest HDRI matching the visual target in Gemini_Generated_Image.jpeg.

Outputs:
  Content/Frontier1755/Art/CC0_Source/Models/<asset_id>/
  Content/Frontier1755/Art/CC0_Source/Textures/<asset_id>/
  Content/Frontier1755/Art/CC0_Source/HDRI/misty_pines_2k.hdr
  Content/Frontier1755/Art/CC0_Source/asset_manifest.json
  docs/CC0_ASSET_LICENSES.md
"""

from __future__ import annotations

import concurrent.futures
import hashlib
import json
import os
import sys
import urllib.request
from pathlib import Path
from typing import Any

USER_AGENT = "Frontier1755-CC0AssetFetcher/1.0"
API_BASE = "https://api.polyhaven.com"

PROJECT_ROOT = Path(__file__).resolve().parent.parent
CC0_ROOT = PROJECT_ROOT / "Content" / "Frontier1755" / "Art" / "CC0_Source"
DOCS_DIR = PROJECT_ROOT / "docs"

# Curated 100% CC0 3D models matching Frontier1755's 1755 woodland clearing
CURATED_MODELS = [
    {"id": "fir_tree_01", "role": "canopy_spruce", "foliage": True},
    {"id": "pine_tree_01", "role": "canopy_pine", "foliage": True},
    {"id": "fir_sapling_medium", "role": "sapling_spruce", "foliage": True},
    {"id": "fern_02", "role": "fern_cluster", "foliage": True},
    {"id": "shrub_01", "role": "woodland_shrub", "foliage": True},
    {"id": "grass_medium_01", "role": "forest_grass", "foliage": True},
    {"id": "moss_01", "role": "moss_patch", "foliage": True},
    {"id": "rock_moss_set_01", "role": "mossy_boulder_a", "foliage": False},
    {"id": "rock_moss_set_02", "role": "mossy_boulder_b", "foliage": False},
    {"id": "boulder_01", "role": "granite_boulder", "foliage": False},
    {"id": "stone_01", "role": "campfire_stone", "foliage": False},
    {"id": "dead_tree_trunk", "role": "fallen_log_a", "foliage": False},
    {"id": "dead_tree_trunk_02", "role": "fallen_log_b", "foliage": False},
    {"id": "dry_branches_medium_01", "role": "campfire_sticks_debris", "foliage": False},
]

# Curated 100% CC0 2K PBR seamless textures for Landscape Auto-Material & Props
CURATED_TEXTURES = [
    {"id": "forest_ground_04", "role": "landscape_forest_floor"},
    {"id": "forest_leaves_04", "role": "landscape_leaf_litter"},
    {"id": "brown_mud_leaves_01", "role": "landscape_mud_bank"},
    {"id": "river_small_rocks", "role": "landscape_creek_bed"},
    {"id": "mossy_rock", "role": "detail_mossy_rock"},
    {"id": "pine_bark", "role": "detail_pine_bark"},
    {"id": "brown_leather", "role": "character_leather"},
]

CURATED_HDRI = {"id": "misty_pines", "role": "skylight_forest_hdri"}

TARGET_RES = "2k"


def api_get_json(url: str) -> dict[str, Any]:
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(req, timeout=30) as resp:
        return json.loads(resp.read().decode("utf-8"))


def md5_file(path: Path) -> str:
    h = hashlib.md5()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def download_file(url: str, dest: Path, expected_md5: str | None = None) -> tuple[Path, int, bool]:
    dest.parent.mkdir(parents=True, exist_ok=True)
    if dest.exists() and expected_md5 and md5_file(dest) == expected_md5:
        return dest, dest.stat().st_size, False

    tmp = dest.with_suffix(dest.suffix + ".part")
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(req, timeout=120) as resp, tmp.open("wb") as out:
        while True:
            chunk = resp.read(1 << 18)
            if not chunk:
                break
            out.write(chunk)

    if expected_md5 and md5_file(tmp) != expected_md5:
        tmp.unlink(missing_ok=True)
        raise RuntimeError(f"MD5 mismatch for {url}")

    tmp.replace(dest)
    return dest, dest.stat().st_size, True


def pick_res(node: dict[str, Any], preferred: tuple[str, ...] = ("2k", "1k", "4k")) -> str | None:
    for r in preferred:
        if r in node:
            return r
    return next(iter(node.keys()), None)


def pick_image_entry(res_node: dict[str, Any], prefer_png: bool = False) -> tuple[str, dict[str, Any]] | None:
    order = ("png", "jpg", "exr") if prefer_png else ("jpg", "png", "exr")
    for fmt in order:
        if fmt in res_node and isinstance(res_node[fmt], dict) and "url" in res_node[fmt]:
            return fmt, res_node[fmt]
    return None


def collect_model_downloads(asset_id: str, files_json: dict[str, Any]) -> tuple[list[tuple[str, Path, str | None]], dict[str, Any]]:
    tasks: list[tuple[str, Path, str | None]] = []
    out_dir = CC0_ROOT / "Models" / asset_id
    entry: dict[str, Any] = {"id": asset_id, "fbx": None, "textures": {}}

    fbx_root = files_json.get("fbx", {})
    res = pick_res(fbx_root, (TARGET_RES, "1k", "4k"))
    if not res or "fbx" not in fbx_root[res]:
        raise RuntimeError(f"No FBX available for {asset_id}")

    fbx_info = fbx_root[res]["fbx"]
    fbx_name = Path(fbx_info["url"]).name
    fbx_dest = out_dir / fbx_name
    tasks.append((fbx_info["url"], fbx_dest, fbx_info.get("md5")))
    entry["fbx"] = str(fbx_dest.relative_to(PROJECT_ROOT)).replace("\\", "/")

    # Download FBX companion textures (keeps relative textures/ folder intact for UE5 FBX importer)
    # Skip massive EXRs if we will pull cleaner 2K PNG/JPG PBR maps below, except keep alpha/diff/rough/nor
    for rel_path, inc_info in fbx_info.get("include", {}).items():
        if rel_path.lower().endswith(".exr"):
            # We'll pull explicit PNG/JPG maps (including DirectX nor_dx) right below so UE5 imports cleanly
            continue
        inc_dest = out_dir / rel_path
        tasks.append((inc_info["url"], inc_dest, inc_info.get("md5")))

    # Explicitly pull UE5-ready 2K PNG/JPG maps (DirectX normal nor_dx, Diffuse, ARM, Rough, Alpha/Mask)
    tex_dir = out_dir / "textures"
    for map_key, map_val in files_json.items():
        if map_key in ("blend", "gltf", "usd", "fbx", "mtlx") or not isinstance(map_val, dict):
            continue
        lk = map_key.lower()
        # Only pull maps Unreal needs (skip nor_gl and disp to keep repo lean)
        want = (
            "diff" in lk
            or "nor_dx" in lk
            or lk.endswith("arm")
            or lk == "arm"
            or "rough" in lk
            or "alpha" in lk
            or "mask" in lk
            or lk == "ao"
        )
        if not want:
            continue
        m_res = pick_res(map_val, (TARGET_RES, "1k", "4k"))
        if not m_res:
            continue
        prefer_png = ("alpha" in lk or "mask" in lk or "nor_dx" in lk or "arm" in lk)
        picked = pick_image_entry(map_val[m_res], prefer_png=prefer_png)
        if not picked:
            continue
        fmt, info = picked
        if fmt == "exr":
            continue
        fname = Path(info["url"]).name
        dest = tex_dir / fname
        tasks.append((info["url"], dest, info.get("md5")))
        entry["textures"][map_key] = str(dest.relative_to(PROJECT_ROOT)).replace("\\", "/")

    return tasks, entry


def collect_texture_downloads(asset_id: str, files_json: dict[str, Any]) -> tuple[list[tuple[str, Path, str | None]], dict[str, Any]]:
    tasks: list[tuple[str, Path, str | None]] = []
    out_dir = CC0_ROOT / "Textures" / asset_id
    entry: dict[str, Any] = {"id": asset_id, "maps": {}}

    wanted_maps = [
        ("Diffuse", False),
        ("nor_dx", True),
        ("arm", True),
        ("Rough", False),
        ("AO", False),
        ("Displacement", True),
    ]
    for map_key, prefer_png in wanted_maps:
        node = files_json.get(map_key)
        if not isinstance(node, dict):
            continue
        m_res = pick_res(node, (TARGET_RES, "1k", "4k"))
        if not m_res:
            continue
        picked = pick_image_entry(node[m_res], prefer_png=prefer_png)
        if not picked:
            continue
        fmt, info = picked
        if fmt == "exr":
            continue
        fname = Path(info["url"]).name
        dest = out_dir / fname
        tasks.append((info["url"], dest, info.get("md5")))
        entry["maps"][map_key] = str(dest.relative_to(PROJECT_ROOT)).replace("\\", "/")

    return tasks, entry


def main() -> int:
    CC0_ROOT.mkdir(parents=True, exist_ok=True)
    DOCS_DIR.mkdir(parents=True, exist_ok=True)

    all_tasks: list[tuple[str, Path, str | None]] = []
    manifest: dict[str, Any] = {
        "license": "CC0 1.0 Universal (Public Domain)",
        "source": "https://polyhaven.com",
        "resolution": TARGET_RES,
        "models": [],
        "textures": [],
        "hdri": {},
    }
    license_rows: list[tuple[str, str, str, str]] = []

    print("[1/3] Querying Poly Haven CC0 file manifests...")
    for item in CURATED_MODELS:
        aid = item["id"]
        files_json = api_get_json(f"{API_BASE}/files/{aid}")
        tasks, entry = collect_model_downloads(aid, files_json)
        entry["role"] = item["role"]
        entry["foliage"] = item["foliage"]
        manifest["models"].append(entry)
        all_tasks.extend(tasks)
        license_rows.append((aid, "3D Model", item["role"], f"https://polyhaven.com/a/{aid}"))

    for item in CURATED_TEXTURES:
        aid = item["id"]
        files_json = api_get_json(f"{API_BASE}/files/{aid}")
        tasks, entry = collect_texture_downloads(aid, files_json)
        entry["role"] = item["role"]
        manifest["textures"].append(entry)
        all_tasks.extend(tasks)
        license_rows.append((aid, "PBR Texture Set", item["role"], f"https://polyhaven.com/a/{aid}"))

    # HDRI
    hdri_id = CURATED_HDRI["id"]
    hdri_json = api_get_json(f"{API_BASE}/files/{hdri_id}")
    hdri_info = hdri_json["hdri"][TARGET_RES]["hdr"]
    hdri_dest = CC0_ROOT / "HDRI" / Path(hdri_info["url"]).name
    all_tasks.append((hdri_info["url"], hdri_dest, hdri_info.get("md5")))
    manifest["hdri"] = {
        "id": hdri_id,
        "role": CURATED_HDRI["role"],
        "file": str(hdri_dest.relative_to(PROJECT_ROOT)).replace("\\", "/"),
    }
    license_rows.append((hdri_id, "HDRI Sky", CURATED_HDRI["role"], f"https://polyhaven.com/a/{hdri_id}"))

    # Deduplicate tasks by destination path
    dedup: dict[Path, tuple[str, Path, str | None]] = {}
    for url, dest, md5 in all_tasks:
        dedup[dest] = (url, dest, md5)
    unique_tasks = list(dedup.values())

    print(f"[2/3] Downloading {len(unique_tasks)} CC0 files (6 parallel workers, MD5 verified)...")
    total_bytes = 0
    downloaded_count = 0
    cached_count = 0

    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
        futs = {pool.submit(download_file, url, dest, md5): dest for url, dest, md5 in unique_tasks}
        for fut in concurrent.futures.as_completed(futs):
            dest, size, was_downloaded = fut.result()
            total_bytes += size
            if was_downloaded:
                downloaded_count += 1
            else:
                cached_count += 1
            if (downloaded_count + cached_count) % 15 == 0 or (downloaded_count + cached_count) == len(unique_tasks):
                print(f"  Progress: {downloaded_count + cached_count}/{len(unique_tasks)} files ({total_bytes / (1024 * 1024):.1f} MB)")

    manifest_path = CC0_ROOT / "asset_manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    # Generate CC0 license documentation
    lines = [
        "# Frontier1755 — Open-Source CC0 Asset Licenses",
        "",
        "All third-party environment 3D models, PBR textures, and forest HDRI files in",
        "`Content/Frontier1755/Art/CC0_Source/` were fetched from **Poly Haven** under the",
        "**CC0 1.0 Universal (Public Domain Dedication)** license (`https://polyhaven.com/license`).",
        "No attribution is legally required, and commercial/game use is unrestricted.",
        "",
        "| Asset ID | Type | Frontier1755 Role | Source URL | License |",
        "| :--- | :--- | :--- | :--- | :--- |",
    ]
    for aid, atype, role, url in license_rows:
        lines.append(f"| `{aid}` | {atype} | `{role}` | {url} | CC0 1.0 |")
    lines.append("")
    (DOCS_DIR / "CC0_ASSET_LICENSES.md").write_text("\n".join(lines), encoding="utf-8")

    print(
        f"[3/3] Done! Downloaded {downloaded_count} new files, {cached_count} already cached "
        f"({total_bytes / (1024 * 1024):.1f} MB total)."
    )
    print(f"Manifest written to: {manifest_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
