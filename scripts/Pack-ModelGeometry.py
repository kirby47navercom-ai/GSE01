"""Pack the project's plain GLB exports after offline modelling; no mesh reordering or rebaking."""
import json
from pathlib import Path
import struct

import numpy as np

ROOT = Path(__file__).resolve().parents[1] / "SimpleGame/Assets/Models"


def pack(path):
    raw = path.read_bytes()
    size = struct.unpack_from("<I", raw, 12)[0]
    doc = json.loads(raw[20:20+size])
    # Leave unfamiliar future exports in their original layout.
    if doc.get("extensionsUsed") or len(doc["buffers"]) != 1 or any("sparse" in a for a in doc["accessors"]):
        return
    data = bytearray(raw[28+size:])
    views, access = doc["bufferViews"], doc["accessors"]
    def values(index):
        a=access[index]
        dtype=np.dtype({5121:"u1",5123:"<u2",5126:"<f4"}[a["componentType"]])
        v=views[a["bufferView"]]
        return np.ndarray((a["count"],4),dtype,data,v.get("byteOffset",0)+a.get("byteOffset",0),
                          (v.get("byteStride",4*dtype.itemsize),dtype.itemsize))

    refs=[]
    for mesh in doc["meshes"]:
        for q in mesh["primitives"]:
            attr=q["attributes"]
            if "JOINTS_0" in attr:
                values(attr["JOINTS_0"])[values(attr["WEIGHTS_0"])==0]=0
            for attrs in [attr,*q.get("targets",[])]:
                refs.extend((attrs,k) for k in attrs)
            if "indices" in q:
                refs.append((q,"indices"))
    refs.extend((s,"inverseBindMatrices") for s in doc.get("skins",[]) if "inverseBindMatrices" in s)
    for anim in doc.get("animations",[]):
        for sampler in anim["samplers"]:
            refs.extend(((sampler,"input"),(sampler,"output")))
    used=sorted({obj[key] for obj,key in refs})
    remap={old:new for new,old in enumerate(used)}
    for obj,key in refs:
        obj[key]=remap[obj[key]]
    doc["accessors"]=[access[i] for i in used]
    holders=[a for a in [*doc["accessors"],*doc.get("images",[])] if "bufferView" in a]
    kept=sorted({h["bufferView"] for h in holders})
    remap={old:new for new,old in enumerate(kept)}
    packed=bytearray()
    for i in kept:
        packed.extend(bytes(-len(packed)%4))
        v=views[i]
        start=v.get("byteOffset",0)
        v["byteOffset"]=len(packed)
        packed.extend(data[start:start+v["byteLength"]])
    for holder in holders:
        holder["bufferView"]=remap[holder["bufferView"]]
    doc["bufferViews"]=[views[i] for i in kept]
    doc["buffers"][0]["byteLength"]=len(packed)
    packed.extend(bytes(-len(packed)%4))
    desc=json.dumps(doc,separators=(",",":")).encode()
    desc+=b" "*(-len(desc)%4)
    out=(struct.pack("<4sIII4s",b"glTF",2,28+len(desc)+len(packed),len(desc),b"JSON")+desc+
         struct.pack("<I4s",len(packed),b"BIN\0")+packed)
    if out!=raw:
        temp=path.with_suffix(".glb.tmp")
        temp.write_bytes(out)
        temp.replace(path)


if __name__=="__main__":
    for file in sorted(ROOT.rglob("*.glb")):
        pack(file)
