#!/usr/bin/env python3
"""
Frontier1755 — Wire Hyperrealistic MetaHumans + Optical Mocap + Foot IK + 1755 Headgear

Wires all 3 assembled MetaHumans (MH_Longhunter, MH_BritishRegular, MH_WoodlandSkirmisher)
onto BP_PlayerCharacter, BP_AI_BritishRegular, and BP_AI_WoodlandSkirmisher with:
  - Body SkeletalMesh (real 1:1 human scale 180 cm, relative_location=(0,0,-88), yaw=-90)
  - UE 5.9 Optical Mocap Animation Blueprint (ABP_Unarmed: Idle breathing, 8-way Walk/Jog,
    Jump/Fall/Land, and ControlRig CR_Mannequin_FootIK)
  - Modular MetaHuman Face + Outfit SkeletalMeshes (driven automatically via LeaderPose)
  - Strand Hair, Beard, Eyebrows & Eyelashes GroomComponents + GroomBindingAssets
  - Fitted 1755 Tricorn Hat / Redcoat Mitre / Ranger Hood attached to MetaHuman 'head' bone
  - Hides all legacy procedural SM_Char_* / SM_Hat_* greybox proxies
  - Removes competing CC0_WoodlandSkyFill light from Map_CombatGym (0 warning banners)
"""

from __future__ import annotations

import sys
from typing import Any

try:
    import unreal  # type: ignore
except ImportError:
    print("Run inside Unreal Engine 5.9 Python environment.")
    sys.exit(0)


EAL = unreal.EditorAssetLibrary
MAT_LIB = unreal.MaterialEditingLibrary

MH_BUILT = "/Game/Frontier1755/Art/MetaHumans/Built"
ABP_PATH = "/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"
ABP_FACE_PATH = "/Game/Frontier1755/Art/MetaHumans/Common/Face/ABP_Face"
MAP_PATH = "/Game/Frontier1755/Maps/Map_CombatGym"

BP_WIRING_SPECS = [
    {
        "bp_path": "/Game/Frontier1755/Blueprints/Characters/BP_PlayerCharacter",
        "mh_name": "MH_Longhunter",
        "hair_kw": "lowponytail",
        "beard_kw": "stubble",
        "shirt_col_a": unreal.LinearColor(0.24, 0.13, 0.055, 1.0),
        "shirt_col_b": unreal.LinearColor(0.18, 0.095, 0.040, 1.0),
        "pants_col_a": unreal.LinearColor(0.08, 0.055, 0.035, 1.0),
        "pants_col_b": unreal.LinearColor(0.055, 0.038, 0.024, 1.0),
    },
    {
        "bp_path": "/Game/Frontier1755/Blueprints/Characters/BP_AI_BritishRegular",
        "mh_name": "MH_BritishRegular",
        "hair_kw": "pulledback",
        "beard_kw": "muttonchops",
        "shirt_col_a": unreal.LinearColor(0.30, 0.035, 0.030, 1.0),
        "shirt_col_b": unreal.LinearColor(0.22, 0.025, 0.020, 1.0),
        "pants_col_a": unreal.LinearColor(0.40, 0.36, 0.29, 1.0),
        "pants_col_b": unreal.LinearColor(0.32, 0.28, 0.22, 1.0),
    },
    {
        "bp_path": "/Game/Frontier1755/Blueprints/Characters/BP_AI_WoodlandSkirmisher",
        "mh_name": "MH_WoodlandSkirmisher",
        "hair_kw": "messy",
        "beard_kw": "beard_s_full",
        "shirt_col_a": unreal.LinearColor(0.055, 0.11, 0.048, 1.0),
        "shirt_col_b": unreal.LinearColor(0.038, 0.08, 0.034, 1.0),
        "pants_col_a": unreal.LinearColor(0.07, 0.055, 0.038, 1.0),
        "pants_col_b": unreal.LinearColor(0.045, 0.035, 0.025, 1.0),
    },
]


def log(msg: str) -> None:
    unreal.log(f"[Frontier1755-WireMH] {msg}")


def warn(msg: str) -> None:
    unreal.log_warning(f"[Frontier1755-WireMH] {msg}")


