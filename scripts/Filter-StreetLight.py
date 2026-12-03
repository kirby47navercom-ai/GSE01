"""Bake six roughness bands from the CC0 cobblestone_street_night HDR panorama."""
import sys
from pathlib import Path

import cv2
import numpy as np
from PIL import Image


def bake(path):
    hdr=cv2.imread(str(path),cv2.IMREAD_UNCHANGED)[:,:,::-1]
    hdr=np.clip(hdr*(.20 / max(.0001,np.percentile(hdr.mean(axis=2),70))),0,12)
    y,x=np.indices((96,192))
    latitude=(y+.5)*np.pi/96
    longitude=((x+.5)/192-.5)*2*np.pi
    n=np.stack((np.sin(latitude)*np.cos(longitude),np.cos(latitude),np.sin(latitude)*np.sin(longitude)),axis=2)
    t=np.stack((-np.sin(longitude),np.zeros_like(longitude),np.cos(longitude)),axis=2)
    b=np.cross(n,t)
    bands=[]
    for rough in np.linspace(.04,1,6):
        result=np.zeros_like(n)
        weight=np.zeros_like(latitude)
        for i in range(128):
            u=(i+.5)/128
            az=int(f"{i:07b}"[::-1],2)/128*2*np.pi
            nh=np.sqrt((1-u)/(1+(rough**4-1)*u))
            h=nh*n+np.sqrt(1-nh*nh)*(t*np.cos(az)+b*np.sin(az))
            l=2*nh*h-n
            nl=max(0,2*nh*nh-1)
            if not nl:
                continue
            px=((np.arctan2(l[:,:,2],l[:,:,0])/(2*np.pi)+.5)*hdr.shape[1]).astype(int)%hdr.shape[1]
            py=np.clip(np.arccos(np.clip(l[:,:,1],-1,1))*hdr.shape[0]/np.pi,0,hdr.shape[0]-1).astype(int)
            result+=nl*hdr[py,px]
            weight+=nl
        linear=result/(weight[:,:,None]*12)
        rgb=np.where(linear<=.0031308,12.92*linear,1.055*linear**(1/2.4)-.055)
        bands.append(np.uint8(np.clip(rgb*255+.5,0,255)))
    return Image.fromarray(np.vstack(bands))


if __name__=="__main__":
    bake(Path(sys.argv[1])).save(Path(__file__).resolve().parents[1]/"SimpleGame/Assets/Models/street-reflection.png")
