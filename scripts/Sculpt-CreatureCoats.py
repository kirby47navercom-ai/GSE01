"""Unify overlapping muscle/limb forms, transfer the rig, and bake species-specific coats.

Run on refined GLBs with NumPy, SciPy, scikit-image, PyMeshLab and Pillow.
Only the main fur primitive changes. Antlers, eyes, claws and animation tracks remain separate.
"""
import io
import json
from pathlib import Path
import struct

import numpy as np
from PIL import Image
import pymeshlab
from scipy.ndimage import gaussian_filter
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import ConvexHull, QhullError, cKDTree
from skimage.measure import marching_cubes

ROOT=Path(__file__).resolve().parents[1]/"SimpleGame/Assets/Models/LowPolyModular/Rigged/creatures"
COLORS={"wolf":(117,111,97),"boar":(99,73,52),"bear":(99,72,50),"lynx":(173,136,92),
        "deer":(159,106,64),"ibex":(151,127,96),"hare":(145,125,105)}


def continuous_surface(pos, tri):
    pts,inv=np.unique(np.round(pos,6),axis=0,return_inverse=True)
    f=inv[tri]
    edges=np.vstack((f[:,[0,1]],f[:,[1,2]],f[:,[2,0]]))
    graph=coo_matrix((np.ones(len(edges)),edges.T),shape=(len(pts),len(pts)))
    count,labels=connected_components(graph,directed=False)
    step=np.ptp(pts,axis=0).max()/108
    origin=pts.min(axis=0)-step*4
    volume=np.zeros(np.ceil((pts.max(axis=0)-origin)/step+5).astype(int),dtype=bool)
    # The authored components are closed convex lobes (chest, thighs, paws, muzzle).
    for i in range(count):
        blob=pts[labels==i]
        if len(blob)<4:
            continue
        try:
            planes=ConvexHull(blob).equations
        except QhullError:
            continue
        lo=np.floor((blob.min(axis=0)-origin)/step).astype(int)
        hi=np.ceil((blob.max(axis=0)-origin)/step).astype(int)+1
        grid=np.indices(hi-lo).reshape(3,-1).T
        sample=origin+step*(grid+lo)
        inside=np.ones(len(grid),dtype=bool)
        for plane in planes:
            inside &= sample @ plane[:3] + plane[3] <= step*.12
        volume[tuple(slice(a,b) for a,b in zip(lo,hi))] |= inside.reshape(hi-lo)
    verts,faces,_,_=marching_cubes(gaussian_filter(volume.astype(np.float32),1.15),.43)
    verts=origin+verts*step
    a,b,c=verts[faces].transpose(1,0,2)
    if np.sum(a*np.cross(b,c))<0:
        faces=faces[:,::-1]
    ms=pymeshlab.MeshSet()
    ms.add_mesh(pymeshlab.Mesh(verts,faces.copy()))
    ms.meshing_decimation_quadric_edge_collapse(targetfacenum=1800,preservenormal=True)
    result=ms.current_mesh()
    output=result.vertex_matrix().copy()
    if np.any(np.ptp(output,axis=0)<np.ptp(pts,axis=0)*.91):
        raise ValueError("Remesh discarded a major extremity")
    return output,result.vertex_normal_matrix().copy(),result.face_matrix().copy()


def coat(name):
    y,x=np.indices((256,512))+.5
    x,y=x/512,y/256
    pattern=1+.14*np.cos(y*np.pi)-.22*np.exp(-((y-.92)/.17)**2)
    if name=="wolf":
        pattern-=.23*np.exp(-((x-.50)/.34)**2-((y-.79)/.19)**2)
    elif name in ("lynx","deer"):
        spots=np.exp(-5*(np.sin(x*74+np.sin(y*18))**2+np.sin(y*37+np.cos(x*12))**2))
        pattern+=(-.48 if name=="lynx" else .16)*spots*np.clip((y-.35)*4,0,1)
    strands=.035*np.sin(x*750+3*np.sin(y*28)+np.sin(45*x))
    rgb=(pattern+strands)[:,:,None]*COLORS[name]
    rgb+=(1-y)[:,:,None]**3*np.array([22,25,27])
    out=io.BytesIO()
    Image.fromarray(np.uint8(np.clip(rgb,0,255))).save(out,format="JPEG",quality=90)
    return out.getvalue()


