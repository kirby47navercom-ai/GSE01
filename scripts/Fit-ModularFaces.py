"""Fit the CC0 MakeHuman hm08 face to the existing modular head/neck bones.

Usage: python scripts/Fit-ModularFaces.py PATH/TO/base.obj
Run after Finish-ModelSurfaces.py. Requires NumPy, Pillow and PyMeshLab.
"""
import io
import json
from pathlib import Path
import struct
import sys

import numpy as np
from PIL import Image
import pymeshlab

ROOT = Path(__file__).resolve().parents[1] / "SimpleGame/Assets/Models/LowPolyModular"


def read_head(path):
    points, faces = [], {"body": [], "helper-l-eye": [], "helper-r-eye": []}
    group = None
    for line in path.read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "v":
            points.append(tuple(map(float, fields[1:4])))
        elif fields[0] == "g":
            group = fields[1]
        elif fields[0] == "f" and group in faces:
            ids = [int(x.split("/")[0])-1 for x in fields[1:]]
            if group != "body" or all(points[i][1] >= 5.85 for i in ids):
                faces[group].extend((ids[0], ids[i], ids[i+1]) for i in range(1, len(ids)-1))
    parts = []
    for group, triangles in faces.items():
        ids, indices = np.unique(triangles, return_inverse=True)
        ms = pymeshlab.MeshSet()
        ms.add_mesh(pymeshlab.Mesh(np.asarray(points)[ids], indices.reshape(-1,3).astype(np.int32)))
        if group == "body":
            ms.meshing_decimation_quadric_edge_collapse(targetfacenum=1400, preservenormal=True,
                                                        preserveboundary=True, optimalplacement=True)
        mesh = ms.current_mesh()
        pos = mesh.vertex_matrix().copy()
        if group == "body":
            uv = np.column_stack((pos[:,0]/2+.5, (8.55-pos[:,1])/2.75))
        else:
            uv = np.column_stack(((pos[:,0]-pos[:,0].mean())/.285+.5, (7.284-pos[:,1])/.285+.5))
        parts.append((group,pos,mesh.vertex_normal_matrix().copy(),uv,mesh.face_matrix().copy()))
    return parts


def portrait_texture(eyes):
    size = 256
    y,x = (np.indices((size,size))+.5)/size
    rng = np.random.default_rng(127)
    if eyes:
        dx,dy = x-.5,y-.5
        r, angle = np.hypot(dx,dy), np.arctan2(dy,dx)
        iris = np.clip((.237-r)*250,0,1)
        fiber = .81+.15*np.sin(angle*83+np.cos(27*r))+.11*np.sin(49*angle+42*r)
        fiber *= np.clip((.24-r)*30,.17,1)*np.clip((r-.084)*65,.06,1)
        rgb = (1-iris[:,:,None])*np.array([218,204,194])+iris[:,:,None]*fiber[:,:,None]*[120,88,63]
    else:
        # Dye variations multiply the resident's own skin palette.
        cheek=np.exp(-((abs(x-.5)-.22)/.12)**2-((y-.53)/.11)**2)
        lip=np.exp(-((x-.5)/.145)**4-((y-.691)/.025)**2)
        brow=np.exp(-((abs(x-.5)-.16)/.10)**4-((y-.39+.019*np.cos(x*17))/.012)**2)
        mottling=rng.normal(0,1.6,(size,size))
        rgb=np.stack([244+mottling-39*lip,235+mottling-11*cheek-84*lip,
                      228+mottling-14*cheek-75*lip],axis=2)*(1-.64*brow[:,:,None])
    stream=io.BytesIO()
    Image.fromarray(np.uint8(np.clip(rgb,0,255))).save(stream,format="PNG")
    return stream.getvalue()