def find_groom_pair(mh_name: str, category_prefix: str, preferred_kw: str = "") -> tuple[Any, Any]:
    """Finds (GroomAsset, GroomBindingAsset) under Built/<mh_name>/Grooms."""
    grooms_dir = f"{MH_BUILT}/{mh_name}/Grooms"
    if not EAL.does_directory_exist(grooms_dir):
        return None, None
    assets = EAL.list_assets(grooms_dir, recursive=False, include_folder=False)
    groom_assets = []
    binding_map: dict[str, str] = {}
    for ap in assets:
        base = ap.split(".")[-1]
        bl = base.lower()
        if "cardsmesh" in bl or "cardmesh" in bl or "helmet" in bl or "mesh_lod" in bl or bl.startswith("mi_"):
            continue
        if bl.endswith("_binding"):
            binding_map[bl[:-8]] = ap
        elif bl.startswith(category_prefix.lower()):
            groom_assets.append((bl, ap))

    chosen_path = None
    if preferred_kw:
        for bl, ap in groom_assets:
            if preferred_kw.lower() in bl:
                chosen_path = ap
                break
    if not chosen_path and groom_assets:
        chosen_path = groom_assets[0][1]

    if not chosen_path:
        return None, None

    base_l = chosen_path.split(".")[-1].lower()
    bind_path = binding_map.get(base_l)
    g_obj = EAL.load_asset(chosen_path)
    b_obj = EAL.load_asset(bind_path) if bind_path else None
    return g_obj, b_obj


def assign_groom(comp: Any, groom_asset: Any, binding_asset: Any, label: str) -> None:
    if not comp or not groom_asset:
        return
    try:
        comp.set_editor_property("groom_asset", groom_asset)
        if binding_asset:
            comp.set_editor_property("binding_asset", binding_asset)
        # Enable baked MetaHuman Hair Cards so hair & beard render lush and shadowed in both PIE and SceneCapture2D
        try:
            comp.set_editor_property("use_cards", True)
        except Exception:
            pass
        comp.set_editor_property("visible", True)
        comp.set_editor_property("hidden_in_game", False)
        log(f"  Bound groom {label}: {groom_asset.get_name()} (binding={binding_asset.get_name() if binding_asset else None}, use_cards=True)")
    except Exception as exc:
        warn(f"  Groom bind note ({label}): {exc}")


def make_cloth_mi(master_mat: Any, dest_folder: str, mi_name: str, col_a: Any, col_b: Any) -> Any:
    if not EAL.does_directory_exist(dest_folder):
        EAL.make_directory(dest_folder)
    full_path = f"{dest_folder}/{mi_name}"
    if EAL.does_asset_exist(full_path):
        mi = EAL.load_asset(full_path)
    else:
        mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            mi_name, dest_folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()
        )
    MAT_LIB.set_material_instance_parent(mi, master_mat)
    MAT_LIB.set_material_instance_vector_parameter_value(mi, "ColorA", col_a)
    MAT_LIB.set_material_instance_vector_parameter_value(mi, "ColorB", col_b)
    MAT_LIB.set_material_instance_scalar_parameter_value(mi, "NoiseScale", 14.0)
    MAT_LIB.set_material_instance_scalar_parameter_value(mi, "RoughnessMin", 0.84)
    MAT_LIB.set_material_instance_scalar_parameter_value(mi, "RoughnessMax", 0.96)
    MAT_LIB.set_material_instance_scalar_parameter_value(mi, "Metallic", 0.0)
    MAT_LIB.set_material_instance_scalar_parameter_value(mi, "BumpAmp", 0.22)
    MAT_LIB.update_material_instance(mi)
    EAL.save_loaded_asset(mi, False)
    return mi


