"""Bake the approved editable Plan07 animals to high-resolution RGBA frames."""

import math
from pathlib import Path
import sys

import bpy

ROOT = Path(__file__).resolve().parents[2]
MODELS = ROOT / "artifacts/plan07_20261202/blender"
FRAMES = 18


def bake(name, model, output):
    bpy.ops.wm.open_mainfile(filepath=str(MODELS/model),load_ui=False,use_scripts=False)
    scene = bpy.context.scene
    if name == "blue_dream":
        for mat in bpy.data.materials:
            if not mat.use_nodes:
                continue
            shader = mat.node_tree.nodes.get("Principled BSDF")
            if shader and "carapace" in mat.name:
                shader.inputs["Coat Weight"].default_value = .16
                shader.inputs["Roughness"].default_value = .35
            for node in mat.node_tree.nodes:
                if node.type == "BUMP":
                    node.inputs["Distance"].default_value *= .7
    if name == "river_snail":
        part = bpy.data.objects.get("Aperture shade")
        if part:
            part.scale *= .8
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.resolution_x = scene.render.resolution_y = 320
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    directory = output/name
    directory.mkdir(parents=True,exist_ok=True)
    span = scene.frame_end - scene.frame_start
    for i in range(FRAMES):
        frame = scene.frame_start + span*i/FRAMES
        whole = math.floor(frame)
        scene.frame_set(whole,subframe=frame-whole)
        scene.render.filepath = str(directory/f"{i:02}.png")
        bpy.ops.render.render(write_still=True)
    print(f"PASS {name} {FRAMES} sampled frames")


if __name__ == "__main__":
    out = Path(sys.argv[sys.argv.index("--")+1]).resolve()
    for asset, blend in (("blue_dream","blue-dream.blend"),("river_snail","river-snail.blend"),
                         ("moon","moon-lod0.blend")):
        bake(asset,blend,out)