def fit(path, source):
    raw = path.read_bytes()
    n = struct.unpack_from("<I",raw,12)[0]
    doc = json.loads(raw[20:20+n])
    extras=doc["asset"].setdefault("extras",{})
    if extras.get("anatomicalFace"):
        return
    data=bytearray(raw[28+n:])
    views=doc["bufferViews"]
    access=doc["accessors"]

    def view(blob,target=None):
        data.extend(bytes(-len(data)%4))
        v=dict(buffer=0,byteOffset=len(data),byteLength=len(blob))
        if target:
            v["target"]=target
        views.append(v)
        data.extend(blob)
        return len(views)-1

    types={5121:"u1",5123:"<u2",5125:"<u4",5126:"<f4"}
    def read(index):
        a=access[index]
        v=views[a["bufferView"]]
        cols={"SCALAR":1,"VEC3":3,"VEC4":4}[a["type"]]
        dtype=types[a["componentType"]]
        return np.ndarray((a["count"],cols),dtype,data,v.get("byteOffset",0)+a.get("byteOffset",0),
                          (v.get("byteStride",cols*np.dtype(dtype).itemsize),np.dtype(dtype).itemsize)).copy()

    def put(values,kind="VEC3",ctype=5126,bounds=False):
        values=np.ascontiguousarray(values,dtype=types[ctype])
        a=dict(componentType=ctype,type=kind,count=len(values),
               bufferView=view(values.tobytes(),34963 if kind=="SCALAR" else 34962))
        if bounds:
            a.update(min=values.min(axis=0).tolist(),max=values.max(axis=0).tolist())
        access.append(a)
        return len(access)-1

    def pigment(name,eyes):
        images=doc.setdefault("images",[])
        textures=doc.setdefault("textures",[])
        textures.append(dict(source=len(images)))
        images.append(dict(bufferView=view(portrait_texture(eyes)),mimeType="image/png"))
        doc["materials"].append(dict(name=name,doubleSided=True,pbrMetallicRoughness=dict(
            baseColorTexture=dict(index=len(textures)-1),metallicFactor=0,roughnessFactor=.22 if eyes else .63,
            baseColorFactor=[1,1,1,1] if eyes else [.64,.41,.31,1])))
        return len(doc["materials"])-1

    face_mat=eye_mat=None
    for node in doc["nodes"]:
        name=node.get("name","")
        if "mesh" not in node or not name.startswith(("chr-body-","chr-hair-")):
            continue
        mesh=doc["meshes"][node["mesh"]]
        if name.startswith("chr-hair-"):
            for prim in mesh["primitives"]:
                attr=prim["attributes"]
                pos=read(attr["POSITION"])
                pos[:,0]*=.55
                pos[:,2]=pos[:,2]*.61+.009
                pos[:,1]=1.182+(pos[:,1]-1.25)*.50
                attr["POSITION"]=put(pos,bounds=True)
                normals=read(attr["NORMAL"])/[.55,.5,.61]
                attr["NORMAL"]=put(normals/np.maximum(1.e-9,np.linalg.norm(normals,axis=1)[:,None]))
            continue
        limbs=[]
        for prim in mesh["primitives"]:
            if doc["materials"][prim["material"]]["name"]=="mat-skin":
                tri=read(prim["indices"]).reshape(-1,3)
                keep=tri[read(prim["attributes"]["POSITION"])[tri,1].max(axis=1)<1.245]
                if len(keep):
                    prim["indices"]=put(keep.ravel(),"SCALAR",5125)
                    limbs.append(prim)
        if not limbs:
            raise ValueError(f"No neck/arm geometry retained in {name}")
        if face_mat is None:
            face_mat=pigment("mat-skin",False)
            eye_mat=pigment("anatomical-iris",True)
        for group,original,normals,uv,tri in source:
            width=.123 if "female" in name else .131
            scales=np.array([width,.125,.131])
            pos=(original-[0,5.85,.61])*scales+[0,1.143,.002]
            ns=normals/scales
            ns/=np.maximum(1.e-9,np.linalg.norm(ns,axis=1)[:,None])
            attrs=dict(POSITION=put(pos,bounds=True),NORMAL=put(ns),TEXCOORD_0=put(uv,"VEC2"))
            if "skin" in node:
                joints=[doc["nodes"][j]["name"] for j in doc["skins"][node["skin"]]["joints"]]
                ids=np.zeros((len(pos),4),dtype=np.uint16)
                ids[:,0],ids[:,1]=joints.index("head"),joints.index("neck")
                weights=np.zeros((len(pos),4))
                weights[:,0]=np.clip((pos[:,1]-1.143)/.08,0,1)
                weights[:,1]=1-weights[:,0]
                attrs.update(JOINTS_0=put(ids,"VEC4",5123),WEIGHTS_0=put(weights,"VEC4"))
            limbs.append(dict(attributes=attrs,indices=put(tri.ravel(),"SCALAR",5125),
                              material=face_mat if group=="body" else eye_mat))
        mesh["primitives"]=limbs
    extras["anatomicalFace"]=1
    doc["buffers"][0]["byteLength"]=len(data)
    data.extend(bytes(-len(data)%4))
    desc=json.dumps(doc,separators=(",",":")).encode()
    desc+=b" "*(-len(desc)%4)
    result=struct.pack("<4sIII4s",b"glTF",2,28+len(desc)+len(data),len(desc),b"JSON")+desc
    tmp=path.with_suffix(".glb.tmp")
    tmp.write_bytes(result+struct.pack("<I4s",len(data),b"BIN\0")+data)
    tmp.replace(path)


if __name__=="__main__":
    parts=read_head(Path(sys.argv[1]))
    for file in sorted(ROOT.rglob("*.glb")):
        if file.name.startswith(("npc-modular-rigged","chr-hair-","chr-body-")):
            fit(file,parts)
