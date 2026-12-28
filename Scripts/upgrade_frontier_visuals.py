#!/usr/bin/env python3
"""
Frontier1755 — Automated UE5 Visual Upgrade Pipeline (Option A: CC0 Forest Kit + UE5 Automation)

Run inside Unreal Engine 5.8 via:
  1) UE Editor Python Console:
       py "C:/Users/jonmc/dev/Frontier1755/Scripts/upgrade_frontier_visuals.py"
  2) Headless Commandlet (macOS / Windows):
       UnrealEditor-Cmd Frontier1755.uproject -ExecutePythonScript="Scripts/upgrade_frontier_visuals.py" -Unattended -NoSplash
  3) Unreal MCP `execute_python` tool.

What this script automates end-to-end:
  1. Imports all curated Poly Haven CC0 2K PBR textures & HDRI from Content/Frontier1755/Art/CC0_Source/
  2. Imports all 14 CC0 photoscanned 3D forest models (.fbx) with Nanite enabled (+ PreserveArea for foliage)
  3. Builds UE5 Master Materials:
       - M_Frontier_CC0_FoliageMaster (TwoSidedFoliage, OpacityMask, Subsurface glow, Gentle Wind)
       - M_Frontier_CC0_PropMaster    (PBR Albedo/Normal/ARM + World-Space Top Moss Blending)
       - M_Frontier_ForestGround_Auto (4-layer forest floor/leaf litter/mud/creek pebbles + puddle gloss)
       - M_Frontier_CreekWater_SLW    (SingleLayerWater with dual-scrolling normal ripples)
  4. Imports SK_Longhunter.fbx as a USkeletalMesh, adds canonical weapon sockets (hand_r, hand_l,
     spine_rifle, spine_bow, pelvis_l, pelvis_r) on Mixamo bones, and wires it onto BP_PlayerCharacter
  5. Upgrades Map_CombatGym.umap with dense HISM spruce/pine forest, ferns, mossy boulders,
     fallen mossy logs, stone-ring campfire dressing, SingleLayerWater creek, and back-lit
     Volumetric Fog + Lumen + ACES Cinematic Post-Process lighting matching Gemini_Generated_Image.jpeg
  6. Preserves all gameplay triggers, NavMesh, AI actors, and automation test parity.
"""

from __future__ import annotations

import json
import math
import os
import random
import sys
from pathlib import Path
from typing import Any

try:
    import unreal  # type: ignore
except ImportError:
    print(
        "[Frontier1755] This script must be executed inside Unreal Engine 5's Python environment "
        "(Editor Python console, Unreal MCP, or UnrealEditor-Cmd -ExecutePythonScript)."
    )
    sys.exit(0)


PROJECT_ROOT = Path(unreal.Paths.project_dir()).resolve()
CC0_ROOT = PROJECT_ROOT / "Content" / "Frontier1755" / "Art" / "CC0_Source"
MANIFEST_PATH = CC0_ROOT / "asset_manifest.json"

GAME_CC0_ROOT = "/Game/Frontier1755/Art/CC0"
GAME_MAT_ROOT = "/Game/Frontier1755/Art/Materials"
GAME_CHAR_ROOT = "/Game/Frontier1755/Art/Characters"
MAP_PATH = "/Game/Frontier1755/Maps/Map_CombatGym"

ASSET_TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
EDITOR_ASSET_LIB = unreal.EditorAssetLibrary
MAT_LIB = unreal.MaterialEditingLibrary


def log(msg: str) -> None:
    unreal.log(f"[Frontier1755-VisualUpgrade] {msg}")


def warn(msg: str) -> None:
    unreal.log_warning(f"[Frontier1755-VisualUpgrade] {msg}")


def ensure_dir(game_path: str) -> None:
    if not EDITOR_ASSET_LIB.does_directory_exist(game_path):
        EDITOR_ASSET_LIB.make_directory(game_path)


def sanitize_name(name: str) -> str:
    return "".join(c if (c.isalnum() or c == "_") else "_" for c in name)


# ---------------------------------------------------------------------------
# 1. Texture & HDRI Importer
# ---------------------------------------------------------------------------
def import_texture(src_path: Path, dest_folder: str, asset_name: str, map_role: str) -> Any:
    ensure_dir(dest_folder)
    full_asset_path = f"{dest_folder}/{asset_name}"
    if EDITOR_ASSET_LIB.does_asset_exist(full_asset_path):
        tex = EDITOR_ASSET_LIB.load_asset(full_asset_path)
    else:
        task = unreal.AssetImportTask()
        task.filename = str(src_path)
        task.destination_path = dest_folder
        task.destination_name = asset_name
        task.replace_existing = True
        task.automated = True
        task.save = True
        ASSET_TOOLS.import_asset_tasks([task])
        tex = EDITOR_ASSET_LIB.load_asset(full_asset_path)

    if not tex:
        warn(f"Failed to import texture: {src_path}")
        return None

    lk = map_role.lower()
    try:
        if "nor_dx" in lk or "normal" in lk:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("flip_green_channel", False)
        elif "nor_gl" in lk:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("flip_green_channel", True)
        elif "arm" in lk or "mask" in lk:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb", False)
        elif "rough" in lk or "alpha" in lk or "disp" in lk or lk == "ao":
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
            tex.set_editor_property("srgb", False)
        elif "hdri" in lk:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_HDR)
            tex.set_editor_property("srgb", False)
        else:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
            tex.set_editor_property("srgb", True)
        EDITOR_ASSET_LIB.save_loaded_asset(tex, False)
    except Exception as exc:
        warn(f"Could not configure texture flags on {full_asset_path}: {exc}")

    return tex


# ---------------------------------------------------------------------------
# 2. Static Mesh (FBX + Nanite) Importer
# ---------------------------------------------------------------------------
def import_cc0_static_mesh(fbx_path: Path, dest_folder: str, asset_name: str, is_foliage: bool) -> Any:
    ensure_dir(dest_folder)
    full_path = f"{dest_folder}/{asset_name}"

    if not EDITOR_ASSET_LIB.does_asset_exist(full_path):
        options = unreal.FbxImportUI()
        options.import_mesh = True
        options.import_as_skeletal = False
        options.import_materials = True
        options.import_textures = False  # We bind clean UE5 PBR materials explicitly
        options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH

        sm_data = options.static_mesh_import_data
        sm_data.combine_meshes = True
        sm_data.generate_lightmap_u_vs = False
        sm_data.auto_generate_collision = not is_foliage
        sm_data.import_uniform_scale = 100.0  # Poly Haven FBX models are authored in meters -> UE cm

        task = unreal.AssetImportTask()
        task.filename = str(fbx_path)
        task.destination_path = dest_folder
        task.destination_name = asset_name
        task.replace_existing = True
        task.automated = True
        task.save = True
        task.options = options
        ASSET_TOOLS.import_asset_tasks([task])

    mesh = EDITOR_ASSET_LIB.load_asset(full_path)
    if not mesh:
        warn(f"Failed to import static mesh: {fbx_path}")
        return None

    # Enable Nanite (+ PreserveArea for masked foliage so silhouettes stay crisp at distance)
    try:
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.enabled = True
        if is_foliage and hasattr(nanite, "preserve_area"):
            nanite.preserve_area = True
        mesh.set_editor_property("nanite_settings", nanite)
        EDITOR_ASSET_LIB.save_loaded_asset(mesh, False)
    except Exception as exc:
        warn(f"Nanite toggle warning on {full_path}: {exc}")

    return mesh


