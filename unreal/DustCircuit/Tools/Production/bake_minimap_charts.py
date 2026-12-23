"""Draw the navigation chart of each district for the minimap, full map, briefing and replay.

Flat land tones, gentle relief, contours, woods, rock, water, yards and building outlines, all from
the shipping maps. Each district also gets a simplified Overview for the full map, briefing and
replay, where single trees and rocks would only read as noise. Run survey_districts.py first, then import_minimap_charts.py.
"""
import json
import re
import sys
from pathlib import Path

import cv2
import numpy as np
from PIL import Image
from scipy.interpolate import griddata
from scipy.ndimage import gaussian_filter, label as regions, map_coordinates

project = Path(__file__).resolve().parents[2]
stage = project/"Saved/Authoring"
out = stage/"charts"

# size, half road width (m), land from low to high, woods, rock, road, contour spacing (m)
STYLE = {
    "CinderBasin": ("cinder", 2048, 7., ((88, 62, 48), (122, 87, 64), (158, 116, 84)), (98, 96, 56), (64, 42, 33), (196, 176, 144), 6),
    "WhiteoutRelay": ("relay", 2048, 7., ((78, 97, 113), (108, 127, 142), (148, 165, 176)), (56, 82, 88), (62, 74, 86), (208, 217, 222), 6),
    "TidebreakPort": ("port", 2048, 7., ((60, 78, 82), (73, 92, 94), (88, 107, 106)), (46, 80, 64), (40, 52, 56), (178, 186, 180), 1.5),
    "EmberCaldera": ("caldera", 2048, 7., ((62, 53, 57), (86, 73, 76), (114, 97, 95)), (58, 64, 48), (38, 31, 35), (178, 165, 158), 6),
    "Terrain001": ("Terrain001", 4096, 5., ((66, 72, 54), (99, 97, 71), (148, 137, 108)), (52, 71, 48), (66, 64, 54), (202, 190, 158), 15),
    "Terrain002": ("Terrain002", 4096, 5., ((50, 69, 60), (83, 101, 83), (138, 147, 130)), (39, 64, 52), (60, 68, 66), (196, 196, 176), 12),
    "OsmicRally": ("OsmicRally", 2048, 5.5, ((66, 76, 50), (88, 95, 62), (117, 119, 82)), (51, 70, 44), (68, 68, 54), (196, 182, 148), 3),
    "SmallCircuit": ("SmallCircuit", 2048, 12.5, ((53, 74, 58), (69, 91, 69), (92, 112, 85)), (43, 67, 51), (60, 68, 62), (150, 156, 156), 3),
}
TREE = re.compile("Pine|Fir|Spruce|Aspen|Acacia|quiver_tree")
ROCK = re.compile("Sandstone|Granite|Basalt|Boulder|boulder|cliff_side|Shoulder_")
YARD = re.compile("ServiceYard|_Apron")
BUILDING = re.compile("^SM_(Container|Tank|Workshop|Headframe|Conveyor|CoolingStack|PipeWorks|Gantry|Dish|WeatherHut|Coaster|RaceStand|Field_Genset)$")


def smooth(a, b, x):
    x = np.clip((x-a)/(b-a), 0, 1)
    return x*x*(3-2*x)


def tidy(layer, least):
    """Drop patches and holes too small to read on an overview."""
    for flip in (False, True):
        solid = (layer < .5) if flip else (layer >= .5)
        ids, _ = regions(solid)
        area = np.bincount(ids.ravel())
        layer = np.where((area[ids] < least) & solid, 1. if flip else 0., layer)
    return smooth(.3, .7, gaussian_filter(layer.astype(np.float32), 1.5))


