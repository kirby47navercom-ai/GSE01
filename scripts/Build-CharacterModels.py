"""Run in Blender background mode; exports runtime meshes, never renders or touches the user's scene."""
import bpy
import json
import math
import pathlib
import struct
import sys
from mathutils import Matrix

ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / 'SimpleGame/Assets/Models'


def build(sex):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    source = OUT / 'Source' / f'hair-sample-{sex}.vrm'
    raw = source.read_bytes()
    size = struct.unpack_from('<I', raw, 12)[0]
    document = json.loads(raw[20:20 + size])
    assert document['extensions']['VRM']['meta']['licenseName'] == 'CC0'
    assert document['extensions']['VRM']['meta']['violentUssageName'] == 'Allow'
    bpy.ops.import_scene.gltf(filepath=str(source))
    # Export the bind mesh and retain the reference skeleton for GPU skinning.
    names = {bone['bone']: document['nodes'][bone['node']]['name']
             for bone in document['extensions']['VRM']['humanoid']['humanBones']}
    armature = next(obj for obj in bpy.context.scene.objects if obj.type == 'ARMATURE')
    for obj in bpy.context.scene.objects:
        for modifier in obj.modifiers:
            if modifier.type == 'ARMATURE': modifier.show_viewport = False
    bpy.context.view_layer.update()
    export_scene(sex, armature, names)


def export_scene(sex, armature=None, names=None):
    graph = bpy.context.evaluated_depsgraph_get()
    parts = []
    saved_images = {}
    skin_parts = []
    bones = list(armature.pose.bones) if armature else []
    bone_indices = {bone.name:i for i,bone in enumerate(bones)}
    for obj in bpy.context.scene.objects:
        if obj.type != 'MESH' or not obj.material_slots:
            continue
        evaluated = obj.evaluated_get(graph)
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        normal_matrix = obj.matrix_world.to_3x3().inverted().transposed()
        uv = mesh.uv_layers.active
        groups = {}
        skin_groups = {}
        for triangle in mesh.loop_triangles:
            points = [obj.matrix_world @ mesh.vertices[mesh.loops[i].vertex_index].co for i in triangle.loops]
            face_normal = (points[1]-points[0]).cross(points[2]-points[0])
            if face_normal.length_squared < 1.e-16:
                continue
            face_normal.normalize()
            for index in triangle.loops:
                loop = mesh.loops[index]
                p = obj.matrix_world @ mesh.vertices[loop.vertex_index].co
                n = (normal_matrix @ loop.normal).normalized()
                if n.length_squared < .5:
                    n = face_normal
                # Blender Z-up -> runtime Y-up, same handedness; model front is +Z.
                coords = (p.x, p.z, -p.y, n.x, n.z, -n.y)
                tex = uv.data[index].uv if uv else (0, 0)
                groups.setdefault(triangle.material_index, []).append((*coords, tex[0], tex[1]))
                if armature:
                    influences = [(bone_indices[obj.vertex_groups[g.group].name],g.weight)
                                  for g in obj.data.vertices[loop.vertex_index].groups
                                  if obj.vertex_groups[g.group].name in bone_indices and g.weight>0]
                    influences = sorted(influences,key=lambda pair:pair[1],reverse=True)[:4] or [(0,1)]
                    total = sum(weight for _,weight in influences)
                    ids = [index for index,_ in influences]+[0]*(4-len(influences))
                    weights = [weight/total for _,weight in influences]+[0]*(4-len(influences))
                    skin_groups.setdefault(triangle.material_index,[]).append((*ids,*weights))
        for material_index, vertices in groups.items():
            material = obj.material_slots[material_index].material
            image = next((node.image for node in material.node_tree.nodes
                          if node.type == 'TEX_IMAGE' and node.image), None) if material and material.use_nodes else None
            filename = ''
            if image:
                filename = saved_images.get(image.name, f'{sex}-{len(saved_images):02d}.png')
                if image.name not in saved_images:
                    image.filepath_raw = str(OUT / filename)
                    image.file_format = 'PNG'
                    image.save()
                    saved_images[image.name] = filename
            parts.append((filename, vertices))
            if armature: skin_parts.append(skin_groups[material_index])
        evaluated.to_mesh_clear()
    assert parts
    if sex == 'hotel':
        merged = {}
        for filename, vertices in parts:
            merged.setdefault(filename, []).extend(vertices)
        parts = list(merged.items())
    positions = [v[:3] for _, vertices in parts for v in vertices]
    low = [min(p[i] for p in positions) for i in range(3)]
    high = [max(p[i] for p in positions) for i in range(3)]
    height = high[1] - low[1]
    assert height > .1
    center_x, center_z = (low[0] + high[0]) / 2, (low[2] + high[2]) / 2
    target = OUT / f'{sex}.model'
    with target.open('wb') as stream:
        stream.write(b'RVMESH1\0' + struct.pack('<I', len(parts)))
        for filename, vertices in parts:
            name = filename.encode('ascii')
            stream.write(struct.pack('<I', len(name)) + name + struct.pack('<I', len(vertices)))
            for x,y,z,nx,ny,nz,u,v in vertices:
                x, y, z = (x-center_x)/height, (y-low[1])/height, (z-center_z)/height
                if armature:
                    t = max(0., min(1., (y-.78)/.12))
                    scale = 1 - .13*t*t*(3-2*t)
                    slope = -.13*6*t*(1-t)/.12
                    nx, nz = nx/scale, nz/scale
                    ny -= slope*(x*nx + z*nz)
                    length = math.sqrt(nx*nx + ny*ny + nz*nz)
                    nx, ny, nz = nx/length, ny/length, nz/length
                    x, z = x*scale, z*scale
                stream.write(struct.pack('<8f', x,y,z,nx,ny,nz,u,v))
    if armature:
        with (OUT / f'{sex}.skin').open('wb') as stream:
            stream.write(b'RVSKIN1\0'+struct.pack('<I',len(skin_parts)))
            for vertices in skin_parts:
                stream.write(struct.pack('<I',len(vertices)))
                for vertex in vertices: stream.write(struct.pack('<8f',*vertex))
        export_animation(sex,armature,names,bones,height,center_x,center_z,low[1])
        for obj in bpy.context.scene.objects:
            for modifier in obj.modifiers:
                if modifier.type == 'ARMATURE': modifier.show_viewport = True
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT / f'{sex}.blend'))
    print(f'EXPORT {target.name}: parts={len(parts)} triangles={len(positions)//3} source_height={height:.3f}')


