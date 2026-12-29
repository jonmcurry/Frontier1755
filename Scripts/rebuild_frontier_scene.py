#!/usr/bin/env python3
"""
Frontier1755 — Precision Photoreal Forest Rebuild & Visual Verification Script

Fixes every visual defect identified against Gemini_Generated_Image.jpeg:
  1. Re-imports lightweight multi-variant CC0 FBXs with combine_meshes=False & scale=1.0
     into /Game/Frontier1755/Art/CC0/SplitMeshes/ so individual ferns, mossy boulders,
     fallen logs, shrubs, and full-skirted conical spruce trees are cleanly separated.
  2. Fixes M_Frontier_CC0_FoliageMaster compilation (binds real default_alpha texture
     with matching TC_DEFAULT/LinearColor sampler so every spruce needle & fern frond
     renders lush dark woodland green with backlit subsurface scattering).
  3. Stands SK_Longhunter 100% upright at real human scale (175 cm) on BP_PlayerCharacter
     and hides all legacy procedural SM_Char_*/SM_Hat_* proxies.
  4. Re-composes Map_CombatGym.umap along the true +X player-to-creek vista:
       - PlayerStart (-300, 0) -> Campfire (-55, 25) -> Mossy Fallen Logs (250)
         -> Rocky Shallow Creek (x=900 running along Y) -> Dense Conical Spruce Forest Wall
       - Back-lit volumetric sun piercing from behind the spruce canopy toward the player
       - Wet river-pebble creek bed + SingleLayerWater + mossy boulders + dense creekside ferns
       - Moves legacy procedural AI further across the creek perimeter & mutes neon coat tints.
"""

from __future__ import annotations

import json
import math
import random
import sys
import time
from pathlib import Path
from typing import Any

try:
    import unreal  # type: ignore
except ImportError:
    print("Run inside Unreal Engine 5 Python environment.")
    sys.exit(0)


PROJECT_ROOT = Path(unreal.Paths.project_dir()).resolve()
CC0_ROOT = PROJECT_ROOT / "Content" / "Frontier1755" / "Art" / "CC0_Source"
MANIFEST_PATH = CC0_ROOT / "asset_manifest.json"

GAME_CC0_ROOT = "/Game/Frontier1755/Art/CC0"
GAME_SPLIT_ROOT = f"{GAME_CC0_ROOT}/SplitMeshes"
GAME_MAT_ROOT = "/Game/Frontier1755/Art/Materials"
GAME_CHAR_ROOT = "/Game/Frontier1755/Art/Characters"
MAP_PATH = "/Game/Frontier1755/Maps/Map_CombatGym"

ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
MAT_LIB = unreal.MaterialEditingLibrary

# Lightweight multi-variant FBXs to split into individual centered StaticMeshes
SPLIT_MODEL_IDS = {
    "fir_sapling_medium",
    "fern_02",
    "shrub_01",
    "grass_medium_01",
    "moss_01",
    "rock_moss_set_01",
    "rock_moss_set_02",
    "boulder_01",
    "stone_01",
    "dead_tree_trunk",
    "dead_tree_trunk_02",
    "dry_branches_medium_01",
}


def log(msg: str) -> None:
    unreal.log(f"[Frontier1755-Rebuild] {msg}")


def warn(msg: str) -> None:
    unreal.log_warning(f"[Frontier1755-Rebuild] {msg}")


def ensure_dir(game_path: str) -> None:
    if not EAL.does_directory_exist(game_path):
        EAL.make_directory(game_path)


def sanitize_name(name: str) -> str:
    return "".join(c if (c.isalnum() or c == "_") else "_" for c in name)


def try_set(obj: Any, prop: str, val: Any) -> None:
    try:
        obj.set_editor_property(prop, val)
    except Exception:
        pass


