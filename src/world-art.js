import cinderTracks from '../assets/field/cinder-tracks.webp';
import relayTracks from '../assets/field/relay-tracks.webp';
import portTracks from '../assets/field/port-tracks.webp';
import calderaTracks from '../assets/field/caldera-tracks.webp';
const trackMaps={cinder:cinderTracks,relay:relayTracks,port:portTracks,caldera:calderaTracks};
import {routeDistance} from './districts.js';
import * as T from 'three';
import { HDRLoader } from 'three/addons/loaders/HDRLoader.js';
import { roadHeight } from './topography.js';
import { randomSource, TAU } from './simulation.js';
import cinderColor from '../assets/rally/cinder-color.webp';
import cinderNormal from '../assets/rally/cinder-normal.webp';
import cinderRough from '../assets/rally/cinder-rough.webp';
import cinderSky from '../assets/rally/cinder-sky.webp';
import cinderLight from '../assets/rally/cinder-light.hdr';
import relayColor from '../assets/rally/relay-color.webp';
import relayNormal from '../assets/rally/relay-normal.webp';
import relayRough from '../assets/rally/relay-rough.webp';
import relaySky from '../assets/rally/relay-sky.webp';
import relayLight from '../assets/rally/relay-light.hdr';
import portColor from '../assets/rally/port-color.webp';
import portNormal from '../assets/rally/port-normal.webp';
import portRough from '../assets/rally/port-rough.webp';
import portSky from '../assets/rally/port-sky.webp';
import portLight from '../assets/rally/port-light.hdr';
import calderaColor from '../assets/rally/caldera-color.webp';
import calderaNormal from '../assets/rally/caldera-normal.webp';
import calderaRough from '../assets/rally/caldera-rough.webp';
import calderaSky from '../assets/rally/caldera-sky.webp';
import calderaLight from '../assets/rally/caldera-light.hdr';
import rockA from '../assets/rally/namaqualand_boulder_02.mesh';
import rockAColor from '../assets/rally/namaqualand_boulder_02-color.webp';
import rockANormal from '../assets/rally/namaqualand_boulder_02-normal.webp';
import rockB from '../assets/rally/boulder_01.mesh';
import rockBColor from '../assets/rally/boulder_01-color.webp';
import rockBNormal from '../assets/rally/boulder_01-normal.webp';

import riverbed from '../assets/rally/riverbed.webp';
import canyonRelief from '../assets/rally/cinder-relief.dem';
import alpineRelief from '../assets/rally/relay-relief.dem';
import volcanicRelief from '../assets/rally/caldera-relief.dem';
import escarpment from '../assets/rally/ridge.webp';
import steelColor from '../assets/rally/steel-color.webp';
import steelNormal from '../assets/rally/steel-normal.webp';
import steelRough from '../assets/rally/steel-rough.webp';

const venues = {
  cinder: {
    color: cinderColor,
    normal: cinderNormal,
    rough: cinderRough,
    sky: cinderSky,
    light: cinderLight,
    sun: [0.538, 0.724, 0.431],
    tile: 4.4,
  },
  relay: {
    color: relayColor,
    normal: relayNormal,
    rough: relayRough,
    sky: relaySky,
    light: relayLight,
    sun: [0.715, 0.471, 0.517],
    tile: 3.6,
  },
  port: {
    color: portColor,
    normal: portNormal,
    rough: portRough,
    sky: portSky,
    light: portLight,
    sun: [0.554, 0.741, 0.38],
    tile: 6,
  },
  caldera: {
    color: calderaColor,
    normal: calderaNormal,
    rough: calderaRough,
    sky: calderaSky,
    light: calderaLight,
    sun: [0.611, 0.18, 0.784],
    tile: 4.5,
  },
};
const tiles = new Map();

function texture(url, color, repeating = false, flipY = true) {
  const key = url;
  if (tiles.has(key)) return tiles.get(key);
  let resolve, reject;
  const ready = new Promise((ok, fail) => {
    resolve = ok;
    reject = fail;
  });
  const tex = new T.TextureLoader().load(url, resolve, undefined, reject);
  tex.colorSpace = color ? T.SRGBColorSpace : T.NoColorSpace;
  tex.flipY = flipY;
  if (repeating) tex.wrapS = tex.wrapT = T.RepeatWrapping;
  tex.anisotropy = 8;
  const result = { tex, ready };
  tiles.set(key, result);
  return result;
}

function probe(bytes) {
  const { data, width, height, type } = new HDRLoader().parse(bytes.buffer);
  const result = new T.DataTexture(data, width, height, T.RGBAFormat, type);
  result.flipY = true;
  result.mapping = T.EquirectangularReflectionMapping;
  result.colorSpace = T.LinearSRGBColorSpace;
  result.minFilter = result.magFilter = T.LinearFilter;
  result.needsUpdate = true;
  return result;
}