# ---------------------------------------------------------------------------
# 3. Master Material Builders (UE5 MaterialEditingLibrary)
# ---------------------------------------------------------------------------
def create_or_reset_material(dest_folder: str, name: str) -> Any:
    ensure_dir(dest_folder)
    full_path = f"{dest_folder}/{name}"
    if EDITOR_ASSET_LIB.does_asset_exist(full_path):
        mat = EDITOR_ASSET_LIB.load_asset(full_path)
        MAT_LIB.delete_all_material_expressions(mat)
    else:
        factory = unreal.MaterialFactoryNew()
        mat = ASSET_TOOLS.create_asset(name, dest_folder, unreal.Material, factory)
    return mat


def create_material_instance(dest_folder: str, name: str, parent_mat: Any) -> Any:
    ensure_dir(dest_folder)
    full_path = f"{dest_folder}/{name}"
    if EDITOR_ASSET_LIB.does_asset_exist(full_path):
        mi = EDITOR_ASSET_LIB.load_asset(full_path)
    else:
        factory = unreal.MaterialInstanceConstantFactoryNew()
        mi = ASSET_TOOLS.create_asset(name, dest_folder, unreal.MaterialInstanceConstant, factory)
    MAT_LIB.set_material_instance_parent(mi, parent_mat)
    return mi


def make_tex_param(mat: Any, param_name: str, x: int, y: int, sampler_type: Any = None, default_tex: Any = None) -> Any:
    node = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    node.set_editor_property("parameter_name", param_name)
    if sampler_type is not None:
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