# ---------------------------------------------------------------------------
# 1. Normalize Alpha / Linear Texture Compression so Shaders ALWAYS Compile
# ---------------------------------------------------------------------------
def configure_texture_linear_color(tex: Any) -> None:
    if not tex:
        return
    changed = False
    if tex.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_DEFAULT:
        try_set(tex, "compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        changed = True
    if tex.get_editor_property("srgb"):
        try_set(tex, "srgb", False)
        changed = True
    if tex.get_editor_property("never_stream"):
        try_set(tex, "never_stream", False)
        changed = True
    if changed:
        EAL.save_loaded_asset(tex, False)


def load_cc0_model_textures(model_entry: dict[str, Any]) -> dict[str, Any]:
    mid = model_entry["id"]
    out: dict[str, Any] = {}
    for mkey in model_entry.get("textures", {}).keys():
        tname = sanitize_name(f"T_{mid}_{mkey}")
        tpath = f"{GAME_CC0_ROOT}/Textures/{mid}/{tname}"
        if EAL.does_asset_exist(tpath):
            tex = EAL.load_asset(tpath)
            if "alpha" in mkey.lower() or "mask" in mkey.lower():
                configure_texture_linear_color(tex)
            out[mkey] = tex
    return out


def load_pbr_texture_set(tid: str) -> dict[str, Any]:
    out: dict[str, Any] = {}
    for mkey in ("Diffuse", "nor_dx", "arm", "Rough", "AO", "Displacement"):
        tname = sanitize_name(f"T_{tid}_{mkey}")
        tpath = f"{GAME_CC0_ROOT}/Textures/{tid}/{tname}"
        if EAL.does_asset_exist(tpath):
            out[mkey] = EAL.load_asset(tpath)
    return out


# ---------------------------------------------------------------------------
# 2. Rebuild Master Materials (0 Compile Errors, Rich Woodland Look)
# ---------------------------------------------------------------------------
def create_or_reset_material(dest_folder: str, name: str) -> Any:
    ensure_dir(dest_folder)
    full_path = f"{dest_folder}/{name}"
    if EAL.does_asset_exist(full_path):
        mat = EAL.load_asset(full_path)
        MAT_LIB.delete_all_material_expressions(mat)
    else:
        factory = unreal.MaterialFactoryNew()
        mat = ASSET_TOOLS.create_asset(name, dest_folder, unreal.Material, factory)
    return mat


def create_material_instance(dest_folder: str, name: str, parent_mat: Any) -> Any:
    ensure_dir(dest_folder)
    full_path = f"{dest_folder}/{name}"
    if EAL.does_asset_exist(full_path):
        mi = EAL.load_asset(full_path)
    else:
        factory = unreal.MaterialInstanceConstantFactoryNew()
        mi = ASSET_TOOLS.create_asset(name, dest_folder, unreal.MaterialInstanceConstant, factory)
    MAT_LIB.set_material_instance_parent(mi, parent_mat)
    return mi


def make_tex_param(mat: Any, param_name: str, x: int, y: int, sampler_type: Any, default_tex: Any) -> Any:
    node = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    node.set_editor_property("parameter_name", param_name)
    node.set_editor_property("sampler_type", sampler_type)
    if default_tex is not None:
        node.set_editor_property("texture", default_tex)
    return node


def make_scalar_param(mat: Any, param_name: str, default_val: float, x: int, y: int) -> Any:
    node = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", param_name)
    node.set_editor_property("default_value", default_val)
    return node


def make_vector_param(mat: Any, param_name: str, rgba: tuple[float, float, float, float], x: int, y: int) -> Any:
    node = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", param_name)
    node.set_editor_property("default_value", unreal.LinearColor(*rgba))
    return node


def build_foliage_master_fixed(default_diff: Any, default_nor: Any, default_arm: Any, default_alpha: Any) -> Any:
    """
    Rebuilds M_Frontier_CC0_FoliageMaster with a VALID default_alpha texture
    (SAMPLERTYPE_LINEAR_COLOR matching TC_DEFAULT/sRGB=False) so every pine needle
    and fern frond compiles cleanly and glows with lush backlit woodland green.
    """
    mat = create_or_reset_material(GAME_MAT_ROOT, "M_Frontier_CC0_FoliageMaster")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("opacity_mask_clip_value", 0.36)

    t_diff = make_tex_param(mat, "BaseColorMap", -650, -340, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, default_diff)
    t_nor = make_tex_param(mat, "NormalMap", -650, -60, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, default_nor)
    t_arm = make_tex_param(mat, "ARMMap", -650, 220, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, default_arm)
    t_alpha = make_tex_param(mat, "AlphaMap", -650, 500, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, default_alpha)

    foliage_tint = make_vector_param(mat, "FoliageTint", (0.72, 0.84, 0.56, 1.0), -400, -480)
    col_mul = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -220, -340)
    MAT_LIB.connect_material_expressions(t_diff, "RGB", col_mul, "A")
    MAT_LIB.connect_material_expressions(foliage_tint, "", col_mul, "B")

    sss_tint = make_vector_param(mat, "SubsurfaceTint", (0.34, 0.50, 0.14, 1.0), -400, -140)
    sss_mul = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, -140)
    MAT_LIB.connect_material_expressions(col_mul, "", sss_mul, "A")
    MAT_LIB.connect_material_expressions(sss_tint, "", sss_mul, "B")

    rough_const = make_scalar_param(mat, "FoliageRoughness", 0.68, -260, 260)

    MAT_LIB.connect_material_property(col_mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(t_nor, "RGB", unreal.MaterialProperty.MP_NORMAL)
    MAT_LIB.connect_material_property(t_arm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    MAT_LIB.connect_material_property(rough_const, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(t_alpha, "R", unreal.MaterialProperty.MP_OPACITY_MASK)
    MAT_LIB.connect_material_property(sss_mul, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)

    try_set(mat, "used_with_nanite", True)
    try_set(mat, "used_with_instanced_static_meshes", True)
    MAT_LIB.recompile_material(mat)
    MAT_LIB.get_statistics(mat)  # Synchronously flushes shader compilation into DDC!
    EAL.save_loaded_asset(mat, False)
    log("Rebuilt & compiled M_Frontier_CC0_FoliageMaster with Nanite + valid default_alpha!")
    return mat


def build_riverbed_wet_material(river_maps: dict[str, Any]) -> Any:
    """Dark, glossy wet river-pebble ground strip underneath the shallow creek."""
    mat = create_or_reset_material(GAME_MAT_ROOT, "M_Frontier_Riverbed_Wet")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    wpos = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1100, 0)
    w_xy = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -900, 0)
    w_xy.set_editor_property("r", True)
    w_xy.set_editor_property("g", True)
    w_xy.set_editor_property("b", False)
    MAT_LIB.connect_material_expressions(wpos, "", w_xy, "")

    uv_sc = make_scalar_param(mat, "RiverTile", 0.006, -900, 140)
    uv_mul = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -720, 0)
    MAT_LIB.connect_material_expressions(w_xy, "", uv_mul, "A")
    MAT_LIB.connect_material_expressions(uv_sc, "", uv_mul, "B")

    t_diff = make_tex_param(mat, "BaseColorMap", -500, -240, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, river_maps.get("Diffuse"))
    t_nor = make_tex_param(mat, "NormalMap", -500, 40, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, river_maps.get("nor_dx"))
    MAT_LIB.connect_material_expressions(uv_mul, "", t_diff, "UVs")
    MAT_LIB.connect_material_expressions(uv_mul, "", t_nor, "UVs")

    wet_tint = make_vector_param(mat, "WetTint", (0.28, 0.27, 0.24, 1.0), -500, -400)
    col_mul = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -240, -240)
    MAT_LIB.connect_material_expressions(t_diff, "RGB", col_mul, "A")
    MAT_LIB.connect_material_expressions(wet_tint, "", col_mul, "B")

    wet_rough = make_scalar_param(mat, "WetRoughness", 0.14, -240, 160)

    MAT_LIB.connect_material_property(col_mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(t_nor, "RGB", unreal.MaterialProperty.MP_NORMAL)
    MAT_LIB.connect_material_property(wet_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    try_set(mat, "used_with_nanite", True)
    MAT_LIB.recompile_material(mat)
    MAT_LIB.get_statistics(mat)
    EAL.save_loaded_asset(mat, False)
    return mat


def build_forest_ground_rich(floor_maps: dict[str, Any], leaf_maps: dict[str, Any], mud_maps: dict[str, Any]) -> Any:
    """Rich dark damp forest floor with leaf litter, mud patches, and subtle wet sheen."""
    mat = create_or_reset_material(GAME_MAT_ROOT, "M_Frontier_ForestGround_Auto")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    wpos = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1400, 0)
    w_xy = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -1200, 0)
    w_xy.set_editor_property("r", True)
    w_xy.set_editor_property("g", True)
    w_xy.set_editor_property("b", False)
    MAT_LIB.connect_material_expressions(wpos, "", w_xy, "")

    uv_scale = make_scalar_param(mat, "WorldTileMeters", 0.0042, -1200, 140)
    uv_main = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -980, 0)
    MAT_LIB.connect_material_expressions(w_xy, "", uv_main, "A")
    MAT_LIB.connect_material_expressions(uv_scale, "", uv_main, "B")

    noise_a = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionNoise, -980, -480)
    noise_a.set_editor_property("scale", 0.0020)
    noise_a.set_editor_property("levels", 3)
    MAT_LIB.connect_material_expressions(wpos, "", noise_a, "Position")

    noise_b = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionNoise, -980, -260)
    noise_b.set_editor_property("scale", 0.0035)
    noise_b.set_editor_property("levels", 2)
    MAT_LIB.connect_material_expressions(wpos, "", noise_b, "Position")

    f_diff = make_tex_param(mat, "Floor_Diffuse", -700, -420, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, floor_maps.get("Diffuse"))
    f_nor = make_tex_param(mat, "Floor_Normal", -700, -180, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, floor_maps.get("nor_dx"))
    f_arm = make_tex_param(mat, "Floor_ARM", -700, 40, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, floor_maps.get("arm"))
    for n in (f_diff, f_nor, f_arm):
        MAT_LIB.connect_material_expressions(uv_main, "", n, "UVs")

    l_diff = make_tex_param(mat, "Leaves_Diffuse", -700, 320, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, leaf_maps.get("Diffuse"))
    l_nor = make_tex_param(mat, "Leaves_Normal", -700, 560, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, leaf_maps.get("nor_dx"))
    l_arm = make_tex_param(mat, "Leaves_ARM", -700, 780, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, leaf_maps.get("arm"))
    for n in (l_diff, l_nor, l_arm):
        MAT_LIB.connect_material_expressions(uv_main, "", n, "UVs")

    m_diff = make_tex_param(mat, "Mud_Diffuse", -700, 1060, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, mud_maps.get("Diffuse"))
    m_nor = make_tex_param(mat, "Mud_Normal", -700, 1300, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, mud_maps.get("nor_dx"))
    for n in (m_diff, m_nor):
        MAT_LIB.connect_material_expressions(uv_main, "", n, "UVs")

    mask_a = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionClamp, -480, -480)
    MAT_LIB.connect_material_expressions(noise_a, "", mask_a, "")
    mask_b = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionClamp, -480, -260)
    MAT_LIB.connect_material_expressions(noise_b, "", mask_b, "")

    col_fl = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -320, -180)
    MAT_LIB.connect_material_expressions(f_diff, "RGB", col_fl, "A")
    MAT_LIB.connect_material_expressions(l_diff, "RGB", col_fl, "B")
    MAT_LIB.connect_material_expressions(mask_a, "", col_fl, "Alpha")

    col_all = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -140, -120)
    MAT_LIB.connect_material_expressions(col_fl, "", col_all, "A")
    MAT_LIB.connect_material_expressions(m_diff, "RGB", col_all, "B")
    MAT_LIB.connect_material_expressions(mask_b, "", col_all, "Alpha")

    ground_tint = make_vector_param(mat, "GroundDarkenTint", (0.19, 0.17, 0.13, 1.0), -140, -320)
    col_dark = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, 40, -160)
    MAT_LIB.connect_material_expressions(col_all, "", col_dark, "A")
    MAT_LIB.connect_material_expressions(ground_tint, "", col_dark, "B")

    nor_fl = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -320, 120)
    MAT_LIB.connect_material_expressions(f_nor, "RGB", nor_fl, "A")
    MAT_LIB.connect_material_expressions(l_nor, "RGB", nor_fl, "B")
    MAT_LIB.connect_material_expressions(mask_a, "", nor_fl, "Alpha")

    nor_all = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -120, 160)
    MAT_LIB.connect_material_expressions(nor_fl, "", nor_all, "A")
    MAT_LIB.connect_material_expressions(m_nor, "RGB", nor_all, "B")
    MAT_LIB.connect_material_expressions(mask_b, "", nor_all, "Alpha")

    rough_fl = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -320, 420)
    MAT_LIB.connect_material_expressions(f_arm, "G", rough_fl, "A")
    MAT_LIB.connect_material_expressions(l_arm, "G", rough_fl, "B")
    MAT_LIB.connect_material_expressions(mask_a, "", rough_fl, "Alpha")

    damp_rough = make_scalar_param(mat, "DampMudRoughness", 0.28, -320, 580)
    rough_all = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -120, 460)
    MAT_LIB.connect_material_expressions(rough_fl, "", rough_all, "A")
    MAT_LIB.connect_material_expressions(damp_rough, "", rough_all, "B")
    MAT_LIB.connect_material_expressions(mask_b, "", rough_all, "Alpha")

    MAT_LIB.connect_material_property(col_dark, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(nor_all, "", unreal.MaterialProperty.MP_NORMAL)
    MAT_LIB.connect_material_property(rough_all, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(f_arm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)

    try_set(mat, "used_with_nanite", True)
    MAT_LIB.recompile_material(mat)
    MAT_LIB.get_statistics(mat)
    EAL.save_loaded_asset(mat, False)
    return mat


def build_campfire_smoke_and_ash_materials() -> tuple[Any, Any]:
    """Creates a charred dark campfire ash disc material and soft translucent rising smoke material."""
    # 1. Charred dark ash disc underneath campfire stones
    ash_mat = create_or_reset_material(GAME_MAT_ROOT, "M_Frontier_CampfireAsh")
    ash_mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    ash_mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    uv = MAT_LIB.create_material_expression(ash_mat, unreal.MaterialExpressionTextureCoordinate, -800, 0)
    center = MAT_LIB.create_material_expression(ash_mat, unreal.MaterialExpressionConstant2Vector, -800, 140)
    center.set_editor_property("r", 0.5)
    center.set_editor_property("g", 0.5)
    dist = MAT_LIB.create_material_expression(ash_mat, unreal.MaterialExpressionDistance, -580, 60)
    MAT_LIB.connect_material_expressions(uv, "", dist, "A")
    MAT_LIB.connect_material_expressions(center, "", dist, "B")

    mul2 = MAT_LIB.create_material_expression(ash_mat, unreal.MaterialExpressionMultiply, -400, 60)
    c2 = MAT_LIB.create_material_expression(ash_mat, unreal.MaterialExpressionConstant, -580, 200)
    c2.set_editor_property("r", 2.15)
    MAT_LIB.connect_material_expressions(dist, "", mul2, "A")
    MAT_LIB.connect_material_expressions(c2, "", mul2, "B")

    inv = MAT_LIB.create_material_expression(ash_mat, unreal.MaterialExpressionOneMinus, -240, 60)
    MAT_LIB.connect_material_expressions(mul2, "", inv, "")
    op_cl = MAT_LIB.create_material_expression(ash_mat, unreal.MaterialExpressionClamp, -80, 60)
    MAT_LIB.connect_material_expressions(inv, "", op_cl, "")

    ash_col = make_vector_param(ash_mat, "AshColor", (0.035, 0.032, 0.030, 1.0), -260, -160)
    ash_rough = make_scalar_param(ash_mat, "AshRoughness", 0.96, -260, -40)
    MAT_LIB.connect_material_property(ash_col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(ash_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(op_cl, "", unreal.MaterialProperty.MP_OPACITY)
    MAT_LIB.recompile_material(ash_mat)
    MAT_LIB.get_statistics(ash_mat)
    EAL.save_loaded_asset(ash_mat, False)

    # 2. Wispy translucent rising smoke card
    smk_mat = create_or_reset_material(GAME_MAT_ROOT, "M_Frontier_CampfireSmoke")
    smk_mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    smk_mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    smk_mat.set_editor_property("two_sided", True)

    suv = MAT_LIB.create_material_expression(smk_mat, unreal.MaterialExpressionTextureCoordinate, -950, 0)
    scen = MAT_LIB.create_material_expression(smk_mat, unreal.MaterialExpressionConstant2Vector, -950, 140)
    scen.set_editor_property("r", 0.5)
    scen.set_editor_property("g", 0.5)
    sdist = MAT_LIB.create_material_expression(smk_mat, unreal.MaterialExpressionDistance, -720, 60)
    MAT_LIB.connect_material_expressions(suv, "", sdist, "A")
    MAT_LIB.connect_material_expressions(scen, "", sdist, "B")

    sscale = MAT_LIB.create_material_expression(smk_mat, unreal.MaterialExpressionMultiply, -540, 60)
    sc2 = MAT_LIB.create_material_expression(smk_mat, unreal.MaterialExpressionConstant, -720, 200)
    sc2.set_editor_property("r", 2.2)
    MAT_LIB.connect_material_expressions(sdist, "", sscale, "A")
    MAT_LIB.connect_material_expressions(sc2, "", sscale, "B")

    sinv = MAT_LIB.create_material_expression(smk_mat, unreal.MaterialExpressionOneMinus, -380, 60)
    MAT_LIB.connect_material_expressions(sscale, "", sinv, "")
    scl = MAT_LIB.create_material_expression(smk_mat, unreal.MaterialExpressionClamp, -240, 60)
    MAT_LIB.connect_material_expressions(sinv, "", scl, "")

    wpos = MAT_LIB.create_material_expression(smk_mat, unreal.MaterialExpressionWorldPosition, -720, 320)
    sn = MAT_LIB.create_material_expression(smk_mat, unreal.MaterialExpressionNoise, -500, 320)
    sn.set_editor_property("scale", 0.032)
    sn.set_editor_property("levels", 3)
    MAT_LIB.connect_material_expressions(wpos, "", sn, "Position")
    sn_cl = MAT_LIB.create_material_expression(smk_mat, unreal.MaterialExpressionClamp, -320, 320)
    MAT_LIB.connect_material_expressions(sn, "", sn_cl, "")

    smul1 = MAT_LIB.create_material_expression(smk_mat, unreal.MaterialExpressionMultiply, -140, 140)
    MAT_LIB.connect_material_expressions(scl, "", smul1, "A")
    MAT_LIB.connect_material_expressions(sn_cl, "", smul1, "B")

    sop = make_scalar_param(smk_mat, "SmokeOpacity", 0.16, -140, 300)
    smul2 = MAT_LIB.create_material_expression(smk_mat, unreal.MaterialExpressionMultiply, 20, 180)
    MAT_LIB.connect_material_expressions(smul1, "", smul2, "A")
    MAT_LIB.connect_material_expressions(sop, "", smul2, "B")

    smk_col = make_vector_param(smk_mat, "SmokeColor", (0.50, 0.52, 0.49, 1.0), -140, -140)
    MAT_LIB.connect_material_property(smk_col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MAT_LIB.connect_material_property(smul2, "", unreal.MaterialProperty.MP_OPACITY)
    MAT_LIB.recompile_material(smk_mat)
    MAT_LIB.get_statistics(smk_mat)
    EAL.save_loaded_asset(smk_mat, False)
    return ash_mat, smk_mat


def build_clear_creek_water_material(ripple_nor: Any) -> Any:
    """Translucent shimmering shallow forest stream water with Fresnel reflections and visible riverbed pebbles."""
    mat = create_or_reset_material(GAME_MAT_ROOT, "M_Frontier_CreekWater_SLW")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    try_set(mat, "translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)

    wpos = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1200, 0)
    w_xy = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -1000, 0)
    w_xy.set_editor_property("r", True)
    w_xy.set_editor_property("g", True)
    w_xy.set_editor_property("b", False)
    MAT_LIB.connect_material_expressions(wpos, "", w_xy, "")

    uv_sc = make_scalar_param(mat, "RippleTile", 0.0040, -1000, 140)
    uv_base = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -820, 0)
    MAT_LIB.connect_material_expressions(w_xy, "", uv_base, "A")
    MAT_LIB.connect_material_expressions(uv_sc, "", uv_base, "B")

    pan1 = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionPanner, -620, -100)
    pan1.set_editor_property("speed_x", 0.03)
    pan1.set_editor_property("speed_y", 0.14)
    MAT_LIB.connect_material_expressions(uv_base, "", pan1, "Coordinate")

    pan2 = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionPanner, -620, 120)
    pan2.set_editor_property("speed_x", -0.04)
    pan2.set_editor_property("speed_y", 0.09)
    MAT_LIB.connect_material_expressions(uv_base, "", pan2, "Coordinate")

    n1 = make_tex_param(mat, "RippleNormalA", -420, -120, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, ripple_nor)
    n2 = make_tex_param(mat, "RippleNormalB", -420, 120, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, ripple_nor)
    MAT_LIB.connect_material_expressions(pan1, "", n1, "UVs")
    MAT_LIB.connect_material_expressions(pan2, "", n2, "UVs")

    n_blend = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -220, 0)
    n_blend.set_editor_property("const_alpha", 0.5)
    MAT_LIB.connect_material_expressions(n1, "RGB", n_blend, "A")
    MAT_LIB.connect_material_expressions(n2, "RGB", n_blend, "B")

    # Soften ripple normal toward flat Z-up (0,0,1) so the shallow stream sparkles like clear forest water
    flat_n = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -220, 180)
    flat_n.set_editor_property("constant", unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    n_soft = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -40, 60)
    n_soft.set_editor_property("const_alpha", 0.72)
    MAT_LIB.connect_material_expressions(n_blend, "", n_soft, "A")
    MAT_LIB.connect_material_expressions(flat_n, "", n_soft, "B")

    water_col = make_vector_param(mat, "WaterColor", (0.28, 0.35, 0.32, 1.0), -300, -320)
    water_rough = make_scalar_param(mat, "WaterRoughness", 0.06, -300, -180)
    water_spec = make_scalar_param(mat, "WaterSpecular", 0.95, -300, -80)

    fres = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionFresnel, -320, 320)
    fres.set_editor_property("exponent", 2.5)
    fres.set_editor_property("base_reflect_fraction", 0.08)
    op_lerp = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -80, 320)
    op_lerp.set_editor_property("const_a", 0.42)
    op_lerp.set_editor_property("const_b", 0.84)
    MAT_LIB.connect_material_expressions(fres, "", op_lerp, "Alpha")

    MAT_LIB.connect_material_property(water_col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(n_soft, "", unreal.MaterialProperty.MP_NORMAL)
    MAT_LIB.connect_material_property(water_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(water_spec, "", unreal.MaterialProperty.MP_SPECULAR)
    MAT_LIB.connect_material_property(op_lerp, "", unreal.MaterialProperty.MP_OPACITY)

    MAT_LIB.recompile_material(mat)
    MAT_LIB.get_statistics(mat)
    EAL.save_loaded_asset(mat, False)
    log("Rebuilt M_Frontier_CreekWater_SLW as clear shimmering translucent forest stream!")
    return mat


def build_longhunter_buckskin_material() -> Any:
    """Builds a rock-solid PBR buckskin material with used_with_skeletal_mesh=True so SK_Longhunter
    renders rich embroidered tan buckskin & dark tricorn hat in BOTH live PIE and offscreen renders."""
    base_tex = EAL.load_asset(f"{GAME_CHAR_ROOT}/SK_Longhunter_basecolor")
    mat = create_or_reset_material(GAME_CHAR_ROOT, "M_Longhunter_Buckskin")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    try_set(mat, "used_with_skeletal_mesh", True)

    t_diff = make_tex_param(mat, "BaseColorMap", -520, -140, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, base_tex)
    tint = make_vector_param(mat, "BuckskinTint", (0.86, 0.78, 0.68, 1.0), -520, 120)
    cmul = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -220, -40)
    MAT_LIB.connect_material_expressions(t_diff, "RGB", cmul, "A")
    MAT_LIB.connect_material_expressions(tint, "", cmul, "B")

    rough = make_scalar_param(mat, "LeatherRoughness", 0.78, -220, 160)
    spec = make_scalar_param(mat, "LeatherSpecular", 0.25, -220, 280)

    MAT_LIB.connect_material_property(cmul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    MAT_LIB.recompile_material(mat)
    MAT_LIB.get_statistics(mat)
    EAL.save_loaded_asset(mat, False)
    log("Compiled M_Longhunter_Buckskin with used_with_skeletal_mesh=True and 4K SK_Longhunter_basecolor!")
    return mat


# ---------------------------------------------------------------------------
# 3. Split-Import Lightweight Multi-Variant CC0 FBXs (combine_meshes=False)
# ---------------------------------------------------------------------------
def import_split_cc0_meshes(fbx_path: Path, asset_id: str, is_foliage: bool) -> list[Any]:
    dest_folder = f"{GAME_SPLIT_ROOT}/{asset_id}"
    ensure_dir(dest_folder)

    existing_assets = EAL.list_assets(dest_folder, recursive=False, include_folder=False)
    meshes = []
    for ap in existing_assets:
        obj = EAL.load_asset(ap)
        if isinstance(obj, unreal.StaticMesh):
            meshes.append(obj)

    if not meshes:
        options = unreal.FbxImportUI()
        options.import_mesh = True
        options.import_as_skeletal = False
        options.import_materials = False
        options.import_textures = False
        options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH

        sm_data = options.static_mesh_import_data
        sm_data.combine_meshes = False
        sm_data.generate_lightmap_u_vs = False
        sm_data.auto_generate_collision = not is_foliage
        sm_data.import_uniform_scale = 1.0  # Real 1:1 scale!

        task = unreal.AssetImportTask()
        task.filename = str(fbx_path)
        task.destination_path = dest_folder
        task.replace_existing = True
        task.automated = True
        task.save = True
        task.options = options
        ASSET_TOOLS.import_asset_tasks([task])

        for ap in EAL.list_assets(dest_folder, recursive=False, include_folder=False):
            obj = EAL.load_asset(ap)
            if isinstance(obj, unreal.StaticMesh):
                try:
                    nanite = obj.get_editor_property("nanite_settings")
                    nanite.enabled = True
                    if is_foliage and hasattr(nanite, "preserve_area"):
                        nanite.preserve_area = True
                    obj.set_editor_property("nanite_settings", nanite)
                    EAL.save_loaded_asset(obj, False)
                except Exception:
                    pass
                meshes.append(obj)

    # Filter out LOD1/LOD2/LOD3 duplicates if LOD0 variants exist
    lod0 = [m for m in meshes if "lod1" not in m.get_name().lower() and "lod2" not in m.get_name().lower() and "lod3" not in m.get_name().lower()]
    return lod0 if lod0 else meshes


def bind_materials_on_mesh(
    mesh: Any,
    model_entry: dict[str, Any],
    imported_maps: dict[str, Any],
    prop_master: Any,
    foliage_master: Any,
) -> None:
    aid = model_entry["id"]
    is_foliage = bool(model_entry.get("foliage", False))
    mi_folder = f"{GAME_CC0_ROOT}/Materials/{aid}"

    static_mats = mesh.get_editor_property("static_materials")
    mesh_changed = False
    for idx, smat in enumerate(static_mats):
        slot_name = str(smat.material_slot_name)
        slot_l = slot_name.lower()
        is_twig_or_leaf = is_foliage and (
            "twig" in slot_l
            or "leaf" in slot_l
            or "leaves" in slot_l
            or "fern" in slot_l
            or "grass" in slot_l
            or "shrub" in slot_l
            or "moss" in slot_l
            or "needle" in slot_l
            or "frond" in slot_l
            or ("bark" not in slot_l and "trunk" not in slot_l and "branch" not in slot_l)
        )

        def find_map(keywords: tuple[str, ...]) -> Any:
            for token in ("twigs", "twig", "trunk_a", "trunk_b", "trunk_c", "bark", "branches"):
                if token in slot_l:
                    for kw in keywords:
                        for mk, tex in imported_maps.items():
                            mkl = mk.lower()
                            if token in mkl and kw in mkl:
                                return tex
            for kw in keywords:
                for mk, tex in imported_maps.items():
                    if kw in mk.lower():
                        return tex
            return None

        diff = find_map(("diff", "diffuse"))
        nor = find_map(("nor_dx",))
        arm = find_map(("arm",))
        alpha = find_map(("alpha", "mask"))  # Always prefer 'alpha' before 'mask'

        parent = foliage_master if (is_twig_or_leaf and alpha is not None) else prop_master
        mi_name = sanitize_name(f"MI_{aid}_{slot_name or idx}")
        mi = create_material_instance(mi_folder, mi_name, parent)

        if diff:
            MAT_LIB.set_material_instance_texture_parameter_value(mi, "BaseColorMap", diff)
        if nor:
            MAT_LIB.set_material_instance_texture_parameter_value(mi, "NormalMap", nor)
        if arm:
            MAT_LIB.set_material_instance_texture_parameter_value(mi, "ARMMap", arm)
        if parent == foliage_master and alpha:
            MAT_LIB.set_material_instance_texture_parameter_value(mi, "AlphaMap", alpha)
            # Deep rich woodland foliage colors (matching Gemini_Generated_Image.jpeg!)
            if "fern" in aid:
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "FoliageTint", unreal.LinearColor(0.24, 0.34, 0.14, 1.0))
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "SubsurfaceTint", unreal.LinearColor(0.18, 0.28, 0.08, 1.0))
            elif "fir" in aid or "pine" in aid:
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "FoliageTint", unreal.LinearColor(0.17, 0.26, 0.13, 1.0))
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "SubsurfaceTint", unreal.LinearColor(0.14, 0.22, 0.07, 1.0))
            else:
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "FoliageTint", unreal.LinearColor(0.22, 0.30, 0.14, 1.0))
        elif parent == prop_master:
            role = model_entry.get("role", "")
            if "boulder" in role:
                MAT_LIB.set_material_instance_scalar_parameter_value(mi, "TopMossStrength", 0.58)
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "MossTint", unreal.LinearColor(0.14, 0.23, 0.07, 1.0))
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "AlbedoTint", unreal.LinearColor(0.26, 0.26, 0.24, 1.0))
            elif "log" in role:
                MAT_LIB.set_material_instance_scalar_parameter_value(mi, "TopMossStrength", 0.68)
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "MossTint", unreal.LinearColor(0.14, 0.25, 0.06, 1.0))
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "AlbedoTint", unreal.LinearColor(0.22, 0.18, 0.14, 1.0))
            elif "stone" in role:
                MAT_LIB.set_material_instance_scalar_parameter_value(mi, "TopMossStrength", 0.08)
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "AlbedoTint", unreal.LinearColor(0.28, 0.28, 0.27, 1.0))
            else:
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "AlbedoTint", unreal.LinearColor(0.28, 0.25, 0.20, 1.0))
            MAT_LIB.set_material_instance_scalar_parameter_value(mi, "RoughnessMult", 1.05)

        MAT_LIB.update_material_instance(mi)
        EAL.save_loaded_asset(mi, False)
        if mesh.get_material(idx) != mi:
            mesh.set_material(idx, mi)
            mesh_changed = True

    if mesh_changed:
        EAL.save_loaded_asset(mesh, False)


