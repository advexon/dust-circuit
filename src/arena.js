import {dressField} from './field-art.js';
import {dressDistrict} from './district-art.js';
import { addSurfaces, atmosphere } from './biomes.js';
import * as T from 'three';
import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js';
import { createLandscape, garageDeck } from './world-art.js';
import { roadHeight } from './topography.js';
import { TireEffects } from './tire-effects.js';
import { Parts, buggy } from './models.js';
import { LIMIT, TAU, randomSource, clamp, hasSight } from './simulation.js';

const tmp = new T.Object3D(),
  target = new T.Vector3(),
  look = new T.Vector3();
const rivalColors = [
  '#458c98',
  '#ecb84b',
  '#d96349',
  '#99ae8b',
  '#e7debd',
  '#677eae',
  '#cf8252',
  '#b7c3bd',
  '#7e9359',
  '#dfab59',
  '#b66663',
];
function studioLights(scene) {
  const sun = new T.DirectionalLight(0xffead7, 2.5);
  sun.position.set(-4, 7, 5);
  sun.castShadow = true;
  sun.shadow.mapSize.set(1024, 1024);
  Object.assign(sun.shadow.camera, { left: -5, right: 5, top: 5, bottom: -5, near: 0.1, far: 20 });
  sun.shadow.camera.updateProjectionMatrix();
  sun.shadow.normalBias = 0.013;
  const rim = new T.DirectionalLight(0xaacfed, 1.5);
  rim.position.set(5, 3, -5);
  scene.add(sun, rim, new T.HemisphereLight(0xe7eef2, 0x685d54, 0.65));
}
function canvasTexture(size, draw) {
  const c = document.createElement('canvas');
  c.width = c.height = size;
  draw(c.getContext('2d'), size);
  const texture = new T.CanvasTexture(c);
  texture.colorSpace = T.SRGBColorSpace;
  return texture;
}
function labelMap(text, color) {
  return canvasTexture(128, (c, n) => {
    c.translate(n / 2, n / 2);
    c.rotate(Math.PI / 4);
    c.fillStyle = '#202a29';
    c.fillRect(-39, -39, 78, 78);
    c.strokeStyle = color;
    c.lineWidth = 6;
    c.strokeRect(-39, -39, 78, 78);
    c.rotate(-Math.PI / 4);
    c.fillStyle = color;
    if (text === '+') {
      c.fillRect(-7, -23, 14, 46);
      c.fillRect(-23, -7, 46, 14);
    } else {
      c.beginPath();
      c.moveTo(6, -26);
      c.lineTo(-16, 4);
      c.lineTo(-1, 4);
      c.lineTo(-7, 26);
      c.lineTo(17, -5);
      c.lineTo(3, -5);
      c.closePath();
      c.fill();
    }
  });
}
const shadowMap = () =>
  canvasTexture(96, (c, n) => {
    const g = c.createRadialGradient(n / 2, n / 2, 4, n / 2, n / 2, n / 2);
    g.addColorStop(0, 'rgba(34,24,20,.80)');
    g.addColorStop(0.56, 'rgba(34,24,20,.49)');
    g.addColorStop(1, 'rgba(34,24,20,0)');
    c.fillStyle = g;
    c.fillRect(0, 0, n, n);
  });
function poolMesh(geometry, material, amount) {
  const mesh = new T.InstancedMesh(geometry, material, amount);
  mesh.count = 0;
  mesh.frustumCulled = false;
  return mesh;
}
function instance(mesh, index, pos, scale, angle = 0) {
  tmp.position.set(...pos);
  tmp.rotation.set(0, angle, 0);
  tmp.scale.set(...scale);
  tmp.updateMatrix();
  mesh.setMatrixAt(index, tmp.matrix);
}