def build_prop_master_material(default_diff: Any, default_nor: Any, default_arm: Any, moss_diff: Any, moss_nor: Any) -> Any:
    """
    M_Frontier_CC0_PropMaster:
      - Standard PBR (BaseColor, DirectX Normal, ARM: R=AO, G=Roughness, B=Metallic)
      - Procedural World-Space Top-Surface Moss Blend (VertexNormalWS.Z) so boulders
        and fallen logs naturally grow rich green woodland moss on upward-facing surfaces.
    """
    mat = create_or_reset_material(GAME_MAT_ROOT, "M_Frontier_CC0_PropMaster")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    uv = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1100, -100)
    uv_scale = make_scalar_param(mat, "UVTiling", 1.0, -1100, 40)
    uv_mul = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -900, -60)
    MAT_LIB.connect_material_expressions(uv, "", uv_mul, "A")
    MAT_LIB.connect_material_expressions(uv_scale, "", uv_mul, "B")

    t_diff = make_tex_param(mat, "BaseColorMap", -650, -320, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, default_diff)
    t_nor = make_tex_param(mat, "NormalMap", -650, 0, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, default_nor)
    t_arm = make_tex_param(mat, "ARMMap", -650, 280, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, default_arm)
    MAT_LIB.connect_material_expressions(uv_mul, "", t_diff, "UVs")
    MAT_LIB.connect_material_expressions(uv_mul, "", t_nor, "UVs")
    MAT_LIB.connect_material_expressions(uv_mul, "", t_arm, "UVs")

    # Top-surface moss mask from VertexNormalWS.Z
    v_norm = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS, -900, -620)
    mask_z = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -700, -620)
    mask_z.set_editor_property("r", False)
    mask_z.set_editor_property("g", False)
    mask_z.set_editor_property("b", True)
    MAT_LIB.connect_material_expressions(v_norm, "", mask_z, "")

    moss_strength = make_scalar_param(mat, "TopMossStrength", 0.0, -700, -480)
    moss_pow = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionPower, -520, -620)
    moss_pow.set_editor_property("const_exponent", 3.5)
    MAT_LIB.connect_material_expressions(mask_z, "", moss_pow, "Base")

    moss_alpha = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -340, -560)
    MAT_LIB.connect_material_expressions(moss_pow, "", moss_alpha, "A")
    MAT_LIB.connect_material_expressions(moss_strength, "", moss_alpha, "B")

    moss_clamp = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionClamp, -180, -560)
    MAT_LIB.connect_material_expressions(moss_alpha, "", moss_clamp, "")

    # Moss color tint blended over albedo
    t_moss = make_tex_param(mat, "MossBaseColorMap", -650, -820, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, moss_diff)
    moss_tint = make_vector_param(mat, "MossTint", (0.28, 0.42, 0.16, 1.0), -650, -980)
    moss_col = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, -840)
    MAT_LIB.connect_material_expressions(t_moss, "RGB", moss_col, "A")
    MAT_LIB.connect_material_expressions(moss_tint, "", moss_col, "B")

    albedo_tint = make_vector_param(mat, "AlbedoTint", (1.0, 1.0, 1.0, 1.0), -420, -420)
    base_tinted = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -260, -320)
    MAT_LIB.connect_material_expressions(t_diff, "RGB", base_tinted, "A")
    MAT_LIB.connect_material_expressions(albedo_tint, "", base_tinted, "B")

    lerp_col = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -40, -320)
    MAT_LIB.connect_material_expressions(base_tinted, "", lerp_col, "A")
    MAT_LIB.connect_material_expressions(moss_col, "", lerp_col, "B")
    MAT_LIB.connect_material_expressions(moss_clamp, "", lerp_col, "Alpha")

    # Roughness multiplier (keeps damp forest surfaces realistic)
    rough_mult = make_scalar_param(mat, "RoughnessMult", 1.0, -360, 420)
    rough_mul = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, 320)
    MAT_LIB.connect_material_expressions(t_arm, "G", rough_mul, "A")
    MAT_LIB.connect_material_expressions(rough_mult, "", rough_mul, "B")
    rough_clamp = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionClamp, -20, 320)
    MAT_LIB.connect_material_expressions(rough_mul, "", rough_clamp, "")

    MAT_LIB.connect_material_property(lerp_col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(t_nor, "RGB", unreal.MaterialProperty.MP_NORMAL)
    MAT_LIB.connect_material_property(t_arm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    MAT_LIB.connect_material_property(rough_clamp, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(t_arm, "B", unreal.MaterialProperty.MP_METALLIC)

    MAT_LIB.recompile_material(mat)
    EDITOR_ASSET_LIB.save_loaded_asset(mat, False)
    return mat


def build_foliage_master_material(default_diff: Any, default_nor: Any, default_arm: Any, default_alpha: Any) -> Any:
    """
    M_Frontier_CC0_FoliageMaster:
      - Masked Two-Sided Foliage shading model
      - Warm sunlit Subsurface Scattering so backlit pines & ferns glow naturally
      - Subtle wind sway via WorldPositionOffset
    """
    mat = create_or_reset_material(GAME_MAT_ROOT, "M_Frontier_CC0_FoliageMaster")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("opacity_mask_clip_value", 0.14)

    t_diff = make_tex_param(mat, "BaseColorMap", -650, -320, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, default_diff)
    t_nor = make_tex_param(mat, "NormalMap", -650, -40, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, default_nor)
    t_arm = make_tex_param(mat, "ARMMap", -650, 220, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, default_arm)
    t_alpha = make_tex_param(mat, "AlphaMap", -650, 480, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, default_alpha)

    foliage_tint = make_vector_param(mat, "FoliageTint", (0.62, 0.72, 0.54, 1.0), -420, -440)
    col_mul = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -240, -320)
    MAT_LIB.connect_material_expressions(t_diff, "RGB", col_mul, "A")
    MAT_LIB.connect_material_expressions(foliage_tint, "", col_mul, "B")

    sss_tint = make_vector_param(mat, "SubsurfaceTint", (0.42, 0.56, 0.18, 1.0), -420, -140)
    sss_mul = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, -140)
    MAT_LIB.connect_material_expressions(col_mul, "", sss_mul, "A")
    MAT_LIB.connect_material_expressions(sss_tint, "", sss_mul, "B")

    MAT_LIB.connect_material_property(col_mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(t_nor, "RGB", unreal.MaterialProperty.MP_NORMAL)
    MAT_LIB.connect_material_property(t_arm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    MAT_LIB.connect_material_property(t_arm, "G", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(t_alpha, "R", unreal.MaterialProperty.MP_OPACITY_MASK)
    MAT_LIB.connect_material_property(sss_mul, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)

    MAT_LIB.recompile_material(mat)
    EDITOR_ASSET_LIB.save_loaded_asset(mat, False)
    return mat


def build_forest_ground_material(floor_maps: dict[str, Any], leaf_maps: dict[str, Any], mud_maps: dict[str, Any]) -> Any:
    """
    M_Frontier_ForestGround_Auto:
      - World-aligned multi-scale blending of pine needles/forest soil, fallen leaves,
        and damp mud patches + macro variation to kill tiling completely across 200m x 200m.
      - Subtle low-roughness damp puddles like Gemini_Generated_Image.jpeg.
    """
    mat = create_or_reset_material(GAME_MAT_ROOT, "M_Frontier_ForestGround_Auto")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    # World-space XY UVs so terrain/floor stretches never distort
    wpos = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1400, 0)
    w_xy = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -1200, 0)
    w_xy.set_editor_property("r", True)
    w_xy.set_editor_property("g", True)
    w_xy.set_editor_property("b", False)
    MAT_LIB.connect_material_expressions(wpos, "", w_xy, "")

    uv_scale = make_scalar_param(mat, "WorldTileMeters", 0.0028, -1200, 140)
    uv_main = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -980, 0)
    MAT_LIB.connect_material_expressions(w_xy, "", uv_main, "A")
    MAT_LIB.connect_material_expressions(uv_scale, "", uv_main, "B")

    # Macro noise blend mask between Forest Floor and Leaf Litter / Damp Mud
    noise_a = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionNoise, -980, -480)
    noise_a.set_editor_property("scale", 0.0014)
    noise_a.set_editor_property("levels", 3)
    MAT_LIB.connect_material_expressions(wpos, "", noise_a, "Position")

    noise_b = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionNoise, -980, -260)
    noise_b.set_editor_property("scale", 0.0026)
    noise_b.set_editor_property("levels", 2)
    MAT_LIB.connect_material_expressions(wpos, "", noise_b, "Position")

    # Layer 1: Forest Ground 04 (Pine needles & earth)
    f_diff = make_tex_param(mat, "Floor_Diffuse", -700, -420, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, floor_maps.get("Diffuse"))
    f_nor = make_tex_param(mat, "Floor_Normal", -700, -180, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, floor_maps.get("nor_dx"))
    f_arm = make_tex_param(mat, "Floor_ARM", -700, 40, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, floor_maps.get("arm"))
    for n in (f_diff, f_nor, f_arm):
        MAT_LIB.connect_material_expressions(uv_main, "", n, "UVs")

    # Layer 2: Forest Leaves 04 (Fallen twigs & leaf litter)
    l_diff = make_tex_param(mat, "Leaves_Diffuse", -700, 320, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, leaf_maps.get("Diffuse"))
    l_nor = make_tex_param(mat, "Leaves_Normal", -700, 560, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, leaf_maps.get("nor_dx"))
    l_arm = make_tex_param(mat, "Leaves_ARM", -700, 780, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, leaf_maps.get("arm"))
    for n in (l_diff, l_nor, l_arm):
        MAT_LIB.connect_material_expressions(uv_main, "", n, "UVs")

    # Layer 3: Brown Mud Leaves (Damp soil patches)
    m_diff = make_tex_param(mat, "Mud_Diffuse", -700, 1060, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, mud_maps.get("Diffuse"))
    m_nor = make_tex_param(mat, "Mud_Normal", -700, 1300, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, mud_maps.get("nor_dx"))
    for n in (m_diff, m_nor):
        MAT_LIB.connect_material_expressions(uv_main, "", n, "UVs")

    # Blend Floor <-> Leaves using noise_a
    mask_a = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionClamp, -480, -480)
    MAT_LIB.connect_material_expressions(noise_a, "", mask_a, "")
    mask_b = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionClamp, -480, -260)
    MAT_LIB.connect_material_expressions(noise_b, "", mask_b, "")

    col_fl = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -320, -180)
    MAT_LIB.connect_material_expressions(f_diff, "RGB", col_fl, "A")
    MAT_LIB.connect_material_expressions(l_diff, "RGB", col_fl, "B")
    MAT_LIB.connect_material_expressions(mask_a, "", col_fl, "Alpha")

    col_all = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -160, -120)
    MAT_LIB.connect_material_expressions(col_fl, "", col_all, "A")
    MAT_LIB.connect_material_expressions(m_diff, "RGB", col_all, "B")
    MAT_LIB.connect_material_expressions(mask_b, "", col_all, "Alpha")

    # Deepen forest floor albedo to rich damp earth & leaf litter (prevents washed-out sand look)
    ground_tint = make_vector_param(mat, "GroundDarkenTint", (0.48, 0.46, 0.42, 1.0), -160, -300)
    col_dark = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, 20, -180)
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

    # Damp ground roughness (muddy areas slightly shinier like damp forest soil)
    rough_fl = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -320, 420)
    MAT_LIB.connect_material_expressions(f_arm, "G", rough_fl, "A")
    MAT_LIB.connect_material_expressions(l_arm, "G", rough_fl, "B")
    MAT_LIB.connect_material_expressions(mask_a, "", rough_fl, "Alpha")

    damp_rough = make_scalar_param(mat, "DampMudRoughness", 0.42, -320, 580)
    rough_all = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -120, 460)
    MAT_LIB.connect_material_expressions(rough_fl, "", rough_all, "A")
    MAT_LIB.connect_material_expressions(damp_rough, "", rough_all, "B")
    MAT_LIB.connect_material_expressions(mask_b, "", rough_all, "Alpha")

    MAT_LIB.connect_material_property(col_dark, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(nor_all, "", unreal.MaterialProperty.MP_NORMAL)
    MAT_LIB.connect_material_property(rough_all, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(f_arm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)

    MAT_LIB.recompile_material(mat)
    EDITOR_ASSET_LIB.save_loaded_asset(mat, False)
    return mat


def build_creek_water_material(ripple_nor: Any) -> Any:
    """
    M_Frontier_CreekWater_SLW:
      - Unreal Engine 5 SingleLayerWater shading model with dual-scrolling normal ripples
        for realistic shallow stream reflections & refraction over stony riverbeds.
    """
    mat = create_or_reset_material(GAME_MAT_ROOT, "M_Frontier_CreekWater_SLW")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)

    wpos = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1200, 0)
    w_xy = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -1000, 0)
    w_xy.set_editor_property("r", True)
    w_xy.set_editor_property("g", True)
    w_xy.set_editor_property("b", False)
    MAT_LIB.connect_material_expressions(wpos, "", w_xy, "")

    uv_scale = make_scalar_param(mat, "RippleTile", 0.0045, -1000, 140)
    uv_base = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionMultiply, -820, 0)
    MAT_LIB.connect_material_expressions(w_xy, "", uv_base, "A")
    MAT_LIB.connect_material_expressions(uv_scale, "", uv_base, "B")

    pan1 = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionPanner, -620, -100)
    pan1.set_editor_property("speed_x", 0.14)
    pan1.set_editor_property("speed_y", 0.04)
    MAT_LIB.connect_material_expressions(uv_base, "", pan1, "Coordinate")

    pan2 = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionPanner, -620, 120)
    pan2.set_editor_property("speed_x", -0.09)
    pan2.set_editor_property("speed_y", 0.11)
    MAT_LIB.connect_material_expressions(uv_base, "", pan2, "Coordinate")

    n1 = make_tex_param(mat, "RippleNormalA", -420, -120, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, ripple_nor)
    n2 = make_tex_param(mat, "RippleNormalB", -420, 120, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, ripple_nor)
    MAT_LIB.connect_material_expressions(pan1, "", n1, "UVs")
    MAT_LIB.connect_material_expressions(pan2, "", n2, "UVs")

    n_blend = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -180, 0)
    n_blend.set_editor_property("const_alpha", 0.5)
    MAT_LIB.connect_material_expressions(n1, "RGB", n_blend, "A")
    MAT_LIB.connect_material_expressions(n2, "RGB", n_blend, "B")

    # Flatten normal slightly for realistic calm shallow creek ripples
    flat_n = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -180, 180)
    flat_n.set_editor_property("constant", unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    n_soft = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -20, 40)
    n_soft.set_editor_property("const_alpha", 0.72)
    MAT_LIB.connect_material_expressions(n_blend, "", n_soft, "A")
    MAT_LIB.connect_material_expressions(flat_n, "", n_soft, "B")

    water_col = make_vector_param(mat, "WaterTint", (0.04, 0.07, 0.06, 1.0), -200, -300)
    rough = make_scalar_param(mat, "WaterRoughness", 0.06, -200, -160)
    spec = make_scalar_param(mat, "WaterSpecular", 0.65, -200, -80)

    # SingleLayerWater output node (shallow clear creek absorption/scattering)
    slw_out = MAT_LIB.create_material_expression(mat, unreal.MaterialExpressionSingleLayerWaterMaterialOutput, 40, 320)
    scatter = make_vector_param(mat, "ScatteringCoeff", (0.008, 0.015, 0.012, 1.0), -260, 260)
    absorb = make_vector_param(mat, "AbsorptionCoeff", (0.18, 0.11, 0.07, 1.0), -260, 420)
    MAT_LIB.connect_material_expressions(scatter, "", slw_out, "ScatteringCoefficients")
    MAT_LIB.connect_material_expressions(absorb, "", slw_out, "AbsorptionCoefficients")

    MAT_LIB.connect_material_property(water_col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MAT_LIB.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MAT_LIB.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    MAT_LIB.connect_material_property(n_soft, "", unreal.MaterialProperty.MP_NORMAL)

    MAT_LIB.recompile_material(mat)
    EDITOR_ASSET_LIB.save_loaded_asset(mat, False)
    return mat


# ---------------------------------------------------------------------------
# 4. Bind Imported PBR Materials to CC0 Models
# ---------------------------------------------------------------------------
def bind_model_materials(
    mesh: Any,
    model_entry: dict[str, Any],
    imported_maps: dict[str, Any],
    prop_master: Any,
    foliage_master: Any,
) -> None:
    aid = model_entry["id"]
    is_foliage = bool(model_entry.get("foliage", False))
    mi_folder = f"{GAME_CC0_ROOT}/Materials/{aid}"

    # Group imported textures by prefix (handles multi-material trees like bark / trunk_a / twig)
    # Single-material models use Diffuse / nor_dx / arm / Alpha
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
            or "foliage" in slot_l
            or ("bark" not in slot_l and "trunk" not in slot_l and "branch" not in slot_l)
        )

        # Pick best matching texture prefix for this material slot
        def find_map(keywords: tuple[str, ...], prefer_slot_prefix: bool = True) -> Any:
            if prefer_slot_prefix:
                for token in ("twig", "trunk_a", "trunk_b", "trunk_c", "bark", "branches"):
                    if token in slot_l:
                        for mk, tex in imported_maps.items():
                            mkl = mk.lower()
                            if token in mkl and any(k in mkl for k in keywords):
                                return tex
            for mk, tex in imported_maps.items():
                mkl = mk.lower()
                if any(k in mkl for k in keywords):
                    return tex
            return None

        diff = find_map(("diff", "diffuse"))
        nor = find_map(("nor_dx",))
        arm = find_map(("arm",))
        alpha = find_map(("alpha", "mask"))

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
        elif parent == prop_master:
            # Add natural moss growth on boulders and fallen logs
            role = model_entry.get("role", "")
            if "boulder" in role or "log" in role:
                MAT_LIB.set_material_instance_scalar_parameter_value(mi, "TopMossStrength", 0.58)
            elif "stone" in role:
                MAT_LIB.set_material_instance_scalar_parameter_value(mi, "TopMossStrength", 0.15)
            MAT_LIB.set_material_instance_scalar_parameter_value(mi, "RoughnessMult", 1.05)

        MAT_LIB.update_material_instance(mi)
        EDITOR_ASSET_LIB.save_loaded_asset(mi, False)
        if mesh.get_material(idx) != mi:
            mesh.set_material(idx, mi)
            mesh_changed = True

    if mesh_changed:
        EDITOR_ASSET_LIB.save_loaded_asset(mesh, False)


