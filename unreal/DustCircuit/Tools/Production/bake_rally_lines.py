"""Generate world-space racing-line distance fields from the two imported courses.
Run with the system Python, then bake the Unreal materials in author_ground18.py.
"""
from pathlib import Path
import json
import numpy as np
import cv2

base = Path(__file__).resolve().parents[2] / 'Saved/DistrictExpansion'
courses = json.loads((base / 'layouts.json').read_text(encoding='utf8'))
size = 2048
for key in ('SmallCircuit', 'OsmicRally'):
    course = courses[key]
    mask = np.ones((size, size), np.uint8)
    pts = np.asarray(course['nodes'], np.float32)
    # Smooth the route centre with a closed cubic B spline before sampling
    # distances. Keep wear continuous across corners and the start line.
    curves = []
    for i in range(len(pts)):
        a, b, c, d = (pts[j % len(pts)] for j in range(i-1, i+3))
        for t in np.linspace(0, 1, 45, endpoint=False):
            curves.append((a*(1-t)**3+b*(4-6*t*t+3*t**3)+c*(1+3*t+3*t*t-3*t**3)+d*t**3)/6)
    line = (np.array(curves)/course['span']+.5)*size-.5
    cv2.polylines(mask, [np.rint(line).astype(np.int32)], True, 0, 1)
    dist = cv2.distanceTransform(mask,cv2.DIST_L2,cv2.DIST_MASK_PRECISE)*course['span']/size
    dist = cv2.GaussianBlur(dist, (7,7), .95)
    out = np.round(255*np.clip(dist/24,0,1)).astype(np.uint8)
    data = np.dstack([out,out,out])
    filename = base / ('T_RallyLine_' + key + '.png')
    assert cv2.imwrite(str(filename),data)
    print(filename,filename.stat().st_size)
