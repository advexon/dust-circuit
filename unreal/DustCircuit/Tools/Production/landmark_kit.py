"""One nonblocking hardware batch per district landmark. Coordinates are cm in
the local frame of the original asset, matching export-districts.mjs (X,Z,Y).
"""
from math import cos, sin, tau, hypot
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "DepotArt"))
from industrial_detail import Batch, INK, RUBBER, METAL, ZINC, IVORY, SAFETY, RUST

SIDES = (-1, 1)
BLUE = (.042, .15, .195)
RED = (.60, .041, .017)
SNOW = (.80, .86, .89)


def beam(m, a, b, width, color):
    """A square extruded section with closed ends, even on inclined trusses."""
    dx, dy, dz = (v-u for u, v in zip(a, b))
    run = hypot(dx, dy)
    length = hypot(run, dz)
    assert length > 0
    c, s = (dx/run, dy/run) if run else (1., 0.)
    half = width/2
    lateral = (-s*half, c*half, 0.)
    up = (-c*dz*half/length, -s*dz*half/length, run*half/length)
    ring = [tuple(o + i*x + j*y for o, x, y in zip(p, lateral, up))
            for p in (a, b) for i, j in ((-1,-1), (1,-1), (1,1), (-1,1))]
    m.quad(*ring[3::-1], color)
    m.quad(*ring[4:], color)
    for i in range(4):
        j = (i+1) % 4
        m.quad(ring[i], ring[j], ring[j+4], ring[i+4], color)


def rail(m, a, b, count, h=99):
    for i in range(count+1):
        foot = tuple(u + (v-u)*i/count for u, v in zip(a, b))
        m.box((*foot[:2], foot[2]+h/2), (6, 6, h), METAL)
    for rise, color in ((h, SAFETY), (.51*h, ZINC)):
        beam(m, (*a[:2], a[2]+rise), (*b[:2], b[2]+rise), 6, color)


def tower(m, half, height):
    for i in range(1, 5):
        w = half*(1-.55*i/4)
        h = height*i/4
        for side in SIDES:
            m.box((0, side*w, h), (2*w, 17, 17), METAL)
            m.box((side*w, 0, h), (17, 2*w, 17), METAL)
            for other in SIDES:
                m.box((side*w, other*w, h), (64, 64, 44), RUST)
    for side in SIDES:
        for other in SIDES:
            x, y = side*half, other*half
            m.box((x, y, 38), (113, 113, 11), METAL)
            for dx in SIDES:
                for dy in SIDES:
                    m.tube(x+dx*42, y+dy*42, 43, 10, 7, ZINC, 6)
    # Rungs follow the same taper as the four legs. Each fourth landing ties
    # the ladder rails back into a structural crossmember.
    for side in SIDES:
        beam(m, (-half-33, side*37, 15), (-half*.45-33, side*37, height), 8, SAFETY)
    for z in range(38, height, 36):
        m.box((-half*(1-.55*z/height)-33, 0, z), (7, 78, 7), ZINC)
    for i in range(1, 5):
        m.box((-half*(1-.55*i/4)-16, 0, height*i/4), (38, 81, 6), METAL)


def gantry(m):
    for y in (-470, 470):
        # Service walkways alongside the twin bridge rails.
        out = 1 if y > 0 else -1
        m.box((600, y, 2249), (4310, 141, 11), METAL)
        m.box((600, y, 2152), (4310, 137, 12), INK)
        rail(m, (-1540, y+out*63, 2254), (2740, y+out*63, 2254), 21)
        for x in range(-1520, 2750, 185):
            m.box((x, y, 2200), (14, 126, 94), RUST)
        for x in (-700, 700):
            s = 1 if x > 0 else -1
            m.box((x, out*600, 123), (314, 212, 24), RUST)
            m.box((x, out*600, 55), (307, 206, 25), SAFETY)
            for j in range(5):
                m.box((x-111+j*55, out*600, 56), (30, 208, 26), INK)
            for level in (360, 1880):
                m.box((s*(700-140*level/2200), out*(600-102*level/2200), level),
                      (153, 151, 59), RUST)
        m.box((2000, y, 2290), (267, 138, 74), SAFETY)
        for x in (1925, 2075):
            m.box((x, y, 1715), (9, 9, 932), RUBBER)
            m.box((x, y, 1198), (46, 86, 132), INK)
        for j in range(6):
            m.box((1850+60*j, out*502, 1200), (28, 7, 98), INK)
    for x in (-1380, -839, -172, 503, 1170, 2000, 2640):
        m.box((x, 0, 2200), (54, 941, 64), METAL)
    m.box((-500, 0, 2576), (549, 636, 32), RUST)
    for y in range(-261, 277, 90):
        m.box((-230, y, 2400), (11, 10, 237), ZINC)
    for s in SIDES:
        m.box((-500, s*302, 2433), (389, 13, 126), BLUE)
        for x in range(-695, -290, 98):
            m.box((x, s*311, 2433), (10, 10, 138), IVORY)