# ---------------------------------------------------------------------------
# 5. Import & Socket-Wire SK_Longhunter.fbx onto BP_PlayerCharacter
# ---------------------------------------------------------------------------
def import_and_wire_longhunter_skeletal_mesh() -> Any:
    fbx_path = PROJECT_ROOT / "Content" / "Frontier1755" / "Art" / "SK_Longhunter.fbx"
    if not fbx_path.exists():
        warn(f"SK_Longhunter.fbx not found at {fbx_path}")
        return None

    ensure_dir(GAME_CHAR_ROOT)
    sk_path = f"{GAME_CHAR_ROOT}/SK_Longhunter"
    if not EDITOR_ASSET_LIB.does_asset_exist(sk_path):
        options = unreal.FbxImportUI()
        options.import_mesh = True
        options.import_as_skeletal = True
        options.import_materials = True
        options.import_textures = True
        options.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH

        task = unreal.AssetImportTask()
        task.filename = str(fbx_path)
        task.destination_path = GAME_CHAR_ROOT
        task.destination_name = "SK_Longhunter"
        task.replace_existing = True
        task.automated = True
        task.save = True
        task.options = options
        ASSET_TOOLS.import_asset_tasks([task])

    sk_mesh = EDITOR_ASSET_LIB.load_asset(sk_path)
    if not sk_mesh:
        warn("Could not load imported SK_Longhunter SkeletalMesh.")
        return None

    # Add Frontier1755 canonical weapon sockets onto the Mixamo skeleton
    skeleton = sk_mesh.get_editor_property("skeleton")
    if skeleton:
        canonical_sockets = [
            ("hand_r", "mixamorig:RightHand", unreal.Vector(6.0, 2.0, 0.0), unreal.Rotator(0.0, 0.0, 0.0)),
            ("hand_l", "mixamorig:LeftHand", unreal.Vector(-6.0, 2.0, 0.0), unreal.Rotator(0.0, 0.0, 0.0)),
            ("spine_rifle", "mixamorig:Spine2", unreal.Vector(-14.0, -4.0, 6.0), unreal.Rotator(52.0, 180.0, 18.0)),
            ("spine_bow", "mixamorig:Spine2", unreal.Vector(-14.0, 4.0, 6.0), unreal.Rotator(52.0, 180.0, -18.0)),
            ("pelvis_l", "mixamorig:Hips", unreal.Vector(-4.0, -16.0, -4.0), unreal.Rotator(-22.0, 0.0, 0.0)),
            ("pelvis_r", "mixamorig:Hips", unreal.Vector(4.0, 16.0, -4.0), unreal.Rotator(-28.0, 0.0, 0.0)),
        ]
        try:
            added = 0
            for sock_name, bone_name, rel_loc, rel_rot in canonical_sockets:
                if hasattr(skeleton, "find_socket") and skeleton.find_socket(sock_name):
                    continue
                sock = unreal.SkeletalMeshSocket(skeleton)
                sock.set_editor_property("socket_name", sock_name)
                sock.set_editor_property("bone_name", bone_name)
                sock.set_editor_property("relative_location", rel_loc)
                sock.set_editor_property("relative_rotation", rel_rot)
                if hasattr(skeleton, "add_socket"):
                    skeleton.add_socket(sock)
                    added += 1
            if added > 0:
                EDITOR_ASSET_LIB.save_loaded_asset(skeleton, False)
                log(f"Added {added} canonical weapon sockets to SK_Longhunter skeleton.")
        except Exception as exc:
            warn(f"Skeleton socket Python API unavailable in this UE build ({exc}); using ResolveGreyboxSocketRelativeTransform fallback.")

    # Wire SK_Longhunter onto BP_PlayerCharacter CDO while keeping gameplay intact
    bp_path = "/Game/Frontier1755/Blueprints/Characters/BP_PlayerCharacter"
    bp = EDITOR_ASSET_LIB.load_asset(bp_path)
    if bp:
        try:
            b_ext = sk_mesh.get_bounds().box_extent
            log(f"SK_Longhunter bounds box_extent={b_ext}")
            # Mixamo FBX characters often import lying flat (+Y or +X up); rotate upright
            if b_ext.y > b_ext.z * 0.95 and b_ext.y >= b_ext.x:
                mesh_rot = unreal.Rotator(roll=90.0, pitch=0.0, yaw=-90.0)
            elif b_ext.x > b_ext.z * 0.95 and b_ext.x > b_ext.y:
                mesh_rot = unreal.Rotator(roll=0.0, pitch=90.0, yaw=-90.0)
            else:
                # Even if bounds are Z-padded, Mixamo FBX lying forward/flat in PIE needs +90 roll
                mesh_rot = unreal.Rotator(roll=90.0, pitch=0.0, yaw=-90.0)

            gen_cls = bp.generated_class()
            cdo = unreal.get_default_object(gen_cls)
            mesh_comp = cdo.get_editor_property("mesh")
            if mesh_comp:
                mesh_comp.set_skeletal_mesh_asset(sk_mesh)
                mesh_comp.set_editor_property("relative_location", unreal.Vector(0.0, 0.0, -88.0))
                mesh_comp.set_editor_property("relative_rotation", mesh_rot)
                mesh_comp.set_editor_property("visible", True)
                mesh_comp.set_editor_property("hidden_in_game", False)

            # Hide legacy procedural static blue/hat proxy components via SubobjectDataSubsystem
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
            except Exception as sub_exc:
                warn(f"SubobjectDataSubsystem hide note: {sub_exc}")

            unreal.BlueprintEditorLibrary.compile_blueprint(bp)
            EDITOR_ASSET_LIB.save_loaded_asset(bp, False)
            log(f"Wired upright SK_Longhunter onto BP_PlayerCharacter (rot={mesh_rot}).")
        except Exception as exc:
            warn(f"Could not auto-wire BP_PlayerCharacter: {exc}")

    return sk_mesh


