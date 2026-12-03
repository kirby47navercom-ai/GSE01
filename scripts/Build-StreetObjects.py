"""Blender --background --factory-startup --python-exit-code 1 --python scripts/Build-StreetObjects.py"""
from pathlib import Path
import json
import math
import random
import struct

import bpy
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[1] / "SimpleGame/Assets/Models"
EXISTING = ROOT / "LowPolyModular/meshes"
STREET = ROOT / "Street"
STREET.mkdir(exist_ok=True)
MATERIALS = {
    "steel": ((.16,.19,.20),.72,.44), "gold": ((.44,.28,.11),.8,.36),
    "stone": ((.36,.32,.28),0,.85), "darkstone": ((.085,.092,.10),0,.84),
    "wood": ((.31,.19,.105),0,.67), "glass": ((.07,.30,.34),.30,.16),
    "light": ((.53,.86,.81),.06,.26), "rubber": ((.028,.034,.036),0,.85),
    "asphalt": ((.135,.145,.15),0,.73), "paving": ((.26,.27,.25),0,.81),
    "paint": ((.59,.57,.45),0,.64), "red": ((.41,.047,.034),.05,.42),
    "leaf": ((.06,.18,.05),0,.70), "leaflight": ((.15,.28,.07),0,.62),
    "violet-leaf": ((.22,.13,.24),0,.67), "petal": ((.80,.77,.65),0,.6),
    "soil": ((.07,.05,.035),0,.95),
}


def material(key):
    name = "mat-" + key
    mat = bpy.data.materials.get(name)
    if mat:
        return mat
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get("Principled BSDF")
    rgb, metal, rough = MATERIALS[key]
    shader.inputs["Base Color"].default_value = (*rgb, 1)
    shader.inputs["Metallic"].default_value = metal
    shader.inputs["Roughness"].default_value = rough
    if key == "light":
        shader.inputs["Emission Color"].default_value = (*rgb, 1)
        shader.inputs["Emission Strength"].default_value = .5
    return mat


def xyz(point):
    x, depth, height = point
    return Vector((x, -depth, height))


def box(p, size, key, bevel=.012):
    bpy.ops.mesh.primitive_cube_add(size=1, location=xyz(p))
    obj = bpy.context.object
    obj.dimensions = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.data.materials.append(material(key))
    if bevel:
        mod = obj.modifiers.new("Edge radius", "BEVEL")
        mod.width = min(bevel, min(size)*.22)
        mod.segments = 2
        obj.modifiers.new("Panel normals", "WEIGHTED_NORMAL")
    return obj


def tube(start, end, radius, key, sides=12, tip=None):
    a, b = xyz(start), xyz(end)
    bpy.ops.mesh.primitive_cone_add(vertices=sides, radius1=radius, radius2=radius if tip is None else tip,
                                    depth=(b-a).length, location=(a+b)*.5)
    obj = bpy.context.object
    obj.rotation_euler = (b-a).to_track_quat("Z","Y").to_euler()
    obj.data.materials.append(material(key))
    for face in obj.data.polygons:
        face.use_smooth = len(face.vertices) <= 4
    return obj


def post(x, d, h0, h1, r, mat, tip=None):
    return tube((x,d,h0),(x,d,h1),r,mat,16,tip)


def hardware(x, depth, h, r=.018):
    tube((x,depth-.008,h),(x,depth+.008,h),r,"gold",6)


def case(width, depth, height, key="steel"):
    box((0,0,height/2),(width,depth,height),key,.045)
    box((0,0,height*.82),(width*1.012,depth*1.018,height*.025),"rubber")
    for x in (-.34*width,.34*width):
        box((x,depth*.515,height*.80),(.065,.04,height*.23),"gold")
        hardware(x,depth*.54,height*.78)
    for h in (.09*height,.94*height):
        for x in (-.43*width,.43*width):
            hardware(x,depth*.504,h,.013)
    for x in (-.12,.12):
        box((x,0,height+.03),(.035,.04,.065),"steel")
    box((0,0,height+.065),(.27,.052,.04),"rubber")