def headframe(m):
    tower(m, 460, 1900)
    for s in SIDES:
        rail(m, (-338, s*336, 1927), (338, s*336, 1927), 5)
        rail(m, (s*336, -338, 1927), (s*336, 338, 1927), 5)
        m.box((0, s*262, 2026), (508, 11, 102), BLUE)
        for x in range(-255, 256, 85):
            m.box((x, s*270, 2026), (11, 11, 116), IVORY)
        m.box((0, s*280, 2163), (674, 20, 16), RUST)
        # Two cable sheaves above the hoist house.
        def wheel(a, r=116):
            return (14 + r*cos(a), s*160, 2245 + r*sin(a))
        for i in range(18):
            beam(m, wheel(tau*i/18), wheel(tau*(i+1)/18), 16, METAL)
            if i % 3 == 0:
                beam(m, wheel(tau*i/18, 0), wheel(tau*i/18), 11, RUST)
        beam(m, wheel(1.44), (-990, s*54, 278), 6, RUBBER)
        beam(m, (-84, s*160, 2164), wheel(0, 0), 20, SAFETY)
    m.box((14, 0, 2245), (31, 396, 31), ZINC)
    m.tube(0, 0, 2444, 35, 20, RED)


def dish(m):
    tower(m, 360, 1200)
    c, s = cos(.58), sin(.58)
    def bowl(a, r, h):
        return (r*cos(a)*c-h*s, r*sin(a), 1380+r*cos(a)*s+h*c)
    # Concentric stiffeners follow the reverse face of the tilted reflector.
    for i in range(36):
        a, b = i*tau/36, (i+1)*tau/36
        for r, h in ((741, 201), (402, 39)):
            beam(m, bowl(a,r,h), bowl(b,r,h), 18, BLUE if r==741 else METAL)
        if i % 2 == 0:
            beam(m, bowl(a,0,-27), bowl(a,400,38), 11, METAL)
            beam(m, bowl(a,400,38), bowl(a,740,190), 11, METAL)
        if i % 6 == 0:
            beam(m, bowl(a,731,199), bowl(b,731,199), 20, SAFETY)
    m.tube(0, 0, 1225, 61, 137, BLUE, 20)
    m.tube(0, 0, 1275, 19, 151, ZINC, 20)
    for y in (-101,101):
        beam(m,(0,y,1270),(27,y,1386),47,METAL)


def stack(m):
    # Intake bays are tangent to the tapered shell. Plate rings follow the
    # original section widths instead of intersecting the narrower throat.
    for i in range(24):
        a = tau*(i+.5)/24
        c, s = cos(a), sin(a)
        m.box((630*c,630*s,102),(12,136,209),INK,a)
        for h in (29,64,99,134,169):
            m.box((640*c,640*s,h),(13,133,12),METAL,a)
        m.box((637*c,637*s,213),(33,169,20),ZINC,a)
        m.box((617*c,617*s,106),(87,25,229),METAL,a+tau/48)
        m.box((487*c,487*s,2251),(8,8,102),RUST)
        for z in (2250,2298):
            m.box((483*c,483*s,z),(8,130,7),SAFETY,a+tau/48)
    for h, r in ((287,606),(980,517),(1619,428),(2085,488)):
        m.tube(0,0,h,21,r,METAL,24,r-23)
    for h in (220,605,1050,1390):
        r=162-h*.028
        m.tube(730,200,h,24,r,METAL,16,r-21)
    m.tube(730,200,1400,18,103,INK,16)
    for y in (166,234):
        m.box((896,y,714),(7,7,1450),SAFETY)
    for z in range(37,1420,40):
        m.box((896,200,z),(8,71,6),ZINC)
    for z in (173,598,1022,1378):
        m.box((863,200,z),(74,83,7),METAL)


def hut(m):
    m.box((0,0,465),(782,28,18),SNOW)
    for s in SIDES:
        m.box((0,s*262,329),(779,16,22),SNOW)
        m.box((0,s*234,62),(730,14,26),METAL)
        m.box((0,s*247,215),(7,8,105),IVORY)
        m.box((0,s*246,211),(153,7,7),IVORY)
        m.box((0,s*248,153),(185,33,12),SNOW)
        for x in range(-340,341,34):
            if abs(x)>88:
                m.box((x,s*231,193),(5,7,272),RUST)
        for x in (-359,359):
            m.box((x,s*229,191),(13,15,289),IVORY)
        # Fill the open gable with painted boards and cap the snow edge.
        for i in range(10):
            m.box((s*357,0,344+12*i),(8,451-45*i,12),RUST)
        for edge in SIDES:
            beam(m,(s*383,edge*265,330),(s*383,0,465),13,IVORY)
        m.box((-369,s*51,150),(15,9,213),IVORY)
        m.box((-369,s*29,237),(9,44,5),ZINC)
        m.tube(337,s*251,-12,345,8,METAL)
    m.box((-373,0,198),(7,66,52),BLUE)
    m.box((-371,0,260),(20,125,15),IVORY)
    m.box((-389,0,271),(60,145,12),SNOW)
    for i in range(3):
        m.box((-381-32*i,0,38-15*i),(36,140,16),METAL)
    for z in (463,533,697):
        m.tube(200,0,z,33,10,RED)


