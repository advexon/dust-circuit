import {OPEN_RADIUS,DISTRICTS} from './districts.js';
import { roadGrade } from './topography.js';
import { getMap, LEVELS, patchAt } from './maps.js';
export const STEP = 1 / 60;
export const LIMIT = 995;
export const COUNT = 12;
export const TAU = Math.PI * 2;
export const clamp = (value, min, max) => Math.min(max, Math.max(min, value));
const wrap = (a) => Math.atan2(Math.sin(a), Math.cos(a));
const distance = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);
export const IDLE = Object.freeze({ throttle: 0, steer: 0, boost: false, brake: false, fire: false });
export const LIVERIES = [
  { name: 'Signal Orange', color: '#ee5426' },
  { name: 'Glacier Blue', color: '#40b4c4' },
  { name: 'Sulfur Yellow', color: '#e8b935' },
  { name: 'Chalk White', color: '#e5e0d1' },
];
const NAMES = [
  'RIG 07',
  'Sidewinder',
  'Dust Devil',
  'Copperhead',
  'Switchback',
  'Grit',
  'Redline',
  'Drifter',
  'Scorch',
  'Jackal',
  'Vandal',
  'Outrider',
];
export function randomSource(seed) {
  let value = seed >>> 0;
  return () => {
    value = (Math.imul(1664525, value) + 1013904223) >>> 0;
    return value / 4294967296;
  };
}

export const ROCKS = getMap('cinder').rocks;

const PHASES = [
  [18, OPEN_RADIUS, 1.6],
  [30, 630, 2.2],
  [16, 630, 2.4],
  [29, 395, 3],
  [13, 395, 3.4],
  [27, 195, 4.1],
  [10, 195, 4.7],
  [21, 62, 5.6],
  [7, 62, 6.6],
  [18, 0, 9],
];
export function zoneAt(time, destination = { x: 0, z: 0 }) {
  let radius = OPEN_RADIUS,
    t = time;
  for (let i = 0; i < PHASES.length; i++) {
    const [duration, next, damage] = PHASES[i];
    if (t < duration) {
      const current = radius + ((next - radius) * t) / duration;
      const forecast = next === radius ? PHASES[i + 1][1] : next;
      return {
        radius: current,
        x: destination.x * (1 - current / OPEN_RADIUS),
        z: destination.z * (1 - current / OPEN_RADIUS),
        nextRadius: forecast,
        nextX: destination.x * (1 - forecast / OPEN_RADIUS),
        nextZ: destination.z * (1 - forecast / OPEN_RADIUS),
        closing: next < radius,
        remaining: duration - t,
        phase: Math.floor(i / 2) + 1,
        damage,
        final: false,
      };
    }
    t -= duration;
    radius = next;
  }
  return {
    radius: 0,
    x: destination.x,
    z: destination.z,
    nextRadius: 0,
    nextX: destination.x,
    nextZ: destination.z,
    closing: true,
    remaining: 0,
    phase: 5,
    damage: 32,
    final: true,
  };
}

export function createMatch(seed = Date.now(), mapId = 'cinder', difficulty = 'sport') {
  const random = randomSource(seed),
    map = getMap(mapId);
  const [x, z] = map.pockets[Math.floor(random() * map.pockets.length)];
  const destination = { x, z };
  const occupied = [];
  const rigs = Array.from({ length: COUNT }, (_, id) => {
    const a = (id / COUNT) * TAU + (id ? (random() - 0.5) * 0.13 : 0);
    let radius = id ? 580 + random()*176 : 700;
    const spawn = () => ({x:Math.sin(a)*radius,z:Math.cos(a)*radius});
    let position=spawn();
    if(id===0){
      const [,x,z]=map.district.sites[0];
      const heading=DISTRICTS[map.id].angle*Math.PI/180;
      position={x:x-54*Math.cos(heading),z:z-54*Math.sin(heading)};
    }
    while(map.rocks.some(o=>distance(position,o)<o.r+5) || occupied.some(p=>distance(position,p)<12)){
      radius+=3;
      position=spawn();
    }
    occupied.push(position);
    return {
      id,
      name: NAMES[id],
      ...position,
      yaw: id ? a + Math.PI : Math.PI/2-DISTRICTS[map.id].angle*Math.PI/180,
      speed: 0,
      vx: 0,
      vz: 0,
      steer: 0,
      hull: 100,
      charge: 100,
      alive: true,
      boost: false,
      kills: 0,
      cooldown: 0.5,
      hit: 0,
      decision: 0,
      shotsFired: 0,
      hits: 0,
      surface: null,
      ramReady: 0,
      routeTime: 0,
      routeYaw: 0,
      movementCheck: 1.4,
      checkX: position.x,
      checkZ: position.z,
      recovery: 0,
      target: -1,
      sightTime: 0,
      evadeUntil: 0,
      evadeReady: 0,
      orbit: random() > 0.5 ? 1 : -1,
      aiPhase: random() * TAU,
      boostLock: false,
    };
  });
  return {
    rigs,
    map,
    destination,
    difficulty: Object.hasOwn(LEVELS, difficulty) ? difficulty : 'sport',
    live: COUNT,
    time: 0,
    zone: zoneAt(0, destination),
    shots: [],
    events: [],
    supplies: map.supplies.map(([x, z], i) => ({ x, z, type: i % 2 ? 'energy' : 'repair', wait: 0 })),
    result: null,
    random,
  };
}