def cabinet():
    box((0,0,.055),(.57,.48,.11),"darkstone")
    box((0,0,.49),(.37,.32,.82),"steel",.045)
    box((0,.172,.48),(.29,.026,.61),"rubber")
    for i in range(6):
        box((0,.192,.33+i*.045),(.24,.022,.016),"steel")
    box((0,0,1.06),(.62,.38,.43),"steel",.045)
    box((0,.196,1.08),(.52,.017,.29),"rubber")
    box((0,.207,1.08),(.46,.008,.235),"glass")
    for i in range(3):
        box((-.13,.212,1.12-i*.045),(.115+.025*i,.004,.009),"light",0)
    for x in (-.21,.21):
        hardware(x,.206,.89)
    box((.19,.20,.96),(.07,.018,.025),"gold")


def bench():
    for x in (-.48,.48):
        box((x,0,.046),(.12,.45,.092),"steel")
        tube((x,.15,.07),(x,.14,.43),.031,"steel")
        tube((x,-.16,.07),(x,-.24,.89),.031,"steel")
        box((x,0,.40),(.07,.47,.046),"steel")
    for j in range(5):
        box((0,-.18+j*.09,.445),(1.28,.077,.054),"wood")
    for j in range(3):
        box((0,-.22-j*.012,.62+j*.105),(1.28,.045,.088),"wood")
        for x in (-.48,.48):
            hardware(x,-.195-j*.012,.62+j*.105,.012)


def mailbox():
    box((0,0,.045),(.45,.39,.09),"darkstone")
    post(0,0,.07,.72,.078,"steel")
    box((0,0,.88),(.49,.34,.47),"steel",.038)
    box((0,0,1.13),(.53,.38,.068),"gold",.02)
    box((0,.181,.89),(.413,.018,.36),"rubber")
    box((0,.196,.89),(.39,.012,.33),"steel")
    box((0,.208,.96),(.28,.008,.044),"rubber")
    box((0,.227,.995),(.33,.055,.017),"gold")
    hardware(.14,.21,.80,.022)
    for h in (.78,.87):
        post(-.20,.202,h,h+.05,.018,"gold")


def lantern():
    box((0,0,.05),(.34,.34,.10),"darkstone")
    post(0,0,.06,.29,.13,"steel",.085)
    post(0,0,.25,1.94,.075,"steel",.047)
    post(0,0,1.91,2.00,.12,"gold",.19)
    post(0,0,2.00,2.32,.15,"light",.135)
    for i in range(6):
        a=i*math.tau/6
        post(.144*math.cos(a),.144*math.sin(a),1.99,2.33,.012,"steel")
    post(0,0,2.32,2.43,.19,"steel",.045)


def fountain():
    for z0,z1,r0,r1,mat in ((0,.1,.88,.91,"darkstone"),(.10,.23,.85,.91,"stone"),
                             (.23,.26,.91,.91,"gold"),(.26,.27,.84,.84,"glass"),
                             (.27,.79,.21,.12,"stone"),(.79,.92,.12,.41,"gold"),
                             (.92,.96,.41,.42,"stone"),(.96,1.17,.072,.046,"steel")):
        post(0,0,z0,z1,r0,mat,r1)
    for i in range(8):
        a=i*math.tau/8
        post(.73*math.cos(a),.73*math.sin(a),.266,.30,.027,"steel",.018)


