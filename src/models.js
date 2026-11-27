import * as T from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { RoundedBoxGeometry } from 'three/addons/geometries/RoundedBoxGeometry.js';
import { TAU } from './simulation.js';

const cube = new T.BoxGeometry(1, 1, 1);
const barrel = new T.CylinderGeometry(1, 1, 1, 24);
const unitCylinder = new T.CylinderGeometry(1, 1, 1, 8);
const normal = new T.Vector3(0, 1, 0);
const paint = new T.MeshStandardMaterial({
  vertexColors: true,
  roughness: 0.86,
  metalness: 0.12,
  flatShading: false,
});

// Per-vertex finish keeps the cast metal, tubular frame, rubber and enamel in one draw call.
const vehiclePaint = new T.MeshStandardMaterial({ vertexColors: true, roughness: 1, metalness: 1 });
vehiclePaint.onBeforeCompile = (shader) => {
  shader.vertexShader =
    'attribute vec2 finish; varying vec2 vFinish; varying vec3 localPoint;\n' +
    shader.vertexShader.replace(
      '#include <begin_vertex>',
      '#include <begin_vertex>\nvFinish=finish;localPoint=position;',
    );
  shader.fragmentShader =
    'varying vec2 vFinish; varying vec3 localPoint;\n' +
    shader.fragmentShader
      .replace(
        '#include <roughnessmap_fragment>',
        '#include <roughnessmap_fragment>\nroughnessFactor=vFinish.x;',
      )
      .replace(
        '#include <metalnessmap_fragment>',
        '#include <metalnessmap_fragment>\nmetalnessFactor=vFinish.y;',
      )
      .replace(
        '#include <color_fragment>',
        `#include <color_fragment>
      float dust=1.-smoothstep(.35,1.55,localPoint.y);
      diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.17,.128,.09),dust*.14*(1.-vFinish.y));`,
      );
};
const rounded = new RoundedBoxGeometry(1, 1, 1, 2, 0.09);
const lampOff = new T.MeshStandardMaterial({
  color: 0x621b13,
  emissive: 0x661209,
  emissiveIntensity: 0.44,
  roughness: 0.24,
});
const lampOn = new T.MeshStandardMaterial({
  color: 0xfc3113,
  emissive: 0xfe2208,
  emissiveIntensity: 2.1,
  roughness: 0.22,
});
const lampGeo = new T.BoxGeometry(0.32, 0.073, 0.048);
export class Parts {
  shapes = [];
  constructor(vehicle = false) {
    this.vehicle = vehicle;
  }
  add(geometry, color, position = [0, 0, 0], scale = [1, 1, 1], rotation = [0, 0, 0]) {
    const source = geometry.index ? geometry.toNonIndexed() : geometry.clone();
    source.deleteAttribute('uv');
    const orient = rotation.isQuaternion
      ? rotation
      : new T.Quaternion().setFromEuler(new T.Euler(...rotation));
    source.applyMatrix4(
      new T.Matrix4().compose(new T.Vector3(...position), orient, new T.Vector3(...scale)),
    );
    const c = new T.Color(color),
      colors = new Float32Array(source.attributes.position.count * 3);
    for (let i = 0; i < colors.length; i += 3) {
      colors[i] = c.r;
      colors[i + 1] = c.g;
      colors[i + 2] = c.b;
    }
    if (this.vehicle) {
      const metal = ['#afb2a5', '#827b6e', '#b8ada0', '#8e9597', '#a69c85', '#666058'].includes(color);
      const rubber = ['#202021', '#252627', '#303032', '#29292a', '#312f2e', '#433c36'].includes(color);
      const enamel = color === this.vehicle || color === ivory;
      const rough = metal ? 0.3 : rubber ? 0.87 : enamel ? 0.29 : 0.5,
        metallic = metal ? 0.88 : rubber ? 0.02 : enamel ? 0.46 : 0.62;
      const finish = new Float32Array(source.attributes.position.count * 2);
      for (let i = 0; i < finish.length; i += 2) {
        finish[i] = rough;
        finish[i + 1] = metallic;
      }
      source.setAttribute('finish', new T.BufferAttribute(finish, 2));
    }
    source.setAttribute('color', new T.BufferAttribute(colors, 3));
    this.shapes.push(source);
  }
  box(color, pos, size, rot) {
    this.add(cube, color, pos, size, rot);
  }
  panel(color, pos, size, rot) {
    this.add(rounded, color, pos, size, rot);
  }
  cylinder(color, pos, size, rot) {
    this.add(barrel, color, pos, size, rot);
  }
  rod(color, start, end, radius = 0.065) {
    const a = new T.Vector3(...start),
      b = new T.Vector3(...end);
    const direction = b.clone().sub(a),
      length = direction.length();
    this.add(
      unitCylinder,
      color,
      a.add(b).multiplyScalar(0.5).toArray(),
      [radius, length, radius],
      new T.Quaternion().setFromUnitVectors(normal, direction.normalize()),
    );
  }
  mesh(material = paint) {
    const mesh = new T.Mesh(mergeGeometries(this.shapes), material);
    this.shapes.forEach((g) => g.dispose());
    this.shapes.length = 0;
    return mesh;
  }
}