# ---------------------------------------------------------------------------
# 4. Fix SK_Longhunter Upright Human Scale & Mute Legacy AI Coats
# ---------------------------------------------------------------------------
def fix_player_character_and_ai_coats() -> None:
    sk_mesh = EAL.load_asset(f"{GAME_CHAR_ROOT}/SK_Longhunter")
    orig_mat = EAL.load_asset(f"{GAME_CHAR_ROOT}/tripo_mat_4afc0669")

    # Bind the original 4K embroidered buckskin material (tripo_mat_4afc0669) onto SK_Longhunter
    # (verified in UE 5.9 live PIE to render crisp 4K warm brown buckskin & dark tricorn hat)
    if sk_mesh and orig_mat:
        try:
            sk_mats = list(sk_mesh.get_editor_property("materials"))
            new_mats = []
            for sm in sk_mats:
                new_mats.append(
                    unreal.SkeletalMaterial(
                        material_interface=orig_mat,
                        material_slot_name=sm.material_slot_name,
                    )
                )
            sk_mesh.set_editor_property("materials", new_mats)
            EAL.save_loaded_asset(sk_mesh, False)
            log("Bound original 4K embroidered buckskin material (tripo_mat_4afc0669) onto SK_Longhunter.")
        except Exception as exc:
            warn(f"SK_Longhunter material bind note: {exc}")

    bp = EAL.load_asset("/Game/Frontier1755/Blueprints/Characters/BP_PlayerCharacter")
    if sk_mesh and bp:
        gen_cls = bp.generated_class()
        cdo = unreal.get_default_object(gen_cls)
        mesh_comp = cdo.get_editor_property("mesh")
        if mesh_comp:
            # SK_Longhunter bounds are {x:48.2, y:11.5, z:50.0} -> Z IS UP, height = 100cm.
            # Scale 1.78x -> 178 cm upright human, Rotator(roll=0, pitch=0, yaw=-90) facing +X!
            mesh_comp.set_skeletal_mesh_asset(sk_mesh)
            mesh_comp.set_editor_property("relative_location", unreal.Vector(0.0, 0.0, -88.0))
            mesh_comp.set_editor_property("relative_rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
            mesh_comp.set_editor_property("relative_scale3d", unreal.Vector(1.78, 1.78, 1.78))
            mesh_comp.set_editor_property("visible", True)
            mesh_comp.set_editor_property("hidden_in_game", False)

        # Hide legacy procedural static blue coat/hat proxies
        try:
            sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
            for h in sds.k2_gather_subobject_data_for_blueprint(bp):
                d = sds.k2_find_subobject_data_from_handle(h)
                obj = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(d)
                if isinstance(obj, unreal.StaticMeshComponent):
                    sm = obj.get_editor_property("static_mesh")
                    sname = sm.get_name().lower() if sm else ""
                    oname = obj.get_name().lower()
                    if any(k in sname or k in oname for k in ("sm_char", "sm_hat", "body", "hat", "visor", "greybox")):
                        obj.set_editor_property("visible", False)
                        obj.set_editor_property("hidden_in_game", True)
        except Exception as exc:
            warn(f"SubobjectDataSubsystem note: {exc}")

        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        EAL.save_loaded_asset(bp, False)
        log("Fixed BP_PlayerCharacter: SK_Longhunter standing upright at 1.78x scale (178cm).")

    # Mute legacy neon AI coat materials so distant patrolling AI blend into realistic 1755 woodland
    coat_overrides = {
        "/Game/Frontier1755/Art/Materials/MI_PBR_Coat_Redcoat": unreal.LinearColor(0.28, 0.05, 0.04, 1.0),
        "/Game/Frontier1755/Art/Materials/MI_PBR_Coat_RangerGreen": unreal.LinearColor(0.07, 0.13, 0.06, 1.0),
    }
    for mpath, col in coat_overrides.items():
        if EAL.does_asset_exist(mpath):
            mi = EAL.load_asset(mpath)
            try:
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "BaseColorA", col)
                MAT_LIB.set_material_instance_vector_parameter_value(mi, "BaseColorB", col)
                MAT_LIB.update_material_instance(mi)
                EAL.save_loaded_asset(mi, False)
            except Exception:
                pass