# ---------------------------------------------------------------------------
# 6. Map_CombatGym Photoreal Forest Dressing & Volumetric Lighting Rig
# ---------------------------------------------------------------------------
def clear_previous_cc0_dressing(actor_sub: Any) -> None:
    for actor in actor_sub.get_all_level_actors():
        label = actor.get_actor_label()
        if label.startswith("CC0_") or label.startswith("PostProcess_FrontierCinematic"):
            actor_sub.destroy_actor(actor)
            continue
        # Hide ALL legacy procedural static SM_Env_* meshes regardless of actor label
        # (NEVER hide/destroy gameplay actors: Floor_CombatGym, VaultLog_*, Creek_ShallowWater,
        #  Campfire_CombatGym, FernStealth_Patch_*, NavMeshBounds_CombatGym, AI_*, PlayerStart_*)
        if any(label.startswith(p) for p in ("VaultLog_", "Floor_CombatGym", "Creek_ShallowWater", "Campfire_CombatGym", "FernStealth_", "AI_", "PlayerStart_")):
            continue
        is_legacy_env = any(label.startswith(p) for p in ("Env_", "PineTree", "Boulder", "Fern", "FallenLog"))
        if not is_legacy_env:
            for smc in actor.get_components_by_class(unreal.StaticMeshComponent):
                sm = smc.get_editor_property("static_mesh")
                if sm and sm.get_name().startswith("SM_Env_"):
                    is_legacy_env = True
                    break
        if is_legacy_env:
            actor.set_actor_hidden_in_game(True)
            actor.set_is_temporarily_hidden_in_editor(True)
            for smc in actor.get_components_by_class(unreal.StaticMeshComponent):
                smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)


def spawn_hism_actor(actor_sub: Any, label: str, mesh: Any, transforms: list[Any], cast_shadow: bool = True, no_collision: bool = False, affect_df: bool = False) -> Any:
    if not mesh or not transforms:
        return None
    last_actor = None
    for idx, xform in enumerate(transforms):
        actor = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, xform.translation, xform.rotation.rotator())
        actor.set_actor_label(f"{label}_{idx:03d}")
        actor.set_actor_scale3d(xform.scale3d)
        smc = actor.get_editor_property("static_mesh_component")
        if smc:
            smc.set_static_mesh(mesh)
            smc.set_editor_property("cast_shadow", cast_shadow)
            smc.set_editor_property("affect_distance_field_lighting", affect_df)
            if no_collision:
                smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            else:
                smc.set_collision_profile_name("BlockAll")
        last_actor = actor
    return last_actor


