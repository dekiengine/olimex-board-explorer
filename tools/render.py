"""Renders the board seen from straight above, in Blender.

    blender -b -P tools/render.py -- top bottom [--scale 54] [--samples 128]

Writes generated/board/render_<side>.png. The bare board is the picture
board.py makes, the parts on it are built by shapes.py.
"""
import argparse
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import shapes  # noqa: E402

OUT = TOOLS.parent / 'generated/board'
BOARD = json.loads((OUT / 'board.json').read_text())
WIDTH, HEIGHT = BOARD['width'], BOARD['height']
MIDDLE = Vector((WIDTH / 2, -HEIGHT / 2, 0))

# Empty space round the board, in millimetres.
MARGIN = 6


def new_material(name, color, roughness, metallic=0.0, picture=None):
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    tree = material.node_tree
    shader = tree.nodes['Principled BSDF']
    shader.inputs['Base Color'].default_value = (*color, 1)
    shader.inputs['Roughness'].default_value = roughness
    shader.inputs['Metallic'].default_value = metallic
    if picture:
        texture = tree.nodes.new('ShaderNodeTexImage')
        texture.image = bpy.data.images.load(str(picture))
        tree.links.new(texture.outputs[0], shader.inputs['Base Color'])
    if metallic >= .5:
        brush(tree, shader)
    return material


def brush(tree, shader):
    """A flat sheet of metal seen from straight above mirrors a single spot. A
    little unevenness, as a pressed sheet has, and a grain give it its shine."""
    place = tree.nodes.new('ShaderNodeNewGeometry')

    def noise(scale, detail, stretch):
        mapping = tree.nodes.new('ShaderNodeMapping')
        mapping.inputs['Scale'].default_value = (1, stretch, 1)
        texture = tree.nodes.new('ShaderNodeTexNoise')
        texture.inputs['Scale'].default_value = scale
        texture.inputs['Detail'].default_value = detail
        tree.links.new(place.outputs['Position'], mapping.inputs[0])
        tree.links.new(mapping.outputs[0], texture.inputs['Vector'])
        return texture.outputs[0]

    def bump(height, strength, distance):
        node = tree.nodes.new('ShaderNodeBump')
        node.inputs['Strength'].default_value = strength
        node.inputs['Distance'].default_value = distance
        tree.links.new(height, node.inputs['Height'])
        return node

    wave = bump(noise(.085, 0, 1), 1, 2.5)
    grain = bump(noise(1.2, 2, 14), .25, .012)
    tree.links.new(wave.outputs[0], grain.inputs['Normal'])
    tree.links.new(grain.outputs[0], shader.inputs['Normal'])


def add_face(scene, name, z, back):
    corners = [(0, -HEIGHT, z), (WIDTH, -HEIGHT, z), (WIDTH, 0, z), (0, 0, z)]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(corners, [], [(3, 2, 1, 0) if back else (0, 1, 2, 3)])
    places = [(1, 1), (0, 1), (0, 0), (1, 0)] if back else [(0, 0), (1, 0), (1, 1), (0, 1)]
    for loop, uv in zip(mesh.uv_layers.new().data, places):
        loop.uv = uv
    mesh.materials.append(new_material(name, (1, 1, 1), .33, picture=OUT / f'{name}.png'))
    scene.collection.objects.link(bpy.data.objects.new(name, mesh))


def add_board(scene):
    top, bottom = -.02, -shapes.BOARD
    bpy.ops.mesh.primitive_cube_add(size=1, location=(WIDTH / 2, -HEIGHT / 2, (top + bottom) / 2))
    slab = bpy.context.object
    slab.scale = (WIDTH, HEIGHT, top - bottom)
    slab.data.materials.append(new_material('laminate', (.35, .27, .13), .7))
    add_face(scene, 'top', 0, False)
    add_face(scene, 'bottom', bottom - .02, True)


