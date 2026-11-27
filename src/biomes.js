import * as T from 'three';
import { Parts } from './models.js';
import { TAU, randomSource } from './simulation.js';

const dish = new T.SphereGeometry(1, 20, 10, 0, TAU, Math.PI * 0.64, Math.PI * 0.36);

function relay(p) {
  for (const [x, z] of [
    [-83, -135],
    [86, -119],
    [141, 51],
  ]) {
    p.cylinder('#626e70', [x, 6, z], [1.7, 12, 1.7]);
    p.box('#a6b8b3', [x, 12, z], [4, 3, 4]);
    p.add(dish, '#9aaeb3', [x, 17, z], [12, 5.5, 12], [0.61, 0, -0.3]);
    p.add(dish, '#dbe9e8', [x, 17.2, z], [-11.8, 5.35, 11.8], [0.61, 0, -0.3]);
    p.rod('#74868b', [x - 8, 17, z], [x + 1, 22, z + 3], 0.17);
    p.rod('#74868b', [x + 8, 17, z], [x + 1, 22, z + 3], 0.17);
    p.box('#cf6046', [x - 8, 2, z], [9, 4, 6]);
  }
}

export function atmosphere(scene, map) {
  if (!['relay', 'caldera'].includes(map.id)) return null;
  const snow = map.id === 'relay',
    rng = randomSource(map.seed + 9),
    coords = [];
  for (let i = 0; i < (snow ? 340 : 135); i++) coords.push(rng() * 70, rng() * 32, rng() * 70);
  const geo = new T.BufferGeometry();
  geo.setAttribute('position', new T.Float32BufferAttribute(coords, 3));
  const material = new T.ShaderMaterial({
    transparent: true,
    depthWrite: false,
    uniforms: {
      t: { value: 0 },
      anchor: { value: new T.Vector3() },
      drift: { value: snow ? -2.0 : 1.1 },
      shade: { value: new T.Color(snow ? '#efffff' : '#ff964f') },
    },
    vertexShader: `uniform float t;uniform float drift;uniform vec3 anchor;varying float strength;
    void main(){vec3 v=position+vec3(t*.83,t*drift,sin(t*.5+position.y)*.6);
    vec3 w=mod(v-anchor+vec3(35.,16.,35.),vec3(70.,32.,70.))-vec3(35.,16.,35.)+anchor;
    vec4 mv=modelViewMatrix*vec4(w,1.);gl_Position=projectionMatrix*mv;
    gl_PointSize=clamp(26./max(2.,-mv.z),1.,3.4);strength=.55*smoothstep(.5,6.,-mv.z)*(1.-smoothstep(16.,34.,distance(w,anchor)));}`,
    fragmentShader: `varying float strength;uniform vec3 shade;void main(){float r=length(gl_PointCoord-.5);gl_FragColor=vec4(shade,(1.-smoothstep(.2,.5,r))*strength);
    #include <colorspace_fragment>
    }`,
  });
  const flakes = new T.Points(geo, material);
  flakes.frustumCulled = false;
  scene.add(flakes);
  return material.uniforms;
}
function crane(p, x, z, angle) {
  const at = (u, y, v) => [
    x + Math.cos(angle) * u + Math.sin(angle) * v,
    y,
    z - Math.sin(angle) * u + Math.cos(angle) * v,
  ];
  const iron = '#bd6245',
    truss = '#cc7d51';
  for (const u of [-8, 8])
    for (const v of [-6, 6]) {
      p.rod(iron, at(u, 0, v), at(u * 0.8, 25, v * 0.8), 0.65);
      p.rod(truss, at(u, 5, v), at(-u * 0.8, 21, v * 0.8), 0.27);
      p.rod(truss, at(u, 5, v), at(u * 0.8, 21, -v * 0.8), 0.27);
    }
  for (const v of [-4, 4]) {
    p.rod(iron, at(-17, 25, v), at(33, 25, v), 0.55);
    p.rod(truss, at(-12, 34, v), at(28, 25, v), 0.33);
    p.rod(truss, at(-12, 34, v), at(-10, 25, v), 0.45);
    p.rod('#475859', at(20, 25, v), at(20, 13, v), 0.09);
  }
  p.box('#bfbe9f', at(-8, 27, 1), [5, 4, 5], [0, angle, 0]);
  p.box('#bb6748', at(20, 12, 0), [5, 3, 9], [0, angle, 0]);
}
function port(p, rng) {
  const colors = ['#486d70', '#b1684b', '#778776', '#a98c54', '#557985'];
  for (let i = 0; i < 32; i++) {
    const a = (i * TAU) / 32,
      r = 159 + rng() * 18,
      x = Math.sin(a) * r,
      z = Math.cos(a) * r;
    const stacks = 1 + Math.floor(rng() * 3);
    for (let j = 0; j < stacks; j++) {
      p.box(colors[(i + j) % colors.length], [x, j * 4.6 + 2.2, z], [14, 4.45, 5.5], [0, a, 0]);
      for (let k = -5; k <= 5; k += 2) {
        p.box(
          '#4b5857',
          [
            x + Math.cos(a) * k - Math.sin(a) * 2.8,
            j * 4.6 + 2.2,
            z - Math.sin(a) * k - Math.cos(a) * 2.8,
          ],
          [0.13, 4.18, 0.15],
          [0, a, 0],
        );
      }
    }
    if (i % 6 === 1) crane(p, x * 1.12, z * 1.12, a);
    if (i % 4 === 0) {
      p.rod('#626c6a', [x, 0, z], [x, 14, z], 0.27);
      p.box('#ffda8a', [x, 14, z], [4.3, 0.6, 1.2]);
    }
  }
}
function freighter(p, x, z) {
  const stations = [
    [-61, 1.8],
    [-48, 9],
    [-35, 11],
    [35, 11],
    [51, 8],
    [62, 0.8],
  ];
  const hull = [];
  for (let i = 1; i < stations.length; i++) {
    const [a, wa] = stations[i - 1],
      [b, wb] = stations[i];
    for (const side of [-1, 1]) {
      const al = [x + a, -3, z + side * wa * 0.73],
        bl = [x + b, -3, z + side * wb * 0.73],
        at = [x + a, 8, z + side * wa],
        bt = [x + b, 8, z + side * wb];
      const tri = side > 0 ? [al, bl, bt, al, bt, at] : [al, at, bt, al, bt, bl];
      hull.push(...tri.flat());
    }
    hull.push(
      x + a,
      8,
      z - wa,
      x + a,
      8,
      z + wa,
      x + b,
      8,
      z + wb,
      x + a,
      8,
      z - wa,
      x + b,
      8,
      z + wb,
      x + b,
      8,
      z - wb,
    );
  }
  const geo = new T.BufferGeometry();
  geo.setAttribute('position', new T.Float32BufferAttribute(hull, 3));
  geo.computeVertexNormals();
  p.add(geo, '#414f57');
  geo.dispose();
  const colors = ['#93604c', '#676f64', '#4e6c75', '#976c49'];
  for (let i = 0; i < 7; i++)
    for (let j = 0; j < 3; j++)
      for (let k = 0; k < (i % 3 ? 2 : 3); k++) {
        p.box(
          colors[(i + j + k) % 4],
          [x - 32 + i * 10, 9.7 + k * 3.5, z + (j - 1) * 5.1],
          [9.8, 3.45, 4.92],
        );
      }
  p.box('#c0beb0', [x + 41, 13, z], [11, 10, 16]);
  p.box('#627679', [x + 41, 18.4, z], [13, 1.35, 18]);
  p.box('#d3cfc1', [x + 41, 19.3, z], [14, 0.65, 18.5]);
  p.cylinder('#955948', [x + 35, 19, z - 4], [1.4, 5, 1.4]);
  p.rod('#777e76', [x + 42, 19, z], [x + 42, 28, z], 0.21);
}

