"""Finish Blender GLB exports in place. Requires NumPy and Pillow; preserves rigs and animation bytes."""
import io
import json
import struct
from pathlib import Path
import zlib

import numpy as np
from PIL import Image
from PIL.PngImagePlugin import PngInfo


ROOT = Path(__file__).resolve().parents[1] / "SimpleGame/Assets/Models"


def surface(name):
    """Neutral albedo detail: catalog tints and authored base colors remain usable."""
    size = 128
    rng = np.random.default_rng(zlib.crc32(name.encode()))
    y, x = np.indices((size, size)) * (2 * np.pi / size)
    grain = rng.normal(0, 1, x.shape)
    broad = np.sin(x * 2 + np.sin(y * 3)) * np.cos(y + np.sin(x))
    metal, rough = 0., .76
    if name in ("mat-steel", "mat-gold", "brass"):
        metal, rough = .88, .37
        detail = .028 * np.sin(43 * y + broad) + .018 * grain + .04 * broad
    elif name in ("mat-glass", "mat-eye", "mob-mat-eye", "glass"):
        rough = .18
        detail = .012 * broad
    elif name == "mat-wood":
        ring = np.sin(7 * x + 2 * np.sin(y) + np.sin(3 * y) + broad)
        detail = .12 * ring + .055 * np.sin(27 * x + 3 * ring) + .024 * grain
    elif name in ("mat-cloth", "mat-lining", "mat-white", "mat-violet"):
        detail = .061 * np.sin(31 * x) * np.cos(32 * y) + .035 * grain + .025 * broad
    elif name.startswith("mat-leaf"):
        veins = np.exp(-6 * np.abs(np.sin(5 * y + 2 * np.cos(x))))
        detail = .075 * broad - .10 * veins + .025 * grain
    elif name == "mat-hair" or name.startswith("mob-mat-"):
        strands = np.sin(39 * x + 2.5 * np.sin(2 * y + x) + broad)
        detail = .08 * strands + .045 * broad + .025 * grain
        if name.endswith(("lynx", "deer")):
            spots = np.exp(-4 * ((np.sin(7*x + np.cos(y))**2) + (np.sin(6*y + np.cos(2*x))**2)))
            detail += spots * (-.30 if name.endswith("lynx") else .16)
    elif name in ("mat-skin", "mat-leather"):
        rough = .62
        detail = (.024 if name == "mat-skin" else .06) * (grain + broad)
    else:
        detail = .075 * broad + .055 * grain + .035 * np.sin(8 * x + np.cos(4 * y))
    pixels = np.uint8(255 * np.clip(.90 + detail, .55, 1))
    return Image.fromarray(pixels).convert("RGB"), metal, rough


def round_head(points, normals, neck, height):
    # Taper the cranium as one volume so eyes, hair and face retain their alignment.
    t = np.clip((points[:, 1] - neck) / height, 0, 1)
    fade = t * t * (3 - 2 * t)
    scale = 1 - .18 * fade
    slope = -.18 * 6 * t * (1 - t) / height
    normals[:, 0] /= scale
    normals[:, 2] /= scale
    normals[:, 1] -= slope * (points[:, 0] * normals[:, 0] + points[:, 2] * normals[:, 2])
    points[:, 0] *= scale
    points[:, 2] *= scale
    normals /= np.maximum(1.e-8, np.linalg.norm(normals, axis=1)[:, None])


def service_vent(width, height):
    """Side-mounted condenser housing, recessed grille blades and wall brackets, in metres."""
    boxes = [((width + .085, height * .62, -.15), (.19, .54, .78))]
    for i in range(6):
        boxes.append(((width + .195, height * .62 - .18 + .069*i, -.15), (.045, .022, .66)))
    for offset in (-.41, .11):
        boxes.append(((width + .085, height * .62 - .30, offset), (.25, .055, .065)))
    vertices, normals, texcoords, indices = [], [], [], []
    for center, size in boxes:
        for axis in range(3):
            for sign in (-1, 1):
                first = len(vertices)
                for s, t in ((-1,-1), (1,-1), (1,1), (-1,1)):
                    normal = np.eye(3)[axis] * sign
                    corner = normal.copy()
                    corner[(axis+1)%3], corner[(axis+2)%3] = s*sign, t
                    vertices.append(center + np.asarray(size)*.5*corner)
                    normals.append(normal)
                    texcoords.append(((s+1)*.5, (t+1)*.5))
                indices.extend(first+i for i in (0,1,2,0,2,3))
    return vertices, normals, texcoords, indices


