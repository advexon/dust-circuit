"""Bake the four Dust Circuit vinyl designs into the stock shell UVs.

Called by author_liveries.py after Unreal exports the shell mesh and original
diffuse textures. Requires Python 3, numpy, scipy, OpenCV and Pillow.
"""
import json
import sys
from pathlib import Path

import cv2
import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components


SIZE = 2048
STYLES = ("Foundry", "Breakwater", "Alpine", "NightSignal")
SLOTS = {0: ("T_OffroadCar_Body_D.tga", ""), 2: ("Seats_D.tga", "_Side"),
         3: ("Suspension_D.tga", "_Hood")}


def select_shell(slot, vertices):
    """Select connected exterior pieces, leaving seat, engine and bolts alone."""
    xyz = vertices[:, :, :3]
    _, ids = np.unique(xyz.reshape(-1, 3).round(2), axis=0, return_inverse=True)
    ids = ids.reshape(-1, 3)
    graph = coo_matrix((np.ones(ids.size, np.uint8),
                        (ids.ravel(), np.roll(ids, 1, axis=1).ravel())),
                       shape=(int(ids.max()) + 1,) * 2)
    _, labels = connected_components(graph, directed=False)
    groups = labels[ids[:, 0]]
    selected = np.zeros(len(xyz), bool)
    for group in np.unique(groups):
        which = groups == group
        points = xyz[which].reshape(-1, 3)
        lo, hi = points.min(0), points.max(0)
        span = hi - lo
        # The stock model is centimetres, nose toward +X.
        if slot == 0:
            include = (span[0] > 330 or
                       (lo[2] > 129 and span[1] > 125) or
                       (lo[0] > 180 and span[1] > 45))
        elif slot == 2:
            # Outboard door, quarter and sail panels, plus rear deck/bulkhead.
            include = (max(lo[1], -hi[1]) > 63 and span[0] > 32 or
                       hi[0] < -45 and span[1] > 125 and
                       (lo[2] > 118 or hi[0] < -85 and span[2] > 65))
        else:
            # Upper bonnet shell, excluding the radiator and engine underneath.
            include = lo[0] > 103 and lo[2] > 92 and span[0] > 70 and span[1] > 75
        if include:
            selected[which] = True
    if not selected.any():
        raise ValueError(f"No exterior panels found for material slot {slot}")
    return selected


def surface_pixels(vertices):
    """Rasterize body-space coordinates onto UV0 once for each paintable texel."""
    uv = vertices[:, :, 3:] * SIZE - .5
    triangle_map = np.full((SIZE, SIZE), -1, np.int32)
    valid = np.abs((uv[:, 1, 0] - uv[:, 0, 0]) * (uv[:, 2, 1] - uv[:, 0, 1])
                   - (uv[:, 1, 1] - uv[:, 0, 1]) * (uv[:, 2, 0] - uv[:, 0, 0])) > .02
    for i in np.flatnonzero(valid):
        cv2.fillConvexPoly(triangle_map, np.rint(uv[i] * 16).astype(np.int32),
                           int(i), shift=4)
    row, col = np.nonzero(triangle_map >= 0)
    tri = triangle_map[row, col]
    a, b, c = uv[tri, 0], uv[tri, 1], uv[tri, 2]
    d1, d2 = b-a, c-a
    qx, qy = col-a[:, 0], row-a[:, 1]
    det = d1[:, 0]*d2[:, 1] - d1[:, 1]*d2[:, 0]
    u = np.clip((qx*d2[:, 1] - qy*d2[:, 0])/det, 0., 1.).astype(np.float32)
    v = np.clip((d1[:, 0]*qy - d1[:, 1]*qx)/det, 0., 1.-u).astype(np.float32)
    xyz = vertices[tri, :, :3]
    points = xyz[:, 0] + (xyz[:, 1]-xyz[:, 0])*u[:, None] + (xyz[:, 2]-xyz[:, 0])*v[:, None]
    return row, col, points