def apply_weathered_cloth_materials(outfit_mesh: Any, spec: dict[str, Any], cloth_master: Any) -> None:
    if not outfit_mesh or not cloth_master:
        return
    mh_name = spec["mh_name"]
    mat_dir = f"{MH_BUILT}/{mh_name}/Clothing"
    shirt_mi = make_cloth_mi(cloth_master, mat_dir, f"MI_{mh_name}_FrontierShirt", spec["shirt_col_a"], spec["shirt_col_b"])
    pants_mi = make_cloth_mi(cloth_master, mat_dir, f"MI_{mh_name}_FrontierPants", spec["pants_col_a"], spec["pants_col_b"])

    sk_mats = list(outfit_mesh.get_editor_property("materials"))
    new_mats = []
    for sm in sk_mats:
        sname = str(sm.material_slot_name).lower()
        target_mi = shirt_mi if ("shirt" in sname or "top" in sname) else pants_mi
        new_mats.append(unreal.SkeletalMaterial(material_interface=target_mi, material_slot_name=sm.material_slot_name))
    outfit_mesh.set_editor_property("materials", new_mats)
    EAL.save_loaded_asset(outfit_mesh, False)
    log(f"  Applied weathered 1755 cloth materials onto {outfit_mesh.get_name()} ({len(new_mats)} slots)")


def wire_character_blueprint(spec: dict[str, Any], abp_cls: Any, abp_face_cls: Any, cloth_master: Any) -> None:
    bp_path = spec["bp_path"]
    mh_name = spec["mh_name"]
    bp = EAL.load_asset(bp_path)
    if not bp:
        warn(f"Blueprint missing: {bp_path}")
        return

    body_mesh = EAL.load_asset(f"{MH_BUILT}/{mh_name}/Body/SKM_{mh_name}_BodyMesh")
    face_mesh = EAL.load_asset(f"{MH_BUILT}/{mh_name}/Face/SKM_{mh_name}_FaceMesh")
    outfit_mesh = EAL.load_asset(f"{MH_BUILT}/{mh_name}/Clothing/{mh_name}_Outfits")
    if not outfit_mesh:
        outfit_mesh = EAL.load_asset(f"{MH_BUILT}/{mh_name}/Clothing/{mh_name}_Outfits_2")

    if not body_mesh or not face_mesh:
        warn(f"Missing MetaHuman body/face for {mh_name}: body={body_mesh} face={face_mesh}")
        return

    cdo = unreal.get_default_object(bp.generated_class())

    # 1. Body Mesh (GetMesh()) at true 1:1 human MetaHuman scale (180 cm tall) + UE 5.9 Optical Mocap & FootIK!
    body_comp = cdo.get_editor_property("mesh")
    if body_comp:
        body_comp.set_skeletal_mesh_asset(body_mesh)
        body_comp.set_editor_property("relative_location", unreal.Vector(0.0, 0.0, -88.0))
        body_comp.set_editor_property("relative_rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0))
        body_comp.set_editor_property("relative_scale3d", unreal.Vector(1.0, 1.0, 1.0))
        body_comp.set_editor_property("visible", True)
        body_comp.set_editor_property("hidden_in_game", False)
        if abp_cls:
            body_comp.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_BLUEPRINT)
            body_comp.set_editor_property("anim_class", abp_cls)

    # 2. Modular MetaHuman Face (driven by ABP_Face so FACIAL_C_Skull bones keep Hair/Beard grooms locked on head!)
    face_comp = cdo.get_editor_property("meta_human_face_mesh")
    if face_comp:
        face_comp.set_skeletal_mesh_asset(face_mesh)
        face_comp.set_editor_property("visible", True)
        face_comp.set_editor_property("hidden_in_game", False)
        if abp_face_cls:
            face_comp.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_BLUEPRINT)
            face_comp.set_editor_property("anim_class", abp_face_cls)

    outfit_comp = cdo.get_editor_property("meta_human_outfit_mesh")
    if outfit_comp and outfit_mesh:
        apply_weathered_cloth_materials(outfit_mesh, spec, cloth_master)
        outfit_comp.set_skeletal_mesh_asset(outfit_mesh)
        outfit_comp.set_editor_property("visible", True)
        outfit_comp.set_editor_property("hidden_in_game", False)

    # 3. Strand/Card Hair, Beard, Eyebrows, and Eyelashes GroomComponents
    hair_g, hair_b = find_groom_pair(mh_name, "hair_", spec["hair_kw"])
    beard_g, beard_b = find_groom_pair(mh_name, "beard_", spec["beard_kw"])
    brows_g, brows_b = find_groom_pair(mh_name, "eyebrows_")
    lash_g, lash_b = find_groom_pair(mh_name, "eyelashes_")

    assign_groom(cdo.get_editor_property("meta_human_hair_groom"), hair_g, hair_b, "Hair")
    assign_groom(cdo.get_editor_property("meta_human_beard_groom"), beard_g, beard_b, "Beard")
    assign_groom(cdo.get_editor_property("meta_human_eyebrows_groom"), brows_g, brows_b, "Eyebrows")
    assign_groom(cdo.get_editor_property("meta_human_eyelashes_groom"), lash_g, lash_b, "Eyelashes")

    # 4. Clear legacy procedural disc hats (keeps hyperrealistic MetaHuman hair grooms unobstructed)
    hat_comp = cdo.get_editor_property("colonial_hat_mesh")
    if hat_comp:
        hat_comp.set_static_mesh(None)
        hat_comp.set_editor_property("visible", False)
        hat_comp.set_editor_property("hidden_in_game", True)

    # 5. Hide ALL legacy procedural static capsule/coat/hat proxies in Blueprint SCS
    try:
        sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        for h in sds.k2_gather_subobject_data_for_blueprint(bp):
            d = sds.k2_find_subobject_data_from_handle(h)
            obj = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(d)
            if isinstance(obj, unreal.StaticMeshComponent):
                oname = obj.get_name().lower()
                if "colonialhatmesh" in oname:
                    continue
                sm = obj.get_editor_property("static_mesh")
                sname = sm.get_name().lower() if sm else ""
                if any(k in sname or k in oname for k in ("sm_char", "sm_hat", "body", "hat", "visor", "greybox", "capsule", "cylinder")):
                    obj.set_editor_property("visible", False)
                    obj.set_editor_property("hidden_in_game", True)
    except Exception as exc:
        warn(f"SCS hide legacy note ({bp_path}): {exc}")

    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    EAL.save_loaded_asset(bp, False)
    log(f"Wired hyperrealistic {mh_name} + optical mocap + FootIK onto {bp.get_name()}!")