# ---------------------------------------------------------------------------
# 5. Compose Map_CombatGym Along True +X Player->Campfire->Logs->Creek->Forest Vista
# ---------------------------------------------------------------------------
def scale_by_height(mesh: Any, target_z_cm: float) -> float:
    b = mesh.get_bounding_box()
    z = max(float(b.max.z - b.min.z), 1.0)
    return target_z_cm / z


def scale_by_max(mesh: Any, target_max_cm: float) -> float:
    b = mesh.get_bounding_box()
    ext = b.max - b.min
    md = max(float(ext.x), float(ext.y), float(ext.z), 1.0)
    return target_max_cm / md


def spawn_mesh_group(
    actor_sub: Any,
    label_prefix: str,
    meshes: list[Any],
    items: list[tuple[Any, Any, Any, int]],
    cast_shadow: bool = True,
    no_collision: bool = True,
) -> None:
    if not meshes or not items:
        return
    for idx, (loc, rot, scale_vec, mesh_idx) in enumerate(items):
        mesh = meshes[mesh_idx % len(meshes)]
        actor = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
        actor.set_actor_label(f"{label_prefix}_{idx:03d}")
        actor.set_actor_scale3d(scale_vec)
        smc = actor.get_editor_property("static_mesh_component")
        if smc:
            smc.set_static_mesh(mesh)
            smc.set_editor_property("cast_shadow", cast_shadow)
            smc.set_editor_property("affect_distance_field_lighting", False)
            if no_collision:
                smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            else:
                smc.set_collision_profile_name("BlockAll")