def artwork(style, slot, xyz):
    x, y, z = xyz.T
    # For the broad rear deck and bonnet, crossing the car is the Y axis.
    # For doors and the rear bulkhead, the graphic rises with Z.
    side = (np.abs(y) > 62) & (slot == 2)
    deck = ~side
    color = np.empty((len(x), 3), np.uint8)

    def ink(mask, rgb):
        color[mask] = rgb

    def band(value, start, end):
        return (value >= start) & (value < end)

    if style == "Foundry":
        color[:] = (230, 76, 28)
        if slot == 0:
            ink((z < 57) | (x < -87), (73, 43, 40))
            ink(band(x + .19*z, -109, -98) | band(x + .19*z, 82, 90), (255, 223, 166))
        else:
            ink(deck & (np.abs(y) < 16), (40, 44, 45))
            ink(deck & band(np.abs(y), 1.8, 13.4), (248, 224, 182))
            r = x - .64*(z-74)
            ink(side & (z < 68), (50, 46, 46))
            ink(side & band(z, 68, 69.5), (249, 214, 152))
            ink(side & band(r, -24, -3), (52, 46, 45))
            ink(side & (band(r, -22, -18) | band(r, -16, -6)), (247, 224, 188))
    elif style == "Breakwater":
        color[:] = (13, 166, 158)
        if slot == 0:
            ink(z < 73, (20, 66, 82))
            ink((x < -95) | band(x, 32, 45), (206, 241, 225))
        else:
            curve = 13*np.sin((x-40)/67) + 10
            rail = y - curve
            ink(deck & (rail < 7), (21, 70, 97))
            ink(deck & band(rail, 2, 12.8), (212, 243, 224))
            ink(deck & band(rail, 16, 18), (123, 220, 201))
            wave = 75 + 8*np.sin((x+17)/30) + .12*(x+28)
            ink(side & (z < wave + 1), (20, 75, 99))
            ink(side & band(z-wave, 0, 5), (218, 242, 228))
            ink(side & band(z-wave, 8, 9.4), (118, 219, 196))
    elif style == "Alpine":
        color[:] = (233, 231, 213)
        if slot == 0:
            ink((z < 85) | (x < -96), (44, 64, 90))
            ink(band(x, -137, -127) | band(x, 68, 74), (211, 59, 47))
        else:
            ink(deck & band(y, -28, -8), (38, 58, 88))
            ink(deck & band(y, -8, -4), (205, 51, 43))
            ink(deck & band(y, -32.5, -31), (47, 65, 91))
            # A line of peaks extends along both doors, clear of the grid plate.
            peak = np.maximum(0, 17 - .70*np.abs(x+25))
            peak = np.maximum(peak, np.maximum(0, 10 - .83*np.abs(x-7)))
            ridge = 65 + peak + .06*x
            ink(side & (z < ridge), (36, 56, 87))
            ink(side & band(z-ridge, .2, 2.1), (204, 53, 44))
    else:
        color[:] = (116, 57, 174)
        if slot == 0:
            ink((z < 68) | (x > 149), (49, 39, 66))
            ink(band(x, -143, -127) | band(x, 57, 68), (194, 231, 62))
        else:
            field = x + .67*y
            tick = np.mod(field+5, 11)
            ink(deck & band(field, 141, 170), (41, 37, 58))
            ink(deck & band(field, 141, 166) & (tick < 5.8), (200, 232, 65))
            ink(deck & band(field, -91, -82), (200, 232, 65))
            stripe = x - .75*(z-78)
            ink(side & (z < 69), (39, 37, 57))
            ink(side & band(stripe, -57, -26), (39, 37, 57))
            ink(side & band(stripe, -57, -26) & (np.mod(stripe+58, 10) < 4.8), (198, 232, 67))
            ink(side & band(stripe, 30, 33), (193, 225, 68))
    return color


def bake(work):
    data = json.loads((work/"SM_Offroad_Body.json").read_text())
    for slot, (source, suffix) in SLOTS.items():
        vertices = np.asarray([v for m, v in data if m == slot], np.float32)
        row, col, points = surface_pixels(vertices[select_shell(slot, vertices)])
        stock = np.array(Image.open(work/source).convert("RGB").resize((SIZE, SIZE), Image.Resampling.LANCZOS))
        # Original albedo retains baked rivets, welds and subtle surface variation.
        luma = stock[row, col] @ np.array([.2126, .7152, .0722], np.float32)
        relief = np.clip(.69 + .38*np.sqrt(luma/np.maximum(25, np.median(luma))), .70, 1.17)
        mask = np.zeros((SIZE, SIZE), np.uint8)
        mask[row, col] = 1
        # Pad into vacant UV gutters to avoid dark seams in mipmaps. Do not
        # expand over a neighboring unpainted island such as the seat cushion.
        occupied = np.zeros_like(mask)
        for t in vertices:
            poly = np.rint((t[:, 3:]*SIZE - .5)*16).astype(np.int32)
            cv2.fillConvexPoly(occupied, poly, 1, shift=4)
        pad = (cv2.dilate(mask, np.ones((9,9), np.uint8)) != 0) & (occupied == 0)
        _, nearest = distance_transform_edt(mask == 0, return_indices=True)
        for style in STYLES:
            out = stock.copy()
            paint = artwork(style, slot, points) * relief[:, None]
            out[row, col] = np.clip(paint, 0, 255).astype(np.uint8)
            out[pad] = out[nearest[0][pad], nearest[1][pad]]
            Image.fromarray(out).save(work/f"T_Livery_{style}{suffix}.png", compress_level=3)
        print(f"{suffix or 'Frame'}: {len(row):,} exterior texels per style", flush=True)


if __name__ == "__main__":
    bake(Path(sys.argv[1]))
