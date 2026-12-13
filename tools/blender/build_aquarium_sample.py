"""Build and render the Plan05 aquarium environment with Blender 4.5.17."""

import argparse
import hashlib
import json
import math
from pathlib import Path
import random
import sys
import time

import bpy
from mathutils import Vector


ROOT = Path(__file__).resolve().parents[2]
TEXTURES = ROOT / "art_source/plan04/polyhaven"
MANIFEST = ROOT / "art_source/plan05_blender/source_manifest.json"
SEED = 5205


def material(name, color, roughness=.5):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1)
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*color, 1)
    shader.inputs["Roughness"].default_value = roughness
    return mat, shader


def apply_noise(mat, shader, dark, light, scale, relief):
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    coord = nodes.new("ShaderNodeTexCoord")
    noise = nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = scale
    noise.inputs["Detail"].default_value = 3
    links.new(coord.outputs["Object"], noise.inputs["Vector"])
    ramp = nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].color = (*dark, 1)
    ramp.color_ramp.elements[1].color = (*light, 1)
    links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    links.new(ramp.outputs["Color"], shader.inputs["Base Color"])
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value = relief
    links.new(noise.outputs["Fac"], bump.inputs["Height"])
    links.new(bump.outputs["Normal"], shader.inputs["Normal"])


def rock_material():
    mat, shader = material("Rock Boulder Dry • 1K", (.24, .22, .16))
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    for suffix, noncolor in (("diff", False), ("rough", True), ("nor_gl", True)):
        image = bpy.data.images.load(str(TEXTURES / f"rock_boulder_dry_{suffix}_1k.jpg"))
        if noncolor:
            image.colorspace_settings.name = "Non-Color"
        sampler = nodes.new("ShaderNodeTexImage")
        sampler.image = image
        if suffix == "nor_gl":
            normal = nodes.new("ShaderNodeNormalMap")
            normal.inputs["Strength"].default_value = .42
            links.new(sampler.outputs["Color"], normal.inputs["Color"])
            links.new(normal.outputs["Normal"], shader.inputs["Normal"])
        else:
            field = "Base Color" if suffix == "diff" else "Roughness"
            links.new(sampler.outputs["Color"], shader.inputs[field])
    return mat


def mesh(name, vertices, faces, mat, group):
    geometry = bpy.data.meshes.new(name)
    geometry.from_pydata(vertices, [], faces)
    geometry.update()
    obj = bpy.data.objects.new(name, geometry)
    group.objects.link(obj)
    obj.data.materials.append(mat)
    for poly in geometry.polygons:
        poly.use_smooth = True
    return obj


def tube(name, points, radii, mat, group):
    curve = bpy.data.curves.new(name, "CURVE")
    curve.dimensions = "3D"
    curve.resolution_u = 10
    curve.bevel_depth = .16
    curve.bevel_resolution = 5
    curve.use_fill_caps = True
    spline = curve.splines.new("BEZIER")
    spline.bezier_points.add(len(points) - 1)
    for p, position, radius in zip(spline.bezier_points, points, radii):
        p.co, p.radius = position, radius
        p.handle_left_type = p.handle_right_type = "AUTO"
    obj = bpy.data.objects.new(name, curve)
    group.objects.link(obj)
    obj.data.materials.append(mat)
    return obj


def move_to(obj, group):
    for old in list(obj.users_collection):
        old.objects.unlink(obj)
    group.objects.link(obj)


def group(name):
    layer = bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(layer)
    return layer


def sand_height(x, y):
    return .048 * math.sin(5 * x + 2 * y) + .055 * math.sin(2 * x - 3 * y) + .11 * y


def make_sand(mat, rng, layer):
    side = 64
    vertices = []
    for row in range(side + 1):
        for col in range(side + 1):
            x, y = col / side * 16 - 8, row / side * 15 - 6
            vertices.append((x, y, sand_height(x, y) + rng.uniform(-.016, .016)))
    stride = side + 1
    faces = []
    for row in range(side):
        for col in range(side):
            i = row * stride + col
            faces.append((i, i + 1, i + stride + 1, i + stride))
    mesh("Rippled quartz bed", vertices, faces, mat, layer)


def rock(name, location, scale, mat, layer, detail=3):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=8 * detail, ring_count=5 * detail, location=location)
    obj = bpy.context.object
    obj.name = name
    move_to(obj, layer)
    for v in obj.data.vertices:
        x, y, z = v.co * 2.7 + Vector(location)
        offsets = Vector((
            .62 * math.sin(2*x + y + z) + .25 * math.cos(4*y - 2*z),
            .57 * math.sin(2*y - z + x) + .25 * math.cos(3*x - 2*y),
            .51 * math.sin(2*z - x + y) + .31 * math.cos(4*z + y + x),
        ))
        v.co += offsets * (.29 if detail > 1 else .17)
    obj.scale = scale
    obj.data.materials.append(mat)
    for poly in obj.data.polygons:
        poly.use_smooth = detail > 1
    return obj