export function damage(match, rig, amount, owner = -1, source = owner < 0 ? 'storm' : 'pulse') {
  if (!rig.alive || match.result || match.live <= 1) return;
  rig.hull = Math.max(0, rig.hull - amount);
  if (owner >= 0) rig.hit = 0.19;
  if (rig.hull > 0) return;
  const placement = match.live--;
  rig.alive = false;
  if (owner >= 0 && owner !== rig.id) match.rigs[owner].kills++;
  match.events.push({ type: 'out', x: rig.x, z: rig.z, id: rig.id, owner, source });
  if (rig.id === 0)
    match.result = { place: placement, kills: rig.kills, time: match.time, cause: owner, source };
  else if (match.live === 1)
    match.result = { place: 1, kills: match.rigs[0].kills, time: match.time, cause: null };
}

// Earliest point at which the moving pulse touches a collision circle.
function segmentHit(x, z, dx, dz, other, r) {
  const sx = x - other.x,
    sz = z - other.z;
  const a = dx * dx + dz * dz,
    b = sx * dx + sz * dz,
    c = sx * sx + sz * sz - r * r;
  if (c <= 0) return 0;
  const d = b * b - a * c;
  if (d < 0 || a === 0) return Infinity;
  const t = (-b - Math.sqrt(d)) / a;
  return t >= 0 && t <= 1 ? t : Infinity;
}

// Cover is fixed for a round. Each cell includes every obstacle within a 70 m margin.
const obstacleGrids = new WeakMap();
function localCover(rocks,x,z){
  if(rocks.length<60) return rocks;
  let grid=obstacleGrids.get(rocks);
  if(!grid){grid=new Map();obstacleGrids.set(rocks,grid);}
  const i=Math.floor(x/80),j=Math.floor(z/80),key=(i+40)*128+j+40;
  let list=grid.get(key);
  if(!list){
    list=rocks.filter(o=>Math.abs(o.x-(i+.5)*80)<110+o.r && Math.abs(o.z-(j+.5)*80)<110+o.r);
    grid.set(key,list);
  }
  return list;
}

export function hasSight(a, b, rocks = ROCKS) {
  const candidates=Math.max(Math.abs(a.x-b.x),Math.abs(a.z-b.z))<69?localCover(rocks,a.x,a.z):rocks;
  return !candidates.some((rock) => segmentHit(a.x, a.z, b.x - a.x, b.z - a.z, rock, rock.r) < Infinity);
}

function fire(m, rig) {
  let angle = rig.yaw;
  const level = LEVELS[m.difficulty];
  let best = rig.id === 0 ? 0.16 : 0.16 - level.aim * 0.5;
  const targets = rig.id === 0 ? m.rigs : [m.rigs[rig.target]];
  for (const target of targets) {
    if (!target) continue;
    if (!target.alive || target === rig || distance(rig, target) > 66) continue;
    const travel = (distance(rig, target) / 95) * (rig.id ? level.lead : 0.78);
    const aim = Math.atan2(target.x + target.vx * travel - rig.x, target.z + target.vz * travel - rig.z);
    const error = Math.abs(wrap(aim - rig.yaw));
    if (error < best && hasSight(rig, target, m.map.rocks)) {
      angle = aim;
      best = error;
    }
  }
  if (rig.id) angle += level.aim * Math.sin(3.2 * m.time + rig.aiPhase);
  const dx = Math.sin(angle),
    dz = Math.cos(angle);
  m.shots.push({
    x: rig.x + dx * 3,
    z: rig.z + dz * 3,
    dx: dx * 95,
    dz: dz * 95,
    owner: rig.id,
    life: 0.86,
  });
  rig.signal = m.time + 2.2;
  rig.shotsFired++;
  rig.cooldown = rig.id ? LEVELS[m.difficulty].interval + m.random() * 0.12 : 0.245;
  m.events.push({ type: 'pulse', x: rig.x, z: rig.z, id: rig.id });
}