function makeRoad(map, cfg, maps, bed, tracks) {
  const material = new T.MeshStandardMaterial({
    map: maps[0].tex,
    normalMap: maps[1].tex,
    roughnessMap: maps[2].tex,
    roughness: 0.96,
    vertexColors: true,
    normalScale: new T.Vector2(0.82, 0.82),
    color: map.id === 'cinder' ? 0xf2d0ac : map.id === 'caldera' ? 0xd2c4b9 : 0xffffff,
  });
  const geometry = new T.PlaneGeometry(2400, 2400, 240, 240).rotateX(-Math.PI / 2);
  const vertices = geometry.attributes.position,
    uv = geometry.attributes.uv;
  const colors = [],
    verge = [];
  for (let i = 0; i < vertices.count; i++) {
    const x=vertices.getX(i), z=vertices.getZ(i);
    vertices.setXYZ(i, x, roadHeight(map, x, z), z);
    uv.setXY(i, x / cfg.tile, -z / cfg.tile);
    const broad =
      0.87 + 0.09 * Math.sin(x * 0.054 + Math.sin(z * 0.044)) + 0.055 * Math.cos(z * 0.19 + x * 0.043);
    const lane = Math.max(0,Math.min(1,(15-routeDistance(map.district.routes,x,z))/8)),
      tone = map.id === 'relay' ? 1 - .34 * lane : 0.89 + 0.11 * lane;
    colors.push(broad * tone, broad * tone * 0.99, broad * tone * 0.98);
    verge.push(lane);
  }
  geometry.setAttribute('color', new T.Float32BufferAttribute(colors, 3));
  geometry.setAttribute('verge', new T.Float32BufferAttribute(verge, 1));
  const tint={cinder:'vec3(.64,.43,.26)',relay:'vec3(.44,.54,.60)',port:'vec3(.24,.25,.25)',caldera:'vec3(.32,.27,.25)'}[map.id];
  material.onBeforeCompile=(sh)=>{
    sh.uniforms.bedMap={value:bed};sh.uniforms.wearMap={value:tracks};
    sh.vertexShader='varying vec2 fieldCoord;\n'+sh.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nfieldCoord=position.xz;');
    sh.fragmentShader='varying vec2 fieldCoord;uniform sampler2D bedMap;uniform sampler2D wearMap;\n'+
      sh.fragmentShader.replace('#include <map_fragment>',`#include <map_fragment>
        vec3 wear=texture2D(wearMap,fieldCoord/2400.0+.5).rgb;
        vec3 gravel=texture2D(bedMap,fieldCoord*.16949).rgb;
        vec3 worn=${tint}*(.19+1.40*dot(gravel,vec3(.23,.6,.17)));
        diffuseColor.rgb=mix(diffuseColor.rgb,worn,min(1.,wear.r*1.08))*(1.-.42*wear.g);
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.66,.48,.18),wear.b*.87);`);
  };
  material.customProgramCacheKey=()=>map.id+'-tracks';
  geometry.computeVertexNormals();
  const mesh = new T.Mesh(geometry, material);
  mesh.receiveShadow = true;
  return mesh;
}

