"""Bake continuous eroded mountain ranges outside the eight driving districts.

The inner and outer shells are independent terrain patches, each with a closed
angular seam. The vertex colours carry elevation, local shelter and distance.
The shared lighting stays in Unreal, including each district's own fog and sun.
"""
from math import cos, sin, tau, exp
from random import Random

import unreal as u
import industrial_detail as kit
from author_world_finish import Graph, art, prop, st, edit
from verge_kit import bake_mesh

ROOT = art + 'Verge/'
# Half width relative to 500 metres, vertical gain of the two layers,
# quarter turns and palette. Keep the innermost slope outside the race square.
DISTRICTS = {
    'CinderBasin':   (2.0, .88, .78, 1, 'Ochre'),
    'WhiteoutRelay': (2.0, 1.05, 1.33, 2, 'Glacial'),
    'TidebreakPort': (2.0, .43, .54, 0, 'Coastal'),
    'EmberCaldera':  (2.0, 1.18, 1.09, 3, 'Cinder'),
    'Terrain001':    (4.0, 1.28, 1.39, 2, 'Granite'),
    'Terrain002':    (4.0, 1.12, 1.23, 0, 'Granite'),
    'OsmicRally':    (.8, .97, 1.02, 3, 'Pine'),
    'SmallCircuit':  (.6, .58, .76, 1, 'Coastal')
}
# Low slopes, bare stone, onset of snow retention (above 1 disables snow).
PALETTES = {
    'Ochre': ((.157, .083, .035), (.264, .136, .072), 1.5),
    'Cinder': ((.059, .041, .029), (.119, .083, .068), 1.5),
    'Glacial': ((.114, .154, .166), (.152, .165, .184), .03),
    'Coastal': ((.056, .082, .043), (.135, .143, .138), 1.5),
    'Pine': ((.024, .057, .029), (.091, .111, .123), .50),
    'Granite': ((.077, .101, .042), (.193, .182, .164), .54)
}


def material(name):
    low, rock, frost = PALETTES[name]
    g = Graph(ROOT + 'M_Escarpment_' + name)
    # The material sees world coordinates rather than repeating angular UVs.
    vertex = g.node(u.MaterialExpressionVertexColor, -1180, -530)
    up = g.node(u.MaterialExpressionVertexNormalWS, -1180, -280)
    slope = g.node(u.MaterialExpressionVertexInterpolator, -810, -280)
    assert edit.connect_material_expressions(up, '', slope, '')
    grain = art + 'T_MountainGrain'
    broken = g.tex(grain, st.SAMPLERTYPE_LINEAR_COLOR, 0,
                   g.uv('float2(P.x+.29*P.y-.88*P.z,P.y-.29*P.x+.54*P.z)/4150.', 0))
    broad = g.tex(grain, st.SAMPLERTYPE_LINEAR_COLOR, 270,
                  g.uv('float2(.8*P.x+.6*P.y,.8*P.y-.6*P.x+.95*P.z)/18400.', 270))
    outcrop = g.tex(art + 'T_caldera_color', st.SAMPLERTYPE_COLOR, 560,
                    g.uv('float2(P.y-.4*P.x+.61*P.z,P.x+.4*P.y+P.z)/2060.', 560))
    code = """
float3 n=normalize(Up);
float inclination=1.-abs(n.z);
float shelves=.63*(B.g-.5)+.24*(Q.r-.5);
float cliff=smoothstep(.11,.48,inclination+shelves*.54);
float elevation=V.r+shelves*.31+.09*(B.r-.5);
float veins=clamp(dot(Face,float3(.22,.63,.15))*5.25,.39,1.93);
float grain=clamp(1.+.91*(B.r-.5)+.80*(Q.g-.5)+.56*(Q.r-.5),.44,1.47);
float3 stone=float3(ROCK)*lerp(1.,veins,.53)*lerp(.77,1.21,B.g);
float3 foothill=float3(LOW)*lerp(.74,1.36,B.r);
float3 land=lerp(foothill,stone,max(cliff*smoothstep(-.09,.27,elevation),smoothstep(.22,.48,elevation)));
float accumulation=elevation-.56*inclination-.11*n.y+.14*(.5-V.g);
float snow=smoothstep(LINE,LINE+.075,accumulation)*(1.-smoothstep(.45,.71,inclination));
float3 cap=float3(.63,.695,.755)*lerp(.83,1.12,Q.r);
float3 colour=lerp(land*grain,cap,snow)*lerp(.44,1.17,V.g);
// The outer range receives softer skylight. Cooler shadows in the
// valley leave the front ridge readable even against a backlit peak.
return colour*lerp(float3(.85,.93,1.),float3(.38,.51,.68),V.b);
"""
    code = code.replace('ROCK', ','.join(map(str, rock))).replace(
        'LOW', ','.join(map(str, low))).replace('LINE', str(frost))
    ins = [('Up', slope, ''), ('V', vertex, ''), ('Q', broken, 'RGB'),
           ('B', broad, 'RGB'), ('Face', outcrop, 'RGB')]
    g.put(g.custom(code, ins, 3, -275, -300), prop.MP_BASE_COLOR)
    g.put(g.custom('return .88+.10*G;', [('G', broken, 'G')], 1, -225, 30),
          prop.MP_ROUGHNESS)
    g.put(g.custom('return float3(.061,.099,.155)*(.21+.91*V.b)*(1.-.34*V.r);',
                   [('V', vertex, '')], 3, -225, 277), prop.MP_EMISSIVE_COLOR)
    g.finish()
    return g.mat