def export_animation(sex,armature,names,bones,height,center_x,center_z,ground):
    canonical = Matrix(((1/height,0,0,-center_x/height),(0,0,1/height,-ground/height),
                        (0,-1/height,0,-center_z/height),(0,0,0,1)))
    inverse = canonical.inverted()
    world = armature.matrix_world.copy()
    world_inverse = world.inverted()
    def rotate(name,axis,degrees):
        bone = armature.pose.bones.get(names.get(name,''))
        if not bone: return
        axes = world.to_3x3() @ bone.bone.matrix_local.to_3x3()
        bone.rotation_mode = 'QUATERNION'
        delta = (axes.inverted() @ Matrix.Rotation(math.radians(degrees),3,axis) @ axes).to_quaternion()
        bone.rotation_quaternion = delta @ bone.rotation_quaternion
    frames=[]
    for clip,count in [('idle',4),('walk',12),('attack',8)]:
        armature.animation_data_create()
        armature.animation_data.action=bpy.data.actions.new(clip)
        for frame in range(count):
            for bone in bones: bone.matrix_basis.identity()
            wave=math.sin(frame/count*math.tau)
            rotate('leftUpperArm','Y',-65)
            rotate('rightUpperArm','Y',65)
            if clip=='idle':
                rotate('chest','X',wave*1.5); rotate('head','Z',wave*1.2)
            elif clip=='walk':
                for side,sign in [('left',1),('right',-1)]:
                    stride=wave*sign
                    rotate(side+'UpperLeg','X',stride*24)
                    rotate(side+'LowerLeg','X',max(0,-stride)*28)
                    rotate(side+'UpperArm','X',-stride*17)
                rotate('hips','Z',wave*2)
            else:
                reach=math.sin(frame/(count-1)*math.pi)
                rotate('rightUpperArm','X',reach*65)
                rotate('rightLowerArm','Y',reach*22)
                rotate('chest','Z',reach*9)
            bpy.context.view_layer.update()
            for bone in bones:
                transform=canonical @ world @ bone.matrix @ bone.bone.matrix_local.inverted() @ world_inverse @ inverse
                frames.extend(transform[row][column] for column in range(4) for row in range(4))
                bone.keyframe_insert(data_path='rotation_quaternion',frame=frame)
        # Keep each clip when the editing file is saved, even when it is not the active action.
        armature.animation_data.action.use_fake_user=True
    armature.animation_data.action=bpy.data.actions.get('idle')
    bpy.context.scene.frame_set(0)
    with (OUT/f'{sex}.anim').open('wb') as stream:
        stream.write(b'RVANIM1\0'+struct.pack('<II',len(bones),24))
        stream.write(struct.pack(f'<{len(frames)}f',*frames))
    print(f'ANIMATION {sex}: bones={len(bones)} idle=4 walk=12 attack=8')