def leaf(verts, faces, root, tip, breadth, curl):
    root, tip = Vector(root), Vector(tip)
    delta = tip - root
    across = Vector((delta.z, 0, -delta.x)).normalized()
    first = len(verts)
    segments = 12
    for step in range(segments + 1):
        t = step / segments
        arch = math.sin(math.pi * t)
        center = root + delta * t + Vector((curl * t * t, .28 * arch, .16 * arch))
        width = breadth * max(.008, arch ** .8)
        for column in (-1, 0, 1):
            local = center + across * (column * width)
            local.y += abs(column) * width * .29
            verts.append(local)
        if step:
            for column in (0, 1):
                i = first + (step - 1) * 3 + column
                faces.append((i, i + 1, i + 4, i + 3))


def planting(rng, mats, layer, fine):
    for index, (x, y, height) in enumerate([
        (-3.2, -1.6, 2.05), (-2.6, -.6, 1.5), (-3.6, 1.1, 2.65),
        (2.9, -1.7, 1.7), (3.6, -.1, 2.15), (3.4, 1.5, 2.7),
        (2.55, 2.5, 1.65), (-1.95, 3.0, 1.85), (-2.8, 4.2, 2.55),
        (1.95, 5.1, 1.25),
    ]):
        points, faces = [], []
        for _ in range(13 if fine else 6):
            root = (x + rng.uniform(-.23, .23), y + rng.uniform(-.15, .15), sand_height(x, y))
            tip = (root[0] + rng.uniform(-.85, .85), root[1] + rng.uniform(-.5, .7),
                   root[2] + height * rng.uniform(.38, 1.0))
            leaf(points, faces, root, tip, rng.uniform(.035, .11), rng.uniform(-.42, .42))
        mesh(f"Ribbon grass {index + 1:02}", points, faces, mats[index % len(mats)], layer)

    for index, (x, y, z, s) in enumerate([(-2.8, .0, .65, 1), (2.8, .6, .52, .9),
                                          (-2.1, 2.8, .69, .68), (3, -1.9, .18, .9)]):
        points, faces = [], []
        for stem in range(4 if fine else 2):
            dx = s * (-.7 + .45 * stem)
            tube(f"Fern stem {index}-{stem}", [(x,y,z), (x+dx*.4,y,z+s*.48), (x+dx,y+.1,z+s)],
                 [.09, .055, .015], mats[0], layer)
            for pair in range(2, 10):
                t = pair / 10
                origin = (x + dx*t, y, z+s*t)
                for side in (-1, 1):
                    reach = s * (1.05-t) * side * .58
                    leaf(points, faces, origin, (origin[0]+reach, y-.07, origin[2]+.13*s),
                         s * .046 * (1.2-t), reach*.18)
        mesh(f"Fern {index + 1:02}", points, faces, mats[1], layer)


def area(name, position, target, power, color, size):
    light = bpy.data.lights.new(name, "AREA")
    light.shape, light.size = "DISK", size
    light.energy, light.color = power, color
    obj = bpy.data.objects.new(name, light)
    bpy.context.scene.collection.objects.link(obj)
    obj.location = position
    aim(obj, target)
    return light


def aim(obj, target):
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()


