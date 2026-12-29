#!/usr/bin/env python3
"""
Frontier1755 — Automated 1080p Third-Person Visual Verification Capture

Opens Map_CombatGym.umap, temporarily places the upright SK_Longhunter at
PlayerStart_CombatGym (-300, 0), frames the exact over-the-shoulder third-person
camera matching Gemini_Generated_Image.jpeg, renders via SceneCapture2D, and
exports Saved/Captures/CombatGym_Verify.png.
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


def run() -> None:
    CAPTURE_DIR.mkdir(parents=True, exist_ok=True)
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    eal = unreal.EditorAssetLibrary

    level_sub.load_level(MAP_PATH)
    world = unreal.EditorLevelLibrary.get_editor_world()

    # Ensure SkyLight cubemap irradiance is freshly convolved & wait briefly for any async shader compile
    for a in actor_sub.get_all_level_actors():
        if a.get_actor_label() == "Ambient_SkyLight":
            sl = a.get_component_by_class(unreal.SkyLightComponent)
            if sl:
                try:
                    sl.recapture_sky()
                except Exception:
                    pass
    time.sleep(5.0)

    # Temporarily place upright SK_Longhunter at PlayerStart (-300, 0, 2) for framing check
    temp_actors = []
    sk_mesh = eal.load_asset("/Game/Frontier1755/Art/Characters/SK_Longhunter")
    if sk_mesh:
        char_actor = actor_sub.spawn_actor_from_class(
            unreal.SkeletalMeshActor,
            unreal.Vector(-300.0, 0.0, 2.0),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0),
        )
        char_actor.set_actor_label("Temp_VerifyLonghunter")
        char_actor.set_actor_scale3d(unreal.Vector(1.78, 1.78, 1.78))
        skc = char_actor.get_editor_property("skeletal_mesh_component")
        if skc:
            skc.set_skeletal_mesh_asset(sk_mesh)
        temp_actors.append(char_actor)

    # Elevated third-person over-the-shoulder camera matching Gemini_Generated_Image.jpeg framing:
    # Camera slightly to the RIGHT (+Y) looking slightly RIGHT (+Y) puts Longhunter (-300, 0) cleanly
    # in the LEFT third of the frame while campfire (-32, 82), mossy logs, glistening creek & spruces fill center/right!
    cam_loc = unreal.Vector(-510.0, 42.0, 200.0)
    look_target = unreal.Vector(320.0, 128.0, 56.0)
    cam_rot = unreal.MathLibrary.find_look_at_rotation(cam_loc, look_target)
    unreal.log(f"[Frontier1755-Capture] Framing cam_loc={cam_loc} cam_rot={cam_rot}")

    rt = unreal.RenderingLibrary.create_render_target2d(
        world, 1920, 1080, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB
    )
    cap_actor = actor_sub.spawn_actor_from_class(unreal.SceneCapture2D, cam_loc, cam_rot)
    cap_actor.set_actor_label("Temp_VerifyCapture2D")
    temp_actors.append(cap_actor)

    cap_comp = cap_actor.get_editor_property("capture_component2d")
    cap_comp.set_editor_property("texture_target", rt)
    cap_comp.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap_comp.set_editor_property("fov_angle", 62.0)
    cap_comp.set_editor_property("always_persist_rendering_state", True)

    # In offscreen commandlet SceneCapture2D, Lumen GI doesn't converge in 5 synchronous frames
    # and suppresses direct SkyLight; override GI to NONE only on this preview camera so
    # Ambient_SkyLight (T_HDRI_MistyPines) renders natural woodland shadow fill accurately!
    try:
        pps = cap_comp.get_editor_property("post_process_settings")
        pps.set_editor_property("override_dynamic_global_illumination_method", True)
        pps.set_editor_property("dynamic_global_illumination_method", unreal.DynamicGlobalIlluminationMethod.NONE)
        cap_comp.set_editor_property("post_process_settings", pps)
    except Exception:
        pass

    # Force full 2K/4K mip residency in offscreen commandlet preview so verification reflects live PIE sharpness
    unreal.SystemLibrary.execute_console_command(world, "r.TextureStreaming 0")
    unreal.SystemLibrary.execute_console_command(world, "r.Streaming.FullyLoadUsedTextures 1")
    unreal.SystemLibrary.execute_console_command(world, "r.Streaming.PoolSize 4096")
    for _ in range(8):
        cap_comp.capture_scene()
        time.sleep(0.35)

    unreal.RenderingLibrary.export_render_target(world, rt, str(CAPTURE_DIR), "CombatGym_Verify.png")
    for a in temp_actors:
        actor_sub.destroy_actor(a)

    unreal.log(f"[Frontier1755-Capture] Exported 1920x1080 verify frame -> {CAPTURE_DIR / 'CombatGym_Verify.png'}")


if __name__ == "__main__":
    run()