// The two baked scan meshes contain interleaved positions, normals and UVs followed
// by 16-bit triangle indices. Normalize the footprint to fit the collision layout.
function scannedGeometry(bytes) {
  const counts = new Uint32Array(bytes.buffer, bytes.byteOffset, 2);
  const verts = new Float32Array(bytes.buffer, bytes.byteOffset + 8, counts[0] * 8);
  const indices = new Uint16Array(bytes.buffer, bytes.byteOffset + 8 + verts.byteLength, counts[1]);
  const data = new T.InterleavedBuffer(verts, 8),
    geo = new T.BufferGeometry();
  geo.setAttribute('position', new T.InterleavedBufferAttribute(data, 3, 0));
  geo.setAttribute('normal', new T.InterleavedBufferAttribute(data, 3, 3));
  geo.setAttribute('uv', new T.InterleavedBufferAttribute(data, 2, 6));
  geo.setIndex(new T.BufferAttribute(indices, 1));
  geo.computeBoundingBox();
  return geo;
}
const scans = [
  { geometry: scannedGeometry(rockA), color: rockAColor, normal: rockANormal },
  { geometry: scannedGeometry(rockB), color: rockBColor, normal: rockBNormal },
];
function formations(world, map, wait) {
  const rng = randomSource(map.seed + 84),
    items = [[], []];
  function place(x, z, r, h, angle, shape) {
    items[shape].push({ x, z, r, h, angle });
  }
  for (const [i, o] of map.formations.entries()) {
    const h = o.r * (map.id === 'caldera' ? 1.65 : map.id === 'relay' ? 1.0 : 1.2);
    place(o.x, o.z, o.r, h, rng() * TAU, i % 2);
  }
  const distant = map.id === 'cinder' ? 42 : map.id === 'caldera' ? 70 : 23;
  for (let i = 0; i < distant; i++) {
    const a = (i / distant) * TAU,
      r = 1045 + rng() * 110,
      w = 8 + rng() * 23;
    place(
      Math.sin(a) * r,
      Math.cos(a) * r,
      w,
      w * (map.id === 'caldera' ? 1.2 : 0.55),
      rng() * TAU,
      i % 2,
    );
  }
  for (let i = 0; i < 390; i++) {
    const a = rng() * TAU,
      rad = Math.sqrt(rng()) * 995,
      w = 0.045 + rng() * 0.16;
    place(Math.sin(a) * rad, Math.cos(a) * rad, w, w * 0.65, rng() * TAU, i % 2);
  }
  const dummy = new T.Object3D(),
    center = new T.Vector3(),
    size = new T.Vector3();
  scans.forEach((scan, i) => {
    const color = texture(scan.color, true, false, false),
      normal = texture(scan.normal, false, false, false);
    wait.push(color.ready, normal.ready);
    const tint = map.id === 'caldera' ? 0x786663 : map.id === 'cinder' ? 0xedc19d : 0xd2d9da;
    const mat = new T.MeshStandardMaterial({
      map: color.tex,
      normalMap: normal.tex,
      color: tint,
      roughness: 0.86,
    });
    if (map.id === 'relay') {
      mat.onBeforeCompile = (sh) => {
        sh.vertexShader =
          'varying float snowUp;\n' +
          sh.vertexShader.replace(
            '#include <beginnormal_vertex>',
            '#include <beginnormal_vertex>\nsnowUp=normal.y;',
          );
        sh.fragmentShader =
          'varying float snowUp;\n' +
          sh.fragmentShader.replace(
            '#include <map_fragment>',
            '#include <map_fragment>\nfloat snow=smoothstep(.28,.80,snowUp+(diffuseColor.r-.27)*.65);diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.72,.84,.89),snow*.94);',
          );
      };
    }
    const geo = scan.geometry;
    geo.boundingBox.getCenter(center);
    geo.boundingBox.getSize(size);
    // Gravel shares a cheaper geometry to keep the scan detail on large formations.
    for (const gravel of [false, true]) {
      const list = items[i].filter((v) => v.r < 1 === gravel);
      const geometry = gravel ? new T.IcosahedronGeometry(1, 0) : geo;
      const gravelMat = gravel
        ? new T.MeshStandardMaterial({
            color: map.id === 'relay' ? 0xa9b3b0 : map.id === 'caldera' ? 0x574e4a : 0x9d8369,
            roughness: 0.95,
          })
        : mat;
      const mesh = new T.InstancedMesh(geometry, gravelMat, list.length);
      mesh.castShadow = !gravel;
      mesh.receiveShadow = true;
      list.forEach((o, j) => {
        const y = roadHeight(map, o.x, o.z);
        dummy.rotation.set(0, o.angle, 0);
        if (gravel) {
          dummy.scale.set(o.r, o.h, o.r * 0.84);
          dummy.position.set(o.x, y + 0.015, o.z);
        } else {
          dummy.scale.set((2 * o.r) / size.x, o.h / size.y, (2 * o.r) / size.z);
          dummy.position.set(
            -center.x * dummy.scale.x,
            -geo.boundingBox.min.y * dummy.scale.y,
            -center.z * dummy.scale.z,
          );
          dummy.position.applyQuaternion(dummy.quaternion);
          dummy.position.add(new T.Vector3(o.x, y - o.h * 0.16, o.z));
        }
        dummy.updateMatrix();
        mesh.setMatrixAt(j, dummy.matrix);
      });
      world.add(mesh);
    }
  });
}