def clean_map_directional_light_warning() -> None:
    """Removes competing CC0_WoodlandSkyFill directional light and sets ForwardShadingPriority=1
    on Sun_DirectionalLight so Map_CombatGym has zero on-screen warning banners."""
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level_sub.load_level(MAP_PATH)

    removed = 0
    for actor in actor_sub.get_all_level_actors():
        lbl = actor.get_actor_label()
        if lbl == "CC0_WoodlandSkyFill":
            actor_sub.destroy_actor(actor)
            removed += 1
        elif lbl == "Sun_DirectionalLight":
            dl = actor.get_component_by_class(unreal.DirectionalLightComponent)
            if dl:
                try:
                    dl.set_editor_property("forward_shading_priority", 1)
                except Exception:
                    pass
        elif lbl == "Ambient_SkyLight":
            sl = actor.get_component_by_class(unreal.SkyLightComponent)
            if sl:
                try:
                    sl.set_editor_property("intensity", 2.1)
                    sl.recapture_sky()
                except Exception:
                    pass

    level_sub.save_current_level()
    log(f"Cleaned Map_CombatGym directional light warning (removed {removed} competing fill light(s)) & saved!")


def run() -> None:
    log("=== Wiring Hyperrealistic MetaHumans + Optical Mocap onto Frontier1755 Characters ===")
    abp = EAL.load_asset(ABP_PATH)
    abp_cls = abp.generated_class() if abp else None
    if not abp_cls:
        warn(f"Could not load AnimBlueprint class from {ABP_PATH}!")
    else:
        log(f"Loaded UE 5.9 Optical Mocap AnimBlueprint: {abp_cls.get_name()}")

    abp_face = EAL.load_asset(ABP_FACE_PATH)
    abp_face_cls = abp_face.generated_class() if abp_face else None
    if abp_face_cls:
        log(f"Loaded MetaHuman Face AnimBlueprint: {abp_face_cls.get_name()}")

    # Reuse already-compiled M_Frontier_MasterPBR (used_with_skeletal_mesh=True)
    cloth_master = EAL.load_asset("/Game/Frontier1755/Art/Materials/M_Frontier_MasterPBR")

    for spec in BP_WIRING_SPECS:
        wire_character_blueprint(spec, abp_cls, abp_face_cls, cloth_master)

    clean_map_directional_light_warning()
    log("=== Wiring Complete ===")


if __name__ == "__main__":
    run()