def sculpt(file):
    raw=file.read_bytes()
    size=struct.unpack_from("<I",raw,12)[0]
    doc=json.loads(raw[20:20+size])
    flags=doc["asset"].setdefault("extras",{})
    if flags.get("continuousCoat"):
        return
    data=bytearray(raw[28+size:])
    views,access=doc["bufferViews"],doc["accessors"]
    def put_bytes(payload,target=None):
        data.extend(bytes(-len(data)%4))
        v=dict(buffer=0,byteOffset=len(data),byteLength=len(payload))
        if target:
            v["target"]=target
        data.extend(payload)
        views.append(v)
        return len(views)-1
    types={5121:"u1",5123:"<u2",5125:"<u4",5126:"<f4"}
    def read(i):
        a=access[i]
        v=views[a["bufferView"]]
        n={"SCALAR":1,"VEC3":3,"VEC4":4}[a["type"]]
        t=np.dtype(types[a["componentType"]])
        return np.ndarray((a["count"],n),t,data,v.get("byteOffset",0)+a.get("byteOffset",0),
                          (v.get("byteStride",n*t.itemsize),t.itemsize)).copy()
    def put(values,kind,ty=5126,bounds=False):
        values=np.asarray(values,dtype=types[ty])
        a=dict(type=kind,count=len(values),componentType=ty,
               bufferView=put_bytes(values.tobytes(),34963 if kind=="SCALAR" else 34962))
        if bounds:
            a.update(min=values.min(axis=0).tolist(),max=values.max(axis=0).tolist())
        access.append(a)
        return len(access)-1
    name=file.stem.split("-")[-1]
    q=next(q for q in doc["meshes"][0]["primitives"] if doc["materials"][q["material"]]["name"]=="mob-mat-"+name)
    attr=q["attributes"]
    src=read(attr["POSITION"])
    pos,normals,tri=continuous_surface(src,read(q["indices"]).reshape(-1,3))
    distances,neighbors=cKDTree(src).query(pos,k=8)
    old_ids,old_weights=read(attr["JOINTS_0"]),read(attr["WEIGHTS_0"])
    ids=np.zeros((len(pos),4),np.uint16)
    weights=np.zeros((len(pos),4))
    for i,(nn,ds) in enumerate(zip(neighbors,distances)):
        scores=np.bincount(old_ids[nn].ravel(),(old_weights[nn]/np.maximum(ds[:,None],.001)**2).ravel())
        top=np.argsort(scores)[::-1][:4]
        ids[i,:len(top)]=top
        weights[i,:len(top)]=scores[top]/scores[top].sum()
    uv=(pos[:,[2,1]]-pos.min(axis=0)[[2,1]])/np.ptp(pos,axis=0)[[2,1]]
    attr.update(POSITION=put(pos,"VEC3",bounds=True),NORMAL=put(normals,"VEC3"),
                TEXCOORD_0=put(uv,"VEC2"),JOINTS_0=put(ids,"VEC4",5123),WEIGHTS_0=put(weights,"VEC4"))
    q["indices"]=put(tri.ravel(),"SCALAR",5125)
    pbr=doc["materials"][q["material"]]["pbrMetallicRoughness"]
    textures,images=doc["textures"],doc["images"]
    pbr.update(baseColorFactor=[1,1,1,1],baseColorTexture={"index":len(textures)})
    textures.append({"source":len(images)})
    images.append(dict(mimeType="image/jpeg",bufferView=put_bytes(coat(name))))
    flags["continuousCoat"]=1
    doc["buffers"][0]["byteLength"]=len(data)
    data.extend(bytes(-len(data)%4))
    desc=json.dumps(doc,separators=(",",":")).encode()
    desc+=b" "*(-len(desc)%4)
    tmp=file.with_suffix(".glb.tmp")
    tmp.write_bytes(struct.pack("<4sIII4s",b"glTF",2,28+len(desc)+len(data),len(desc),b"JSON")+
                    desc+struct.pack("<I4s",len(data),b"BIN\0")+data)
    tmp.replace(file)


if __name__=="__main__":
    for path in sorted(ROOT.glob("mob-*.glb")):
        sculpt(path)