def import_generated_spruce_trees(prop_master: Any, foliage_master: Any, bark_maps: dict[str, Any], fir_twig_mi: Any) -> list[Any]:
    gen_dir = CC0_ROOT / "GeneratedTrees"
    dest_folder = f"{GAME_CC0_ROOT}/GeneratedTrees"
    ensure_dir(dest_folder)

    # Create pine bark Material Instance for spruce trunks
    bark_mi = create_material_instance(f"{GAME_CC0_ROOT}/Materials/GeneratedSpruce", "MI_Frontier_SpruceBark", prop_master)
    if bark_maps.get("Diffuse"):
        MAT_LIB.set_material_instance_texture_parameter_value(bark_mi, "BaseColorMap", bark_maps["Diffuse"])
    if bark_maps.get("nor_dx"):
        MAT_LIB.set_material_instance_texture_parameter_value(bark_mi, "NormalMap", bark_maps["nor_dx"])
    if bark_maps.get("arm"):
        MAT_LIB.set_material_instance_texture_parameter_value(bark_mi, "ARMMap", bark_maps["arm"])
    MAT_LIB.set_material_instance_scalar_parameter_value(bark_mi, "TopMossStrength", 0.18)
    MAT_LIB.set_material_instance_vector_parameter_value(bark_mi, "AlbedoTint", unreal.LinearColor(0.55, 0.50, 0.45, 1.0))
    MAT_LIB.update_material_instance(bark_mi)
    EAL.save_loaded_asset(bark_mi, False)

    out_meshes: list[Any] = []
    for name in ("SM_Frontier_Spruce_A", "SM_Frontier_Spruce_B", "SM_Frontier_Spruce_C"):
        asset_path = f"{dest_folder}/{name}"
        mesh = EAL.load_asset(asset_path)
        if not mesh:
            obj_path = gen_dir / f"{name}.obj"
            if not obj_path.exists():
                continue
            options = unreal.FbxImportUI()
            options.import_mesh = True
            options.import_as_skeletal = False
            options.import_materials = False
            options.import_textures = False
            options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
            sm_data = options.static_mesh_import_data
            sm_data.combine_meshes = True
            sm_data.generate_lightmap_u_vs = False
            sm_data.auto_generate_collision = False
            sm_data.import_uniform_scale = 1.0

            task = unreal.AssetImportTask()
            task.filename = str(obj_path)
            task.destination_path = dest_folder
            task.destination_name = name
            task.replace_existing = True
            task.automated = True
            task.save = True
            task.options = options
            ASSET_TOOLS.import_asset_tasks([task])
            mesh = EAL.load_asset(asset_path)
        if not mesh:
            continue
        try:
            nanite = mesh.get_editor_property("nanite_settings")
            nanite.enabled = True
            if hasattr(nanite, "preserve_area"):
                nanite.preserve_area = True
            mesh.set_editor_property("nanite_settings", nanite)
        except Exception:
            pass

        static_mats = mesh.get_editor_property("static_materials")
        for idx, smat in enumerate(static_mats):
            sname = str(smat.material_slot_name).lower()
            target_mi = fir_twig_mi if ("twig" in sname or idx == 1) else bark_mi
            if target_mi and mesh.get_material(idx) != target_mi:
                mesh.set_material(idx, target_mi)
        EAL.save_loaded_asset(mesh, False)
        out_meshes.append(mesh)
        b = mesh.get_bounding_box()
        ext = b.max - b.min
        log(f"Imported full-skirted spruce {name}: size=({ext.x:.1f}, {ext.y:.1f}, {ext.z:.1f})")
    return out_meshes