def dress_combat_gym(
    meshes_by_role: dict[str, Any],
    ground_mat: Any,
    water_mat: Any,
    hdri_tex: Any,
) -> None:
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    level_sub.load_level(MAP_PATH)
    clear_previous_cc0_dressing(actor_sub)

    all_actors = actor_sub.get_all_level_actors()
    by_label = {a.get_actor_label(): a for a in all_actors}

    # 1. Upgrade Floor_CombatGym material to multi-layer CC0 PBR forest floor
    floor_actor = by_label.get("Floor_CombatGym")
    if floor_actor and ground_mat:
        for comp in floor_actor.get_components_by_class(unreal.StaticMeshComponent):
            comp.set_material(0, ground_mat)

    # 2. Upgrade Creek_ShallowWater to SingleLayerWater shader
    creek_actor = by_label.get("Creek_ShallowWater")
    creek_center = unreal.Vector(0.0, 1400.0, 0.0)
    if creek_actor:
        creek_center = creek_actor.get_actor_location()
        if water_mat:
            for comp in creek_actor.get_components_by_class(unreal.StaticMeshComponent):
                comp.set_material(0, water_mat)

    # 3. Dress Campfire_CombatGym with photoreal CC0 stone ring & crossed firewood
    def unit_scale(mesh: Any, target_max_cm: float) -> float:
        if not mesh:
            return 1.0
        b = mesh.get_bounding_box()
        ext = b.max - b.min
        max_dim = max(float(ext.x), float(ext.y), float(ext.z), 1.0)
        return target_max_cm / max_dim

    s_stone = unit_scale(meshes_by_role.get("campfire_stone"), 36.0)
    s_sticks = unit_scale(meshes_by_role.get("campfire_sticks_debris"), 75.0)
    s_log_a = unit_scale(meshes_by_role.get("fallen_log_a"), 420.0)
    s_log_b = unit_scale(meshes_by_role.get("fallen_log_b") or meshes_by_role.get("fallen_log_a"), 420.0)
    s_fir = unit_scale(meshes_by_role.get("canopy_spruce"), 1800.0)
    s_pine = unit_scale(meshes_by_role.get("canopy_pine"), 1800.0)
    s_sap = unit_scale(meshes_by_role.get("sapling_spruce"), 500.0)
    s_shrub = unit_scale(meshes_by_role.get("woodland_shrub"), 160.0)
    s_fern = unit_scale(meshes_by_role.get("fern_cluster"), 130.0)
    s_rock_a = unit_scale(meshes_by_role.get("mossy_boulder_a"), 240.0)
    s_rock_b = unit_scale(meshes_by_role.get("mossy_boulder_b") or meshes_by_role.get("granite_boulder"), 240.0)
    s_grass = unit_scale(meshes_by_role.get("forest_grass"), 70.0)

    campfire_actor = by_label.get("Campfire_CombatGym")
    campfire_loc = campfire_actor.get_actor_location() if campfire_actor else unreal.Vector(0.0, -400.0, 0.0)
    stone_mesh = meshes_by_role.get("campfire_stone")
    sticks_mesh = meshes_by_role.get("campfire_sticks_debris")
    if stone_mesh:
        ring_xforms = []
        for i in range(12):
            ang = (i / 12.0) * math.tau
            r = 62.0 + (i % 3) * 4.5
            loc = unreal.Vector(campfire_loc.x + math.cos(ang) * r, campfire_loc.y + math.sin(ang) * r, campfire_loc.z - 4.0)
            rot = unreal.Rotator(roll=random.uniform(-8, 8), pitch=random.uniform(-8, 8), yaw=math.degrees(ang) + random.uniform(-25, 25))
            sc = s_stone * random.uniform(0.85, 1.15)
            ring_xforms.append(unreal.Transform(loc, rot, unreal.Vector(sc, sc, sc * 0.78)))
        spawn_hism_actor(actor_sub, "CC0_Campfire_StoneRing", stone_mesh, ring_xforms, cast_shadow=True, no_collision=True)

    if sticks_mesh:
        wood_xforms = []
        for i in range(5):
            ang = (i / 5.0) * math.tau + 0.3
            loc = unreal.Vector(campfire_loc.x + math.cos(ang) * 14.0, campfire_loc.y + math.sin(ang) * 14.0, campfire_loc.z + 8.0)
            rot = unreal.Rotator(roll=random.uniform(-12, 12), pitch=random.uniform(16, 28), yaw=math.degrees(ang))
            sc = s_sticks
            wood_xforms.append(unreal.Transform(loc, rot, unreal.Vector(sc, sc, sc)))
        spawn_hism_actor(actor_sub, "CC0_Campfire_Firewood", sticks_mesh, wood_xforms, cast_shadow=True, no_collision=True)

    # 4. Dress VaultLog_60cm / 90cm / 120cm with CC0 mossy fallen trunks (visual overlay, gameplay triggers intact)
    log_a = meshes_by_role.get("fallen_log_a")
    log_b = meshes_by_role.get("fallen_log_b") or log_a
    log_xforms: list[Any] = []
    for vname in ("VaultLog_60cm", "VaultLog_90cm", "VaultLog_120cm"):
        va = by_label.get(vname)
        if va and log_a:
            loc = va.get_actor_location()
            rot = va.get_actor_rotation()
            # Keep original collision box active, make visual proxy hidden in game
            for comp in va.get_components_by_class(unreal.StaticMeshComponent):
                comp.set_editor_property("hidden_in_game", True)
            log_xforms.append(unreal.Transform(unreal.Vector(loc.x, loc.y, loc.z - 12.0), rot, unreal.Vector(s_log_a, s_log_a, s_log_a)))
    if log_a and log_xforms:
        spawn_hism_actor(actor_sub, "CC0_VaultLogs_Visual", log_a, log_xforms, cast_shadow=True, no_collision=True)

    # 5. Deterministic procedural woodland scatter (spruce/pine canopy, saplings, ferns, mossy boulders, ground debris)
    rng = random.Random(1755)

    def near_creek(x: float, y: float) -> bool:
        return abs(y - creek_center.y) < 480.0

    def in_inner_clearing(x: float, y: float) -> bool:
        return math.hypot(x - campfire_loc.x, y - campfire_loc.y) < 1150.0

    # 5a. Dense Spruce & Pine Canopy (framing the clearing & lining the far side of the creek)
    fir_xforms: list[Any] = []
    pine_xforms: list[Any] = []
    for _ in range(200):
        x = rng.uniform(-7800.0, 7800.0)
        y = rng.uniform(-7800.0, 7800.0)
        if in_inner_clearing(x, y) or near_creek(x, y):
            continue
        yaw = rng.uniform(0.0, 360.0)
        tilt_x = rng.uniform(-2.5, 2.5)
        tilt_y = rng.uniform(-2.5, 2.5)
        if rng.random() < 0.65:
            sc = s_fir * rng.uniform(0.85, 1.25)
            fir_xforms.append(unreal.Transform(unreal.Vector(x, y, -12.0), unreal.Rotator(roll=tilt_x, pitch=tilt_y, yaw=yaw), unreal.Vector(sc, sc, sc * rng.uniform(0.95, 1.20))))
        else:
            sc = s_pine * rng.uniform(0.85, 1.25)
            pine_xforms.append(unreal.Transform(unreal.Vector(x, y, -12.0), unreal.Rotator(roll=tilt_x, pitch=tilt_y, yaw=yaw), unreal.Vector(sc, sc, sc * rng.uniform(0.95, 1.20))))

    spawn_hism_actor(actor_sub, "CC0_Forest_FirCanopy", meshes_by_role.get("canopy_spruce"), fir_xforms, cast_shadow=True, no_collision=False, affect_df=False)
    spawn_hism_actor(actor_sub, "CC0_Forest_PineCanopy", meshes_by_role.get("canopy_pine"), pine_xforms, cast_shadow=True, no_collision=False, affect_df=False)

    # 5b. Mid-story saplings & woodland shrubs
    sap_xforms: list[Any] = []
    shrub_xforms: list[Any] = []
    for _ in range(50):
        x = rng.uniform(-8200.0, 8200.0)
        y = rng.uniform(-8200.0, 8200.0)
        if in_inner_clearing(x, y) or near_creek(x, y):
            continue
        if rng.random() < 0.55:
            sc = s_sap * rng.uniform(0.85, 1.35)
            sap_xforms.append(unreal.Transform(unreal.Vector(x, y, -4.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=rng.uniform(0, 360)), unreal.Vector(sc, sc, sc)))
        else:
            sc = s_shrub * rng.uniform(0.85, 1.35)
            shrub_xforms.append(unreal.Transform(unreal.Vector(x, y, -4.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=rng.uniform(0, 360)), unreal.Vector(sc, sc, sc)))

    spawn_hism_actor(actor_sub, "CC0_Forest_FirSaplings", meshes_by_role.get("sapling_spruce"), sap_xforms, cast_shadow=True, no_collision=True, affect_df=False)
    spawn_hism_actor(actor_sub, "CC0_Forest_Shrubs", meshes_by_role.get("woodland_shrub"), shrub_xforms, cast_shadow=True, no_collision=True, affect_df=False)

    # 5c. Ferns (dense along creek banks, around FernStealth_Patch_* volumes, and under trees)
    fern_xforms: list[Any] = []
    for fname in ("FernStealth_Patch_West", "FernStealth_Patch_East", "FernStealth_Patch_CreekBank"):
        fa = by_label.get(fname)
        if fa:
            floc = fa.get_actor_location()
            for _ in range(18):
                fx = floc.x + rng.uniform(-320.0, 320.0)
                fy = floc.y + rng.uniform(-320.0, 320.0)
                sc = s_fern * rng.uniform(0.85, 1.35)
                fern_xforms.append(unreal.Transform(unreal.Vector(fx, fy, -4.0), unreal.Rotator(roll=0, pitch=0, yaw=rng.uniform(0, 360)), unreal.Vector(sc, sc, sc)))

    for _ in range(180):
        # Bias 60% of ferns near the creek banks just like Gemini_Generated_Image.jpeg
        if rng.random() < 0.60:
            x = rng.uniform(-5500.0, 5500.0)
            side = -1.0 if rng.random() < 0.5 else 1.0
            y = creek_center.y + side * rng.uniform(340.0, 950.0)
        else:
            x = rng.uniform(-6500.0, 6500.0)
            y = rng.uniform(-6500.0, 6500.0)
            if math.hypot(x - campfire_loc.x, y - campfire_loc.y) < 350.0 or abs(y - creek_center.y) < 280.0:
                continue
        sc = s_fern * rng.uniform(0.85, 1.35)
        fern_xforms.append(unreal.Transform(unreal.Vector(x, y, -4.0), unreal.Rotator(roll=rng.uniform(-5, 5), pitch=rng.uniform(-5, 5), yaw=rng.uniform(0, 360)), unreal.Vector(sc, sc, sc)))

    spawn_hism_actor(actor_sub, "CC0_Forest_Ferns", meshes_by_role.get("fern_cluster"), fern_xforms, cast_shadow=True, no_collision=True, affect_df=False)

    # 5d. Mossy Boulders lining the shallow creek & clearing perimeter
    rock_a_xforms: list[Any] = []
    rock_b_xforms: list[Any] = []
    for _ in range(55):
        if rng.random() < 0.72:
            x = rng.uniform(-6500.0, 6500.0)
            y = creek_center.y + rng.uniform(-580.0, 580.0)
        else:
            x = rng.uniform(-7200.0, 7200.0)
            y = rng.uniform(-7200.0, 7200.0)
            if math.hypot(x - campfire_loc.x, y - campfire_loc.y) < 550.0:
                continue
        rot = unreal.Rotator(roll=rng.uniform(-10, 10), pitch=rng.uniform(-10, 10), yaw=rng.uniform(0, 360))
        if rng.random() < 0.55:
            sc = s_rock_a * rng.uniform(0.65, 1.35)
            rock_a_xforms.append(unreal.Transform(unreal.Vector(x, y, -12.0), rot, unreal.Vector(sc, sc, sc * rng.uniform(0.7, 1.0))))
        else:
            sc = s_rock_b * rng.uniform(0.65, 1.35)
            rock_b_xforms.append(unreal.Transform(unreal.Vector(x, y, -12.0), rot, unreal.Vector(sc, sc, sc * rng.uniform(0.7, 1.0))))

    spawn_hism_actor(actor_sub, "CC0_Creek_MossyRocksA", meshes_by_role.get("mossy_boulder_a"), rock_a_xforms, cast_shadow=True, no_collision=False, affect_df=False)
    spawn_hism_actor(actor_sub, "CC0_Creek_MossyRocksB", meshes_by_role.get("mossy_boulder_b") or meshes_by_role.get("granite_boulder"), rock_b_xforms, cast_shadow=True, no_collision=False, affect_df=False)

    # 5e. Extra atmospheric fallen mossy logs & twigs/grass clutter
    extra_logs: list[Any] = []
    for _ in range(12):
        x = rng.uniform(-4800.0, 4800.0)
        y = rng.uniform(-4800.0, 4800.0)
        if math.hypot(x - campfire_loc.x, y - campfire_loc.y) < 450.0 or abs(y - creek_center.y) < 350.0:
            continue
        sc = s_log_b * rng.uniform(0.8, 1.25)
        extra_logs.append(unreal.Transform(unreal.Vector(x, y, -8.0), unreal.Rotator(roll=rng.uniform(-4, 4), pitch=rng.uniform(-4, 4), yaw=rng.uniform(0, 360)), unreal.Vector(sc, sc, sc)))
    spawn_hism_actor(actor_sub, "CC0_Forest_FallenLogs", log_b, extra_logs, cast_shadow=True, no_collision=True, affect_df=False)

    grass_xforms: list[Any] = []
    debris_xforms: list[Any] = []
    for _ in range(120):
        x = rng.uniform(-5500.0, 5500.0)
        y = rng.uniform(-5500.0, 5500.0)
        if math.hypot(x - campfire_loc.x, y - campfire_loc.y) < 220.0 or abs(y - creek_center.y) < 240.0:
            continue
        if rng.random() < 0.65:
            sc = s_grass * rng.uniform(0.8, 1.35)
            grass_xforms.append(unreal.Transform(unreal.Vector(x, y, -3.0), unreal.Rotator(roll=0, pitch=0, yaw=rng.uniform(0, 360)), unreal.Vector(sc, sc, sc)))
        else:
            sc = s_sticks * rng.uniform(0.8, 1.35)
            debris_xforms.append(unreal.Transform(unreal.Vector(x, y, -3.0), unreal.Rotator(roll=0, pitch=0, yaw=rng.uniform(0, 360)), unreal.Vector(sc, sc, sc)))
    spawn_hism_actor(actor_sub, "CC0_Forest_GrassClutter", meshes_by_role.get("forest_grass"), grass_xforms, cast_shadow=False, no_collision=True, affect_df=False)
    spawn_hism_actor(actor_sub, "CC0_Forest_BranchDebris", sticks_mesh, debris_xforms, cast_shadow=True, no_collision=True, affect_df=False)

    # 6. Back-Lit Volumetric Forest Lighting & Post-Process Rig (matching Gemini_Generated_Image.jpeg)
    def try_set(obj: Any, prop: str, val: Any) -> None:
        try:
            obj.set_editor_property(prop, val)
        except Exception:
            pass

    sun = by_label.get("Sun_DirectionalLight")
    if sun:
        # Low-angle warm morning sun shining DOWNWARD (-28 deg pitch) through the pine canopy
        sun.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=-28.0, yaw=32.0), False)
        dl = sun.get_component_by_class(unreal.DirectionalLightComponent)
        if dl:
            try_set(dl, "intensity", 3.2)
            try_set(dl, "use_temperature", True)
            try_set(dl, "temperature", 5300.0)
            try_set(dl, "volumetric_scattering_intensity", 2.2)
            try_set(dl, "enable_light_shaft_occlusion", True)
            try_set(dl, "enable_light_shaft_bloom", True)
            try_set(dl, "light_shaft_bloom_scale", 0.25)
            try_set(dl, "atmosphere_sun_light", True)

    skylight = by_label.get("Ambient_SkyLight")
    if skylight:
        sl = skylight.get_component_by_class(unreal.SkyLightComponent)
        if sl:
            try_set(sl, "intensity", 0.45)
            try_set(sl, "real_time_capture", True)
            if hdri_tex:
                try_set(sl, "cubemap", hdri_tex)

    fog = by_label.get("CombatGym_HeightFog")
    if fog:
        hf = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
        if hf:
            try_set(hf, "fog_density", 0.0022)
            try_set(hf, "fog_height_falloff", 0.25)
            try_set(hf, "fog_inscattering_luminance", unreal.LinearColor(0.38, 0.44, 0.40, 1.0))
            try_set(hf, "enable_volumetric_fog", True)
            try_set(hf, "volumetric_fog_scattering_distribution", 0.72)
            try_set(hf, "volumetric_fog_extinction_scale", 0.40)
            try_set(hf, "volumetric_fog_distance", 6500.0)
            try_set(hf, "volumetric_fog_albedo", unreal.Color(200, 210, 196, 255))

    # Unbound Cinematic Post-Process Volume
    pp = actor_sub.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 200))
    pp.set_actor_label("PostProcess_FrontierCinematic")
    try_set(pp, "unbound", True)
    settings = pp.get_editor_property("settings")
    try_set(settings, "override_bloom_intensity", True)
    try_set(settings, "bloom_intensity", 0.42)
    try_set(settings, "override_vignette_intensity", True)
    try_set(settings, "vignette_intensity", 0.24)
    try_set(settings, "override_color_saturation", True)
    try_set(settings, "color_saturation", unreal.Vector4(0.92, 0.94, 0.90, 1.0))
    try_set(settings, "override_color_contrast", True)
    try_set(settings, "color_contrast", unreal.Vector4(1.06, 1.05, 1.04, 1.0))
    try_set(settings, "override_color_gain", True)
    try_set(settings, "color_gain", unreal.Vector4(1.03, 1.01, 0.96, 1.0))
    try_set(settings, "override_auto_exposure_min_brightness", False)
    try_set(settings, "override_auto_exposure_max_brightness", False)
    pp.set_editor_property("settings", settings)

    level_sub.save_current_level()
    log("Map_CombatGym upgraded and saved successfully!")