def pickup(kind):
    if kind == "heal":
        case(.53,.31,.32,"paint")
        box((0,.161,.15),(.17,.009,.050),"red")
        box((0,.167,.15),(.054,.009,.16),"red")
    elif kind == "magnet":
        for x in (-.12,.12):
            post(x,0,.02,.38,.081,"steel")
            for i in range(7):
                post(x,0,.06+i*.032,.078+i*.032,.096,"gold")
        box((0,0,.05),(.38,.18,.10),"rubber")
    elif kind == "weapon":
        box((0,0,.10),(.54,.20,.17),"steel")
        for i in range(7):
            box((-.21+i*.058,0,.21),(.026,.22,.11),"gold")
        box((.30,0,.10),(.095,.13,.095),"rubber")
    else:
        post(0,0,0,.055,.14,"steel")
        post(0,0,.055,.32,.108,"glass")
        post(0,0,.32,.38,.14,"gold")
        for x in (-.117,.117):
            post(x,0,.04,.34,.012,"steel")


def foliage(patches, key):
    verts,faces=[],[]
    for root,angle,length,width,rise in patches:
        root=xyz(root)
        forward=Vector((math.cos(angle),math.sin(angle),rise))*length
        side=Vector((-math.sin(angle),math.cos(angle),0))*width
        mid=root+.49*forward
        n=len(verts)
        verts.extend((root,mid-side,mid+Vector((0,0,.16*width)),mid+side,
                      root+forward-Vector((0,0,.12*length))))
        faces.extend(tuple(n+i for i in tri) for tri in ((0,1,2),(1,4,2),(0,2,3),(2,4,3)))
    if verts:
        mesh=bpy.data.meshes.new(key)
        mesh.from_pydata(verts,[],faces)
        mesh.update()
        obj=bpy.data.objects.new(key,mesh)
        bpy.context.collection.objects.link(obj)
        obj.data.materials.append(material(key))


def vegetation(kind, raised=0):
    rng=random.Random(819+kind)
    leaves=[[],[]]
    if kind in (0,1,2):
        conifer=kind==1
        trunk=[(0,0,0),(.035,-.02,.87),(-.025,.01,1.8),(.045,.016,2.66),(0,.06,3.08)]
        for j in range(4):
            tube(trunk[j],trunk[j+1],.116*(1-j*.23),"wood",10,.116*(1-(j+1)*.23))
        count=28 if conifer else 17
        for branch in range(count):
            h=.64+branch*2.2/count
            angle=branch*2.39996+rng.uniform(-.25,.25)
            reach=(3.12-h)*(.25 if conifer else .38)*rng.uniform(.76,1.14)
            end=(math.cos(angle)*reach,math.sin(angle)*reach,h+(.08 if conifer else .45))
            tube((0,0,h),end,.033,"wood",7,.011)
            for fork in (-1,1):
                a=angle+fork*.58
                tip=(end[0]+math.cos(a)*reach*.32,end[1]+math.sin(a)*reach*.32,end[2]+.12)
                tube(end,tip,.012,"wood",6,.003)
                for k in range(11):
                    root=tuple(end[j]+(tip[j]-end[j])*k/10 for j in range(3))
                    leaves[(k+branch)%2].append((root,-a+rng.uniform(-1.8,1.8),rng.uniform(.12,.25),
                        .027 if conifer else rng.uniform(.04,.083),rng.uniform(-.5,.6)))
    else:
        for i in range(29 if kind==3 else 12):
            a=rng.random()*math.tau
            radius=rng.uniform(.02,.23)
            x,d=radius*math.cos(a),radius*math.sin(a)
            h=raised+rng.uniform(.18,.52)
            if kind==3:
                leaves[i%2].append(((x,d,raised),-a,rng.uniform(.16,.35),.013,(h-raised)/.25))
                continue
            stem=(x*1.55,d*1.55,h)
            tube((0,0,raised),stem,.009 if kind==4 else .014,"wood",6,.003)
            for j in range(4 if kind==4 else 3):
                t=.35+.18*j
                root=(stem[0]*t,stem[1]*t,raised+(h-raised)*t)
                for side in (-1,1):
                    leaves[(i+j)%2].append((root,-a+side*.85,.12*(1.45-.17*j),.025 if kind==4 else .049,.28))
            if kind==5:
                foliage([(stem,k*math.tau/5,.06,.024,.25) for k in range(5)],"petal")
    foliage(leaves[0],"violet-leaf" if kind==2 else "leaf")
    foliage(leaves[1],"violet-leaf" if kind==2 else "leaflight")