export function buildBiome(scene, map, height) {
  const rng = randomSource(map.seed),
    p = new Parts();
  if (map.id === 'relay') relay(p);
  if (map.id === 'port') {
    port(p, rng);
    freighter(p, -44, -221);
    for (const { x, z, r } of map.rocks) {
      const y = height(x, z),
        h = r * 1.52;
      p.cylinder('#4f514c', [x, y + 0.21, z], [r * 1.02, 0.42, r * 1.02]);
      for (let k = 1; k <= 4; k++)
        p.cylinder('#8b8982', [x, y + (h * k) / 4, z], [r * 1.008, 0.047, r * 1.008]);
      // Steel ladders and a continuous tubular roof rail give the tanks scale.
      for (const side of [-0.28, 0.28])
        p.rod(
          '#b6ada0',
          [x + side, y + 0.2, z + r * 1.01],
          [x + side, y + h + 0.75, z + r * 1.01],
          0.035,
        );
      for (let k = 0.48; k < h + 0.6; k += 0.43)
        p.rod('#95978d', [x - 0.28, y + k, z + r * 1.01], [x + 0.28, y + k, z + r * 1.01], 0.03);
      for (let k = 0; k < 20; k++) {
        const a = (k * TAU) / 20,
          b = ((k + 1) * TAU) / 20;
        const ax = x + r * 0.95 * Math.sin(a),
          az = z + r * 0.95 * Math.cos(a);
        p.rod('#858b82', [ax, y + h, az], [ax, y + h + 0.7, az], 0.034);
        p.rod(
          '#a8a798',
          [ax, y + h + 0.7, az],
          [x + r * 0.95 * Math.sin(b), y + h + 0.7, z + r * 0.95 * Math.cos(b)],
          0.045,
        );
      }
    }
  }
  for (let i = 0; i < 40; i++) {
    const a = (i * TAU) / 40,
      x = Math.sin(a) * 146,
      z = Math.cos(a) * 146,
      y = height(x, z);
    p.box('#475255', [x, y + 1.3, z], [0.23, 2.7, 0.23]);
    p.box(map.accent, [x, y + 2.55, z], [0.38, 0.6, 0.38]);
  }
  const structures = p.mesh();
  structures.castShadow = structures.receiveShadow = true;
  scene.add(structures);
}