def clamp(x):
    return min(1., max(0., x))


def smooth(x):
    t = clamp(x)
    return t*t*(3.-2.*t)


def terrain(distant):
    """Sample ridged noise along curving drainage lines on a joined radial grid."""
    rng = Random(40991 if distant else 160951)
    columns, rows = (1152, 33) if distant else (960, 39)
    # Independent cyclic waves at each octave. Warping the common angular
    # coordinate keeps fine erosion aligned to the descending ridges.
    octaves = []
    for n in (4, 9, 20, 41, 85, 168, 315):
        field = [rng.uniform(-1., 1.) for _ in range(n)]
        octaves.append(field + field[:1])

    def signal(k, s):
        values = octaves[k]
        x = (s % 1.)*(len(values)-1)
        j = int(x)
        t = x-j
        return values[j]+(values[j+1]-values[j])*t*t*(3.-2.*t)

    grid = []
    for j in range(rows+1):
        row = []
        t = j/rows
        for i in range(columns):
            f = i/columns
            a = f*tau
            x, y = cos(a), sin(a)
            # Round the corners of the inner skirt. Relax to a circular
            # contour towards the far crests so the map bounds disappear.
            corner = (x**10+y**10)**(-.1)-1.
            r = (1.31+2.44*t) if distant else (.89+1.25*t)
            r *= 1.+corner*(.18 if distant else 1.-smooth(t))
            w = f+.005*sin(11*a+8*t)+.0018*sin(31*a-15*t)
            w += .00059*sin(83*a+24*t)
            head = signal(0, w)*.56+signal(1, w)*.44
            axis = .52+.10*signal(1, w+.23)+.049*sin(8*a+.43)
            d = t-axis
            # Wide aprons below narrow peaks and several displaced ribs.
            form = exp(-abs(d*(5.3 if distant else 4.45))**1.36)
            shoulder = exp(-((d+.152+.047*sin(13*a))*6.3)**2)
            mass = .18+.58*form+.28*shoulder
            grain = .0
            for k, amp in enumerate((.122, .084, .052, .032, .016), 2):
                q = signal(k, w+.014*d*sin(a*(k+1)+k))
                grain += amp*(.56-abs(q)) + amp*.69*q
            fold = .062*sin(14*a+2*t)+.037*sin(23*a-4*t)
            flow = .068*abs(sin(31*w*tau+.74*sin(44*a)+t*2.))
            spur = signal(2,w+.029)*.18+.105*signal(3,w+.023)
            shape = mass*max(.18,.93+.66*head+fold+1.55*grain-flow+spur)
            scale = .71 if distant else .232
            gate = smooth((t-.045)/.31)*smooth((1.-t)/.225)
            z = -.13+gate*(.13+scale*shape)
            # The protected driving area extends to the corners of the
            # square. Bury any foothill samples beneath that perimeter.
            if not distant:
                edge = r*max(abs(x), abs(y))
                z = -.13+(z+.13)*smooth((edge-1.005)/.18)
            row.append((r*x, r*y, z))
        grid.append(row)

    batch = kit.Batch()
    for j, row in enumerate(grid):
        for i, (x, y, z) in enumerate(row):
            # Approximate ambient shelter in gullies over two distances.
            curvature = 0.
            for width, weight in ((3, 7.), (13, 3.)):
                side = (row[i-width][2]+row[(i+width)%columns][2])*.5
                curvature += (z-side)*weight
            shelter = clamp(.69+curvature*(1. if distant else 2.))
            batch.points.append((x*50000, y*50000, z*50000))
            batch.colors.append((clamp(z), shelter, float(distant), 1.))
            batch.uv.append((x, y))
            if not j:
                continue
            a = (j-1)*columns+i
            b = (j-1)*columns+(i+1)%columns
            # Alternate diagonals to remove a consistent triangulation bias.
            if (i+j) % 2:
                batch.triangles.extend(((a, b, a+columns), (b, b+columns, a+columns)))
            else:
                batch.triangles.extend(((a, b+columns, a+columns), (a, b, b+columns)))
    return batch


def bake():
    mats = {key: material(key) for key in PALETTES}
    shells = [bake_mesh(terrain(bool(n)), name, mats['Pine'])
              for n, name in enumerate(('TalusBelt', 'Watershed'))]
    return shells, mats


def place(key, actors, data):
    shells, mats = data
    span, low, high, quarter, palette = DISTRICTS[key]
    for a in actors:
        if not isinstance(a, u.StaticMeshActor):
            continue
        c = a.static_mesh_component
        if c.static_mesh and c.static_mesh.get_name() == 'SM_Upland':
            c.modify()
            c.set_visibility(False)
            c.set_hidden_in_game(True)
    counts = {}
    for n, mesh in enumerate(shells):
        yaw = 90*quarter+(71 if n else 0)
        a = kit.ACTORS.spawn_actor_from_class(u.StaticMeshActor, u.Vector(), u.Rotator(yaw=yaw))
        a.tags = ['CircuitLand18']
        a.set_actor_label('Terrain | '+('Watershed' if n else 'Foothills'))
        c = a.static_mesh_component
        c.set_static_mesh(mesh)
        c.set_material(0, mats[palette])
        c.set_collision_profile_name('NoCollision')
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        c.set_cast_shadow(False)
        a.set_actor_scale3d(u.Vector(span, span, span*(high if n else low)))
        counts[mesh.get_name()] = 1
    return counts