// Select a short drivable segment, preserving the current side when detouring around cover.
function routeHeading(m, rig, desired) {
  const reach = 14 + Math.abs(rig.speed) * 0.66;
  let best = desired,
    low = Infinity;
  for (const offset of [0, 0.58, -0.58, 1.03, -1.03, 1.52, -1.52, 2.12, -2.12]) {
    const angle = desired + offset,
      dx = Math.sin(angle) * reach,
      dz = Math.cos(angle) * reach;
    let score = Math.abs(offset) * 2 + 0.36 * Math.abs(wrap(angle - rig.routeYaw));
    for (const o of localCover(m.map.rocks,rig.x,rig.z)) {
      if ((o.x - rig.x) ** 2 + (o.z - rig.z) ** 2 > (reach + o.r + 4) ** 2) continue;
      // The extra planning margin includes drivable ground. A tangent or an
      // outward departure from that margin is a valid way out of contact.
      if ((rig.x - o.x) * dx + (rig.z - o.z) * dz >= 0) continue;
      const hit = segmentHit(rig.x, rig.z, dx, dz, o, o.r + 2.7);
      if (hit < Infinity) score += 6 + 12 * (1 - hit);
    }
    if (Math.hypot(rig.x + dx, rig.z + dz) > LIMIT - 1.7) score += 7;
    if (
      m.map.terrain.damage &&
      (patchAt(m.map, rig.x + dx, rig.z + dz) || patchAt(m.map, rig.x + dx * 0.5, rig.z + dz * 0.5))
    )
      score += 4.7;
    if (score < low) {
      low = score;
      best = angle;
    }
    if (offset === 0 && score < 1.1) break;
  }
  return best;
}
function canReverse(m, rig) {
  const dx = -Math.sin(rig.yaw) * 9,
    dz = -Math.cos(rig.yaw) * 9;
  const x = rig.x + dx,
    z = rig.z + dz;
  if (Math.hypot(x, z) > LIMIT || Math.hypot(x - m.zone.x, z - m.zone.z) > m.zone.radius) return false;
  if (m.map.terrain.damage && patchAt(m.map, x, z)) return false;
  if (
    m.rigs.some(
      (r) =>
        r !== rig &&
        r.alive &&
        (r.x - rig.x) * dx + (r.z - rig.z) * dz > 0 &&
        segmentHit(rig.x, rig.z, dx, dz, r, 3.5) < Infinity,
    )
  )
    return false;
  return !localCover(m.map.rocks,rig.x,rig.z).some((rock) => segmentHit(rig.x, rig.z, dx, dz, rock, rock.r + 1.7) < Infinity);
}
export function botControls(m, rig, dt) {
  const level = LEVELS[m.difficulty];
  rig.decision -= dt;
  rig.routeTime -= dt;
  rig.movementCheck -= dt;
  if (rig.movementCheck <= 0) {
    if (m.time > 2 && Math.hypot(rig.x - rig.checkX, rig.z - rig.checkZ) < 1.8 && rig.recovery <= 0) {
      rig.recovery = 0.86;
      rig.orbit *= -1;
    }
    rig.checkX = rig.x;
    rig.checkZ = rig.z;
    rig.movementCheck = 1.3;
  }
  if (rig.recovery > 0) {
    rig.recovery -= dt;
    rig.routeTime = 0;
    rig.sightTime = 0;
    return { ...IDLE, throttle: -1, steer: rig.orbit * 0.8 };
  }
  if (rig.decision <= 0 || !m.rigs[rig.target]?.alive) {
    rig.decision = level.reaction * (0.8 + m.random() * 0.4);
    const previous = rig.target;
    let target = -1;
    let best = Infinity;
    for (const other of m.rigs) {
      if (other === rig || !other.alive) continue;
      const range = distance(rig, other);
      const score =
        range +
        (hasSight(rig, other, m.map.rocks) ? 0 : 28) +
        (other.id === rig.target ? -5 : 0) +
        other.hull * 0.045;
      if (score < best) {
        best = score;
        target = other.id;
      }
    }
    rig.target = target;
    if (target !== previous) rig.sightTime = 0;
  }
  const enemy = m.rigs[rig.target];
  if (!enemy) return IDLE;
  const range = distance(rig, enemy),
    travel = (Math.min(range, 70) / 95) * level.lead;
  const aim = Math.atan2(enemy.x + enemy.vx * travel - rig.x, enemy.z + enemy.vz * travel - rig.z);
  const aimError = Math.abs(wrap(aim - rig.yaw));
  const tracking = range < 71 && aimError < 0.36 && hasSight(rig, enemy, m.map.rocks);
  rig.sightTime = tracking ? rig.sightTime + dt : 0;
  const canFire = m.time > 2 && aimError < 0.19 && rig.sightTime >= level.acquire;
  const zone = m.zone;
  const exposed = Math.hypot(rig.x - zone.x, rig.z - zone.z) > Math.max(4, zone.radius - 7);
  const rotate =
    exposed ||
    ((zone.closing || zone.remaining < 5) &&
      Math.hypot(rig.x - zone.nextX, rig.z - zone.nextZ) > zone.nextRadius + 8);
  let desired = aim,
    repair = null,
    evading = false;
  if (rotate) desired = Math.atan2(zone.nextX - rig.x, zone.nextZ - rig.z);
  else {
    if (rig.hull < 64) {
      let best = 46;
      for (const s of m.supplies) {
        if (
          s.type !== 'repair' ||
          s.wait > 0 ||
          Math.hypot(s.x - zone.x, s.z - zone.z) > zone.radius - 2
        )
          continue;
        const cost = distance(s, rig) + (hasSight(rig, s, m.map.rocks) ? 0 : 14);
        if (cost < best) {
          best = cost;
          repair = s;
        }
      }
    }
    if (!repair && level.evadeSeconds > 0 && range < 55) {
      if (rig.hit > 0 && m.time >= rig.evadeReady) {
        rig.evadeUntil = m.time + level.evadeSeconds;
        rig.evadeReady = rig.evadeUntil + 2.2;
        rig.routeTime = 0;
      }
      evading = m.time < rig.evadeUntil;
    }
    if (!repair && !evading && tracking && range < level.retreatRange && canReverse(m, rig)) {
      // Brake an oncoming pass, then steer in reverse to keep the rival in view.
      return {
        ...IDLE,
        throttle: -1,
        steer: clamp(wrap(aim - rig.yaw) * (rig.speed < 0 ? -1.9 : 1.9), -1, 1),
        fire: canFire,
      };
    }
    if (repair) desired = Math.atan2(repair.x - rig.x, repair.z - rig.z);
    else if (evading) desired = aim + rig.orbit * 1.45;
    else if (range < 12) desired += rig.orbit * 1.65;
    else desired += level.aim * Math.sin(m.time * 1.7 + rig.aiPhase);
  }
  if (rig.routeTime <= 0) {
    rig.routeYaw = routeHeading(m, rig, desired);
    rig.routeTime = 0.13;
  }
  const error = wrap(rig.routeYaw - rig.yaw);
  // Ease off to hold a clear firing lane. Close passes still need enough speed to turn out.
  const cruise =
    rotate || repair || evading || range > 43 ? level.speed : range < 12 ? 13 : level.attackSpeed;
  return {
    steer: clamp(error * 1.9, -1, 1),
    throttle: rig.speed < cruise ? 1 : 0,
    brake: Math.abs(error) > 1.13,
    boost: (exposed || evading || (range > 56 && rig.charge > 80)) && Math.abs(error) < 0.27,
    fire: canFire,
  };
}