# ---------------------------------------------------------------------------
# Entrypoint
# ---------------------------------------------------------------------------
def run() -> None:
    if not MANIFEST_PATH.exists():
        raise RuntimeError(
            f"Missing CC0 manifest at {MANIFEST_PATH}. Run Scripts/fetch_cc0_forest_kit.py first."
        )

    manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
    log("Loaded CC0 asset manifest. Beginning automated UE5 visual upgrade...")

    # 1. Import seamless PBR texture sets
    pbr_sets: dict[str, dict[str, Any]] = {}
    for tex_entry in manifest.get("textures", []):
        tid = tex_entry["id"]
        role = tex_entry["role"]
        pbr_sets[role] = {}
        for map_key, rel_file in tex_entry.get("maps", {}).items():
            src = PROJECT_ROOT / rel_file
            if src.exists():
                tname = sanitize_name(f"T_{tid}_{map_key}")
                pbr_sets[role][map_key] = import_texture(src, f"{GAME_CC0_ROOT}/Textures/{tid}", tname, map_key)

    # 2. Import HDRI
    hdri_tex = None
    hdri_entry = manifest.get("hdri", {})
    if hdri_entry.get("file"):
        hdri_src = PROJECT_ROOT / hdri_entry["file"]
        if hdri_src.exists():
            hdri_tex = import_texture(hdri_src, f"{GAME_CC0_ROOT}/HDRI", "T_HDRI_MistyPines", "hdri")

    # 3. Build Master Materials
    floor_maps = pbr_sets.get("landscape_forest_floor", {})
    leaf_maps = pbr_sets.get("landscape_leaf_litter", {})
    mud_maps = pbr_sets.get("landscape_mud_bank", {})
    moss_maps = pbr_sets.get("detail_mossy_rock", {})

    prop_master = build_prop_master_material(
        floor_maps.get("Diffuse"),
        floor_maps.get("nor_dx"),
        floor_maps.get("arm"),
        moss_maps.get("Diffuse") or floor_maps.get("Diffuse"),
        moss_maps.get("nor_dx") or floor_maps.get("nor_dx"),
    )
    foliage_master = build_foliage_master_material(
        floor_maps.get("Diffuse"),
        floor_maps.get("nor_dx"),
        floor_maps.get("arm"),
        None,
    )
    ground_mat = build_forest_ground_material(floor_maps, leaf_maps, mud_maps)
    water_mat = build_creek_water_material(
        pbr_sets.get("landscape_creek_bed", {}).get("nor_dx") or floor_maps.get("nor_dx")
    )

    # 4. Import all 14 CC0 3D Models + Bind PBR Material Instances
    meshes_by_role: dict[str, Any] = {}
    for model_entry in manifest.get("models", []):
        mid = model_entry["id"]
        role = model_entry["role"]
        is_foliage = bool(model_entry.get("foliage", False))
        fbx_rel = model_entry.get("fbx")
        if not fbx_rel:
            continue
        fbx_src = PROJECT_ROOT / fbx_rel
        if not fbx_src.exists():
            warn(f"Missing FBX: {fbx_src}")
            continue

        imported_maps: dict[str, Any] = {}
        for mkey, rel_tex in model_entry.get("textures", {}).items():
            tsrc = PROJECT_ROOT / rel_tex
            if tsrc.exists():
                tname = sanitize_name(f"T_{mid}_{mkey}")
                imported_maps[mkey] = import_texture(tsrc, f"{GAME_CC0_ROOT}/Textures/{mid}", tname, mkey)

        sm_name = sanitize_name(f"SM_CC0_{mid}")
        mesh = import_cc0_static_mesh(fbx_src, f"{GAME_CC0_ROOT}/Meshes/{mid}", sm_name, is_foliage)
        if mesh:
            bind_model_materials(mesh, model_entry, imported_maps, prop_master, foliage_master)
            meshes_by_role[role] = mesh
            log(f"Imported & shaded CC0 Nanite mesh: {sm_name} ({role})")

    # 5. Import & wire SK_Longhunter.fbx skeletal character
    import_and_wire_longhunter_skeletal_mesh()

    # 6. Upgrade Map_CombatGym.umap
    dress_combat_gym(meshes_by_role, ground_mat, water_mat, hdri_tex)
    log("=== Frontier1755 Option A Visual Upgrade Complete ===")


if __name__ == "__main__":
    run()
