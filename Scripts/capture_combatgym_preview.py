#!/usr/bin/env python3
"""
Frontier1755 — Automated 1080p Third-Person & Character Close-Up Visual Verification Capture

Opens Map_CombatGym.umap, temporarily spawns BP_PlayerCharacter (hyperrealistic MetaHuman
MH_Longhunter with Face, Outfits, Hair/Beard Grooms, Tricorn Hat, and optical mocap MM_Idle),
renders both:
  1. Saved/Captures/CombatGym_Verify.png          (1920x1080 over-the-shoulder vista)
  2. Saved/Captures/CombatGym_CharacterCloseUp.png (1920x1080 front-3/4 portrait check)
"""

from __future__ import annotations

import sys
import time
from pathlib import Path

try:
    import unreal  # type: ignore
except ImportError:
    print("Run inside Unreal Engine 5 Python environment.")
    sys.exit(0)


PROJECT_ROOT = Path(unreal.Paths.project_dir()).resolve()
CAPTURE_DIR = PROJECT_ROOT / "Saved" / "Captures"
MAP_PATH = "/Game/Frontier1755/Maps/Map_CombatGym"


def capture_shot(world: unreal.World, actor_sub: unreal.EditorActorSubsystem, cam_loc: unreal.Vector, look_target: unreal.Vector, fov: float, filename: str) -> None:
    cam_rot = unreal.MathLibrary.find_look_at_rotation(cam_loc, look_target)
    unreal.log(f"[Frontier1755-Capture] {filename}: cam_loc={cam_loc} cam_rot={cam_rot}")

    rt = unreal.RenderingLibrary.create_render_target2d(
        world, 1920, 1080, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB
    )
    cap_actor = actor_sub.spawn_actor_from_class(unreal.SceneCapture2D, cam_loc, cam_rot)
    cap_actor.set_actor_label(f"Temp_VerifyCapture_{filename}")
    cap_comp = cap_actor.get_editor_property("capture_component2d")
    cap_comp.set_editor_property("texture_target", rt)
    cap_comp.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap_comp.set_editor_property("fov_angle", fov)
    cap_comp.set_editor_property("always_persist_rendering_state", True)

    try:
        pps = cap_comp.get_editor_property("post_process_settings")
        pps.set_editor_property("override_dynamic_global_illumination_method", True)
        pps.set_editor_property("dynamic_global_illumination_method", unreal.DynamicGlobalIlluminationMethod.NONE)
        cap_comp.set_editor_property("post_process_settings", pps)
    except Exception:
        pass

    for _ in range(6):
        cap_comp.capture_scene()
        time.sleep(0.25)

    unreal.RenderingLibrary.export_render_target(world, rt, str(CAPTURE_DIR), filename)
    actor_sub.destroy_actor(cap_actor)


def run() -> None:
    CAPTURE_DIR.mkdir(parents=True, exist_ok=True)
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    eal = unreal.EditorAssetLibrary

    level_sub.load_level(MAP_PATH)
    world = unreal.EditorLevelLibrary.get_editor_world()

    for a in actor_sub.get_all_level_actors():
        if a.get_actor_label() == "Ambient_SkyLight":
            sl = a.get_component_by_class(unreal.SkyLightComponent)
            if sl:
                try:
                    sl.recapture_sky()
                except Exception:
                    pass
    time.sleep(3.0)

    # Temporary bounce fill ONLY for offline SceneCapture2D (approximates live UE5 Lumen GI; destroyed after capture!)
    temp_fill = actor_sub.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0.0, 0.0, 500.0),
        unreal.Rotator(roll=0.0, pitch=-45.0, yaw=-25.0),
    )
    temp_fill.set_actor_label("Temp_CaptureLumenApprox")
    tfdl = temp_fill.get_component_by_class(unreal.DirectionalLightComponent)
    if tfdl:
        tfdl.set_editor_property("intensity", 0.75)
        tfdl.set_editor_property("light_color", unreal.Color(190, 204, 188, 255))
        tfdl.set_editor_property("cast_shadows", False)
        tfdl.set_editor_property("atmosphere_sun_light", False)
        tfdl.set_editor_property("forward_shading_priority", 0)

    # Temporarily spawn our live BP_PlayerCharacter (hyperrealistic MetaHuman MH_Longhunter) at PlayerStart
    temp_actors = [temp_fill]
    bp_player = eal.load_asset("/Game/Frontier1755/Blueprints/Characters/BP_PlayerCharacter")
    idle_anim = eal.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")

    if bp_player:
        char_actor = actor_sub.spawn_actor_from_class(
            bp_player.generated_class(),
            unreal.Vector(-300.0, 0.0, 90.0),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
        )
        char_actor.set_actor_label("Temp_VerifyLonghunterMH")
        # Evaluate natural human mocap MM_Idle pose in editor world (since AnimBP ticks in PIE)
        try:
            body_mc = char_actor.get_editor_property("mesh")
            if body_mc and idle_anim:
                body_mc.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_SINGLE_NODE)
                body_mc.override_animation_data(idle_anim, True, True, 0.25, 1.0)
                body_mc.tick_animation(0.05, False)
                body_mc.refresh_bone_transforms()
            char_actor.refresh_meta_human_attachment()
        except Exception as exc:
            unreal.log_warning(f"[Frontier1755-Capture] Pose eval note: {exc}")
        temp_actors.append(char_actor)

    unreal.SystemLibrary.execute_console_command(world, "r.TextureStreaming 0")
    unreal.SystemLibrary.execute_console_command(world, "r.Streaming.FullyLoadUsedTextures 1")
    unreal.SystemLibrary.execute_console_command(world, "r.Streaming.PoolSize 4096")

    # 1. Over-the-shoulder vista matching Gemini_Generated_Image.jpeg
    capture_shot(
        world,
        actor_sub,
        unreal.Vector(-510.0, 42.0, 196.0),
        unreal.Vector(320.0, 128.0, 62.0),
        62.0,
        "CombatGym_Verify.png",
    )

    # 2. Front-3/4 close-up portrait framed directly on MetaHuman Longhunter's head, face, hair, beard & buckskin shoulders
    capture_shot(
        world,
        actor_sub,
        unreal.Vector(-185.0, -48.0, 174.0),
        unreal.Vector(-300.0, 0.0, 166.0),
        36.0,
        "CombatGym_CharacterCloseUp.png",
    )

    for a in temp_actors:
        actor_sub.destroy_actor(a)

    unreal.log("[Frontier1755-Capture] Exported CombatGym_Verify.png + CombatGym_CharacterCloseUp.png")


if __name__ == "__main__":
    run()
