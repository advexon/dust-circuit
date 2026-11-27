import { roadHeight, roadGrade } from '../src/topography.js';
import { MAPS } from '../src/maps.js';
import test from 'node:test';
import assert from 'node:assert/strict';
import {
  COUNT,
  IDLE,
  LIMIT,
  ROCKS,
  STEP,
  advance,
  botControls,
  createMatch,
  damage,
  hasSight,
  zoneAt,
} from '../src/simulation.js';

function practice() {
  const m = createMatch(17);
  for (const r of m.rigs.slice(2)) r.alive = false;
  m.live = 2;
  m.supplies = [];
  Object.assign(m.rigs[0], { x: 0, z: 0, yaw: 0, cooldown: 0 });
  Object.assign(m.rigs[1], { x: -112, z: -40 });
  return m;
}
function driveFor(m, seconds, controls) {
  for (let i = 0; i < Math.round(seconds / STEP); i++) advance(m, { ...IDLE, ...controls });
}
test('all seeds start with twelve distinct rigs clear of rocks, walls and other rigs', () => {
  for (let seed = 0; seed < 100; seed++) {
    const m = createMatch(seed);
    assert.equal(m.live, COUNT);
    assert.equal(m.rigs.length, COUNT);
    for (const r of m.rigs) {
      assert.ok(Math.hypot(r.x, r.z) < m.zone.radius);
      assert.ok(ROCKS.every((o) => Math.hypot(o.x - r.x, o.z - r.z) > o.r + 2));
      assert.ok(m.rigs.every((o) => o === r || Math.hypot(o.x - r.x, o.z - r.z) > 6));
    }
  }
});
test('forward, steering, handbrake, reverse and boost change the vehicle state', () => {
  const m = practice(),
    p = m.rigs[0];
  driveFor(m, 1, { throttle: 1, boost: true });
  assert.ok(p.z > 10);
  assert.ok(p.speed > 24);
  assert.ok(p.charge < 80);
  const charge = p.charge;
  driveFor(m, 0.45, { throttle: 0, steer: 1, brake: true });
  assert.ok(p.yaw > 0.3);
  assert.ok(p.speed < 18);
  assert.ok(p.charge > charge);
  driveFor(m, 1.8, { throttle: -1 });
  assert.ok(p.speed < 0);
  const yaw = p.yaw;
  driveFor(m, 0.15, { throttle: -1, steer: 1 });
  assert.ok(p.yaw < yaw);
});
test('collisions separate vehicles and stop penetration into rocks and the perimeter', () => {
  const m = practice(),
    p = m.rigs[0],
    other = m.rigs[1];
  Object.assign(other, { x: 0.5, z: 0 });
  advance(m);
  assert.ok(Math.hypot(p.x - other.x, p.z - other.z) >= 3.499);
  const rock = ROCKS[0];
  Object.assign(p, { x: rock.x + rock.r + 0.3, z: rock.z });
  advance(m);
  assert.ok(Math.hypot(p.x - rock.x, p.z - rock.z) >= rock.r + 1.69);
  Object.assign(p, { x: LIMIT + 2, z: 0 });
  advance(m);
  assert.ok(Math.hypot(p.x, p.z) <= LIMIT + 0.001);
});
test('a forward shot damages an exposed rival, attributes the final hit and resolves once', () => {
  const m = practice(),
    p = m.rigs[0],
    r = m.rigs[1];
  Object.assign(r, { x: 0, z: 10, hull: 19 });
  driveFor(m, 0.15, { fire: true });
  assert.equal(r.hull, 0);
  assert.equal(p.kills, 1);
  assert.deepEqual([m.live, m.result.place, m.result.kills], [1, 1, 1]);
  const t = m.time;
  advance(m);
  damage(m, r, 500, 0);
  assert.equal(m.time, t);
  assert.equal(p.kills, 1);
});
test('shallow contact keeps tangent speed and a head-on wall impact allows immediate reverse', () => {
  const m = practice(),
    p = m.rigs[0];
  m.map = { ...m.map, rocks: [{ x: 0, z: 0, r: 7 }], patches: [] };
  const yaw = -0.12;
  Object.assign(p, { x: 8.7, z: 0, yaw, speed: 25, vx: 25 * Math.sin(yaw), vz: 25 * Math.cos(yaw) });
  advance(m, { ...IDLE, throttle: 1 });
  assert.ok(p.speed > 24 && p.vz > 24);
  Object.assign(p, { x: LIMIT, z: 0, yaw: Math.PI / 2, vx: 25, vz: 0, speed: 25 });
  advance(m, { ...IDLE, throttle: 1 });
  assert.ok(Math.abs(p.speed) < 0.001 && Math.abs(p.vx) < 0.001);
  driveFor(m, 0.5, { throttle: -1 });
  assert.ok(p.x < LIMIT - 0.8 && p.speed < -4);
});
test('a shove transfers separation to the movable buggy beside a rock or wall', () => {
  for (const wall of [false, true]) {
    for (const pinnedId of [0, 1]) {
      const m = practice(),
        pinned = m.rigs[pinnedId],
        free = m.rigs[1 - pinnedId];
      m.map = { ...m.map, rocks: [{ x: 0, z: 0, r: 7 }], patches: [] };
      Object.assign(pinned, { x: wall ? LIMIT : 8.7, z: 0 });
      Object.assign(free, { x: pinned.x + (wall ? -2 : 2), z: 0 });
      advance(m);
      for (const r of [pinned, free]) {
        assert.ok(Math.hypot(r.x, r.z) >= 8.7 - 0.00001);
        assert.ok(Math.hypot(r.x, r.z) <= LIMIT + 0.00001);
      }
      assert.ok(Math.hypot(pinned.x - free.x, pinned.z - free.z) >= 3.499);
    }
  }
});
test('a rig can reverse out of the seam between touching rock collision circles', () => {
  const m = practice(),
    p = m.rigs[0];
  m.map = {
    ...m.map,
    rocks: [
      { x: -6, z: 0, r: 5 },
      { x: 6, z: 0, r: 5 },
    ],
    patches: [],
  };
  Object.assign(p, { x: 0.04, z: -5, yaw: 0, speed: 20, vx: 0, vz: 20 });
  for (let i = 0; i < 90; i++) {
    advance(m, { ...IDLE, throttle: 1 });
    for (const rock of m.map.rocks)
      assert.ok(Math.hypot(p.x - rock.x, p.z - rock.z) >= rock.r + 1.7 - 0.00001);
  }
  driveFor(m, 1.4, { throttle: -1 });
  assert.ok(p.z < -8);
});
test('rocks intercept pulses and hide the contact beyond them', () => {
  const m = practice(),
    rock = ROCKS[0],
    p = m.rigs[0],
    r = m.rigs[1];
  Object.assign(p, { x: rock.x, z: rock.z - rock.r - 12 });
  Object.assign(r, { x: rock.x, z: rock.z + rock.r + 12 });
  assert.equal(hasSight(p, r), false);
  driveFor(m, 0.35, { fire: true });
  assert.equal(r.hull, 100);
  assert.ok(m.shots.every((s) => s.z <= rock.z));
});
test('repair and charge pickups restore their own resource and respect respawn', () => {
  const m = practice(),
    p = m.rigs[0],
    s = { x: 0, z: 0, type: 'repair', wait: 0 };
  m.supplies = [s];
  advance(m);
  assert.equal(s.wait, 0);
  p.hull = 37;
  advance(m);
  assert.equal(p.hull, 75);
  assert.equal(s.wait, 19);
  advance(m);
  assert.equal(p.hull, 75);
  s.wait = STEP / 2;
  advance(m);
  assert.equal(p.hull, 100);
  s.type = 'energy';
  s.wait = 0;
  p.charge = 12;
  advance(m);
  assert.ok(p.charge > 76 && p.charge < 78);
  assert.equal(s.wait, 19);
});
test('ring transitions are continuous, damage only exposed rigs, and end the match', () => {
  assert.equal(zoneAt(18).radius, 900);
  assert.equal(zoneAt(48).radius, 630);
  assert.equal(zoneAt(203).final, true);
  const m = practice(),
    p = m.rigs[0];
  p.x = 920;
  advance(m);
  assert.ok(p.hull < 100);
  p.x = 0;
  const hp = p.hull;
  advance(m);
  assert.equal(p.hull, hp);
  m.time = 205;
  p.hull = 0.1;
  advance(m);
  assert.equal(m.result.place, 2);
  assert.equal(m.result.cause, -1);
});
test('rivals can eliminate each other, placement uses the live count, replay starts clean', () => {
  const m = createMatch(101);
  damage(m, m.rigs[2], 100, 1);
  damage(m, m.rigs[2], 100, 1);
  assert.equal(m.rigs[1].kills, 1);
  assert.equal(m.rigs[0].kills, 0);
  assert.equal(m.live, 11);
  damage(m, m.rigs[0], 100, 1);
  assert.equal(m.result.place, 11);
  const fresh = createMatch(101);
  assert.equal(fresh.result, null);
  assert.equal(fresh.rigs[0].hull, 100);
  assert.equal(fresh.rigs[1].kills, 0);
  assert.equal(fresh.live, 12);
});
test('complete seeded matches exercise wins and losses with finite state and live-count consistency', () => {
  let wins = 0,
    losses = 0,
    combatKills = 0;
  for (let seed = 1; seed <= 32; seed++) {
    const m = createMatch(seed);
    while (!m.result && m.time < 220) advance(m, seed % 2 ? botControls(m, m.rigs[0], STEP) : IDLE);
    assert.ok(m.result);
    assert.equal(m.live, m.rigs.filter((r) => r.alive).length);
    if (m.result.place === 1) {
      wins++;
      assert.equal(m.live, 1);
    } else {
      losses++;
      assert.equal(m.result.place, m.live + 1);
    }
    for (const r of m.rigs) {
      assert.ok(Number.isFinite(r.x + r.z + r.yaw + r.hull + r.charge));
      combatKills += r.kills;
    }
  }
  assert.ok(wins > 0 && losses > 0 && combatKills > 24);
});

test('the road mesh and drivetrain agree on the direction and size of slopes', () => {
  for (const map of MAPS)
    for (const yaw of [0, 1.2, -2.18]) {
      const x = 24,
        z = -19,
        h = 0.001,
        s = Math.sin(yaw) * h,
        c = Math.cos(yaw) * h;
      const derivative = (roadHeight(map, x + s, z + c) - roadHeight(map, x - s, z - c)) / (2 * h);
      assert.ok(Math.abs(roadGrade(map, x, z, yaw) - derivative) < 0.000001);
    }
  const speeds = [];
  for (const yaw of [Math.PI / 2, -Math.PI / 2]) {
    const m = practice();
    m.map = { ...m.map, rocks: [], patches: [] };
    Object.assign(m.rigs[0], { yaw, speed: 12, vx: 12 * Math.sin(yaw), vz: 0 });
    advance(m);
    speeds.push(m.rigs[0].speed);
  }
  assert.ok(speeds[0] < speeds[1]);
});