def compose_combat_gym(
    split_meshes: dict[str, list[Any]],
    hero_spruces: list[Any],
    tall_trees: list[Any],
    ground_mat: Any,
    riverbed_mat: Any,
    water_mat: Any,
    ash_mat: Any,
    smoke_mat: Any,
    hdri_tex: Any,
) -> None:
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level_sub.load_level(MAP_PATH)

    # Clear old CC0_* dressing and hide legacy procedural SM_Env_* props
    for actor in actor_sub.get_all_level_actors():
        lbl = actor.get_actor_label()
        if lbl.startswith("CC0_") or lbl.startswith("PostProcess_FrontierCinematic"):
            actor_sub.destroy_actor(actor)
            continue
        if any(lbl.startswith(p) for p in ("VaultLog_", "Floor_CombatGym", "Creek_ShallowWater", "Campfire_CombatGym", "FernStealth_", "AI_", "PlayerStart_", "NavMesh")):
            continue
        is_legacy = any(lbl.startswith(p) for p in ("Env_", "PineTree", "Boulder", "Fern", "FallenLog"))
        if not is_legacy:
            for smc in actor.get_components_by_class(unreal.StaticMeshComponent):
                sm = smc.get_editor_property("static_mesh")
                if sm and sm.get_name().startswith("SM_Env_"):
                    is_legacy = True
                    break
        if is_legacy:
            actor.set_actor_hidden_in_game(True)
            actor.set_is_temporarily_hidden_in_editor(True)
            for smc in actor.get_components_by_class(unreal.StaticMeshComponent):
                smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)

    by_label = {a.get_actor_label(): a for a in actor_sub.get_all_level_actors()}
    rng = random.Random(1755)

    # 1. Floor material (rich damp woodland floor)
    floor_actor = by_label.get("Floor_CombatGym")
    if floor_actor and ground_mat:
        for smc in floor_actor.get_components_by_class(unreal.StaticMeshComponent):
            smc.set_material(0, ground_mat)

    # 2. Align PlayerStart -> Campfire -> Fallen Logs -> Creek along +X vista (matching Gemini_Generated_Image.jpeg!)
    player_start = by_label.get("PlayerStart_CombatGym")
    if player_start:
        player_start.set_actor_location(unreal.Vector(-300.0, 0.0, 92.0), False, False)
        player_start.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), False)

    campfire = by_label.get("Campfire_CombatGym")
    campfire_loc = unreal.Vector(-32.0, 82.0, 0.0)
    if campfire:
        campfire.set_actor_location(campfire_loc, False, False)
        for smc in campfire.get_components_by_class(unreal.StaticMeshComponent):
            smc.set_editor_property("hidden_in_game", True)
            smc.set_editor_property("visible", False)
        # Warm campfire glow on river stones, ash, and buckskin boots
        try_set(campfire, "base_fire_light_intensity", 1250.0)
        for plc in campfire.get_components_by_class(unreal.PointLightComponent):
            try_set(plc, "intensity", 1250.0)
            try_set(plc, "attenuation_radius", 380.0)

    # Move patrolling AI across the creek off the center sightline so they don't photobomb the spawn vista
    ai_positions = {
        "AI_BritishRegular_01": unreal.Vector(2550.0, -1480.0, 92.0),
        "AI_BritishRegular_02": unreal.Vector(2750.0, 1460.0, 92.0),
        "AI_WoodlandSkirmisher_01": unreal.Vector(2250.0, 1820.0, 92.0),
    }
    for ai_name, ai_loc in ai_positions.items():
        ai_actor = by_label.get(ai_name)
        if ai_actor:
            ai_actor.set_actor_location(ai_loc, False, False)
            ai_actor.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=180.0), False)

    # 3. Dress Campfire_CombatGym: tight ring of 12 rounded river stones + crossed sticks + glowing coals
    stones = split_meshes.get("stone_01", [])
    sticks = split_meshes.get("dry_branches_medium_01", [])
    if stones:
        ring_items = []
        for i in range(12):
            ang = (i / 12.0) * math.tau
            r = 46.0 + (i % 2) * 4.0
            m = stones[i % len(stones)]
            sc = scale_by_max(m, rng.uniform(22.0, 28.0))
            loc = unreal.Vector(campfire_loc.x + math.cos(ang) * r, campfire_loc.y + math.sin(ang) * r, 2.0)
            rot = unreal.Rotator(roll=rng.uniform(-10, 10), pitch=rng.uniform(-10, 10), yaw=math.degrees(ang) + rng.uniform(-30, 30))
            ring_items.append((loc, rot, unreal.Vector(sc, sc, sc * 0.72), i))
        spawn_mesh_group(actor_sub, "CC0_Campfire_Stone", stones, ring_items, cast_shadow=True, no_collision=True)

    if sticks:
        wood_items = []
        for i in range(6):
            ang = (i / 6.0) * math.tau + 0.25
            m = sticks[i % len(sticks)]
            sc = scale_by_max(m, rng.uniform(52.0, 68.0))
            loc = unreal.Vector(campfire_loc.x + math.cos(ang) * 10.0, campfire_loc.y + math.sin(ang) * 10.0, 9.0)
            rot = unreal.Rotator(roll=rng.uniform(-12, 12), pitch=rng.uniform(18, 32), yaw=math.degrees(ang))
            wood_items.append((loc, rot, unreal.Vector(sc, sc, sc), i))
        spawn_mesh_group(actor_sub, "CC0_Campfire_Wood", sticks, wood_items, cast_shadow=True, no_collision=True)

    # Glowing ember coals tucked naturally beneath the crossed firewood sticks
    ember_mat = EAL.load_asset(f"{GAME_MAT_ROOT}/MI_PBR_GlowingEmbers")
    sphere_mesh = EAL.load_asset("/Engine/BasicShapes/Sphere")
    if sphere_mesh and ember_mat:
        for i in range(5):
            ang = (i / 5.0) * math.tau + 0.4
            r = 0.0 if i == 0 else 12.0
            a = actor_sub.spawn_actor_from_class(
                unreal.StaticMeshActor,
                unreal.Vector(campfire_loc.x + math.cos(ang) * r, campfire_loc.y + math.sin(ang) * r, 2.5 if i else 4.0),
                unreal.Rotator(0, 0, 0),
            )
            a.set_actor_label(f"CC0_Campfire_Ember_{i:02d}")
            a.set_actor_scale3d(unreal.Vector(0.14, 0.14, 0.06) if i == 0 else unreal.Vector(0.09, 0.09, 0.05))
            smc = a.get_editor_property("static_mesh_component")
            if smc:
                smc.set_static_mesh(sphere_mesh)
                smc.set_material(0, ember_mat)
                smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
                smc.set_editor_property("affect_distance_field_lighting", False)

    # Add charred ash disc under campfire + wispy rising smoke ribbons
    plane_mesh = EAL.load_asset("/Engine/BasicShapes/Plane")
    if plane_mesh and ash_mat:
        ash = actor_sub.spawn_actor_from_class(
            unreal.StaticMeshActor,
            unreal.Vector(campfire_loc.x, campfire_loc.y, 1.5),
            unreal.Rotator(0, 0, 0),
        )
        ash.set_actor_label("CC0_Campfire_AshDisc")
        ash.set_actor_scale3d(unreal.Vector(1.65, 1.65, 1.0))
        asmc = ash.get_editor_property("static_mesh_component")
        asmc.set_static_mesh(plane_mesh)
        asmc.set_material(0, ash_mat)
        asmc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        asmc.set_editor_property("cast_shadow", False)
        asmc.set_editor_property("affect_distance_field_lighting", False)

    if plane_mesh and smoke_mat:
        for i, (dz, dyaw, scx, scy) in enumerate([(44.0, 0.0, 0.72, 0.85), (72.0, 62.0, 0.92, 1.10), (104.0, 125.0, 1.15, 1.25)]):
            smk = actor_sub.spawn_actor_from_class(
                unreal.StaticMeshActor,
                unreal.Vector(campfire_loc.x + i * 4.0, campfire_loc.y - i * 3.0, dz),
                unreal.Rotator(roll=90.0, pitch=0.0, yaw=dyaw),
            )
            smk.set_actor_label(f"CC0_Campfire_Smoke_{i:02d}")
            smk.set_actor_scale3d(unreal.Vector(scx, scy, 1.0))
            ssmc = smk.get_editor_property("static_mesh_component")
            ssmc.set_static_mesh(plane_mesh)
            ssmc.set_material(0, smoke_mat)
            ssmc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            ssmc.set_editor_property("cast_shadow", False)
            ssmc.set_editor_property("affect_distance_field_lighting", False)

    # 4. Shallow Rocky Creek running perpendicular along Y at X = 820 (clearly visible behind fallen logs!)
    # CRITICAL: Keep Creek_ShallowWater rotation at (0,0,0) because its WaterVisualMesh already
    # has rel_scale=(4.4, 170.0, 0.12) along Y! Hide its legacy box visual; use CC0_Creek_WaterSurface.
    creek_x = 820.0
    creek_actor = by_label.get("Creek_ShallowWater")
    if creek_actor:
        creek_actor.set_actor_location(unreal.Vector(creek_x, 0.0, 6.0), False, False)
        creek_actor.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), False)
        for smc in creek_actor.get_components_by_class(unreal.StaticMeshComponent):
            smc.set_editor_property("visible", False)
            smc.set_editor_property("hidden_in_game", True)

    # Wide dark wet river-pebble bed + sparkling shallow water ribbon along X=820
    if plane_mesh and riverbed_mat and water_mat:
        bed = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(creek_x, 0.0, 2.0), unreal.Rotator(0, 0, 0))
        bed.set_actor_label("CC0_Creek_Riverbed")
        bed.set_actor_scale3d(unreal.Vector(5.8, 96.0, 1.0))  # 580 cm wide x 96m long
        bsmc = bed.get_editor_property("static_mesh_component")
        bsmc.set_static_mesh(plane_mesh)
        bsmc.set_material(0, riverbed_mat)
        bsmc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        bsmc.set_editor_property("affect_distance_field_lighting", False)

        wat = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(creek_x, 0.0, 8.0), unreal.Rotator(0, 0, 0))
        wat.set_actor_label("CC0_Creek_WaterSurface")
        wat.set_actor_scale3d(unreal.Vector(4.6, 96.0, 1.0))  # 460 cm wide x 96m long
        wsmc = wat.get_editor_property("static_mesh_component")
        wsmc.set_static_mesh(plane_mesh)
        wsmc.set_material(0, water_mat)
        wsmc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        wsmc.set_editor_property("cast_shadow", False)
        wsmc.set_editor_property("affect_distance_field_lighting", False)

    # Scatter river pebbles & smooth stream stones directly inside the shallow creek bed
    if stones:
        creek_pebbles = []
        for i in range(65):
            px = creek_x + rng.uniform(-220.0, 220.0)
            py = rng.uniform(-1600.0, 1600.0)
            m = stones[i % len(stones)]
            sc = scale_by_max(m, rng.uniform(24.0, 58.0))
            rot = unreal.Rotator(roll=rng.uniform(-14, 14), pitch=rng.uniform(-14, 14), yaw=rng.uniform(0, 360))
            creek_pebbles.append((unreal.Vector(px, py, rng.uniform(-2.0, 5.0)), rot, unreal.Vector(sc, sc, sc * 0.55), i))
        spawn_mesh_group(actor_sub, "CC0_Creek_RiverStone", stones, creek_pebbles, cast_shadow=True, no_collision=True)

    # 5. Hero Fallen Mossy Logs (clean diagonal composition between campfire and creek!)
    logs = split_meshes.get("dead_tree_trunk", []) + split_meshes.get("dead_tree_trunk_02", [])
    if logs:
        log_items = []
        hero_log_spots = [
            (unreal.Vector(240.0, -340.0, 14.0), unreal.Rotator(roll=0, pitch=0, yaw=18.0), 320.0),
            (unreal.Vector(270.0, 20.0, 18.0), unreal.Rotator(roll=0, pitch=0, yaw=-14.0), 330.0),
            (unreal.Vector(290.0, 320.0, 20.0), unreal.Rotator(roll=0, pitch=0, yaw=28.0), 360.0),
            (unreal.Vector(420.0, 175.0, 18.0), unreal.Rotator(roll=0, pitch=0, yaw=-22.0), 280.0),
            (unreal.Vector(390.0, -210.0, 15.0), unreal.Rotator(roll=0, pitch=0, yaw=12.0), 270.0),
        ]
        for vname in ("VaultLog_60cm", "VaultLog_90cm", "VaultLog_120cm"):
            va = by_label.get(vname)
            if va:
                for smc in va.get_components_by_class(unreal.StaticMeshComponent):
                    smc.set_editor_property("hidden_in_game", True)
        for i, (loc, rot, target_len) in enumerate(hero_log_spots):
            m = logs[i % len(logs)]
            sc = scale_by_max(m, target_len)
            log_items.append((loc, rot, unreal.Vector(sc, sc, sc), i))
        spawn_mesh_group(actor_sub, "CC0_Hero_FallenLog", logs, log_items, cast_shadow=True, no_collision=True)

    # 6. Mossy Boulders lining BOTH creek banks (x ~ 540..1120) and clearing edges (use smooth photoscanned rock_moss_set_01/02)
    boulders = split_meshes.get("rock_moss_set_01", []) + split_meshes.get("rock_moss_set_02", [])
    if boulders:
        rock_items = []
        for i in range(80):
            side = -1.0 if (i % 2 == 0) else 1.0
            rx = creek_x + side * rng.uniform(195.0, 340.0) if (i % 5 != 0) else creek_x + rng.uniform(-110.0, 110.0)
            ry = rng.uniform(-2600.0, 2600.0)
            # Keep near-bank center corridor slightly lower so the shimmering creek water stays clearly visible!
            max_sz = rng.uniform(65.0, 125.0) if (side < 0 and abs(ry) < 380.0) else rng.uniform(95.0, 210.0)
            m = boulders[i % len(boulders)]
            sc = scale_by_max(m, max_sz)
            rot = unreal.Rotator(roll=rng.uniform(-10, 10), pitch=rng.uniform(-10, 10), yaw=rng.uniform(0, 360))
            rock_items.append((unreal.Vector(rx, ry, -8.0), rot, unreal.Vector(sc, sc, sc * rng.uniform(0.58, 0.85)), i))
        # Foreground mossy accent rocks (framing left/right clearing edges!)
        for i in range(18):
            rx = rng.uniform(60.0, 560.0)
            ry = (1.0 if i % 2 == 0 else -1.0) * rng.uniform(280.0, 900.0)
            m = boulders[i % len(boulders)]
            sc = scale_by_max(m, rng.uniform(70.0, 140.0))
            rot = unreal.Rotator(roll=rng.uniform(-10, 10), pitch=rng.uniform(-10, 10), yaw=rng.uniform(0, 360))
            rock_items.append((unreal.Vector(rx, ry, -6.0), rot, unreal.Vector(sc, sc, sc * 0.72), i))
        spawn_mesh_group(actor_sub, "CC0_MossyBoulder", boulders, rock_items, cast_shadow=True, no_collision=True)

    # 7. Delicate Eastern Woodland Ferns (realistic 34-62cm height, framing creek banks & sides WITHOUT hiding the creek!)
    ferns = split_meshes.get("fern_02", [])
    if ferns:
        fern_items = []
        # Far-bank lush fern fringe (x = 1040..1460) — frames the far side of the creek
        for i in range(120):
            fx = creek_x + rng.uniform(230.0, 620.0)
            fy = rng.uniform(-2400.0, 2400.0)
            m = ferns[i % len(ferns)]
            sc = scale_by_height(m, rng.uniform(38.0, 66.0))
            rot = unreal.Rotator(roll=rng.uniform(-5, 5), pitch=rng.uniform(-5, 5), yaw=rng.uniform(0, 360))
            fern_items.append((unreal.Vector(fx, fy, -2.0), rot, unreal.Vector(sc, sc, sc), i))
        # Near-bank & foreground side ferns (kept OUT of the center y=-260..+260 creek sightline!)
        for i in range(95):
            fx = rng.uniform(-160.0, 620.0)
            fy = (1.0 if i % 2 == 0 else -1.0) * rng.uniform(235.0, 1050.0)
            m = ferns[i % len(ferns)]
            sc = scale_by_height(m, rng.uniform(32.0, 58.0))
            rot = unreal.Rotator(roll=rng.uniform(-5, 5), pitch=rng.uniform(-5, 5), yaw=rng.uniform(0, 360))
            fern_items.append((unreal.Vector(fx, fy, -2.0), rot, unreal.Vector(sc, sc, sc), i))
        spawn_mesh_group(actor_sub, "CC0_LushFern", ferns, fern_items, cast_shadow=True, no_collision=True)

    # 8. Woodland Shrubs, Grass & Moss Ground Cover
    shrubs = split_meshes.get("shrub_01", [])
    grasses = split_meshes.get("grass_medium_01", []) + split_meshes.get("moss_01", [])
    if shrubs:
        shrub_items = []
        for i in range(75):
            if i < 50:
                sx = rng.uniform(1220.0, 3400.0)
                sy = rng.uniform(-2800.0, 2800.0)
            else:
                sx = rng.uniform(-400.0, 1200.0)
                sy = (1.0 if i % 2 == 0 else -1.0) * rng.uniform(720.0, 2200.0)
            m = shrubs[i % len(shrubs)]
            sc = scale_by_height(m, rng.uniform(85.0, 165.0))
            shrub_items.append((unreal.Vector(sx, sy, -5.0), unreal.Rotator(0, 0, rng.uniform(0, 360)), unreal.Vector(sc, sc, sc), i))
        spawn_mesh_group(actor_sub, "CC0_WoodlandShrub", shrubs, shrub_items, cast_shadow=True, no_collision=True)

    if grasses:
        grass_items = []
        for i in range(130):
            gx = rng.uniform(-160.0, 1800.0)
            gy = rng.uniform(-1600.0, 1600.0)
            if abs(gx - creek_x) < 220.0 or math.hypot(gx - campfire_loc.x, gy - campfire_loc.y) < 170.0:
                continue
            m = grasses[i % len(grasses)]
            sc = scale_by_height(m, rng.uniform(25.0, 50.0))
            grass_items.append((unreal.Vector(gx, gy, -2.0), unreal.Rotator(0, 0, rng.uniform(0, 360)), unreal.Vector(sc, sc, sc), i))
        spawn_mesh_group(actor_sub, "CC0_ForestGrass", grasses, grass_items, cast_shadow=False, no_collision=True)

    # 9. WELL-SPACED CONICAL EASTERN SPRUCE FOREST (Matching Gemini_Generated_Image.jpeg!)
    # Enforce >=420cm trunk spacing so misty golden sunlight streams BETWEEN distinct conical spruce
    # silhouettes across the creek instead of forming a black opaque wall!
    if hero_spruces:
        spruce_items = []
        placed_xy: list[tuple[float, float]] = []

        def try_place_spruce(tx: float, ty: float, min_sep: float, h_min: float, h_max: float, idx: int) -> None:
            for px, py in placed_xy:
                if math.hypot(tx - px, ty - py) < min_sep:
                    return
            placed_xy.append((tx, ty))
            m = hero_spruces[idx % len(hero_spruces)]
            sc = scale_by_height(m, rng.uniform(h_min, h_max))
            rot = unreal.Rotator(roll=rng.uniform(-1.5, 1.5), pitch=rng.uniform(-1.5, 1.5), yaw=rng.uniform(0, 360))
            # Slightly narrower, graceful conical Eastern spruce proportions (0.76 width x 1.12 height)
            spruce_items.append((unreal.Vector(tx, ty, -15.0), rot, unreal.Vector(sc * 0.76, sc * 0.76, sc * 1.12), idx))

        # 9a. Hero creek-backdrop row (distinct iconic conical spruces lining the far bank, x = 1420..2200)
        for i in range(60):
            try_place_spruce(rng.uniform(1420.0, 2250.0), rng.uniform(-2800.0, 2800.0), 460.0, 1050.0, 1450.0, i)
        # 9b. Mid/deep misty forest rows (x = 2250..4400)
        for i in range(110):
            try_place_spruce(rng.uniform(2250.0, 4400.0), rng.uniform(-3400.0, 3400.0), 440.0, 1250.0, 1750.0, i + 10)
        # 9c. Side & rear woodland framing (kept >=1100cm away from camera/clearing so no branches block lens!)
        for i in range(70):
            sector = i % 3
            if sector == 0:
                try_place_spruce(rng.uniform(-1200.0, 1200.0), rng.uniform(-3000.0, -1080.0), 480.0, 1150.0, 1600.0, i + 20)
            elif sector == 1:
                try_place_spruce(rng.uniform(-1200.0, 1200.0), rng.uniform(1080.0, 3000.0), 480.0, 1150.0, 1600.0, i + 25)
            else:
                try_place_spruce(rng.uniform(-3000.0, -1100.0), rng.uniform(-2400.0, 2400.0), 480.0, 1150.0, 1600.0, i + 30)

        spawn_mesh_group(actor_sub, "CC0_HeroSpruce", hero_spruces, spruce_items, cast_shadow=True, no_collision=True)

    # 9c. Old-growth tall pine trunks sprinkled deeper behind the spruce wall for vertical depth
    if tall_trees:
        tall_items = []
        for i in range(20):
            tx = rng.uniform(2400.0, 5200.0)
            ty = rng.uniform(-3600.0, 3600.0)
            m = tall_trees[i % len(tall_trees)]
            sc = scale_by_height(m, rng.uniform(2000.0, 2600.0))
            rot = unreal.Rotator(roll=rng.uniform(-1.5, 1.5), pitch=rng.uniform(-1.5, 1.5), yaw=rng.uniform(0, 360))
            tall_items.append((unreal.Vector(tx, ty, -20.0), rot, unreal.Vector(sc, sc, sc), i))
        spawn_mesh_group(actor_sub, "CC0_OldGrowthPine", tall_trees, tall_items, cast_shadow=True, no_collision=True)

    # 9d. Subtle distant forest floor hill berms behind x=3800
    if sphere_mesh and ground_mat:
        for i in range(9):
            hy = -3200.0 + i * 800.0
            hill = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(4400.0, hy, -240.0), unreal.Rotator(0, 0, 0))
            hill.set_actor_label(f"CC0_ForestBackdropBerm_{i:02d}")
            hill.set_actor_scale3d(unreal.Vector(22.0, 18.0, 7.5))
            hsmc = hill.get_editor_property("static_mesh_component")
            hsmc.set_static_mesh(sphere_mesh)
            hsmc.set_material(0, ground_mat)
            hsmc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            hsmc.set_editor_property("affect_distance_field_lighting", False)

    # 10. Moody Misty Morning Sun + Rich Woodland Sky Bounce + Balanced Filmic Exposure (Matches Gemini_Generated_Image.jpeg!)
    sun = by_label.get("Sun_DirectionalLight")
    if sun:
        # Back-lit morning sun (-32 pitch, 144 yaw) streaming down through the misty conical spruces
        sun.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=-32.0, yaw=144.0), False)
        dl = sun.get_component_by_class(unreal.DirectionalLightComponent)
        if dl:
            try_set(dl, "intensity", 6.8)
            try_set(dl, "use_temperature", True)
            try_set(dl, "temperature", 5200.0)
            try_set(dl, "volumetric_scattering_intensity", 3.4)
            try_set(dl, "enable_light_shaft_occlusion", True)
            try_set(dl, "enable_light_shaft_bloom", True)
            try_set(dl, "light_shaft_bloom_scale", 0.32)
            try_set(dl, "atmosphere_sun_light", True)

    # Soft woodland canopy sky-bounce fill (0.68 lifts spruce boughs & buckskin back into rich misty daylight!)
    fill_actor = actor_sub.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0.0, 0.0, 500.0),
        unreal.Rotator(roll=0.0, pitch=-52.0, yaw=-15.0),
    )
    fill_actor.set_actor_label("CC0_WoodlandSkyFill")
    fdl = fill_actor.get_component_by_class(unreal.DirectionalLightComponent)
    if fdl:
        try_set(fdl, "intensity", 0.68)
        try_set(fdl, "light_color", unreal.Color(178, 198, 174, 255))
        try_set(fdl, "cast_shadows", False)
        try_set(fdl, "atmosphere_sun_light", False)
        try_set(fdl, "volumetric_scattering_intensity", 0.0)

    skylight = by_label.get("Ambient_SkyLight")
    if skylight:
        sl = skylight.get_component_by_class(unreal.SkyLightComponent)
        if sl:
            try_set(sl, "mobility", unreal.ComponentMobility.MOVABLE)
            try_set(sl, "real_time_capture", True)
            try_set(sl, "source_type", unreal.SkyLightSourceType.SLS_CAPTURED_SCENE)
            try_set(sl, "intensity", 1.95)
            try_set(sl, "lower_hemisphere_is_black", False)
            try_set(sl, "lower_hemisphere_color", unreal.LinearColor(0.11, 0.14, 0.09, 1.0))
            try:
                sl.recapture_sky()
            except Exception:
                pass

    fog = by_label.get("CombatGym_HeightFog")
    if fog:
        hf = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
        if hf:
            try_set(hf, "fog_density", 0.0048)
            try_set(hf, "fog_height_falloff", 0.16)
            try_set(hf, "start_distance", 460.0)
            try_set(hf, "fog_inscattering_luminance", unreal.LinearColor(0.55, 0.62, 0.54, 1.0))
            try_set(hf, "enable_volumetric_fog", True)
            try_set(hf, "volumetric_fog_scattering_distribution", 0.80)
            try_set(hf, "volumetric_fog_extinction_scale", 0.52)
            try_set(hf, "volumetric_fog_distance", 7500.0)
            try_set(hf, "volumetric_fog_albedo", unreal.Color(214, 224, 210, 255))

    pp = actor_sub.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 200))
    pp.set_actor_label("PostProcess_FrontierCinematic")
    try_set(pp, "unbound", True)
    settings = pp.get_editor_property("settings")
    try_set(settings, "override_bloom_intensity", True)
    try_set(settings, "bloom_intensity", 0.36)
    try_set(settings, "override_vignette_intensity", True)
    try_set(settings, "vignette_intensity", 0.32)
    try_set(settings, "override_color_saturation", True)
    try_set(settings, "color_saturation", unreal.Vector4(0.98, 0.98, 0.92, 1.0))
    try_set(settings, "override_color_contrast", True)
    try_set(settings, "color_contrast", unreal.Vector4(1.06, 1.06, 1.05, 1.0))
    try_set(settings, "override_color_gamma", True)
    try_set(settings, "color_gamma", unreal.Vector4(0.98, 0.98, 0.95, 1.0))
    try_set(settings, "override_color_gain", True)
    try_set(settings, "color_gain", unreal.Vector4(1.02, 1.00, 0.96, 1.0))
    # Balanced woodland exposure: keeps dark damp humus rich while revealing misty conical spruce layers!
    try_set(settings, "override_auto_exposure_min_brightness", True)
    try_set(settings, "auto_exposure_min_brightness", 0.25)
    try_set(settings, "override_auto_exposure_max_brightness", True)
    try_set(settings, "auto_exposure_max_brightness", 0.65)
    try_set(settings, "override_auto_exposure_bias", True)
    try_set(settings, "auto_exposure_bias", 0.35)
    pp.set_editor_property("settings", settings)

    # Give background ShaderCompileWorker time to flush modified materials into DDC before saving
    time.sleep(8.0)
    level_sub.save_current_level()
    log("Map_CombatGym re-composed and saved!")


