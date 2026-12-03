"""Round silhouettes in bind space, interpolating existing skin weights at each new edge."""
import json
import struct
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1] / "SimpleGame/Assets/Models/LowPolyModular"


def unit(rows):
    return rows / np.maximum(1.e-9, np.linalg.norm(rows, axis=1, keepdims=True))


def organic(name):
    return name.startswith(("mob-", "chr-hair-", "chr-upper-", "chr-lower-", "chr-feet-",
                            "env-tree-", "env-resource-00", "env-resource-01", "env-resource-02",
                            "env-plant-03", "chr-accessory-00", "chr-accessory-03"))


def refine(path):
    raw = path.read_bytes()
    size = struct.unpack_from("<I", raw, 12)[0]
    doc = json.loads(raw[20:20+size])
    extras = doc["asset"].setdefault("extras", {})
    if extras.get("curvedEdges"):
        return
    data = bytearray(raw[28+size:])
    views, access = doc["bufferViews"], doc["accessors"]
    types = {5121:"u1",5123:"<u2",5125:"<u4",5126:"<f4"}

    def read(index):
        a = access[index]
        v = views[a["bufferView"]]
        cols = {"SCALAR":1,"VEC2":2,"VEC3":3,"VEC4":4}[a["type"]]
        dtype = np.dtype(types[a["componentType"]])
        return np.ndarray((a["count"],cols),dtype,data,v.get("byteOffset",0)+a.get("byteOffset",0),
                          (v.get("byteStride",cols*dtype.itemsize),dtype.itemsize)).copy()

    def put(arr, kind, ctype=5126, bounds=False):
        arr = np.asarray(arr,dtype=types[ctype])
        data.extend(bytes(-len(data)%4))
        v = dict(buffer=0,byteOffset=len(data),byteLength=arr.nbytes,target=34963 if kind=="SCALAR" else 34962)
        data.extend(arr.tobytes())
        a = dict(bufferView=len(views),componentType=ctype,count=len(arr),type=kind)
        if bounds:
            a.update(min=arr.min(axis=0).tolist(),max=arr.max(axis=0).tolist())
        views.append(v)
        access.append(a)
        return len(access)-1

    changed = False
    for mesh in doc["meshes"]:
        if not organic(mesh["name"]):
            continue
        changed = True
        primitives = mesh["primitives"]
        positions = [read(q["attributes"]["POSITION"]) for q in primitives]
        normals = [read(q["attributes"]["NORMAL"]) for q in primitives]
        all_pos = np.vstack(positions)
        _, ids = np.unique(np.round(all_pos,6),axis=0,return_inverse=True)
        merged = np.zeros((int(ids.max())+1,3))
        np.add.at(merged,ids,np.vstack(normals))
        smooth = unit(merged)[ids]
        start = 0
        for q,pos,normal in zip(primitives,positions,normals):
            attr = q["attributes"]
            tri = read(q["indices"]).reshape(-1,3)
            a,b,c = tri.T
            all_edges = np.vstack((np.c_[a,b],np.c_[b,c],np.c_[c,a]))
            edges, inv = np.unique(np.sort(all_edges,axis=1),axis=0,return_inverse=True)
            i,j = edges.T
            ab,bc,ca = (inv+len(pos)).reshape(3,-1)
            expanded = np.stack((np.c_[a,ab,ca],np.c_[ab,b,bc],np.c_[ca,bc,c],np.c_[ab,bc,ca]),axis=1)
            guide = smooth[start:start+len(pos)]
            start += len(pos)
            # Cubic Hermite midpoint from endpoint tangent planes. One subdivision per edge.
            delta = pos[j]-pos[i]
            offset = ((delta*guide[j]).sum(axis=1)[:,None]*guide[j]
                      -(delta*guide[i]).sum(axis=1)[:,None]*guide[i])*.125
            mid = .5*(pos[i]+pos[j])+offset
            attr["POSITION"] = put(np.vstack((pos,mid)),"VEC3",bounds=True)
            corner = unit(normal+.65*guide)
            mid_normal = corner[i]+corner[j]
            bad = np.linalg.norm(mid_normal,axis=1)<.001
            mid_normal[bad] = corner[i[bad]]
            attr["NORMAL"] = put(np.vstack((corner,unit(mid_normal))),"VEC3")
            if "TEXCOORD_0" in attr:
                uv = read(attr["TEXCOORD_0"])
                attr["TEXCOORD_0"] = put(np.vstack((uv,.5*(uv[i]+uv[j]))),"VEC2")
            if "JOINTS_0" in attr:
                joints, weights = read(attr["JOINTS_0"]),read(attr["WEIGHTS_0"])
                mj = np.zeros((len(edges),4),dtype=np.uint16)
                mw = np.zeros((len(edges),4))
                for row,(left,right) in enumerate(edges):
                    influences = {}
                    for vertex in (left,right):
                        for joint,weight in zip(joints[vertex],weights[vertex]):
                            if weight:
                                influences[joint] = influences.get(joint,0.)+float(weight)
                    best = sorted(influences.items(),key=lambda item:(-item[1],item[0]))[:4]
                    total = sum(w for _,w in best)
                    for k,(joint,w) in enumerate(best):
                        mj[row,k],mw[row,k] = joint,w/total
                attr["JOINTS_0"] = put(np.vstack((joints,mj)),"VEC4",5123)
                attr["WEIGHTS_0"] = put(np.vstack((weights,mw)),"VEC4")
            q["indices"] = put(expanded.ravel(),"SCALAR",5125)
    if changed:
        extras["curvedEdges"]=1
        doc["buffers"][0]["byteLength"]=len(data)
        data.extend(bytes(-len(data)%4))
        desc=json.dumps(doc,separators=(",",":")).encode()
        desc+=b" "*(-len(desc)%4)
        temp=path.with_suffix(".glb.tmp")
        temp.write_bytes(struct.pack("<4sIII4s",b"glTF",2,28+len(desc)+len(data),len(desc),b"JSON")+
                         desc+struct.pack("<I4s",len(data),b"BIN\0")+data)
        temp.replace(path)


if __name__=="__main__":
    for file in sorted(ROOT.rglob("*.glb")):
        if organic(file.stem) or file.stem=="npc-modular-rigged":
            refine(file)
