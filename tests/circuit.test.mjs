import test from 'node:test';
import assert from 'node:assert/strict';
import { MAPS, LEVELS, patchAt } from '../src/maps.js';
import { STEP, IDLE, createMatch, advance, botControls, hasSight, zoneAt } from '../src/simulation.js';
import {
  freshCareer,
  newTour,
  pointsFor,
  restoreCareer,
  recordRound,
  tourPoints,
  medalFor,
} from '../src/career.js';

function pair(id) {
  const m = createMatch(43, id);
  m.supplies = [];
  m.live = 2;
  m.rigs.slice(2).forEach((r) => (r.alive = false));
  Object.assign(m.rigs[1], { x: -118, z: 0 });
  return m;
}
for (const map of MAPS) {
  test(map.name + ' supports clear grids, accessible supplies and nested, reachable rings', () => {
    for (let seed = 0; seed < 75; seed++) {
      const m = createMatch(seed, map.id);
      for (const r of m.rigs) {
        assert.ok(Math.hypot(r.x, r.z) < m.zone.radius);
        assert.ok(map.rocks.every((o) => Math.hypot(r.x - o.x, r.z - o.z) > o.r + 2));
        assert.ok(m.rigs.every((other) => r === other || Math.hypot(r.x - other.x, r.z - other.z) > 6));
      }
      for (const [x, z] of [...map.pockets, ...map.supplies])
        assert.ok(map.rocks.every((o) => Math.hypot(x - o.x, z - o.z) > o.r + 1.7));
      const end = zoneAt(220, m.destination);
      assert.deepEqual([end.x, end.z], [m.destination.x, m.destination.z]);
      for (let t = 0; t < 192; t += 5.5) {
        const z = zoneAt(t, m.destination);
        assert.ok(Math.hypot(z.nextX - z.x, z.nextZ - z.z) + z.nextRadius <= z.radius + 0.000001);
      }
    }
  });
  test(map.name + ' changes vehicle behavior on its marked surface', () => {
    const m = pair(map.id),
      p = m.rigs[0],
      region = map.patches[0];
    Object.assign(p, { x: region.x, z: region.z, yaw: Math.PI / 2, speed: 20, vx: 0, vz: 17 });
    const dry = pair(map.id),
      q = dry.rigs[0];
    Object.assign(q, { x: 0, z: 106, yaw: p.yaw, speed: 20, vx: 0, vz: 17 });
    assert.ok(patchAt(map, p.x, p.z));
    assert.equal(patchAt(map, q.x, q.z), undefined);
    advance(m);
    advance(dry);
    assert.equal(p.surface, map.surface);
    assert.equal(q.surface, null);
    assert.ok(p.vx < q.vx);
    if (map.terrain.drag) assert.ok(p.speed < q.speed);
    if (map.terrain.damage) assert.ok(p.hull < q.hull);
  });
  test(map.name + ' resolves complete matches at all three difficulties', () => {
    for (const level of Object.keys(LEVELS))
      for (let seed = 9; seed < 13; seed++) {
        const m = createMatch(seed, map.id, level);
        while (!m.result && m.time < 215) advance(m, seed % 2 ? botControls(m, m.rigs[0], STEP) : IDLE);
        assert.ok(m.result);
        assert.ok(m.result.place >= 1 && m.result.place <= 12);
        assert.equal(m.live, m.rigs.filter((r) => r.alive).length);
        assert.ok(m.rigs.every((r) => Number.isFinite(r.x + r.z + r.hull) && r.hits <= r.shotsFired));
      }
  });
}
test('rivals hold fire behind cover, reverse out of a jam and resume navigation', () => {
  const m = pair('port'),
    [p, r] = m.rigs,
    o = m.map.rocks[0];
  m.time = 5;
  Object.assign(r, { x: o.x, z: o.z - o.r - 5, yaw: 0, movementCheck: 1 });
  Object.assign(p, { x: o.x, z: o.z + o.r + 5 });
  assert.equal(hasSight(r, p, m.map.rocks), false);
  assert.equal(botControls(m, r, STEP).fire, false);
  Object.assign(r, { checkX: r.x, checkZ: r.z, movementCheck: 0 });
  assert.equal(botControls(m, r, STEP).throttle, -1);
  for (let i = 0; i < 60; i++) advance(m);
  assert.ok(r.recovery <= 0);
  assert.ok(Math.abs(r.z - (o.z - o.r - 5)) > 1);
});
test('fast contact credits a ram; resting contact cannot repeatedly damage a rig', () => {
  const m = pair('cinder'),
    [p, r] = m.rigs;
  m.time = 1;
  Object.assign(p, { x: -1.8, z: 0, yaw: Math.PI / 2, vx: 30, speed: 30 });
  Object.assign(r, { x: 1.6, z: 0, hull: 12 });
  advance(m);
  assert.equal(m.result.place, 1);
  assert.equal(p.kills, 1);
  assert.ok(m.events.some((e) => e.source === 'ram'));
  const stationary = pair('cinder');
  Object.assign(stationary.rigs[0], { x: 0, z: 0 });
  Object.assign(stationary.rigs[1], { x: 0.8, z: 0 });
  advance(stationary);
  assert.equal(stationary.rigs[1].hull, 100);
});
test('a rival beside cover chooses a path away when its target is behind the rock', () => {
  const m = pair('cinder'),
    [p, r] = m.rigs;
  m.map = { ...m.map, rocks: [{ x: 0, z: 0, r: 7 }], patches: [] };
  Object.assign(p, { x: -25, z: 0 });
  Object.assign(r, { x: 8.71, z: 0, yaw: -Math.PI / 2 });
  botControls(m, r, STEP);
  assert.ok(Math.sin(r.routeYaw) >= 0);
});
test('each difficulty needs a fresh period of sight after an opponent breaks cover', () => {
  const frames = [];
  for (const level of Object.keys(LEVELS)) {
    const m = pair('port'),
      [p, r] = m.rigs;
    m.difficulty = level;
    m.time = 4;
    m.map = { ...m.map, rocks: [], patches: [] };
    Object.assign(p, { x: 0, z: 28 });
    Object.assign(r, { x: 0, z: 0, yaw: 0 });
    let ticks = 0;
    while (!botControls(m, r, STEP).fire && ticks < 60) ticks++;
    assert.ok(ticks > 0 && ticks < 60);
    frames.push(ticks);
    m.map.rocks.push({ x: 0, z: 14, r: 3 });
    assert.equal(botControls(m, r, STEP).fire, false);
    m.map.rocks = [];
    assert.equal(botControls(m, r, STEP).fire, false);
  }
  assert.ok(frames[0] > frames[1] && frames[1] > frames[2]);
});
test('an Ace can back away from an oncoming rival and rejects blocked or unsafe reverse lanes', () => {
  const m = pair('caldera'),
    [p, r] = m.rigs;
  m.map = { ...m.map, rocks: [], patches: [] };
  m.difficulty = 'ace';
  m.time = 5;
  Object.assign(p, { x: 0, z: 11 });
  Object.assign(r, { x: 0, z: 0, yaw: 0 });
  assert.equal(botControls(m, r, STEP).throttle, -1);
  m.map.rocks = [{ x: 0, z: -6, r: 2 }];
  assert.ok(botControls(m, r, STEP).throttle >= 0);
  m.map.rocks = [];
  m.map.patches = [{ x: 0, z: -9, rx: 4, rz: 4 }];
  assert.ok(botControls(m, r, STEP).throttle >= 0);
  m.map.patches = [];
  Object.assign(m.rigs[2], { alive: true, x: 0, z: -6 });
  assert.ok(botControls(m, r, STEP).throttle >= 0);
});
test('incoming fire triggers a timed breakaway and a reachable repair takes priority', () => {
  const m = pair('caldera'),
    [p, r] = m.rigs;
  m.difficulty = 'ace';
  m.time = 5;
  m.map = { ...m.map, rocks: [], patches: [] };
  Object.assign(r, { x: 0, z: 0, yaw: 0, hit: 0.19, hull: 80 });
  Object.assign(p, { x: 0, z: 30 });
  assert.ok(Math.abs(botControls(m, r, STEP).steer) > 0.9);
  const end = r.evadeUntil;
  assert.ok(end > m.time && r.evadeReady > end);
  m.time += 0.5;
  botControls(m, r, STEP);
  assert.equal(r.evadeUntil, end);
  r.hull = 55;
  r.routeTime = 0;
  m.supplies.push({ x: 0, z: 10, type: 'repair', wait: 0 });
  assert.equal(botControls(m, r, STEP).steer, 0);
});
test('a saved tour banks each round once, resumes in order and awards the final medal', () => {
  let c = freshCareer();
  c.tour = newTour('tour-A', 'ace');
  MAPS.forEach((map, index) => {
    const r = {
      id: 'result-' + index,
      map: map.id,
      difficulty: 'ace',
      place: 1,
      kills: 1,
      seconds: 59,
      accuracy: 75,
      points: pointsFor(1, 1),
    };
    const ticket = { id: 'tour-A', index };
    assert.equal(recordRound(c, r, { ...ticket, index: index + 1 }), false);
    assert.equal(recordRound(c, r, ticket), true);
    assert.equal(recordRound(c, r, ticket), false);
    assert.equal(recordRound(c, { ...r, id: 'different-run' }, ticket), false);
    c = restoreCareer(JSON.stringify(c));
    assert.equal(c.tour.rounds.length, index + 1);
  });
  assert.equal(c.total.starts, 4);
  assert.equal(c.total.wins, 4);
  assert.equal(c.total.kills, 4);
  assert.equal(c.tours, 1);
  assert.equal(c.bestTour, 108);
  assert.equal(medalFor(tourPoints(c.tour)), 'Gold');
  assert.equal(restoreCareer('invalid JSON').tour, null);
  assert.equal(restoreCareer('{"tour":{"id":"x","difficulty":"ace","rounds":[{}]}}').tour, null);
});