def add_parts(scene):
    places = json.loads((TOOLS / 'parts.json').read_text())
    pads, looks = {}, {}
    for pad in BOARD['pads']:
        pads.setdefault(pad['ref'], []).append(pad)

    def material(look):
        if look not in looks:
            looks[look] = new_material(f'look {len(looks)}', *look)
        return looks[look]

    builder = shapes.Builder(scene, material)
    for part in BOARD['parts']:
        # NA: a place on the board that is left empty.
        if part['ref'] in places and not part['value'].startswith('NA'):
            shapes.build(builder, part, list(places[part['ref']]['body']), pads.get(part['ref'], []))


def add_room(scene, back):
    """A soft room, bright above and dark at the sides, for the metal to mirror."""
    world = bpy.data.worlds.new('room')
    scene.world = world
    world.use_nodes = True
    tree = world.node_tree
    place, mapping = tree.nodes.new('ShaderNodeTexCoord'), tree.nodes.new('ShaderNodeMapping')
    gradient, ramp = tree.nodes.new('ShaderNodeTexGradient'), tree.nodes.new('ShaderNodeValToRGB')
    mapping.inputs['Rotation'].default_value = (0, math.radians(-90 if back else 90), math.radians(25))
    ramp.color_ramp.elements[0].color = (.05, .055, .07, 1)
    ramp.color_ramp.elements[1].color = (.75, .78, .85, 1)
    tree.links.new(place.outputs['Generated'], mapping.inputs['Vector'])
    tree.links.new(mapping.outputs[0], gradient.inputs[0])
    tree.links.new(gradient.outputs[0], ramp.inputs[0])
    tree.links.new(ramp.outputs[0], tree.nodes['Background'].inputs[0])
    tree.nodes['Background'].inputs[1].default_value = 1.2


def add_light(scene, at, size, power, color):
    light = bpy.data.lights.new('light', 'AREA')
    light.size, light.energy, light.color = size, power, color
    lamp = bpy.data.objects.new('light', light)
    lamp.location = at
    lamp.rotation_euler = (MIDDLE - Vector(at)).to_track_quat('-Z', 'Y').to_euler()
    scene.collection.objects.link(lamp)


def add_camera(scene, back, scale):
    camera = bpy.data.cameras.new('camera')
    camera.type, camera.ortho_scale, camera.clip_end = 'ORTHO', HEIGHT + 2 * MARGIN, 2000
    holder = bpy.data.objects.new('camera', camera)
    holder.location = (MIDDLE.x, MIDDLE.y, -300 if back else 300)
    # The board's long side lies along the picture's.
    holder.rotation_euler = (math.radians(180) if back else 0, 0, math.radians(90))
    scene.collection.objects.link(holder)
    scene.camera = holder
    scene.render.resolution_x = round((HEIGHT + 2 * MARGIN) * scale)
    scene.render.resolution_y = round((WIDTH + 2 * MARGIN) * scale)


def render(scene, samples, path):
    scene.render.engine = 'CYCLES'
    try:
        preferences = bpy.context.preferences.addons['cycles'].preferences
        preferences.compute_device_type = 'OPTIX'
        preferences.get_devices()
        for device in preferences.devices:
            device.use = True
        scene.cycles.device = 'GPU'
    except TypeError:
        print('no graphics card to render with: this takes a while')
    scene.cycles.samples = samples
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = 'Khronos PBR Neutral'
    scene.view_settings.exposure = -.15
    scene.render.film_transparent = True
    scene.render.image_settings.color_mode = 'RGBA'
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def main():
    options = argparse.ArgumentParser()
    options.add_argument('sides', nargs='+', choices=('top', 'bottom'))
    options.add_argument('--scale', type=float, default=54, help='pixels a millimetre')
    options.add_argument('--samples', type=int, default=128)
    options = options.parse_args(sys.argv[sys.argv.index('--') + 1:])
    for side in options.sides:
        back = side == 'bottom'
        bpy.ops.wm.read_factory_settings(use_empty=True)
        scene = bpy.context.scene
        add_board(scene)
        add_parts(scene)
        add_room(scene, back)
        height = -1 if back else 1
        add_light(scene, (-70, 30, 130 * height), 45, 150000, (1, .95, .88))
        add_light(scene, (150, -120, 120 * height), 80, 60000, (.75, .85, 1))
        add_camera(scene, back, options.scale)
        render(scene, options.samples, OUT / f'render_{side}.png')


main()