def leaves_on_surface(pos, triangles, rng, count, length):
    # Scatter folded blades on actual crown faces rather than a bounding sphere.
    faces = pos[triangles.reshape(-1, 3)]
    face_normals = np.cross(faces[:, 1]-faces[:, 0], faces[:, 2]-faces[:, 0])
    areas = np.linalg.norm(face_normals, axis=1)
    vertices, normals, uvs, indices = [], [], [], []
    for i in rng.choice(len(faces), size=count, p=areas/areas.sum()):
        n = face_normals[i]/areas[i]
        a, b = rng.random(2)
        if a+b > 1:
            a, b = 1-a, 1-b
        root = faces[i, 0]*(1-a-b) + faces[i, 1]*a + faces[i, 2]*b
        direction = n + rng.normal(0, .33, 3)
        direction[1] -= .38
        direction *= rng.uniform(.6, 1.3)*length / np.linalg.norm(direction)
        side = np.cross(direction, [0, 1, 0])
        side *= .18*np.linalg.norm(direction)/max(1.e-8, np.linalg.norm(side))
        first = len(vertices)
        vertices.extend((root, root+.49*direction-side, root+.5*direction+[0,length*.07,0],
                         root+.52*direction+side, root+direction))
        blade_normal = np.cross(side, direction)
        blade_normal /= max(1.e-8, np.linalg.norm(blade_normal))
        normals.extend([blade_normal]*5)
        uvs.extend(((.5,0),(0,.5),(.5,.5),(1,.5),(.5,1)))
        indices.extend(first+j for j in (0,2,1,1,2,4,0,3,2,2,3,4))
    return vertices, normals, uvs, indices