def scene_setup(detail):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE_NEXT"
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.resolution_percentage = 100
    scene.render.threads_mode, scene.render.threads = "FIXED", 6
    scene.display_settings.display_device = "sRGB"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.frame_set(1)
    scene.world = bpy.data.worlds.new("Deep teal")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs["Color"].default_value = (.015, .075, .082, 1)
    scene.world.node_tree.nodes["Background"].inputs["Strength"].default_value = .32
    scene["environment_phase"] = .25
    scene["caustic_strength"] = .46
    scene["flow_direction_xy"] = [1., 0.]

    rng = random.Random(SEED)
    geology, foliage, atmosphere = group("Hardscape"), group("Plant layers"), group("Water details")
    sand, sand_shader = material("Quartz and fine silt", (.23, .165, .075), .86)
    apply_noise(sand, sand_shader, (.09,.064,.03), (.57,.43,.24), 13, .035)
    nodes, links = sand.node_tree.nodes, sand.node_tree.links
    voronoi = nodes.new("ShaderNodeTexVoronoi")
    voronoi.feature = "DISTANCE_TO_EDGE"
    voronoi.inputs["Scale"].default_value = 3.5
    links.new(nodes.get("Texture Coordinate").outputs["Object"], voronoi.inputs["Vector"])
    falloff = nodes.new("ShaderNodeMapRange")
    falloff.inputs["From Max"].default_value = .068
    falloff.inputs["To Min"].default_value = .46
    falloff.inputs["To Max"].default_value = 0
    links.new(voronoi.outputs["Distance"], falloff.inputs["Value"])
    links.new(falloff.outputs["Result"], sand_shader.inputs["Emission Strength"])
    sand_shader.inputs["Emission Color"].default_value = (.37, .64, .46, 1)
    make_sand(sand, rng, geology)
    stone = rock_material()
    for i, (x, y, z, sx, sy, sz) in enumerate([
        (-3.25,.5,.42,1.75,.93,1), (-2.3,1.05,.22,1.28,1.15,.6), (-3.5,2.4,.53,1.42,1.27,1.13),
        (3.28,.35,.31,1.65,1.18,.83), (2.64,1.7,.44,1.1,.8,.78),
        (3.7,2.98,.61,1.62,1.25,.92), (-3,-1.55,.02,1.36,.69,.42),
        (2.95,-1.6,.08,1.22,.7,.43), (-1.98,4.69,.52,.82,.68,.6), (2.3,4.3,.5,.96,.75,.52),
    ]):
        obj = rock(f"Weathered rock {i+1:02}", (x,y,z), (sx,sy,sz), stone, geology, 3 if detail else 2)
        obj.rotation_euler = (rng.uniform(-.3,.3),rng.uniform(-.2,.2),rng.uniform(-.5,.5))
    for i in range(60 if detail else 16):
        x = rng.uniform(-4.3,4.3)
        y = rng.uniform(-2.1,4.0)
        s = rng.uniform(.029,.13)
        rock(f"Gravel {i+1:02}", (x,y,sand_height(x,y)), (s, s*.7, s*.56), stone, geology, 1)

    wood, sh = material("Dark driftwood", (.078,.036,.019), .76)
    apply_noise(wood, sh, (.023,.011,.006), (.23,.096,.039), 7, .072)
    tube("Left driftwood", [(-4,1,-.1),(-3.25,.45,.6),(-3.16,1.62,1.37),(-2.02,2.1,2.48),
                           (-.83,3.1,2.94)], [1.95,1.8,1.2,.62,.06], wood, geology)
    tube("Left fork", [(-3.25,.45,.6),(-2.05,.23,.23),(-.99,-.31,-.07)], [1.24,.67,.08], wood, geology)
    tube("Crown fork", [(-3.16,1.62,1.37),(-3.72,1.75,2.78),(-3.67,2.3,3.48)], [.94,.48,.035], wood, geology)
    tube("Right driftwood", [(4,.69,.24),(3.1,1.33,.83),(2.63,1.84,1.52),(1.46,2.93,2.05)],
         [1.37,1.02,.65,.04], wood, geology)
    plant_mats = []
    for label, color in [("Olive ribbon",(.065,.225,.044)),("Fern",(.16,.29,.038)),
                         ("Young blades",(.23,.36,.046))]:
        mat, sh = material(label,color,.34)
        sh.inputs["Subsurface Weight"].default_value = .064
        apply_noise(mat,sh,tuple(c*.47 for c in color),tuple(c*1.35 for c in color),6,.016)
        plant_mats.append(mat)
    planting(rng, plant_mats, foliage, detail)

    pearl, sh = material("Suspended glints", (.28,.63,.57), .17)
    sh.inputs["Emission Color"].default_value = (.19,.42,.35,1)
    sh.inputs["Emission Strength"].default_value = .26
    for i in range(48 if detail else 14):
        size = rng.uniform(.006,.023)
        position = (rng.uniform(-4,4),rng.uniform(-.5,4.5),rng.uniform(.45,4.4))
        rock(f"Silt {i+1:02}", position, (size,size,size), pearl, atmosphere, 1)
    bubble, sh = material("Bubble rims",(.27,.56,.61),.18)
    sh.inputs["Metallic"].default_value = .62
    for i in range(13 if detail else 5):
        z = .83 + i * .237
        x = 2.32 + .13 * math.sin(i*1.23)
        radius = rng.uniform(.027,.068)
        points = [(x+radius*math.cos(t*math.tau/16), 1.75, z+radius*math.sin(t*math.tau/16))
                  for t in range(16)]
        obj = tube(f"Bubble {i+1:02}", points, [.025]*16, bubble, atmosphere)
        obj.data.splines[0].use_cyclic_u = True

    water = group("Water and volume")
    backdrop, sh = material("Teal depth falloff",(.012,.063,.062),.8)
    sh.inputs["Emission Color"].default_value = (.006,.064,.061,1)
    sh.inputs["Emission Strength"].default_value = .73
    mesh("Back glass tone",[(-20,7,-.3),(20,7,-.3),(20,7,15),(-20,7,15)],[(0,1,2,3)],backdrop,water)
    beam = bpy.data.materials.new("Water scattering")
    beam.use_nodes = True
    nodes = beam.node_tree.nodes
    nodes.clear()
    scatter, output = nodes.new("ShaderNodeVolumeScatter"), nodes.new("ShaderNodeOutputMaterial")
    scatter.inputs["Color"].default_value = (.32,.62,.53,1)
    scatter.inputs["Density"].default_value = .034
    scatter.inputs["Anisotropy"].default_value = .46
    beam.node_tree.links.new(scatter.outputs["Volume"], output.inputs["Volume"])
    bpy.ops.mesh.primitive_cube_add(size=2, location=(0,2.1,2.55))
    volume = bpy.context.object
    volume.name, volume.scale = "Water volume • compare on/off", (6.7,5.1,2.84)
    move_to(volume,water)
    volume.data.materials.append(beam)
    volume.hide_render = not detail
    area("Warm surface key", (-3,-.4,5.3), (0,1,.05), 1100, (1,.81,.52), 2.2)
    area("Cool front fill", (1,-5.3,3.1), (0,1,1), 360, (.47,.77,1), 5)
    area("Blue rim", (3.6,4.35,4.15), (0,0,1.0), 850, (.29,.81,.97), 3.1)
    for i in range(4):
        lamp = bpy.data.lights.new(f"Surface ray {i+1}", "SPOT")
        lamp.energy, lamp.color, lamp.spot_size, lamp.spot_blend = 190, (1,.92,.64), .21 + i*.021, .73
        obj = bpy.data.objects.new(lamp.name, lamp)
        scene.collection.objects.link(obj)
        obj.location = (-1.92 + i*.78, 1.85, 5.38)
        aim(obj, (-.9+i*.8, .55, 0))
    lens = bpy.data.cameras.new("Aquarium camera")
    camera = bpy.data.objects.new(lens.name, lens)
    scene.collection.objects.link(camera)
    camera.location = (0,-10.9,3.05)
    aim(camera,(0,1.4,2.01))
    lens.lens = 41
    scene.camera = camera
    return scene, volume, foliage