def build_hotel():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    palette = {'stone': (.64,.58,.48,1), 'trim': (.86,.78,.62,1),
               'brass': (.66,.45,.19,1), 'roof': (.13,.21,.23,1), 'glass': (.08,.15,.19,1)}
    materials = {}
    for name, color in palette.items():
        material = bpy.data.materials.new(name)
        material.use_nodes = True
        image = bpy.data.images.new(name, width=4, height=4)
        image.pixels = list(color) * 16
        texture = material.node_tree.nodes.new('ShaderNodeTexImage')
        texture.image = image
        principled = next(n for n in material.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
        material.node_tree.links.new(texture.outputs['Color'], principled.inputs['Base Color'])
        materials[name] = material
    def cube(name, position, size, material):
        bpy.ops.mesh.primitive_cube_add(size=1, location=position)
        obj = bpy.context.object
        obj.name = name
        obj.scale = size
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        obj.data.materials.append(materials[material])
        bevel = obj.modifiers.new('Crafted edge profiles', 'BEVEL')
        bevel.width = .015
        bevel.segments = 2
        obj.modifiers.new('Facade normals', 'WEIGHTED_NORMAL')
        return obj
    def arch(x, y, z, width, height, material):
        radius = width / 2
        profile = [(-radius,0), (radius,0), (radius,height-radius)]
        profile += [(math.cos(i*math.pi/16)*radius,height-radius+math.sin(i*math.pi/16)*radius) for i in range(1,17)]
        verts = [(x+a,y,z+b) for a,b in profile]
        mesh = bpy.data.meshes.new('Arch profile')
        mesh.from_pydata(verts, [], [list(range(len(verts)))])
        obj = bpy.data.objects.new('Arched window',mesh)
        bpy.context.collection.objects.link(obj)
        obj.data.materials.append(materials[material])
    cube('Foundation',(0,0,.06),(4,2.8,.12),'trim')
    cube('Hotel facade',(0,0,1.6),(3.9,2.7,3.1),'stone')
    for z in (.16,1.05,1.98,3.14):
        cube('Stepped cornice',(0,0,z),(4,2.8,.10),'trim')
        cube('Brass cornice inlay',(0,0,z+.06),(3.98,2.78,.018),'brass')
    for x in (-1.8,-1.05,1.05,1.8):
        cube('Fluted pilaster',(x,-1.36,1.62),(.13,.06,2.98),'trim')
        cube('Pilaster inlay',(x,-1.4,1.62),(.018,.012,2.92),'brass')
    for row in range(3):
        for x in (-1.48,-.73,0,.73,1.48):
            if row==0 and x==0: continue
            z=.32+row*.94
            arch(x,-1.39,z,.43,.63,'brass')
            arch(x,-1.402,z+.025,.36,.57,'glass')
            cube('Window sill',(x,-1.42,z),(.50,.12,.045),'trim')
    arch(0,-1.40,.14,.62,.85,'brass')
    arch(0,-1.415,.15,.52,.77,'glass')
    cube('Door transom',(0,-1.425,.5),(.02,.02,.68),'brass')
    cube('Entry canopy',(0,-1.39,1.03),(1.04,.02,.18),'roof')
    cube('Upper setback',(0,.06,3.4),(3.30,2.30,.42),'roof')
    cube('Roof terrace lip',(0,.06,3.65),(3.35,2.35,.09),'brass')
    cube('Crown',(0,.1,3.88),(1.32,1.34,.44),'stone')
    cube('Crown cap',(0,.1,4.14),(1.40,1.42,.12),'roof')
    cube('Art deco pinnacle',(0,.1,4.40),(.15,.15,.44),'brass')
    for sign in (-1,1):
        for row in range(3):
            for y in (-.8,0,.8):
                cube('Side window',(sign*1.96,y,.62+row*.94),(.025,.39,.58),'brass')
                cube('Inset glazing',(sign*1.98,y,.62+row*.94),(.016,.32,.51),'glass')
    export_scene('hotel')


for sex in ('female', 'male'):
    build(sex)
build_hotel()