def finish_glb(path, source=None):
    raw = (source or path).read_bytes()
    length = struct.unpack_from("<I", raw, 12)[0]
    doc = json.loads(raw[20:20 + length])
    extras = doc["asset"].setdefault("extras", {})
    if extras.get("surfaceEdition") == 1:
        return
    data = bytearray(raw[28 + length:])
    views = doc["bufferViews"]

    def append(payload, target=None):
        data.extend(bytes(-len(data) % 4))
        view = dict(buffer=0, byteOffset=len(data), byteLength=len(payload))
        if target:
            view["target"] = target
        views.append(view)
        data.extend(payload)
        return len(views) - 1

    def floats(index, columns):
        acc = doc["accessors"][index]
        view = views[acc["bufferView"]]
        assert acc["componentType"] == 5126
        return np.ndarray((acc["count"], columns), "<f4", data,
                          view.get("byteOffset", 0) + acc.get("byteOffset", 0),
                          (view.get("byteStride", columns * 4), 4))

    def store_array(values, kind, scalar_type, target):
        values = np.asarray(values, dtype="<u4" if scalar_type == 5125 else "<f4")
        index = len(doc["accessors"])
        doc["accessors"].append(dict(bufferView=append(values.tobytes(), target), type=kind,
                                     componentType=scalar_type, count=len(values)))
        return index

    edited = set()
    for mesh in doc["meshes"]:
        primitives = mesh["primitives"]
        lo = np.min([doc["accessors"][q["attributes"]["POSITION"]]["min"] for q in primitives], axis=0)
        hi = np.max([doc["accessors"][q["attributes"]["POSITION"]]["max"] for q in primitives], axis=0)
        for primitive in mesh["primitives"]:
            attr = primitive["attributes"]
            pos_id = attr["POSITION"]
            pos = floats(pos_id, 3).copy()
            normal = floats(attr["NORMAL"], 3).copy()
            if pos_id not in edited:
                material = doc["materials"][primitive["material"]]["name"]
                if path.name.startswith(("chr-", "npc-")):
                    round_head(pos, normal, 1.36, .23)
                if path.name.startswith("mob-"):
                    # Blend the barrel into the neck and flank of the quadruped, across material seams.
                    z = (pos[:, 2] - lo[2]) / max(.001, hi[2] - lo[2])
                    waist = .04 if "bear" in path.name or "boar" in path.name else .10
                    taper = 1 - waist*np.exp(-((z-.34)/.17)**2)
                    slope = (1-taper)*2*(z-.34)/(.17**2 * max(.001, hi[2]-lo[2]))
                    normal[:, 0] /= taper
                    normal[:, 2] -= normal[:, 0]*pos[:, 0]*slope
                    pos[:, 0] *= taper
                    normal /= np.maximum(1.e-8, np.linalg.norm(normal, axis=1)[:, None])
                if material in ("mat-skin", "mat-hair") or material.startswith("mob-mat-"):
                    # Blend split normals on organic surfaces, retaining the original vertex/skin layout.
                    _, inverse = np.unique(np.round(pos, 5), axis=0, return_inverse=True)
                    total = np.zeros_like(pos)
                    np.add.at(total, inverse, normal)
                    mean = total[inverse]
                    mean /= np.maximum(1.e-8, np.linalg.norm(mean, axis=1)[:, None])
                    normal += .7 * mean
                    normal /= np.maximum(1.e-8, np.linalg.norm(normal, axis=1)[:, None])
                floats(pos_id, 3)[:] = pos
                floats(attr["NORMAL"], 3)[:] = normal
                doc["accessors"][pos_id].update(min=pos.min(axis=0).tolist(), max=pos.max(axis=0).tolist())
                edited.add(pos_id)
            if "TEXCOORD_0" not in attr:
                # Project the two largest axes of previously untextured leaves and garments.
                axes = np.argsort(np.ptp(pos, axis=0))[-2:]
                uv = pos[:, axes].copy()
                uv -= uv.min(axis=0)
                uv /= np.maximum(1.e-6, uv.max(axis=0))
                attr["TEXCOORD_0"] = len(doc["accessors"])
                doc["accessors"].append(dict(bufferView=append(uv.astype("<f4").tobytes(), 34962),
                                             componentType=5126, count=len(uv), type="VEC2"))
        by_name = {doc["materials"][q["material"]]["name"]: q for q in primitives}
        building = path.name.startswith("env-building-")
        foliage = path.name.startswith(("env-tree-", "env-plant-", "env-prop-05"))
        canopy = "mat-leaf" if "mat-leaf" in by_name else "mat-violet"
        if building or (foliage and canopy in by_name):
            part = by_name["mat-darkstone" if building else canopy]
            attr = part["attributes"]
            old_count = doc["accessors"][attr["POSITION"]]["count"]
            ia = doc["accessors"][part["indices"]]
            iv = views[ia["bufferView"]]
            old_indices = np.frombuffer(data, {5121:"u1",5123:"<u2",5125:"<u4"}[ia["componentType"]],
                                        ia["count"], iv.get("byteOffset",0)+ia.get("byteOffset",0)).copy()
            if building:
                stone = doc["accessors"][by_name["mat-stone"]["attributes"]["POSITION"]]["max"]
                vertices, normals, uvs, indices = service_vent(stone[0], stone[1])
            else:
                rng = np.random.default_rng(zlib.crc32(path.name.encode()))
                vertices, normals, uvs, indices = leaves_on_surface(floats(attr["POSITION"], 3).copy(),
                    old_indices, rng, 56 if hi[1] > 2 else 16, .18 if hi[1] > 2 else .09)
            for key, extra, kind in (("POSITION",vertices,"VEC3"), ("NORMAL",normals,"VEC3"), ("TEXCOORD_0",uvs,"VEC2")):
                merged = np.vstack((floats(attr[key], len(extra[0])), extra)).astype("<f4")
                attr[key] = store_array(merged, kind, 5126, 34962)
                if key == "POSITION":
                    doc["accessors"][attr[key]].update(min=merged.min(axis=0).tolist(), max=merged.max(axis=0).tolist())
            part["indices"] = store_array(np.r_[old_indices, np.array(indices)+old_count], "SCALAR", 5125, 34963)
    for material in doc["materials"]:
        pbr = material["pbrMetallicRoughness"]
        if "baseColorTexture" in pbr:
            continue
        image, metal, rough = surface(material["name"])
        stream = io.BytesIO()
        image.save(stream, format="PNG")
        images = doc.setdefault("images", [])
        textures = doc.setdefault("textures", [])
        pbr.update(metallicFactor=metal, roughnessFactor=rough, baseColorTexture={"index": len(textures)})
        textures.append({"source": len(images)})
        images.append(dict(name=material["name"], mimeType="image/png", bufferView=append(stream.getvalue())))
    extras["surfaceEdition"] = 1
    doc["buffers"][0]["byteLength"] = len(data)
    data.extend(bytes(-len(data) % 4))
    desc = json.dumps(doc, separators=(",", ":")).encode()
    desc += b" " * (-len(desc) % 4)
    result = (struct.pack("<4sIII4s", b"glTF", 2, 28 + len(desc) + len(data), len(desc), b"JSON")
              + desc + struct.pack("<I4s", len(data), b"BIN\0") + data)
    temp = path.with_suffix(".glb.tmp")
    temp.write_bytes(result)
    temp.replace(path)