const black = '#26292a',
  frame = '#353b3d',
  chrome = '#afb2a5',
  ivory = '#f4dfa8',
  red = '#d33a27';
const wheelCache = new Map();
const chassisCache = new Map(),
  plateCache = new Map();
function wheelShape(detailed = true) {
  if (wheelCache.has(detailed)) return wheelCache.get(detailed);
  const p = new Parts(true);
  const profile = [
    [0.33, -0.31],
    [0.46, -0.333],
    [0.61, -0.309],
    [0.69, -0.246],
    [0.716, -0.168],
    [0.72, 0],
    [0.716, 0.168],
    [0.69, 0.246],
    [0.61, 0.309],
    [0.46, 0.333],
    [0.33, 0.31],
  ];
  const casing = new T.LatheGeometry(
    profile.map(([r, y]) => new T.Vector2(r, y)),
    detailed ? 36 : 18,
  );
  p.add(casing, '#252627', [0, 0, 0], [1, 1, 1], [0, 0, Math.PI / 2]);
  casing.dispose();
  const rows = detailed ? 30 : 16;
  for (let i = 0; i < rows; i++) {
    const a = (i * TAU) / rows;
    for (const side of [-1, 1]) {
      const q = a + side * 0.028;
      p.box(
        i % 3 ? '#303032' : '#29292a',
        [side * 0.169, Math.sin(q) * 0.707, Math.cos(q) * 0.707],
        [0.31, detailed ? 0.095 : 0.14, 0.068],
        [-q, side * 0.11, side * 0.34],
      );
    }
  }
  for (const side of [-1, 1]) {
    p.cylinder('#26292a', [side * 0.295, 0, 0], [0.385, 0.045, 0.385], [0, 0, Math.PI / 2]);
    const bead = new T.TorusGeometry(0.347, 0.026, 6, detailed ? 32 : 16);
    p.add(bead, '#b8ada0', [side * 0.331, 0, 0], [1, 1, 1], [0, Math.PI / 2, 0]);
    bead.dispose();
    for (let i = 0; i < 7; i++) {
      const a = (TAU * i) / 7;
      p.box(
        '#a69c85',
        [side * 0.322, Math.sin(a) * 0.21, Math.cos(a) * 0.21],
        [0.043, 0.068, 0.25],
        [-a, 0, 0],
      );
      if (detailed)
        p.cylinder(
          '#b8ada0',
          [side * 0.346, Math.sin(a) * 0.307, Math.cos(a) * 0.307],
          [0.019, 0.025, 0.019],
          [0, 0, Math.PI / 2],
        );
    }
    p.cylinder('#666058', [side * 0.343, 0, 0], [0.115, 0.074, 0.115], [0, 0, Math.PI / 2]);
  }
  const geometry = p.mesh(vehiclePaint).geometry;
  wheelCache.set(detailed, geometry);
  return geometry;
}
function wheel() {
  return new T.Mesh(wheelShape(), vehiclePaint);
}
// Stamped body sections narrow and drop towards the nose. Each ring is
// [longitudinal position, shoulder width, keel width, shoulder height, keel height].
function bodywork(parts, color, rings) {
  const points = [];
  const rim = ([z, w, k, top, bottom]) => [
    [-k, bottom, z],
    [-w, top - 0.09, z],
    [-w * 0.78, top, z],
    [w * 0.78, top, z],
    [w, top - 0.09, z],
    [k, bottom, z],
  ];
  for (let i = 1; i < rings.length; i++) {
    const a = rim(rings[i - 1]),
      b = rim(rings[i]);
    for (let j = 0; j < a.length; j++) {
      const n = (j + 1) % a.length;
      points.push(...a[j], ...b[j], ...b[n], ...a[j], ...b[n], ...a[n]);
    }
  }
  const front = rim(rings.at(-1)),
    rear = rim(rings[0]);
  for (let j = 1; j < front.length - 1; j++)
    points.push(...front[0], ...front[j + 1], ...front[j], ...rear[0], ...rear[j], ...rear[j + 1]);
  const geo = new T.BufferGeometry();
  geo.setAttribute('position', new T.Float32BufferAttribute(points, 3));
  geo.computeVertexNormals();
  parts.add(geo, color);
  geo.dispose();
}
let tireLegend;
const letteringGeo = new T.RingGeometry(0.422, 0.595, 44);
function lettering(side) {
  if (!tireLegend) {
    const c = document.createElement('canvas');
    c.width = c.height = 256;
    const ctx = c.getContext('2d');
    ctx.translate(128, 128);
    ctx.font = 'bold 16px Arial';
    ctx.fillStyle = '#b0a899';
    ctx.textAlign = 'center';
    for (const [text, offset] of [
      ['ALL TERRAIN', 0],
      ['SR / A-T', Math.PI],
    ]) {
      [...text].forEach((ch, i) => {
        ctx.save();
        ctx.rotate(offset + (i - (text.length - 1) / 2) * 0.136);
        ctx.fillText(ch, 0, -98);
        ctx.restore();
      });
    }
    const tex = new T.CanvasTexture(c);
    tex.colorSpace = T.SRGBColorSpace;
    tireLegend = new T.MeshStandardMaterial({
      map: tex,
      transparent: true,
      depthWrite: false,
      roughness: 0.91,
    });
  }
  const decal = new T.Mesh(letteringGeo, tireLegend);
  decal.rotation.y = (side * Math.PI) / 2;
  decal.position.x = side * 0.336;
  return decal;
}
const glassGeo = new T.BufferGeometry();
glassGeo.setAttribute(
  'position',
  new T.Float32BufferAttribute(
    [-0.72, 1.58, 0.83, 0.72, 1.58, 0.83, 0.62, 2.14, 0.38, -0.62, 2.14, 0.38],
    3,
  ),
);
glassGeo.setIndex([0, 1, 2, 0, 2, 3]);
glassGeo.computeVertexNormals();
const glass = new T.MeshPhysicalMaterial({
  color: 0x536e72,
  transparent: true,
  opacity: 0.36,
  roughness: 0.14,
  metalness: 0.12,
  clearcoat: 1,
  side: T.DoubleSide,
  depthWrite: false,
});
function chassis(color) {
  if (chassisCache.has(color)) return chassisCache.get(color);
  const p = new Parts(color);
  p.box(black, [0, 0.72, 0], [1.57, 0.28, 3.15]);
  bodywork(p, color, [
    [-1.23, 0.7, 0.64, 1.19, 0.73],
    [-0.62, 0.91, 0.71, 1.36, 0.69],
    [0.43, 0.88, 0.71, 1.3, 0.74],
    [1.06, 0.79, 0.63, 1.36, 0.81],
    [1.82, 0.65, 0.54, 1.15, 0.86],
  ]);
  for (const x of [-0.19, 0.19]) p.panel(ivory, [x, 1.272, 1.44], [0.088, 0.016, 0.742], [0.266, 0, 0]);
  for (const side of [-1, 1]) {
    for (let j = 0; j < 4; j++)
      p.panel('#282c2b', [side * (0.4 + j * 0.065), 1.346, 1.05], [0.037, 0.022, 0.27], [0.24, 0, 0]);
    p.panel('#232628', [side * 0.6, 1.21, 1.65], [0.08, 0.026, 0.115], [0.25, 0, 0]);
    p.rod('#b8ada0', [side * 0.6, 1.24, 1.62], [side * 0.6, 1.22, 1.7], 0.015);
    for (let j = 0; j < 5; j++)
      p.box('#313739', [side * 0.91, 1.16, -0.91 + j * 0.082], [0.055, 0.17, 0.033], [-0.22, 0, 0]);
  }
  p.box('#292b2b', [0, 1.05, 1.84], [1.22, 0.23, 0.12]);
  for (let i = -3; i <= 3; i++) p.box(chrome, [i * 0.145, 1.05, 1.91], [0.031, 0.17, 0.035]);
  p.box('#3d3834', [0, 1.27, -0.92], [1.02, 0.45, 0.7]);
  for (let i = 0; i < 5; i++) p.box('#827b6e', [0, 1.5, -0.69 - i * 0.118], [1.1, 0.065, 0.061]);
  p.box('#433c36', [0, 1.48, -0.07], [0.63, 0.55, 0.48], [-0.16, 0, 0]);
  p.box('#101a1a', [0, 1.74, 0.48], [0.94, 0.22, 0.18]);
  p.box('#6d9b98', [0, 1.76, 0.582], [0.42, 0.056, 0.018]);
  const steeringWheel = new T.TorusGeometry(0.17, 0.023, 6, 24);
  p.add(steeringWheel, '#252627', [-0.24, 1.62, 0.36], [1, 1, 1], [0.37, 0, 0]);
  steeringWheel.dispose();
  for (let j = 0; j < 3; j++) {
    const a = (j * TAU) / 3;
    p.rod(
      '#827b6e',
      [-0.24, 1.62, 0.36],
      [-0.24 + Math.sin(a) * 0.15, 1.62 + Math.cos(a) * 0.14, 0.36 + Math.cos(a) * 0.05],
      0.018,
    );
  }

  for (const s of [-1, 1]) {
    const x = s * 0.79;
    p.rod(frame, [x, 0.98, 1.22], [x * 0.84, 2.23, 0.34], 0.083);
    p.rod(frame, [x * 0.84, 2.23, 0.34], [x * 0.82, 2.23, -0.79], 0.076);
    p.rod(frame, [x * 0.82, 2.23, -0.79], [x, 0.87, -1.72], 0.085);
    p.rod(frame, [x, 1.15, 0.7], [x, 1.18, -1.27], 0.075);
    p.rod(frame, [x, 1.18, -1.27], [x * 0.84, 2.23, 0.34], 0.055);
    p.rod(frame, [x, 0.76, 1.75], [x, 0.68, -1.62], 0.086);
    p.rod(chrome, [s * 0.61, 0.8, -1.35], [s * 0.78, 1.66, -1.62], 0.095);
    p.cylinder(black, [s * 0.79, 1.68, -1.63], [0.101, 0.12, 0.101]);
    p.box(red, [s * 0.58, 1.22, -1.46], [0.33, 0.12, 0.08]);
    p.box(ivory, [s * 0.66, 1.13, 1.88], [0.29, 0.18, 0.13]);
    p.box(color, [s * 0.89, 1.23, -0.42], [0.1, 0.37, 1.06]);
    p.panel(color, [s * 0.88, 1.08, 0.18], [0.16, 0.33, 1.1], [-0.09, 0, 0]);
    p.rod('#8e9597', [s * 0.8, 1.4, 0.6], [s * 1.03, 1.56, 0.59], 0.035);
    p.panel('#26292a', [s * 1.07, 1.58, 0.58], [0.19, 0.12, 0.1]);
    p.panel('#afb2a5', [s * 1.07, 1.58, 0.525], [0.15, 0.084, 0.025]);
    p.cylinder('#827b6e', [s * 0.57, 1.13, -1.52], [0.105, 0.55, 0.105], [Math.PI * 0.44, 0, 0]);
    p.cylinder('#202021', [s * 0.57, 1.17, -1.8], [0.074, 0.023, 0.074], [Math.PI * 0.44, 0, 0]);
    for (const z of [-1.43, 1.37]) {
      p.rod(frame, [s * 0.49, 0.66, z - 0.38], [s * 1.31, 0.69, z], 0.061);
      p.rod('#b8ada0', [s * 0.48, 0.84, z], [s * 1.27, 0.75, z], 0.038);
      p.rod(frame, [s * 0.46, 0.7, z + 0.28], [s * 1.34, 0.69, z], 0.085);
      p.rod(chrome, [s * 0.66, 1.22, z + 0.08], [s * 1.27, 0.68, z], 0.07);
      for (let j = 0; j < 5; j++)
        p.cylinder(
          color,
          [s * (0.79 + j * 0.084), 1.1 - j * 0.073, z + 0.06],
          [0.093, 0.07, 0.093],
          [0, 0, s * -0.78],
        );
    }
  }
  p.rod(frame, [-0.69, 2.22, 0.35], [0.69, 2.22, 0.35], 0.08);
  p.rod(frame, [-0.68, 2.23, -0.79], [0.68, 2.23, -0.79], 0.075);
  p.rod(frame, [-0.77, 1.23, -1.42], [0.66, 2.21, -0.78], 0.06);
  p.rod(frame, [0.77, 1.23, -1.42], [-0.66, 2.21, -0.78], 0.06);
  p.panel(color, [0, 2.23, -0.23], [1.3, 0.065, 0.98]);
  p.box(ivory, [0.25, 2.267, -0.23], [0.15, 0.016, 0.96]);
  for (const x of [-0.49, -0.165, 0.165, 0.49]) {
    p.cylinder(black, [x, 2.34, 0.38], [0.145, 0.16, 0.145], [Math.PI / 2, 0, 0]);
    p.cylinder(ivory, [x, 2.34, 0.474], [0.113, 0.025, 0.113], [Math.PI / 2, 0, 0]);
  }
  p.rod(frame, [-0.99, 0.72, 1.97], [0.99, 0.72, 1.97], 0.09);
  p.rod(frame, [-0.91, 0.84, -1.83], [0.91, 0.84, -1.83], 0.09);
  p.rod(black, [0.68, 1.34, -1], [0.77, 2.85, -1.17], 0.022);
  p.box(color, [0.83, 2.74, -1.16], [0.24, 0.16, 0.035]);
  // Curved fenders follow each tire and leave the independent suspension visible.
  for (const side of [-1, 1])
    for (const z of [-1.42, 1.38]) {
      const arc = new T.CylinderGeometry(0.83, 0.83, 0.44, 16, 1, true, -0.9, 1.8);
      p.add(arc, color, [side * 1.25, 0.72, z], [1, 1, 1], [-Math.PI / 2, 0, Math.PI / 2]);
      arc.dispose();
    }
  p.panel('#312f2e', [0, 1.43, -0.34], [0.71, 0.68, 0.19], [-0.16, 0, 0]);
  for (const x of [-0.19, 0.19]) p.rod('#b84b2a', [x, 1.79, -0.29], [x * 0.7, 1.2, -0.15], 0.038);
  for (let i = 0; i < 9; i++) p.box('#8e9597', [0, 0.91 + i * 0.046, -1.6], [1.06, 0.019, 0.065]);
  p.rod('#afb2a5', [-0.94, 0.68, -1.82], [-0.76, 0.96, -1.86], 0.052);
  p.rod('#afb2a5', [0.94, 0.68, -1.82], [0.76, 0.96, -1.86], 0.052);
  const geometry = p.mesh(vehiclePaint).geometry;
  chassisCache.set(color, geometry);
  return geometry;
}
function numberPlate(number) {
  if (plateCache.has(number)) return plateCache.get(number);
  const canvas = document.createElement('canvas');
  canvas.width = 128;
  canvas.height = 72;
  const ctx = canvas.getContext('2d');
  ctx.fillStyle = '#242626';
  ctx.fillRect(0, 0, 128, 72);
  ctx.fillStyle = '#f6ddba';
  ctx.font = 'italic 900 64px Arial';
  ctx.textAlign = 'center';
  ctx.fillText(number, 62, 60);
  const map = new T.CanvasTexture(canvas);
  map.colorSpace = T.SRGBColorSpace;
  const material = new T.MeshBasicMaterial({ map });
  plateCache.set(number, material);
  return material;
}
const plateGeo = new T.PlaneGeometry(0.6, 0.31);
export function buggy(color, number = '07') {
  const root = new T.Group(),
    body = new T.Mesh(chassis(color), vehiclePaint);
  body.castShadow = body.receiveShadow = true;
  root.add(body);
  const wheels = [];
  for (const z of [-1.42, 1.38])
    for (const x of [-1.32, 1.32]) {
      const pivot = new T.Group();
      pivot.position.set(x, 0.72, z);
      const tire = wheel();
      tire.castShadow = tire.receiveShadow = true;
      tire.add(lettering(Math.sign(x)));
      pivot.add(tire);
      root.add(pivot);
      wheels.push({ pivot, tire, front: z > 0 });
    }
  for (const side of [-1, 1]) {
    const plate = new T.Mesh(plateGeo, numberPlate(number));
    plate.rotation.y = (side * Math.PI) / 2;
    plate.position.set(side * 0.948, 1.23, -0.42);
    body.add(plate);
  }
  const rear = new T.Mesh(plateGeo, numberPlate(number));
  rear.rotation.y = Math.PI;
  rear.position.set(0, 0.99, -1.59);
  body.add(rear);
  const spare = wheel();
  spare.rotation.set(0.63, Math.PI / 2, 0, 'XYZ');
  spare.position.set(0, 1.54, -1.35);
  spare.scale.setScalar(0.84);
  spare.castShadow = true;
  body.add(spare);
  spare.add(lettering(1), lettering(-1));
  const windshield = new T.Mesh(glassGeo, glass);
  body.add(windshield);
  const lamps = [];
  for (const side of [-1, 1]) {
    const lamp = new T.Mesh(lampGeo, lampOff);
    lamp.position.set(side * 0.72, 1.12, -1.66);
    body.add(lamp);
    lamps.push(lamp);
  }
  const roof = new T.Mesh(plateGeo, numberPlate(number));
  roof.rotation.x = -Math.PI / 2;
  roof.scale.set(1.45, 1.65, 1);
  roof.position.set(-0.1, 2.274, -0.24);
  body.add(roof);
  let detail = true;
  return {
    root,
    body,
    wheels,
    heights: new Float32Array(4),
    updateFinish(braking, near) {
      for (const light of lamps) light.material = braking ? lampOn : lampOff;
      if (near === detail) return;
      detail = near;
      for (const w of wheels) {
        w.tire.geometry = wheelShape(near);
        w.tire.children[0].visible = near;
      }
      windshield.visible = near;
      for (const face of spare.children) face.visible = near;
      spare.geometry = wheelShape(near);
    },
  };
}
