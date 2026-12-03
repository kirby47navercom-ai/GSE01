"""Pack the OpenGL normal, diffuse and roughness maps of the licensed sets listed in LICENSES.md.

Usage: python scripts/Pack-SurfaceDetails.py DIRECTORY
Input filenames: <set>-nor.jpg, <set>-diff.jpg, <set>-rough.jpg (1k Poly Haven maps).
The RGB channels pass through the engine's sRGB decoder. Alpha is linear roughness.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image


def pack(source, name, output):
    def read(component, mode):
        with Image.open(source / f"{name}-{component}.jpg") as image:
            return np.asarray(image.convert(mode).resize((512, 512), Image.Resampling.LANCZOS)) / 255.
    normals = read("nor", "RGB") * 2 - 1
    normals /= np.maximum(.001, np.linalg.norm(normals, axis=2, keepdims=True))
    diffuse = read("diff", "L")
    # Keep the authored paint/dye color while retaining photographed surface variation.
    diffuse = np.clip(.5 * (diffuse / max(.01, diffuse.mean()))**1.7, .06, .97)
    linear = np.dstack((normals[:, :, :2]*.5+.5, diffuse))
    encoded = np.where(linear <= .0031308, 12.92*linear, 1.055*linear**(1/2.4)-.055)
    rgba = np.dstack((encoded, np.maximum(.06, read("rough", "L"))))
    Image.fromarray(np.uint8(np.clip(rgba*255+.5, 0, 255))).save(output / f"detail-{name}.png")


if __name__ == "__main__":
    root = Path(__file__).resolve().parents[1] / "SimpleGame/Assets/Models"
    for asset in ("asphalt_04", "concrete_pavement", "brushed_concrete", "metal_plate", "oak_wood_planks",
                  "denim_fabric", "brown_leather", "bark_brown_01", "faux_fur_geometric"):
        pack(Path(sys.argv[1]), asset, root)