def finish_reference_texture(file, layer, sex):
    with Image.open(file) as original:
        if original.info.get("surfaceEdition") == "1":
            return
        pixels = np.array(original.convert("RGBA"))
    h, w = pixels.shape[:2]
    if layer == "iris":
        # Both UV islands use their own aperture; retain the original alpha and eyelid geometry.
        for half in np.array_split(pixels, 2, axis=1):
            ys, xs = np.where(half[:, :, 3] > 128)
            if not len(xs):
                continue
            x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
            y, x = np.indices(half.shape[:2])
            x = (2*x-x0-x1) / max(1, x1-x0)
            y = (2*y-y0-y1) / max(1, y1-y0)
            r, theta = np.hypot(x, y), np.arctan2(y, x)
            fiber = (.10*np.sin(83*theta+2*np.sin(12*theta)+3*r)
                     + .08*np.cos(133*theta-4*r) + .06*np.sin(42*r+3*np.cos(19*theta)))
            light = np.clip((1-r)*8, .22, 1)*np.clip((r-.29)*35, .08, 1)
            color = np.array((137, 103, 62) if sex == "female" else (79, 111, 124))
            rgb = 9 + color*(light*(1+fiber)*(.94+.12*y))[:, :, None]
            half[:, :, :3] = np.uint8(np.clip(rgb, 0, 255))
    else:
        tile, _, _ = surface(layer)
        detail = np.asarray(tile, dtype=np.float32)[:, :, 0] / 255
        detail -= detail.mean()
        repeat = np.tile(detail, ((h+127)//128, (w+127)//128))[:h,:w]
        for c in range(3):
            pixels[:, :, c] = np.uint8(np.clip(pixels[:, :, c]*(1+.50*repeat), 0, 255))
    meta = PngInfo()
    meta.add_text("surfaceEdition", "1")
    Image.fromarray(pixels).save(file, pnginfo=meta)


if __name__ == "__main__":
    for file in sorted((ROOT / "LowPolyModular").rglob("*.glb")):
        finish_glb(file)
    for i, material in enumerate(("trim", "stone", "brass", "glass", "roof")):
        file = ROOT / f"hotel-{i:02}.png"
        with Image.open(file) as original:
            if original.size != (4, 4):
                continue
            tint = np.asarray(original.convert("RGB").getpixel((0, 0)))
        detail, _, _ = surface(material)
        Image.fromarray(np.uint8(np.asarray(detail) * (tint / 255))).save(file)
    for sex, layers in (("female", {5:"iris", 7:"mat-skin", 10:"mat-cloth", 12:"mat-hair", 13:"mat-hair"}),
                        ("male", {2:"iris", 5:"mat-skin", 10:"mat-cloth", 11:"mat-cloth", 13:"mat-hair"})):
        for i, layer in layers.items():
            finish_reference_texture(ROOT / f"{sex}-{i:02}.png", layer, sex)