export class Arena {
  constructor(canvas) {
    this.renderer = new T.WebGLRenderer({
      canvas,
      antialias: true,
      powerPreference: 'high-performance',
    });
    this.renderer.setPixelRatio(Math.min(devicePixelRatio, 1.55));
    this.renderer.outputColorSpace = T.SRGBColorSpace;
    this.renderer.toneMapping = T.ACESFilmicToneMapping;
    this.renderer.toneMappingExposure = 1.04;
    this.renderer.shadowMap.type = T.PCFShadowMap;
    this.hoodView = false;
    this.camera = new T.PerspectiveCamera(61, 1, 0.2, 3000);
    this.scene = new T.Scene();
    this.worlds = new Map();
    this.garage = new T.Scene();
    this.garage.background = new T.Color('#20282a');
    this.garage.fog = new T.FogExp2('#20282a', 0.063);
    studioLights(this.garage);
    const pmrem = new T.PMREMGenerator(this.renderer),
      studio = new RoomEnvironment();
    this.garage.environment = pmrem.fromScene(studio, 0.025).texture;
    studio.dispose();
    pmrem.dispose();
    this.garage.environmentIntensity = 0.85;
    const shopFloor = new T.Mesh(
      new T.PlaneGeometry(52, 52).rotateX(-Math.PI / 2),
      new T.MeshStandardMaterial({ color: 0x373a39, roughness: 0.65 }),
    );
    shopFloor.position.y = -0.15;
    shopFloor.receiveShadow = true;
    this.garage.add(shopFloor, garageDeck());
    const contact = new T.Mesh(
      new T.PlaneGeometry(4.2, 5.7).rotateX(-Math.PI / 2),
      new T.MeshBasicMaterial({ map: shadowMap(), transparent: true, opacity: 0.66, depthWrite: false }),
    );
    contact.position.y = 0.012;
    this.garage.add(contact);
    const pad = new T.Mesh(
      new T.CylinderGeometry(3.65, 3.8, 0.13, 64),
      new T.MeshStandardMaterial({ color: '#384044' }),
    );
    pad.position.y = -0.07;
    this.garage.add(pad);
    const stripe = new T.Mesh(
      new T.RingGeometry(3.41, 3.46, 80),
      new T.MeshBasicMaterial({ color: '#ed7542', side: T.DoubleSide }),
    );
    stripe.rotation.x = -Math.PI / 2;
    stripe.position.y = 0.006;
    this.garage.add(stripe);
    this.shadows = poolMesh(
      new T.PlaneGeometry(1, 1).rotateX(-Math.PI / 2),
      new T.MeshBasicMaterial({ map: shadowMap(), transparent: true, depthWrite: false }),
      12,
    );
    this.scene.add(this.shadows);
    const zoneMat = new T.ShaderMaterial({
      transparent: true,
      depthWrite: false,
      side: T.DoubleSide,
      uniforms: { t: { value: 0 } },
      vertexShader:
        'varying vec2 vUv; void main(){vUv=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
      fragmentShader:
        'varying vec2 vUv; uniform float t; void main(){float a=1.-vUv.y;float line=pow(max(0.,cos(vUv.y*71.-t*2.)),24.);gl_FragColor=vec4(1.,.40,.13,a*a*(.22+line*.27)+.03);}',
    });
    this.wall = new T.Mesh(new T.CylinderGeometry(1, 1, 12, 144, 1, true), zoneMat);
    this.wall.position.y = 5;
    this.scene.add(this.wall);
    this.pulses = poolMesh(
      new T.SphereGeometry(1, 6, 4),
      new T.MeshBasicMaterial({ color: 0xffe5a0 }),
      100,
    );
    this.scene.add(this.pulses);
    this.debris = poolMesh(
      new T.IcosahedronGeometry(1, 0),
      new T.MeshBasicMaterial({
        vertexColors: false,
        transparent: true,
        opacity: 0.65,
        depthWrite: false,
      }),
      260,
    );
    this.scene.add(this.debris);
    this.tires = new TireEffects(this.scene);
    this.particles = [];
    this.rigs = [];
    this.beacons = [];
    this.badges = { repair: labelMap('+', '#9de6a8'), energy: labelMap('bolt', '#72dfde') };
    this.cameraAim = new T.Vector3();
    this.lastW = 0;
    this.lastH = 0;
  }
  resize() {
    const c = this.renderer.domElement,
      w = Math.max(1, c.clientWidth),
      h = Math.max(1, c.clientHeight);
    if (w === this.lastW && h === this.lastH) return;
    this.renderer.setSize(w, h, false);
    this.camera.aspect = w / h;
    this.camera.updateProjectionMatrix();
    this.lastW = w;
    this.lastH = h;
    this.tires.puffs.material.uniforms.scale.value = h * this.renderer.getPixelRatio();
  }
  preview(color, time) {
    if (this.previewColor !== color) {
      if (this.displayRig) this.garage.remove(this.displayRig.root);
      this.displayRig = buggy(color);
      this.garage.add(this.displayRig.root);
      this.previewColor = color;
    }
    this.resize();
    const a = 0.86 + Math.sin(time * 0.22) * 0.32;
    this.camera.fov = 39;
    this.camera.updateProjectionMatrix();
    const zoom = Math.max(1, 1.2 / this.camera.aspect);
    this.camera.position.set(Math.sin(a) * 7.6 * zoom, 3.25 * zoom, Math.cos(a) * 7.6 * zoom);
    this.camera.lookAt(0, 1.13, 0);
    this.renderer.render(this.garage, this.camera);
  }
  setQuality(quality) {
    this.quality = quality;
    this.renderer.shadowMap.enabled = quality !== 'performance';
    const ratio =
      quality === 'performance' ? Math.min(devicePixelRatio, 0.85) : Math.min(devicePixelRatio, 1.55);
    this.renderer.setPixelRatio(ratio);
    this.lastW = 0;
  }
  loadMap(map) {
    if (this.world?.mapId === map.id) return;
    if (this.world) this.scene.remove(this.world);
    if (!this.worlds.has(map.id)) {
      const group = new T.Group();
      group.mapId = map.id;
      const yAt = (x, z) => roadHeight(map, x, z);
      const art = createLandscape(group, map);
      group.userData.art = art;
      dressDistrict(group,map,roadHeight,art.weathered);
      art.ready=Promise.all([art.ready,dressField(group,map,roadHeight)]);
      group.userData.surface = addSurfaces(group, map, yAt, art.sky);
      group.userData.weather = atmosphere(group, map);
      this.worlds.set(map.id, group);
    }
    this.world = this.worlds.get(map.id);
    this.scene.add(this.world);
    const art = this.world.userData.art;
    this.scene.background = art.sky;
    this.scene.backgroundIntensity = map.id === 'relay' ? 0.78 : 0.73;
    this.scene.environment = art.environment;
    this.scene.environmentIntensity = map.id === 'port' ? 0.85 : 1;
    this.scene.fog = new T.FogExp2(map.haze, map.id === 'relay' ? .00112 : .00078);
  }
  reset(m, color) {
    this.loadMap(m.map);
    this.map = m.map;
    this.tires.reset();
    const yAt = (x, z) => roadHeight(m.map, x, z);
    this.rigs.forEach((v) => this.scene.remove(v.root));
    this.rigs = [];
    this.particles = [];
    for (const r of m.rigs) {
      const model = buggy(r.id ? rivalColors[r.id - 1] : color, r.id ? String(r.id + 10) : '07');
      this.scene.add(model.root);
      this.rigs.push(model);
    }
    for (const s of m.supplies.slice(this.beacons.length)) {
        const group = new T.Group(),
          mat = new T.SpriteMaterial({ map: this.badges[s.type], transparent: true, depthWrite: false });
        const badge = new T.Sprite(mat);
        badge.scale.set(1.75, 1.75, 1);
        badge.position.y = 3.1;
        group.add(badge);
        const ring = new T.Mesh(
          new T.RingGeometry(1.07, 1.12, 40),
          new T.MeshBasicMaterial({
            color: s.type === 'repair' ? 0x9cf3af : 0x71e2db,
            side: T.DoubleSide,
          }),
        );
        ring.rotation.x = -Math.PI / 2;
        ring.position.y = 0.09;
        group.add(ring);
        const kit = new Parts();
        kit.panel('#393e3b', [0, 0.36, 0], [1.28, 0.65, 0.9]);
        kit.panel('#878477', [0, 0.72, 0], [1.33, 0.13, 0.94]);
        for (const x of [-0.47, 0.47]) kit.box('#333735', [x, 0.46, 0], [0.12, 0.66, 0.94]);
        kit.box(s.type === 'repair' ? '#a2ce89' : '#65afbb', [0, 0.79, 0], [0.25, 0.023, 0.68]);
        if (s.type === 'repair') kit.box('#a2ce89', [0, 0.8, 0], [0.7, 0.025, 0.22]);
        const crate = kit.mesh();
        crate.castShadow = crate.receiveShadow = true;
        group.add(crate);
        group.position.set(s.x, yAt(s.x, s.z), s.z);
        this.scene.add(group);
        this.beacons.push(group);
      }
    this.beacons.forEach((beacon, i) => {
      const supply = m.supplies[i];
      beacon.visible=!!supply;
      if(!supply)return;
      beacon.position.set(supply.x, yAt(supply.x, supply.z), supply.z);
    });
    this.snap = true;
    this.camera.fov = 61;
    this.camera.updateProjectionMatrix();
    return this.world.userData.art.ready;
  }
  emit(event) {
    if (!['out', 'impact', 'supply', 'ram'].includes(event.type)) return;
    const count = event.type === 'out' ? 29 : 7;
    for (let i = 0; i < count; i++) {
      const a = Math.random() * TAU,
        speed = 2 + Math.random() * (count > 10 ? 12 : 4);
      this.particle(
        event.x,
        roadHeight(this.map, event.x, event.z) + 1,
        event.z,
        Math.sin(a) * speed,
        2 + Math.random() * 6,
        Math.cos(a) * speed,
        0.2 + Math.random() * 0.35,
        event.type === 'supply' ? '#a4ece4' : i % 3 ? '#ff9c40' : '#534a43',
        0.34 + Math.random() * 0.5,
      );
    }
  }
  particle(x, y, z, dx, dy, dz, size, color, life) {
    if (this.particles.length < 250)
      this.particles.push({ x, y, z, dx, dy, dz, size, color, life, start: life });
  }
  draw(m, dt) {
    this.resize();
    const player = m.rigs[0],
      yAt = (x, z) => roadHeight(m.map, x, z);
    const { sun, direction } = this.world.userData.art;
    const ax = Math.round(player.x * 2) / 2,
      az = Math.round(player.z * 2) / 2;
    sun.target.position.set(ax, 0, az);
    sun.position.copy(direction).multiplyScalar(145).add(sun.target.position);
    this.tires.update(m, dt);
    let shadows = 0;

    m.rigs.forEach((r, i) => {
      const model = this.rigs[i],
        root = model.root;
      root.visible = r.alive;
      if (!r.alive) return;
      const ground = yAt(r.x, r.z);
      root.position.set(r.x, ground + 0.06, r.z);
      root.rotation.y = r.yaw;
      const sn = Math.sin(r.yaw),
        cs = Math.cos(r.yaw);
      const heights = model.heights;
      for (let k = 0; k < model.wheels.length; k++) {
        const w = model.wheels[k],
          lx = w.pivot.position.x,
          lz = w.pivot.position.z;
        heights[k] = yAt(r.x + cs * lx + sn * lz, r.z - sn * lx + cs * lz);
        w.pivot.position.y = 0.73 + heights[k] - ground;
        w.tire.rotation.x += ((r.vx * sn + r.vz * cs) * dt) / 0.73;
        if (w.front) w.pivot.rotation.y = r.steer * 0.35;
      }
      const pitch = Math.atan2((heights[0] + heights[1] - heights[2] - heights[3]) * 0.5, 2.8);
      const roll = Math.atan2((heights[1] + heights[3] - heights[0] - heights[2]) * 0.5, 2.64);
      const acceleration = clamp(r.acceleration || 0, -26, 32);
      const lateral = r.vx * cs - r.vz * sn;
      const settle = this.snap ? 1 : 1 - Math.exp(-8 * dt);
      model.body.rotation.x += (pitch - acceleration * 0.0022 - model.body.rotation.x) * settle;
      model.body.rotation.z +=
        (roll + r.steer * clamp(r.speed / 32, -1, 1) * 0.078 + lateral * 0.003 - model.body.rotation.z) *
        settle;
      model.body.position.y = (heights[0] + heights[1] + heights[2] + heights[3]) * 0.25 - ground;
      model.updateFinish(r.braking, i === 0 || Math.hypot(r.x - player.x, r.z - player.z) < 42);
      instance(this.shadows, shadows++, [r.x, ground + 0.066, r.z], [4.9, 1, 6.3], r.yaw);
    });
    this.shadows.count = shadows;
    this.shadows.instanceMatrix.needsUpdate = true;
    this.beacons.forEach((g, i) => {
      g.visible = !!m.supplies[i] && m.supplies[i].wait <= 0;
      if(!g.visible)return;
      const dx = g.position.x - player.x,
        dz = g.position.z - player.z,
        dist = Math.hypot(dx, dz);
      const marker = g.children[0];
      marker.visible =
        dist > 4 && (dist > 13 || dx * Math.sin(player.yaw) + dz * Math.cos(player.yaw) > 0);
      marker.scale.setScalar(Math.min(1.65, 0.78 + dist * 0.045));
      g.children[2].visible = dist > 2.6;
      g.children[0].position.y = 2.35 + Math.sin(m.time * 2.2 + i) * 0.12;
    });
    this.world.userData.surface.uniforms.t.value = m.time;
    if (this.world.userData.weather) {
      this.world.userData.weather.t.value = m.time;
      this.world.userData.weather.anchor.value.set(player.x, 6, player.z);
    }
    this.wall.position.set(m.zone.x, 5, m.zone.z);
    this.wall.scale.set(m.zone.radius, 1, m.zone.radius);
    this.wall.material.uniforms.t.value = m.time;
    this.pulses.count = Math.min(m.shots.length, 100);
    m.shots
      .slice(0, 100)
      .forEach((s, i) =>
        instance(
          this.pulses,
          i,
          [s.x, yAt(s.x, s.z) + 1.24, s.z],
          [0.19, 0.19, 1.18],
          Math.atan2(s.dx, s.dz),
        ),
      );
    this.pulses.instanceMatrix.needsUpdate = true;
    this.particles = this.particles.filter((p) => p.life > 0);
    this.particles.forEach((p, i) => {
      p.life -= dt;
      p.x += p.dx * dt;
      p.y += p.dy * dt;
      p.z += p.dz * dt;
      p.dy -= 2.6 * dt;
      const size = p.size * Math.max(0.08, p.life / p.start);
      instance(this.debris, i, [p.x, p.y, p.z], [size, size, size]);
      this.debris.setColorAt(i, new T.Color(p.color));
    });
    this.debris.count = this.particles.length;
    this.debris.instanceMatrix.needsUpdate = true;
    if (this.debris.instanceColor) this.debris.instanceColor.needsUpdate = true;
    const sx = Math.sin(player.yaw),
      cz = Math.cos(player.yaw),
      g = yAt(player.x, player.z);
    const chase = 7.8 + Math.min(2.2, Math.abs(player.speed) * 0.047);
    target.set(player.x - sx * chase, g + 3.7, player.z - cz * chase);
    look.set(player.x + sx * 8, g + 1.4, player.z + cz * 8);
    const smoothing = this.snap ? 1 : 1 - Math.exp(-8 * dt);
    let safeFraction = 1;
    for (const rock of m.map.rocks) {
      const dx = rock.x - player.x,
        dz = rock.z - player.z,
        back = -sx * dx - cz * dz,
        side = dx * cz - dz * sx;
      if (back > 0 && back < chase + rock.r && Math.abs(side) < rock.r + 1.4) {
        const entry = back - Math.sqrt(Math.max(0, (rock.r + 1.4) ** 2 - side ** 2));
        safeFraction = Math.min(safeFraction, clamp(entry / chase, 0.25, 1));
      }
    }
    if (safeFraction < 1)
      target.set(
        player.x - sx * chase * safeFraction,
        g + 3.7 + (1 - safeFraction) * 2.4,
        player.z - cz * chase * safeFraction,
      );
    if (this.hoodView) {
      target.set(player.x + sx * 0.72, g + 1.99, player.z + cz * 0.72);
      look.set(
        player.x + sx * 28,
        g + 2.35 + 28 * Math.tan(-this.rigs[0].body.rotation.x) * 0.48,
        player.z + cz * 28,
      );
    }
    this.camera.position.lerp(target, this.hoodView ? 1 : smoothing);
    this.cameraAim.lerp(look, this.snap ? 1 : 1 - Math.exp(-12 * dt));
    this.camera.lookAt(this.cameraAim);
    this.snap = false;
    this.camera.fov +=
      ((this.hoodView ? 72 : 59) + (player.boost ? 6 : 0) - this.camera.fov) * smoothing;
    this.camera.updateProjectionMatrix();
    this.renderer.render(this.scene, this.camera);
    const aimX = player.x + sx * 48,
      aimZ = player.z + cz * 48;
    target.set(aimX, yAt(aimX, aimZ) + 1.22, aimZ).project(this.camera);
    return { x: (target.x + 1) * 50, y: (1 - target.y) * 50 };
  }
  contacts(m) {
    const p = m.rigs[0],
      contacts = [];
    for (const rig of m.rigs.slice(1)) {
      const range = Math.hypot(rig.x - p.x, rig.z - p.z);
      if (!rig.alive || range > 85 || !hasSight(p, rig, m.map.rocks)) continue;
      target.set(rig.x, roadHeight(m.map, rig.x, rig.z) + 3.4, rig.z).project(this.camera);
      if (target.z < 0 || target.z > 1 || Math.abs(target.x) > 0.93 || Math.abs(target.y) > 0.83)
        continue;
      contacts.push({
        name: rig.name,
        range,
        x: (1 + target.x) * 50,
        y: (1 - target.y) * 50,
        hull: rig.hull,
      });
    }
    return contacts.sort((a, b) => a.range - b.range).slice(0, 3);
  }
}
