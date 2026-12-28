#!/usr/bin/env python3
"""
Frontier1755 — Automated 1080p Render Capture (SceneCapture2D -> PNG)

Opens Map_CombatGym.umap in Unreal Engine 5.9, spawns a temporary SceneCapture2D
at the over-the-shoulder campfire & creek vista matching Gemini_Generated_Image.jpeg,
warms Lumen/rendering state, and exports Saved/Captures/CombatGym_Preview.png.
"""

from __future__ import annotations

import sys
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

    level_sub.load_level(MAP_PATH)
    world = unreal.EditorLevelLibrary.get_editor_world()

    by_label = {a.get_actor_label(): a for a in actor_sub.get_all_level_actors()}
    campfire = by_label.get("Campfire_CombatGym")
    creek = by_label.get("Creek_ShallowWater")

    cam_target = campfire.get_actor_location() if campfire else unreal.Vector(0.0, -400.0, 40.0)
    creek_loc = creek.get_actor_location() if creek else unreal.Vector(0.0, 1400.0, 0.0)

    cam_dir = creek_loc - cam_target
    cam_dir.z = 0.0
    cam_dir.normalize()

    cam_loc = cam_target - cam_dir * 420.0 + unreal.Vector(-75.0, 0.0, 215.0)
    look_target = cam_target + cam_dir * 520.0 + unreal.Vector(0.0, 0.0, 45.0)
    cam_rot = unreal.MathLibrary.find_look_at_rotation(cam_loc, look_target)
    unreal.log(f"[Frontier1755-Capture] Framing cam_loc={cam_loc} cam_rot={cam_rot}")

    rt = unreal.RenderingLibrary.create_render_target2d(
        world, 1920, 1080, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB
    )
    cap_actor = actor_sub.spawn_actor_from_class(unreal.SceneCapture2D, cam_loc, cam_rot)
    cap_actor.set_actor_label("Temp_PreviewCapture2D")
    cap_comp = cap_actor.get_editor_property("capture_component2d")
    cap_comp.set_editor_property("texture_target", rt)
    cap_comp.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap_comp.set_editor_property("fov_angle", 62.0)
    cap_comp.set_editor_property("always_persist_rendering_state", True)

    # Warm up Lumen / streaming / auto-exposure across 3 captures
    for _ in range(3):
        cap_comp.capture_scene()

    unreal.RenderingLibrary.export_render_target(world, rt, str(CAPTURE_DIR), "CombatGym_Preview.png")
    actor_sub.destroy_actor(cap_actor)
    unreal.log(f"[Frontier1755-Capture] Exported 1920x1080 preview -> {CAPTURE_DIR / 'CombatGym_Preview.png'}")
    unreal.SystemLibrary.quit_editor()


if __name__ == "__main__":
    run()