def render(scene, directory, name, dims, transparent=False):
    path = directory / (name + ".png")
    scene.render.resolution_x, scene.render.resolution_y = dims
    scene.render.film_transparent = transparent
    scene.render.filepath = str(path)
    start = time.perf_counter()
    bpy.ops.render.render(write_still=True)
    return {"file":path.name, "width":dims[0], "height":dims[1],
            "seconds":round(time.perf_counter()-start, 3), "bytes":path.stat().st_size,
            "sha256":hashlib.sha256(path.read_bytes()).hexdigest()}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--blend", type=Path, required=True)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    args.output = args.output.resolve()
    args.blend = args.blend.resolve()
    sources = json.loads(MANIFEST.read_text(encoding="utf-8"))["materials"]
    for source in sources:
        path = ROOT / source["path"]
        if hashlib.sha256(path.read_bytes()).hexdigest() != source["sha256"]:
            raise ValueError(f"Source SHA-256 mismatch: {path}")
    args.output.mkdir(parents=True,exist_ok=True)
    args.blend.parent.mkdir(parents=True,exist_ok=True)
    scene, volume, foliage = scene_setup(True)
    scene.render.resolution_x, scene.render.resolution_y = (1280,800)
    scene.render.filepath = "//aquarium_preview_windows.png"
    bpy.ops.file.pack_all()
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(args.blend.resolve()))
    results = [render(scene,args.output,"aquarium_preview_windows",(1280,800))]
    volume.hide_render = True
    results.append(render(scene,args.output,"volume_off",(1280,800)))
    scene, _, foliage = scene_setup(False)
    scene.camera.data.lens = 36
    results.append(render(scene,args.output,"aquarium_preview_240",(240,240)))
    results.append(render(scene,args.output,"detail_low",(1280,800)))
    for collection in scene.collection.children:
        collection.hide_render = collection != foliage
    results.append(render(scene,args.output,"alpha_check",(480,480),True))
    metadata = {"engine":"EEVEE", "blender":bpy.app.version_string, "seed":SEED,
                "frame":1, "display":"sRGB", "view":"AgX / Medium High Contrast",
                "renders":results}
    (args.output / "render_metrics.json").write_text(json.dumps(metadata,indent=2)+"\n",encoding="utf-8")


if __name__ == "__main__":
    main()