def planter():
    box((0,0,.07),(.79,.58,.14),"darkstone")
    box((0,0,.32),(.75,.54,.47),"stone",.035)
    box((0,0,.558),(.65,.45,.025),"soil")
    for x in (-.36,.36):
        box((x,0,.57),(.075,.59,.075),"steel")
    for d in (-.255,.255):
        box((0,d,.57),(.69,.075,.075),"steel")
    vegetation(6,.575)


def altar():
    box((0,0,.095),(.92,.82,.19),"stone")
    box((0,0,.54),(.70,.58,.78),"darkstone",.036)
    box((0,.30,.62),(.48,.025,.32),"gold")
    for i in range(4):
        box((-.035,.32,.70-.046*i),(.33-.028*i,.007,.011),"darkstone",0)
    box((0,0,.98),(.88,.77,.12),"stone")
    post(0,0,1.04,1.10,.17,"gold")
    post(0,0,1.10,1.46,.12,"glass",.036)


def bollard():
    box((0,0,.055),(.35,.33,.11),"steel")
    for x in (-.12,.12):
        for d in (-.11,.11):
            post(x,d,.11,.132,.022,"gold")
    post(0,0,.11,.91,.11,"steel",.091)
    for h in (.31,.62,.72):
        post(0,0,h,h+.035,.113,"paint")
    post(0,0,.91,.97,.104,"gold",.065)


def street():
    # One 640-unit chunk at 40 world units/metre. The playfield stays flat for collision.
    box((8,8,-.054),(16,16,.1),"paving",0)
    box((8,10.5,.001),(16,5.36,.012),"asphalt",0)
    for center, length in ((3.91,7.82),(14.59,2.82)):
        box((8.75,center,.001),(2.37,length,.012),"asphalt",0)
    for z in (7.81,13.19):
        for left,right in ((0,7.56),(9.94,16)):
            box(((left+right)/2,z,.026),(right-left,.10,.06),"stone",.01)
        for x in (2.4,13.4):
            box((x,z+(.12 if z<10 else -.12),.012),(.59,.205,.015),"rubber",0)
            for i in range(9):
                box((x-.255+.064*i,z+(.12 if z<10 else -.12),.023),(.024,.185,.012),"steel",0)
    for x in (1,4,12,15):
        box((x,10.5,.012),(1.22,.072,.008),"paint",0)
    for i in range(7):
        box((6.96,8.34+i*.67,.012),(.62,.22,.009),"paint",0)
    post(11.27,9.54,.008,.021,.32,"steel")
    for i in range(5):
        box((11.27,9.40+i*.066,.024),(.35,.016,.007),"rubber",0)


def facade(path):
    """Fit glazing and rainwater hardware to the existing structure in its native metres."""
    bpy.ops.import_scene.gltf(filepath=str(path))
    original=[obj for obj in bpy.context.scene.objects if obj.type=="MESH"]
    for obj in original:
        obj["retain_uv"]=True
    pts=[obj.matrix_world @ obj.data.vertices[i].co for obj in original for face in obj.data.polygons
         if obj.data.materials[face.material_index].name=="mat-stone" for i in face.vertices]
    width=max(v.x for v in pts)
    height=max(v.z for v in pts)
    back=max(v.y for v in pts)
    floors=2 if height>3.5 else 1
    for side in (-1,1):
        wall=side*width
        for row in range(floors):
            for depth in (-.60*back,.62*back):
                center=(1.28+row*1.50) if floors==2 else 1.62
                box((wall+side*.016,depth,center),(.055,.66,.79),"steel")
                box((wall+side*.05,depth,center),(.026,.57,.69),"glass")
                box((wall+side*.07,depth,center),(.018,.026,.69),"steel",0)
                box((wall+side*.072,depth,center+.14),(.018,.58,.027),"steel",0)
                box((wall+side*.08,depth,center-.41),(.18,.75,.065),"stone")
        depth=-.83*back
        post(wall+side*.075,depth,.18,height-.12,.038,"steel")
        for h in (.34,height*.49,height-.25):
            box((wall+side*.035,depth,h),(.105,.12,.045),"gold")
        tube((wall+side*.075,depth,.19),(wall+side*.16,depth,.10),.043,"steel")


