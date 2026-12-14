"""Shared surface recipe for the Blender preview and Unreal import."""

FINISH = {
    # Dedicated slots isolate this pass from the rest of the fleet.
    'Osa_Aisle': ((.142, .144, .13), .71, .12, .34, 'PaintN', .27, 3.2, None),
    'Osa_Mat': ((.021, .020, .018), .81, 0., .35, 'RubberN', .23, 3., None),
    'Osa_Pad': ((.055, .057, .031), .48, 0., .24, 'VinylN', .32, 5., None),
    'Osa_Cloth': ((.164, .132, .066), .87, 0., .31, 'WeaveN', .61, 6.25, None),
    'Osa_Binding': ((.102, .085, .043), .74, 0., .2, 'WeaveN', .36, 7., None),
}


def preview(material, key, texture_root, settings):
    """Blender preview using the imported normal map and aisle mask, in the material view."""
    import bpy
    from pathlib import Path
    root = Path(texture_root)
    colour, rough, metal, _, detail, strength, tiling, _ = settings
    tree = material.node_tree
    bsdf = tree.nodes.get('Principled BSDF')
    if not bsdf:
        return

    def node(kind, x, y):
        n = tree.nodes.new('ShaderNode'+kind)
        n.location = (x, y)
        return n

    def sample(name, vector, x, y):
        path = root/('T_Cabin_'+name+'.png')
        tex = node('TexImage', x, y)
        image = bpy.data.images.get(path.name)
        if image is None:
            image = bpy.data.images.load(str(path), check_existing=True)
            image.colorspace_settings.name = 'Non-Color'
            image.filepath_raw = '//../cabin_textures/'+path.name
        tex.image = image
        tree.links.new(vector, tex.inputs[0])
        return tex.outputs[0]

    material.diffuse_color = (*colour, 1.)
    bsdf.inputs['Base Color'].default_value = (*colour, 1.)
    bsdf.inputs['Roughness'].default_value = rough
    bsdf.inputs['Metallic'].default_value = metal
    uv = node('TexCoord', -1670, -280).outputs['UV']
    scale = node('VectorMath', -1420, -400)
    scale.operation = 'SCALE'
    scale.inputs['Scale'].default_value = tiling
    tree.links.new(uv, scale.inputs[0])
    normal = node('NormalMap', -610, -400)
    normal.inputs['Strength'].default_value = strength
    tree.links.new(sample(detail, scale.outputs[0], -1110, -400), normal.inputs['Color'])
    tree.links.new(normal.outputs[0], bsdf.inputs['Normal'])
    if key != 'Osa_Aisle':
        return
    rgb = node('SeparateColor', -1100, 500)
    tree.links.new(sample('OsaWear', uv, -1410, 510), rgb.inputs[0])

    def response(x, y, channel, factor, offset):
        calc = node('Math', x, y)
        calc.operation = 'MULTIPLY_ADD'
        tree.links.new(rgb.outputs[channel], calc.inputs[0])
        calc.inputs[1].default_value = factor
        if isinstance(offset, float):
            calc.inputs[2].default_value = offset
        else:
            tree.links.new(offset, calc.inputs[2])
        return calc.outputs[0]

    tint = node('VectorMath', -390, 540)
    tint.operation = 'ADD'
    tint.inputs[0].default_value = colour
    tree.links.new(response(-600, 560, 2, -.068, response(-860, 550, 0, .088, 0.)), tint.inputs[1])
    tree.links.new(tint.outputs[0], bsdf.inputs['Base Color'])
    tree.links.new(response(-600, 260, 2, .08, response(-860, 260, 1, -.22, rough)), bsdf.inputs['Roughness'])