function slideAlong(r, nx, nz) {
  const inward = r.vx * nx + r.vz * nz;
  if (inward >= 0) return;
  const before = Math.hypot(r.vx, r.vz);
  r.vx -= nx * inward;
  r.vz -= nz * inward;
  r.speed *= Math.hypot(r.vx, r.vz) / before;
}

function constrainRig(r, rocks, safeX, safeZ) {
  // Adjoining rocks can push a rig back inside an earlier contact. Retry the
  // projection locally, then keep the last legal position in a tight corner.
  for (let pass = 0; pass < 4; pass++) {
    let corrected = false;
    for (const rock of localCover(rocks,r.x,r.z)) {
      const d = distance(r, rock),
        edge = rock.r + 1.7;
      if (d >= edge - 0.000001) continue;
      const nx = d ? (r.x - rock.x) / d : -Math.sin(r.yaw);
      const nz = d ? (r.z - rock.z) / d : -Math.cos(r.yaw);
      r.x = rock.x + nx * edge;
      r.z = rock.z + nz * edge;
      slideAlong(r, nx, nz);
      corrected = true;
    }
    const radius = Math.hypot(r.x, r.z);
    if (radius > LIMIT + 0.000001) {
      const nx = r.x / radius,
        nz = r.z / radius;
      r.x = nx * LIMIT;
      r.z = nz * LIMIT;
      slideAlong(r, -nx, -nz);
      corrected = true;
    }
    if (!corrected) return;
  }
  if (rocks.some((rock) => distance(r, rock) < rock.r + 1.7 - 0.000001)) {
    r.x = safeX;
    r.z = safeZ;
  }
}