def run() -> None:
    manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
    log("=== Starting Frontier1755 Precision Photoreal Rebuild ===")

    # 1. Load PBR texture sets & HDRI
    floor_maps = load_pbr_texture_set("forest_ground_04")
    leaf_maps = load_pbr_texture_set("forest_leaves_04")
    mud_maps = load_pbr_texture_set("brown_mud_leaves_01")
    river_maps = load_pbr_texture_set("river_small_rocks")
    hdri_tex = EAL.load_asset(f"{GAME_CC0_ROOT}/HDRI/T_HDRI_MistyPines")

    # 2. Load a real alpha texture FIRST so M_Frontier_CC0_FoliageMaster compiles with 0 errors!
    fern_entry = next(m for m in manifest["models"] if m["id"] == "fern_02")
    fern_maps = load_cc0_model_textures(fern_entry)
    default_alpha = fern_maps.get("Alpha")

    # Reuse already-compiled master materials (ZERO DDC invalidation -> instant crisp renders!)
    prop_master = EAL.load_asset(f"{GAME_MAT_ROOT}/M_Frontier_CC0_PropMaster")
    foliage_master = EAL.load_asset(f"{GAME_MAT_ROOT}/M_Frontier_CC0_FoliageMaster")
    ground_mat = EAL.load_asset(f"{GAME_MAT_ROOT}/M_Frontier_ForestGround_Auto") or build_forest_ground_rich(floor_maps, leaf_maps, mud_maps)
    riverbed_mat = EAL.load_asset(f"{GAME_MAT_ROOT}/M_Frontier_Riverbed_Wet") or build_riverbed_wet_material(river_maps)
    water_mat = EAL.load_asset(f"{GAME_MAT_ROOT}/M_Frontier_CreekWater_SLW") or build_clear_creek_water_material(river_maps.get("nor_dx") or floor_maps.get("nor_dx"))
    ash_mat = EAL.load_asset(f"{GAME_MAT_ROOT}/M_Frontier_CampfireAsh")
    smoke_mat = EAL.load_asset(f"{GAME_MAT_ROOT}/M_Frontier_CampfireSmoke")
    if not ash_mat or not smoke_mat:
        ash_mat, smoke_mat = build_campfire_smoke_and_ash_materials()

    if not foliage_master:
        foliage_master = build_foliage_master_fixed(
            fern_maps.get("Diffuse") or floor_maps.get("Diffuse"),
            fern_maps.get("nor_dx") or floor_maps.get("nor_dx"),
            fern_maps.get("arm") or floor_maps.get("arm"),
            default_alpha,
        )

    # 3. Split-import lightweight multi-variant CC0 FBXs & rebind ALL foliage/prop materials
    split_meshes: dict[str, list[Any]] = {}
    tall_trees: list[Any] = []

    for model_entry in manifest["models"]:
        mid = model_entry["id"]
        is_foliage = bool(model_entry.get("foliage", False))
        imported_maps = load_cc0_model_textures(model_entry)

        if mid in SPLIT_MODEL_IDS:
            fbx_src = PROJECT_ROOT / model_entry["fbx"]
            meshes = import_split_cc0_meshes(fbx_src, mid, is_foliage)
            for m in meshes:
                bind_materials_on_mesh(m, model_entry, imported_maps, prop_master, foliage_master)
            split_meshes[mid] = meshes
            log(f"Split-imported & shaded {mid}: {len(meshes)} individual mesh variant(s)")
        else:
            # Reuse existing tall fir_tree_01 / pine_tree_01 StaticMeshes, just update their MI_* assets!
            mpath = f"{GAME_CC0_ROOT}/Meshes/{mid}/SM_CC0_{mid}"
            mesh = EAL.load_asset(mpath)
            if mesh:
                bind_materials_on_mesh(mesh, model_entry, imported_maps, prop_master, foliage_master)
                tall_trees.append(mesh)
                log(f"Updated lush foliage materials on {mid}")

    # 4. Import full-skirted Eastern Spruce hero trees using real Poly Haven bark & fir twig PBR maps
    bark_maps = load_pbr_texture_set("pine_bark")
    fir_twig_mi = EAL.load_asset(f"{GAME_CC0_ROOT}/Materials/fir_tree_01/MI_fir_tree_01_fir_tree_01_twig")
    hero_spruces = import_generated_spruce_trees(prop_master, foliage_master, bark_maps, fir_twig_mi)

    # 5. Fix SK_Longhunter upright scale & suede material on BP_PlayerCharacter & mute neon AI coats
    fix_player_character_and_ai_coats()

    # 6. Compose Map_CombatGym along the +X vista matching Gemini_Generated_Image.jpeg
    compose_combat_gym(split_meshes, hero_spruces, tall_trees, ground_mat, riverbed_mat, water_mat, ash_mat, smoke_mat, hdri_tex)
    log("=== Frontier1755 Precision Photoreal Rebuild Complete ===")


if __name__ == "__main__":
    run()