// USGS elevation samples run north to south. Each venue scales its distant
// landscape into the arena's sightline, leaving the playable road unobstructed.
function ridgeline(group, map, rockMap) {
  const config = {
    cinder: [canyonRelief, 1395, 0.16],
    relay: [alpineRelief, 1370, 0.062],
    caldera: [volcanicRelief, 945, 0.093],
  }[map.id];
  const [bytes, datum, scale] = config,
    samples = new Uint16Array(bytes.buffer, bytes.byteOffset, bytes.byteLength / 2);
  const side = Math.sqrt(samples.length),
    geo = new T.PlaneGeometry(3500, 3500, side - 1, side - 1);
  geo.rotateX(-Math.PI / 2);
  const pos = geo.attributes.position;
  for (let i = 0; i < pos.count; i++) {
    const x = pos.getX(i),
      z = pos.getZ(i),
      edge = T.MathUtils.smoothstep(Math.hypot(x, z), 1010, 1220);
    pos.setY(i, -42 + edge * Math.max(1, (samples[i] - datum) * scale));
  }
  geo.computeVertexNormals();
  const norm = geo.attributes.normal,
    cover = [];
  const snow = map.id === 'relay';
  for (let i = 0; i < pos.count; i++)
    cover.push(snow ? T.MathUtils.smoothstep(norm.getY(i) + pos.getY(i) * 0.0005, 0.6, 0.87) : 0);
  geo.setAttribute('snow', new T.Float32BufferAttribute(cover, 1));
  const tint = snow
    ? 'vec3(.43,.46,.48)'
    : map.id === 'caldera'
      ? 'vec3(.38,.265,.235)'
      : 'vec3(.78,.52,.31)';
  const mat = new T.MeshStandardMaterial({ map: rockMap, roughness: 0.96 });
  mat.onBeforeCompile = (sh) => {
    sh.vertexShader =
      'attribute float snow; varying float snowMix; varying vec3 rockPos;\n' +
      sh.vertexShader.replace(
        '#include <begin_vertex>',
        '#include <begin_vertex>\nsnowMix=snow;rockPos=position;',
      );
    sh.fragmentShader =
      'varying float snowMix;varying vec3 rockPos;\n' +
      sh.fragmentShader.replace(
        '#include <map_fragment>',
        `vec2 uvRock=vec2(rockPos.x*.037+rockPos.z*.021,rockPos.y*.075+rockPos.z*.032);
      vec3 strata=texture2D(map,uvRock).rgb;float l=dot(strata,vec3(.24,.61,.15));
      vec3 stone=${tint}*(.28+1.20*l);
      diffuseColor.rgb=mix(stone,vec3(.76,.83,.89)*(.84+.20*l),clamp(snowMix+(l-.3)*.13,0.,1.));`,
      );
  };
  mat.customProgramCacheKey = () => map.id;
  group.add(new T.Mesh(geo, mat));
}

function tankFarm(group, map, wait) {
  const water = new T.Mesh(
    new T.PlaneGeometry(4200, 4200).rotateX(-Math.PI / 2),
    new T.MeshStandardMaterial({ color: 0x365d62, roughness: 0.23, metalness: 0.36 }),
  );
  const sea=new T.Mesh(new T.PlaneGeometry(7000,2496).rotateX(-Math.PI/2),water.material);
  sea.position.set(0,2.85,-2252);group.add(sea);
  water.position.y = -3.6;
  group.add(water);
  const metal = [
    texture(steelColor, true, true),
    texture(steelNormal, false, true),
    texture(steelRough, false, true),
  ];
  for (const t of metal) {
    t.tex.repeat.set(5, 1.35);
    wait.push(t.ready);
  }
  const wall = new T.MeshStandardMaterial({
    map: metal[0].tex,
    normalMap: metal[1].tex,
    roughnessMap: metal[2].tex,
    normalScale: new T.Vector2(0.42, 0.42),
    color: 0xb4b5aa,
    metalness: 0.38,
    roughness: 0.86,
  });
  const tanks = new T.InstancedMesh(
    new T.CylinderGeometry(1, 1, 1, 48, 1, true),
    wall,
    map.formations.length,
  );
  const caps = new T.InstancedMesh(
    new T.ConeGeometry(1, 1, 48),
    new T.MeshStandardMaterial({ color: 0x9e9f91, roughness: 0.57, metalness: 0.48 }),
    map.formations.length,
  );
  const dummy = new T.Object3D();
  map.formations.forEach(({ x, z, r }, i) => {
    const y = roadHeight(map, x, z),
      h = r * 1.52;
    dummy.position.set(x, y + h / 2, z);
    dummy.rotation.y = i * 0.7;
    dummy.scale.set(r, h, r);
    dummy.updateMatrix();
    tanks.setMatrixAt(i, dummy.matrix);
    dummy.position.y = y + h + 0.34;
    dummy.scale.y = 0.68;
    dummy.updateMatrix();
    caps.setMatrixAt(i, dummy.matrix);
  });
  tanks.castShadow = tanks.receiveShadow = caps.castShadow = caps.receiveShadow = true;
  group.add(tanks, caps);
  const marks = new T.InstancedMesh(
    new T.PlaneGeometry(0.15, 5).rotateX(-Math.PI / 2),
    new T.MeshStandardMaterial({ color: 0xc5a35a, transparent: true, opacity: 0.53, depthWrite: false }),
    104,
  );
  let i = 0;
  for (const x of [-53, -51, 2, 4])
    for (let z = -126; z <= 124; z += 10) {
      dummy.position.set(x, roadHeight(map, x, z) + 0.035, z);
      dummy.rotation.set(0, 0, 0);
      dummy.scale.set(1, 1, 1);
      dummy.updateMatrix();
      marks.setMatrixAt(i++, dummy.matrix);
    }
  marks.count = i;
  marks.receiveShadow = true;
  group.add(marks);
}