function drive(m, r, c, dt) {
  const previousSpeed = r.speed;
  r.braking = c.brake || (c.throttle < 0 && previousSpeed > 0.8);
  r.cooldown -= dt;
  r.surface = patchAt(m.map, r.x, r.z) ? m.map.surface : null;
  const road = r.surface ? m.map.terrain : null;
  r.hit = Math.max(0, r.hit - dt);
  r.steer = c.steer;
  if (!c.boost || r.charge > 24) r.boostLock = false;
  r.boost = c.boost && c.throttle > 0 && !r.boostLock && r.charge > 0;
  r.charge = clamp(r.charge + (r.boost ? -25 : 10) * dt, 0, 100);
  if (r.charge === 0) r.boostLock = true;
  let accel =
    c.throttle > 0
      ? r.speed < 0
        ? 44
        : r.boost
          ? 42
          : 24
      : c.throttle < 0
        ? r.speed > 0
          ? -48
          : -15
        : 0;
  if (c.throttle || Math.abs(r.speed) > 1) accel -= 9.81 * roadGrade(m.map, r.x, r.z, r.yaw);
  accel -= r.speed * ((c.brake ? 1.65 : c.throttle ? 0.72 : 0.88) + (road?.drag ?? 0));
  r.speed = clamp(r.speed + accel * dt, -10, r.boost ? 46 : Math.max(31, r.speed - 14 * dt));
  const steering =
    clamp(Math.abs(r.speed) / 5, 0, 1) * (c.brake ? 2.65 : 1.73) * (1 - (0.24 * Math.abs(r.speed)) / 46);
  r.yaw = wrap(r.yaw + c.steer * steering * Math.sign(r.speed) * dt);
  const grip = 1 - Math.exp(-(c.brake ? 3.9 : 7.8) * (road?.grip ?? 1) * dt);
  r.vx += (Math.sin(r.yaw) * r.speed - r.vx) * grip;
  r.vz += (Math.cos(r.yaw) * r.speed - r.vz) * grip;
  const startX = r.x,
    startZ = r.z;
  r.x += r.vx * dt;
  r.z += r.vz * dt;
  constrainRig(r, m.map.rocks, startX, startZ);
  r.acceleration = (r.speed - previousSpeed) / dt;
  if (c.fire && r.cooldown <= 0) fire(m, r);
}

function advanceShots(m, dt) {
  m.shots = m.shots.filter((shot) => {
    if (m.result) return true;
    const dx = shot.dx * dt,
      dz = shot.dz * dt;
    let first = Infinity,
      victim = null;
    for (const rock of localCover(m.map.rocks,shot.x,shot.z))
      first = Math.min(first, segmentHit(shot.x, shot.z, dx, dz, rock, rock.r));
    for (const target of m.rigs) {
      if (!target.alive || target.id === shot.owner) continue;
      const hit = segmentHit(shot.x, shot.z, dx, dz, target, 2.05);
      if (hit < first) {
        first = hit;
        victim = target;
      }
    }
    if (first !== Infinity) {
      const x = shot.x + dx * first,
        z = shot.z + dz * first;
      m.events.push({ type: 'impact', x, z, id: victim?.id, owner: shot.owner });
      if (victim) {
        m.rigs[shot.owner].hits++;
        damage(m, victim, shot.owner === 0 ? 19 : 12, shot.owner);
      }
      return false;
    }
    shot.x += dx;
    shot.z += dz;
    shot.life -= dt;
    return shot.life > 0;
  });
}