def bake(key, overview=False):
    name, n, lane, land, woods, rock, road, interval = STYLE[key]
    if overview:
        n = 1024
        land = [tuple(min(255, c*1.22+6) for c in tone) for tone in land]
    data = json.loads((out/(key+".json")).read_text())
    span = data["width"]/100
    ppm = n/span
    col, row = np.meshgrid((np.arange(n)+.5)/ppm-span/2, span/2-(np.arange(n)+.5)/ppm)  # east (Y), north (X)
    image = np.zeros((n, n, 3), np.float32)

    def paint(color, alpha):
        image[:] += (np.asarray(color, np.float32)-image)*np.clip(alpha, 0, 1)[..., None]

    def pixel(points):
        points = np.asarray(points, np.float64)
        return np.stack([(points[:, 1]+span/2)*ppm-.5, (span/2-points[:, 0])*ppm-.5], -1)

    shapes = [(data["meshes"][s[0]], s) for s in data["shapes"]]

    def outline(s, grow=0., round_=False):
        """Corners in metres of the object's box, seen from above."""
        yaw = np.radians(s[4])
        lo, hi = sorted((s[7], s[10])), sorted((s[8], s[11]))
        x0, x1, y0, y1 = lo[0]/100-grow, lo[1]/100+grow, hi[0]/100-grow, hi[1]/100+grow
        if round_:
            a = np.linspace(0, 2*np.pi, 16, endpoint=False)
            local = np.stack([(x0+x1)/2+np.cos(a)*(x1-x0)/2, (y0+y1)/2+np.sin(a)*(y1-y0)/2], -1)
        else:
            local = np.array([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
        c, q = np.cos(yaw), np.sin(yaw)
        return local@np.array([[c, q], [-q, c]])+np.array([s[1], s[2]])/100

    def mask(pattern, grow=0., round_=lambda label: False, least=0.):
        layer = np.zeros((n, n), np.uint8)
        for label, s in shapes:
            if not pattern.search(label): continue
            if max(abs(s[10]-s[7]), abs(s[11]-s[8])) < least*100: continue
            polygon = pixel(outline(s, grow, round_(label)))
            cv2.fillPoly(layer, [np.rint(polygon*16).astype(np.int32)], 255, cv2.LINE_AA, 4)
        return layer.astype(np.float32)/255

    # Heights: the terrain painter's survey, the source height map, or the feet of the ground cover.
    if (stage/f"districts/{name}.json").exists():
        surface = np.asarray(json.loads((stage/f"districts/{name}.json").read_text())["surface"], np.float32).reshape(241, 241)/100
        height = map_coordinates(surface, [(col+1200)/10, (row+1200)/10], order=3)
    elif (project.parents[1]/f"assets/maps/{key}/{key}_Height_2017.png").exists():
        raw = np.asarray(Image.open(project.parents[1]/f"assets/maps/{key}/{key}_Height_2017.png"), np.float64)
        height = map_coordinates(raw, [(col+2500)/5000*2016, (row+2500)/5000*2016], order=1)
        height *= (437 if key == "Terrain001" else 340)/(raw.max()-raw.min())
    else:
        feet = np.array([(s[1], s[2], s[3]) for label, s in shapes if "Meadow" in label or "Grass" in label])/100
        grid = np.linspace(-span/2, span/2, 240)
        e, q = np.meshgrid(grid, grid[::-1])
        height = griddata(feet[:, 1::-1], feet[:, 2], (e, q), "linear")
        near = griddata(feet[:, 1::-1], feet[:, 2], (e, q), "nearest")
        height = cv2.resize(gaussian_filter(np.where(np.isfinite(height), height, near), 4).astype(np.float32), (n, n), interpolation=cv2.INTER_CUBIC)
    height = gaussian_filter(height.astype(np.float32), 9*n/1024 if overview else max(1.2, 4*ppm*span/2000))

    # Land: smooth colour by height, soft light from the north-west.
    lo, hi = np.percentile(height, (2, 98))
    level = np.clip((height-lo)/max(hi-lo, .1), 0, 1)
    if overview:
        # Layered tints: seven flat steps, each with a crisp edge and a thin highlight.
        steps = level*6.999
        edge = np.maximum(np.hypot(*np.gradient(steps)), 1e-5)
        inside = steps-np.floor(steps)
        level = np.clip((np.floor(steps)-1+np.clip(inside/edge/1.4, 0, 1)*1.)/5.5, 0, 1)
        rim = np.clip(1.6-np.abs(inside/edge-1), 0, 1)*(steps > 1)
    tones = np.asarray(land, np.float32)
    image[:] = np.stack([np.interp(level, (0, .5, 1), c) for c in tones.T], -1)
    down, right = np.gradient(height)
    slope = right+down
    light = np.tanh(slope/np.percentile(np.abs(slope), 88)*.8)
    image[:] *= (1+(.09 if overview else .19)*light)[..., None]
    if overview: paint(tones[2]*1.15+16, .22*rim)

    # Contours, one pixel wide at any slope. Every fourth is stronger.
    steep = np.maximum(np.hypot(down, right), 1e-6)
    for step, strength in () if overview else ((interval, .17), (interval*4, .24)):
        gap = np.abs(np.mod(height/step+.5, 1)-.5)*step/steep
        paint(tones[2]*1.18+18, strength*np.clip(1.25-gap, 0, 1)*smooth(.0015, .006, steep))

    # Frozen lakes and lava seams are drawn by the ground materials, so repeat their masks exactly.
    roads = json.loads((out/"roads.json").read_text())[key]
    lines = np.full((n, n), 255, np.uint8)
    for a, b in roads["edges"]:
        p = np.rint(pixel([roads["nodes"][a], roads["nodes"][b]])*16).astype(np.int32)
        cv2.line(lines, p[0].tolist(), p[1].tolist(), 0, 1, cv2.LINE_8, 4)
    distance = cv2.distanceTransform(lines, cv2.DIST_L2, cv2.DIST_MASK_PRECISE)/ppm
    if key in ("WhiteoutRelay", "EmberCaldera"):
        tile = np.asarray(Image.open(project/"Saved/T_Fissures.png"), np.float32)/255
        x, y = row*100, col*100

        def sample(channel, u, v):
            return map_coordinates(tile[..., channel], [v*1024-.5, u*1024-.5], order=1, mode="grid-wrap")
        if key == "WhiteoutRelay":
            zone = sample(2, x/86000+.41, y/86000+.41)
            swirl = sample(2, (.93*x+.37*y)/15500, (.93*y-.37*x)/15500)
            seam = sample(0, (.93*x+.37*y)/15500, (.93*y-.37*x)/15500)
            flat = 1-smooth(.075, .13, steep*ppm)
            ice = gaussian_filter(smooth(.49, .60, zone+.10*(swirl-.5))*smooth(12, 18, distance)*flat, 1.6)
            ice = smooth(.35, .65, ice)
            if overview: ice = tidy(smooth(.45, .55, gaussian_filter(ice, 5)), 900)
            paint((48, 110, 142), ice*.92)
            if not overview: paint((150, 198, 216), ice*smooth(.93, .99, seam)*.42)
            rim = np.clip(np.hypot(*np.gradient(ice))*3, 0, 1)
            paint((196, 224, 234), rim*.55)
        else:
            zone = sample(2, x/98000+.13, y/98000+.13)
            seam = sample(0, (.93*x+.37*y)/21500, (.93*y-.37*x)/21500)
            hot = smooth(.42, .60, zone)*smooth(9, 15, distance)
            if overview:
                zone = tidy(smooth(.45, .55, gaussian_filter(hot, 6)), 900)
                paint((158, 54, 30), .42*zone)
                hot = hot*.45
            paint((150, 46, 26), .50*hot*smooth(.70, .97, seam))
            paint((255, 128, 52), .92*hot*smooth(.945, .985, seam))

    # Woods read as soft-edged canopy rather than thousands of dots.
    if overview:
        grove = gaussian_filter(mask(TREE, 3., lambda label: True), 13*n/1024)
        cover = tidy(smooth(.19, .23, grove), 1100)
        paint(woods, (.24 if key == "WhiteoutRelay" else .46)*cover)
        pads = gaussian_filter(mask(YARD, 0, lambda label: "_Apron" in label), .8)
        paint(np.asarray(road)*.62+tones[1]*.10, .75*pads)
        Image.fromarray(np.uint8(np.clip(image, 0, 255)+.5)).save(out/f"Overview_{name}.png")
        return key
    canopy = gaussian_filter(mask(TREE, .8, lambda label: True), 1.1*max(1, ppm))
    cover = smooth(.10, .34, canopy)
    paint(woods, .80*cover)
    paint(np.asarray(woods)*.72, .40*smooth(.35, .8, canopy))

    solid = gaussian_filter(mask(ROCK, 0, lambda label: True, 3.4), .6)
    shade = np.roll(solid, (2, 2), (0, 1))
    paint((10, 12, 14), .28*shade*(1-solid))
    paint(rock, .92*solid)
    paint(tones[2]*1.12, .50*np.clip(solid-np.roll(solid, (1, 1), (0, 1)), 0, 1))

    pads = smooth(.35, .65, gaussian_filter(mask(YARD, -1.5, lambda label: "_Apron" in label), 1.6*max(1, ppm)))
    paint(np.asarray(road)*.62+tones[1]*.10, .60*pads)

    # Roads: crisp dark casing, pale surface. The dial redraws these as vectors at any resolution.
    feather = .75/ppm
    paint((18, 21, 24), .82*np.clip((lane+2.2-distance)/feather/2+.5, 0, 1))
    paint(road, np.clip((lane-distance)/feather/2+.5, 0, 1))

    block = mask(BUILDING, .4, lambda label: label in ("SM_Tank", "SM_CoolingStack", "SM_Dish"))
    casing = cv2.dilate(block, np.ones((3, 3), np.uint8))
    paint((12, 15, 18), .45*np.roll(casing, (2, 2), (0, 1)))
    paint((24, 28, 32), .95*casing)
    paint(np.asarray(road)*.60+np.array((92, 96, 100))*.40, block)

    chart = Image.fromarray(np.uint8(np.clip(image, 0, 255)+.5))
    chart.save(out/f"Atlas_{name}.png")
    return key


def read_roads():
    """Read the same road graph the route planner uses."""
    text = "".join((project/"Source/DustCircuit"/f).read_text(encoding="utf-8-sig") for f in ("DistrictRoads.inl", "DownloadedRoads.inl"))
    lists = [[(int(a), int(b)) for a, b in re.findall(r"\{(-?\d+), (-?\d+)\}", block)]
             for block in re.findall(r"\{(\{-?\d+, -?\d+\}(?:, \{-?\d+, -?\d+\})*)\}", text)]
    assert len(lists) == 16, len(lists)
    return {key: {"nodes": [(x/100, y/100) for x, y in lists[2*i]], "edges": lists[2*i+1]} for i, key in enumerate(STYLE)}


if __name__ == "__main__":
    (out/"roads.json").write_text(json.dumps(read_roads()))
    for key in [k for k in sys.argv[1:] if k in STYLE] or STYLE:
        if "--overview-only" not in sys.argv: bake(key)
        print("CHART", bake(key, overview=True), flush=True)