// Each surface mesh follows the same ellipse used by the physics and tactical map.
export function addSurfaces(scene, map, height, sky) {
  const vertices = [],
    uvs = [],
    indices = [];
  for (const patch of map.patches) {
    const base = vertices.length / 3,
      sides = 64,
      rings = 12;
    for (let j = 0; j <= rings; j++)
      for (let i = 0; i <= sides; i++) {
        const a = (i / sides) * TAU,
          t = j / rings,
          x = patch.x + Math.cos(a) * patch.rx * t,
          z = patch.z + Math.sin(a) * patch.rz * t;
        vertices.push(x, height(x, z) + 0.06, z);
        uvs.push(Math.cos(a) * t, Math.sin(a) * t);
        if (j && i) {
          const n = base + j * (sides + 1) + i;
          indices.push(n - sides - 2, n - 1, n, n - sides - 2, n, n - sides - 1);
        }
      }
  }
  const geo = new T.BufferGeometry();
  geo.setAttribute('position', new T.Float32BufferAttribute(vertices, 3));
  geo.setAttribute('uv', new T.Float32BufferAttribute(uvs, 2));
  geo.setIndex(indices);
  const kind = ['cinder', 'relay', 'port', 'caldera'].indexOf(map.id);
  const mat = new T.ShaderMaterial({
    side: T.DoubleSide,
    transparent: true,
    depthWrite: false,
    uniforms: {
      sky: { value: sky },
      tone: { value: new T.Color(map.patchColor) },
      kind: { value: kind },
      t: { value: 0 },
    },
    vertexShader:
      'varying vec2 v; varying vec3 w; void main(){v=uv;w=position;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
    fragmentShader: `varying vec2 v; varying vec3 w; uniform vec3 tone; uniform int kind; uniform float t;uniform sampler2D sky;
    float hash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
    float noise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);}
    float crack(vec2 p){
      vec2 cell=floor(p),f=fract(p);float one=8.,two=9.;
      for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){vec2 k=vec2(i,j);vec2 d=k+.15+.7*vec2(hash(cell+k),hash(cell+k+19.2))-f;float r=dot(d,d);
      if(r<one){two=one;one=r;}else two=min(two,r);}
      return sqrt(two)-sqrt(one);
    }
    void main(){
      float grain=noise(w.xz*1.7), broad=noise(w.xz*.24);
      float edge=(1.-smoothstep(.88,1.,length(v)+.045*(grain-.5)));
      vec3 color=tone;float alpha=.5;
      if(kind==0){
        color=mix(vec3(.26,.162,.087),vec3(.57,.38,.20),grain*.45+broad*.55);
        alpha=.19+.16*broad;
      }else if(kind==3){
        float line=1.-smoothstep(.016,.12,crack(w.xz*.61+.22*vec2(grain,broad)));
        color=mix(vec3(.055,.041,.039)*(1.+.9*grain),vec3(1.4,.19,.012)*(1.+.12*sin(t*1.25+w.x*.4)),line);
        alpha=.67+.29*line;
      }else{
        bool water=kind==2;
        vec2 q=w.xz*(water?1.2:.46);
        vec2 wave=vec2(sin(q.x*2.3+q.y*.65+t*1.2),sin(q.y*1.9-q.x*.45+t*.85))* (water?.047:.009);
        vec3 n=normalize(vec3(wave.x,1.,wave.y));
        vec3 eye=normalize(cameraPosition-w),r=reflect(-eye,n);
        vec2 st=vec2(atan(r.z,r.x)*.15915494+.5,asin(clamp(r.y,-1.,1.))*.31830989+.5);
        vec3 reflection=texture2D(sky,st).rgb;
        float fres=.10+.77*pow(1.-max(0.,dot(eye,n)),3.);
        color=mix(water?vec3(.049,.095,.091):vec3(.29,.48,.53),reflection,fres);
        if(!water)color+=vec3(.27)*(.4+.6*grain)*(1.-smoothstep(.003,.034,crack(q+.035*grain)));
        alpha=water?.60+.36*fres:.72+.18*fres;
      }
      gl_FragColor=vec4(color,alpha*edge);
      #include <tonemapping_fragment>
      #include <colorspace_fragment>
    }`,
  });
  scene.add(new T.Mesh(geo, mat));
  return mat;
}