export function advance(m, controls = IDLE, dt = STEP) {
  if (m.result) return;
  m.events.length = 0;
  m.time += dt;
  m.zone = zoneAt(m.time, m.destination);
  for (const s of m.supplies) s.wait = Math.max(0, s.wait - dt);
  const knockouts = [];
  for (const rig of m.rigs) {
    if (!rig.alive) continue;
    drive(m, rig, rig.id ? botControls(m, rig, dt) : controls, dt);
    for (const s of m.supplies) {
      if (s.wait > 0 || distance(s, rig) > 3.6) continue;
      const field = s.type === 'repair' ? 'hull' : 'charge';
      if (rig[field] > 99) continue;
      rig[field] = Math.min(100, rig[field] + (field === 'hull' ? 38 : 65));
      s.wait = 19;
      m.events.push({ type: 'supply', supply: s.type, id: rig.id, x: s.x, z: s.z });
    }
    const range = Math.hypot(rig.x - m.zone.x, rig.z - m.zone.z);
    const heat = rig.surface ? m.map.terrain.damage : 0;
    const storm = m.zone.final || range > m.zone.radius ? m.zone.damage : 0;
    const rate = heat + storm;
    if (rate > 0) {
      const loss = rate * dt;
      if (loss >= rig.hull) {
        knockouts.push({ rig, range, after: rig.hull / rate, source: heat >= storm ? 'heat' : 'storm' });
      } else damage(m, rig, loss);
    }
  }
  // Resolve simultaneous ring and vent losses by survival time within the
  // physics step. If tied, the buggy closer to safety stays in longer.
  knockouts.sort((a, b) => a.after - b.after || b.range - a.range || a.rig.kills - b.rig.kills);
  for (const { rig, source } of knockouts) {
    damage(m, rig, rig.hull, -1, source);
    if (m.result) return;
  }
  for (let a = 0; a < m.rigs.length; a++)
    for (let b = a + 1; b < m.rigs.length; b++) {
      const v = m.rigs[a],
        w = m.rigs[b];
      if (!v.alive || !w.alive) continue;
      const d = distance(v, w);
      if (d >= 3.5) continue;
      const nx = d ? (v.x - w.x) / d : 1,
        nz = d ? (v.z - w.z) / d : 0,
        push = (3.5 - d) * 0.5;
      const startVX = v.x,
        startVZ = v.z,
        startWX = w.x,
        startWZ = w.z;
      v.x += nx * push;
      v.z += nz * push;
      w.x -= nx * push;
      w.z -= nz * push;
      const closing = (v.vx - w.vx) * nx + (v.vz - w.vz) * nz;
      if (closing < -18 && m.time >= v.ramReady && m.time >= w.ramReady) {
        const towardW = -(v.vx * nx + v.vz * nz),
          towardV = w.vx * nx + w.vz * nz;
        const striker = towardW >= towardV ? v : w,
          victim = striker === v ? w : v;
        const impact = clamp((-closing - 12) * 0.85, 4, 28);
        v.ramReady = w.ramReady = m.time + 1.1;
        damage(m, victim, impact, striker.id, 'ram');
        damage(m, striker, impact * 0.36, victim.id, 'ram');
        m.events.push({ type: 'ram', id: victim.id, owner: striker.id, x: victim.x, z: victim.z });
      }
      if (closing < 0) {
        v.vx -= nx * closing * 0.5;
        v.vz -= nz * closing * 0.5;
        w.vx += nx * closing * 0.5;
        w.vz += nz * closing * 0.5;
      }
      // When cover absorbs one rig's half of the separation, give the free rig
      // the remaining displacement. Keep both positions legal after the shove.
      const wx = w.x,
        wz = w.z;
      constrainRig(w, m.map.rocks, startWX, startWZ);
      const blocked = Math.max(0, (w.x - wx) * nx + (w.z - wz) * nz);
      v.x += nx * blocked;
      v.z += nz * blocked;
      const vx = v.x,
        vz = v.z;
      constrainRig(v, m.map.rocks, startVX, startVZ);
      const transfer = Math.max(0, (vx - v.x) * nx + (vz - v.z) * nz);
      if (transfer > 0) {
        const safeX = w.x,
          safeZ = w.z;
        w.x -= nx * transfer;
        w.z -= nz * transfer;
        constrainRig(w, m.map.rocks, safeX, safeZ);
      }
    }
  advanceShots(m, dt);
  if (!m.result && m.live === 1)
    m.result = { place: 1, kills: m.rigs[0].kills, time: m.time, cause: null };
}