def forklift(m):
    for s in SIDES:
        for i in range(6):
            m.box((-135,s*78,72+10*i),(48,5,5),INK)
        m.box((-15,s*75,85),(80,6,18),INK)
        m.box((-15,s*79,79),(78,4,4),IVORY)
        m.box((124,s*34,182),(9,11,335),INK)
        m.box((124,s*34,231),(11,13,83),ZINC)
        m.box((-145,s*79,135),(29,6,13),RED)
        m.box((72,s*44,233),(11,24,18),INK)
        m.box((79,s*44,233),(4,18,11),IVORY)
        for x,r in ((-103,37),(80,48)):
            m.box((x,s*92,r),(r*.6,6,r*.6),METAL)
            for j in range(6):
                a=j*tau/6
                m.box((x+r*.39*cos(a),s*93,r+r*.39*sin(a)),(5,6,5),ZINC)
    m.tube(-126,41,147,111,6,INK)
    m.tube(-126,41,169,66,9,METAL)
    m.tube(-60,2,245,9,11,INK)
    m.tube(-60,2,253,12,9,SAFETY)
    beam(m,(52,0,114),(31,0,175),7,INK)
    m.tube(31,0,174,5,20,RUBBER,12,15)
    m.box((31,0,176),(35,5,4),METAL)
    for y in (-28,0,28):
        m.box((136,y,143),(7,7,93),METAL)
    m.box((136,0,189),(9,109,8),INK)


def conveyor(m):
    for s in SIDES:
        a, b=(-800,s*147,141),(800,s*147,626)
        beam(m,a,b,57,METAL)
        rail(m,(-800,s*171,169),(800,s*171,654),13,87)
        for i in range(11):
            x=-765+145*i
            z=135+(x+800)*.303
            m.box((x,s*114,z+9),(32,18,33),RUST)
            m.box((x,s*124,z+9),(12,15,13),ZINC)
    for x in (-600,100,700):
        m.box((x,0,120+(x+800)*.303),(17,324,18),INK)
    for j in range(5):
        m.box((913,0,638+19*j),(13,206,10),METAL)


def pipeworks(m):
    for i,y in enumerate((-140,0,140)):
        z, r=188+i*33,(31+i*6.5)*1.32
        for x in (-370,-40,380):
            for j in range(8):
                a=j*tau/8
                m.box((x,y+.87*r*cos(a),z+.87*r*sin(a)),(26,6,6),ZINC)
        m.tube(110,y,z+42,11,25,INK)
        for a in (0,tau/3,2*tau/3):
            beam(m,(110,y,z+83),(110+36*cos(a),y+36*sin(a),z+83),6,RED)
    for x in (-400,0,400):
        m.box((x,0,154),(54,384,19),METAL)
        for y in (-180,180):
            m.box((x,y,61),(70,42,13),SAFETY)


def coaster(m):
    for side in SIDES:
        rail(m,(-4280,side*1092,833),(3480,side*1092,833),35,119)
        rail(m,(3480,side*1092,833),(4970,side*899,833),8,119)
        rail(m,(4970,side*899,833),(6390,side*56,833),8,119)
        for z in (953,1261):
            for x in range(-4890,-3300,173):
                m.box((x,side*711,z),(103,20,92),BLUE)
        for x in range(-4890,-3450,122):
            m.box((x,side*920,1700),(18,14,129),IVORY)
        for x in (-5560,4190):
            m.tube(x,side*665,831,150,54,INK)
            m.tube(x,side*665,972,24,71,METAL)
    for x in (-5500,4900):
        m.box((x,0,2080),(28,568,28),ZINC)
        for y in (-234,234):
            beam(m,(x,0,2291),(x,y,2080),13,METAL)
            m.tube(x,y,2094,50,22,RED)


def bake():
    output = {}
    for name, design in (("Gantry", gantry), ("Headframe", headframe),
                         ("Dish", dish), ("CoolingStack", stack), ("WeatherHut", hut),
                         ("Forklift", forklift), ("Conveyor", conveyor),
                         ("PipeWorks", pipeworks), ("Coaster", coaster)):
        batch = Batch()
        design(batch)
        output["SM_"+name] = batch.bake("Landmark_"+name)
    return output
