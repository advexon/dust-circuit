import * as T from 'three';
import { roadHeight } from './topography.js';
import { randomSource, TAU } from './simulation.js';

const capacity = 640,
  maxPuffs = 190;
function plumeTexture() {
  const c = document.createElement('canvas');
  c.width = c.height = 96;
  const ctx = c.getContext('2d'),
    rng = randomSource(314);
  for (let i = 0; i < 46; i++) {
    const a = rng() * TAU,
      d = rng() * 25,
      x = 48 + Math.cos(a) * d,
      y = 48 + Math.sin(a) * d,
      r = 9 + rng() * 16;
    const grad = ctx.createRadialGradient(x, y, 0, x, y, r);
    grad.addColorStop(0, 'rgba(255,255,255,.23)');
    grad.addColorStop(1, 'rgba(255,255,255,0)');
    ctx.fillStyle = grad;
    ctx.fillRect(x - r, y - r, r * 2, r * 2);
  }
  return new T.CanvasTexture(c);
}
export class TireEffects {
  constructor(scene) {
    const geom = new T.BufferGeometry();
    this.positions = new T.BufferAttribute(new Float32Array(capacity * 18), 3).setUsage(
      T.DynamicDrawUsage,
    );
    this.birth = new T.BufferAttribute(new Float32Array(capacity * 6), 1).setUsage(T.DynamicDrawUsage);
    const uv = new Float32Array(capacity * 12);
    for (let i = 0; i < capacity; i++) uv.set([0, 0, 1, 0, 0, 1, 0, 1, 1, 0, 1, 1], i * 12);
    geom.setAttribute('position', this.positions);
    geom.setAttribute('born', this.birth);
    geom.setAttribute('uv', new T.BufferAttribute(uv, 2));
    const material = new T.ShaderMaterial({
      side: T.DoubleSide,
      transparent: true,
      depthWrite: false,
      polygonOffset: true,
      polygonOffsetFactor: -2,
      uniforms: { time: { value: 0 }, ink: { value: new T.Color() } },
      vertexShader: `attribute float born; varying float started; varying vec2 st;
        void main(){started=born;st=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}`,
      fragmentShader: `uniform float time;uniform vec3 ink;varying float started;varying vec2 st;
        void main(){float edge=smoothstep(0.,.17,st.x)*smoothstep(0.,.17,1.-st.x);
        float tread=.77+.23*smoothstep(.18,.62,fract(st.y*7.+abs(st.x-.5)*2.1));
        gl_FragColor=vec4(ink,.31*edge*tread*(1.-smoothstep(5.,15.,time-started)));
        #include <colorspace_fragment>
        }`,
    });
    this.marks = new T.Mesh(geom, material);
    this.marks.frustumCulled = false;
    this.marks.renderOrder = 2;
    scene.add(this.marks);
    const points = new T.BufferGeometry();
    this.coords = new T.BufferAttribute(new Float32Array(maxPuffs * 3), 3).setUsage(T.DynamicDrawUsage);
    this.radii = new T.BufferAttribute(new Float32Array(maxPuffs), 1).setUsage(T.DynamicDrawUsage);
    this.alpha = new T.BufferAttribute(new Float32Array(maxPuffs), 1).setUsage(T.DynamicDrawUsage);
    this.tint = new T.BufferAttribute(new Float32Array(maxPuffs * 3), 3).setUsage(T.DynamicDrawUsage);
    points.setAttribute('position', this.coords);
    points.setAttribute('radius', this.radii);
    points.setAttribute('opacity', this.alpha);
    points.setAttribute('shade', this.tint);
    this.puffs = new T.Points(
      points,
      new T.ShaderMaterial({
        transparent: true,
        depthWrite: false,
        uniforms: { mask: { value: plumeTexture() }, scale: { value: 600 } },
        vertexShader: `attribute float radius;attribute float opacity;attribute vec3 shade;varying float fade;varying vec3 col;uniform float scale;
        void main(){vec4 p=modelViewMatrix*vec4(position,1.);gl_PointSize=clamp(scale*radius/max(.1,-p.z),1.,170.);gl_Position=projectionMatrix*p;fade=opacity;col=shade;}`,
        fragmentShader: `uniform sampler2D mask;varying float fade;varying vec3 col;
        void main(){gl_FragColor=vec4(col,texture2D(mask,gl_PointCoord).a*fade);
        #include <colorspace_fragment>
        }`,
      }),
    );
    this.puffs.frustumCulled = false;
    this.puffs.renderOrder = 4;
    scene.add(this.puffs);
    this.reset();
  }
  reset() {
    this.last = [];
    this.cursor = 0;
    this.count = 0;
    this.cloud = [];
    this.tick = 0;
    this.marks.geometry.setDrawRange(0, 0);
    this.puffs.geometry.setDrawRange(0, 0);
  }
  stroke(a, b, map, time) {
    const dx = b.x - a.x,
      dz = b.z - a.z,
      len = Math.hypot(dx, dz);
    if (len < 0.08 || len > 5) return;
    const x = (dz / len) * 0.19,
      z = (-dx / len) * 0.19;
    let i = this.cursor * 6;
    for (const [p, s] of [
      [a, 1],
      [a, -1],
      [b, 1],
      [b, 1],
      [a, -1],
      [b, -1],
    ]) {
      const px = p.x + s * x,
        pz = p.z + s * z;
      this.positions.setXYZ(i, px, roadHeight(map, px, pz) + 0.052, pz);
      this.birth.setX(i++, time);
    }
    this.cursor = (this.cursor + 1) % capacity;
    this.count = Math.min(capacity, this.count + 1);
  }
  update(m, dt) {
    if (!dt) return;
    this.tick -= dt;
    const map = m.map,
      player = m.rigs[0];
    this.marks.material.uniforms.time.value = m.time;
    this.marks.material.uniforms.ink.value.set(
      map.id === 'relay' ? '#536774' : map.id === 'port' ? '#222a2d' : '#514030',
    );
    if (this.tick <= 0) {
      this.tick = 0.075;
      for (const r of m.rigs) {
        if (!r.alive || Math.abs(r.speed) < 3 || Math.hypot(r.x - player.x, r.z - player.z) > 55) {
          this.last[r.id] = null;
          continue;
        }
        const s = Math.sin(r.yaw),
          c = Math.cos(r.yaw),
          slip = Math.abs(r.vx * c - r.vz * s),
          prev = this.last[r.id];
        const wet = r.surface === 'Floodwater',
          icy = r.surface === 'Sheet ice';
        const track = !wet && !icy && (map.id !== 'port' || slip > 2.3);
        const pair = [];
        for (const side of [-1, 1]) {
          const x = r.x - s * 1.42 + c * 1.32 * side,
            z = r.z - c * 1.42 - s * 1.32 * side,
            p = { x, z };
          if (track && prev) this.stroke(prev[pair.length], p, map, m.time);
          pair.push(p);
          if (
            this.cloud.length < maxPuffs &&
            Math.abs(r.speed) > 5 &&
            (map.id !== 'port' || wet || slip > 2)
          ) {
            const color = wet ? '#adc5c6' : icy ? '#d5e8ed' : map.dust;
            this.cloud.push({
              x,
              y: roadHeight(map, x, z) + 0.16,
              z,
              dx: -r.vx * 0.09 + (Math.random() - 0.5) * 1.1,
              dz: -r.vz * 0.09 + (Math.random() - 0.5) * 1.1,
              dy: wet ? 2.7 : 0.75 + Math.random() * 0.5,
              age: 0,
              life: wet ? 0.46 : 1.1,
              size: (wet ? 0.5 : 0.8) + Math.min(1, slip * 0.065),
              color: new T.Color(color),
              wet,
            });
          }
        }
        this.last[r.id] = track ? pair : null;
      }
      this.marks.geometry.setDrawRange(0, this.count * 6);
      this.positions.needsUpdate = this.birth.needsUpdate = true;
    }
    this.cloud = this.cloud.filter((p) => p.age < p.life);
    this.cloud.forEach((p, i) => {
      p.age += dt;
      p.x += p.dx * dt;
      p.y += p.dy * dt;
      p.z += p.dz * dt;
      if (p.wet) p.dy -= 7.2 * dt;
      const t = Math.min(1, p.age / p.life);
      this.coords.setXYZ(i, p.x, p.y, p.z);
      this.radii.setX(i, p.size * (0.5 + 1.7 * t));
      this.alpha.setX(i, (1 - t) * 0.54);
      this.tint.setXYZ(i, p.color.r, p.color.g, p.color.b);
    });
    this.coords.needsUpdate =
      this.alpha.needsUpdate =
      this.radii.needsUpdate =
      this.tint.needsUpdate =
        true;
    this.puffs.geometry.setDrawRange(0, this.cloud.length);
  }
}