def export(path, build, retrofit=False):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build()
    bpy.ops.object.select_all(action="SELECT")
    if bpy.context.view_layer.objects.active is None:
        bpy.context.view_layer.objects.active=bpy.context.selected_objects[0]
    bpy.ops.object.convert(target="MESH")
    for obj in bpy.context.selected_objects:
        if obj.get("retain_uv"):
            continue
        mesh=obj.data
        uv=mesh.uv_layers.active or mesh.uv_layers.new(name="UVMap")
        rotation=obj.matrix_world.to_3x3().inverted().transposed()
        for face in mesh.polygons:
            normal=rotation @ face.normal
            axis=max(range(3),key=lambda i: abs(normal[i]))
            for li in face.loop_indices:
                p=obj.matrix_world @ mesh.vertices[mesh.loops[li].vertex_index].co
                uv.data[li].uv=((p.y,p.z),(p.x,p.z),(p.x,p.y))[axis]
    bpy.ops.object.join()
    obj=bpy.context.object
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    obj.name=path.stem
    bpy.ops.export_scene.gltf(filepath=str(path),export_format="GLB",export_animations=False)
    raw=path.read_bytes()
    size=struct.unpack_from("<I",raw,12)[0]
    doc=json.loads(raw[20:20+size])
    doc["asset"].setdefault("extras",{})["surfaceEdition"]=1
    if retrofit:
        doc["asset"]["extras"]["facadeEdition"]=1
    desc=json.dumps(doc,separators=(",",":")).encode()
    desc+=b" "*(-len(desc)%4)
    tail=raw[20+size:]
    path.write_bytes(struct.pack("<4sIII4s",b"glTF",2,20+len(desc)+len(tail),len(desc),b"JSON")+desc+tail)


for name, build in (("env-prop-04-bench",bench),("env-prop-07-letter-box",mailbox),
                    ("env-prop-03-street-lantern",lantern),("env-prop-00-contract-fountain",fountain),
                    ("env-prop-01-memory-cache",lambda: case(.79,.48,.48))):
    export(EXISTING/(name+".glb"),build)
for name,build in (("street-crossing",street),("postal-kiosk",cabinet)):
    export(STREET/(name+".glb"),build)
for kind in ("soul","weapon","heal","magnet"):
    export(STREET/("pickup-"+kind+".glb"),lambda:pickup(kind))
for name,build in (("env-prop-05-planter",planter),("env-prop-02-memory-altar",altar),
                   ("env-prop-06-harbor-post",bollard)):
    export(EXISTING/(name+".glb"),build)
for i,name in enumerate(("env-tree-00-broadleaf","env-tree-01-cypress","env-tree-02-memory-tree",
                         "env-plant-00-grass-tuft","env-plant-01-fern","env-plant-02-moon-flowers","env-plant-03-shrub")):
    export(EXISTING/(name+".glb"),lambda:vegetation(i))
for building in sorted(EXISTING.glob("env-building-*.glb")):
    raw=building.read_bytes()
    if not json.loads(raw[20:20+struct.unpack_from("<I",raw,12)[0]])["asset"].get("extras",{}).get("facadeEdition"):
        export(building,lambda:facade(building),retrofit=True)