export function createLandscape(group, map) {
  const cfg = venues[map.id],
    tiles = [
      texture(cfg.color, true, true),
      texture(cfg.normal, false, true),
      texture(cfg.rough, false, true),
    ];
  const wear=texture(steelColor,true,true);
  const weathered=new T.MeshStandardMaterial({vertexColors:true,roughness:.71,metalness:.24});
  weathered.onBeforeCompile=(sh)=>{
    sh.uniforms.fieldWear={value:wear.tex};
    sh.vertexShader='varying vec3 yardPosition;\n'+sh.vertexShader.replace('#include <begin_vertex>',
      '#include <begin_vertex>\nyardPosition=(modelMatrix*instanceMatrix*vec4(position,1.0)).xyz;');
    sh.fragmentShader='uniform sampler2D fieldWear;varying vec3 yardPosition;\n'+sh.fragmentShader.replace('#include <color_fragment>',`#include <color_fragment>
      vec2 wuv=vec2(yardPosition.x*.31+yardPosition.z*.23,yardPosition.y*.41+yardPosition.z*.07);
      vec3 pat=texture2D(fieldWear,wuv).rgb;
      float ox=clamp((pat.r-pat.b)*1.8-.035,0.,1.);
      diffuseColor.rgb=diffuseColor.rgb*(.69+.70*clamp(dot(pat,vec3(.22,.66,.12))*2.,0.,1.))*(1.-.24*ox)+vec3(.10,.035,.012)*ox;`);
  };
  const sky = texture(cfg.sky, true);
  sky.tex.mapping = T.EquirectangularReflectionMapping;
  const wait = [...tiles.map((v) => v.ready), sky.ready, wear.ready];
  const bed = texture(riverbed, true, true),
    ridge = texture(escarpment, true, true);
  wait.push(bed.ready, ridge.ready);
  const tracks=texture(trackMaps[map.id],false,false,false);
  wait.push(tracks.ready);
  group.add(makeRoad(map,cfg,tiles,bed.tex,tracks.tex));
  if (map.id !== 'port') ridgeline(group, map, ridge.tex);
  if (map.id === 'port') tankFarm(group, map, wait);
  else formations(group, map, wait);
  const sun = new T.DirectionalLight(map.light, map.id === 'caldera' ? 2.2 : 2.45);
  const direction = new T.Vector3(...cfg.sun).normalize();
  sun.position.copy(direction).multiplyScalar(145);
  sun.castShadow = true;
  Object.assign(sun.shadow.camera, { left: -58, right: 58, top: 58, bottom: -58, near: 1, far: 285 });
  sun.shadow.camera.updateProjectionMatrix();
  sun.shadow.mapSize.set(2048, 2048);
  sun.shadow.normalBias = 0.035;
  sun.shadow.bias = -0.00015;
  group.add(
    sun,
    sun.target,
    new T.HemisphereLight(map.id === 'relay' ? 0xd8edff : 0xd3e0f0, 0x736453, 0.6),
  );
  return { sky: sky.tex, environment: probe(cfg.light), sun, direction, weathered, ready: Promise.all(wait) };
}

export function garageDeck() {
  const color = texture(portColor, true, true).tex,
    normal = texture(portNormal, false, true).tex;
  const geo = new T.CircleGeometry(3.61, 96).rotateX(-Math.PI / 2);
  const uv = geo.attributes.uv;
  for (let i = 0; i < uv.count; i++) uv.setXY(i, uv.getX(i) * 1.8, uv.getY(i) * 1.8);
  const surface = new T.Mesh(
    geo,
    new T.MeshStandardMaterial({
      color: 0xb3ada2,
      map: color,
      normalMap: normal,
      normalScale: new T.Vector2(0.4, 0.4),
      roughness: 0.72,
    }),
  );
  surface.receiveShadow = true;
  return surface;
}
