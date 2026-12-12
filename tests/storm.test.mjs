import assert from 'node:assert/strict';
import test from 'node:test';
import { MAPS } from '../src/maps.js';
import { advance, createMatch, STEP, zoneAt } from '../src/simulation.js';
import { StormWall } from '../src/storm-wall.js';
import { roadHeight } from '../src/topography.js';

test('the storm wall reaches road height over peaks and valleys, including when changing maps', () => {
  const wall = new StormWall();
  for (const map of MAPS) {
    for (const seconds of [0, 37, 82, 138, 184]) {
      const zone = zoneAt(seconds, { x: 540, z: -160 });
      wall.update(map, zone, seconds);
      const p = wall.geometry.attributes.position;
      const version = p.version;
      assert.equal(wall.visible, true);
      for (let i = 0; i < p.count / 2; i++) {
        const x = wall.position.x + p.getX(i) * wall.scale.x;
        const z = wall.position.z + p.getZ(i) * wall.scale.z;
        const elevation = roadHeight(map, x, z);
        assert.ok(Math.abs(Math.hypot(x - zone.x, z - zone.z) - zone.radius) < .001);
        assert.ok(Math.abs(p.getY(i) - elevation - 12) < .001);
        assert.ok(Math.abs(p.getY(i + p.count / 2) - elevation + 1) < .001);
      }
      wall.update(map, zone, seconds + 1);
      assert.equal(p.version, version);
      assert.equal(wall.material.uniforms.t.value, seconds + 1);
    }
    wall.update(map, zoneAt(205), 205);
    assert.equal(wall.visible, false);
  }
  wall.geometry.dispose();
  wall.material.dispose();
});

test('the final ring uses fractional survival time before the order of the drivers', () => {
  for (const betterHull of [0, 1]) {
    const m = createMatch(4);
    m.rigs.length = m.live = 2;
    m.time = 205;
    m.supplies = [];
    for (const rig of m.rigs) rig.hull = (rig.id === betterHull ? .85 : .15) * 32 * STEP;
    advance(m);
    assert.equal(m.rigs[betterHull].alive, true);
    assert.equal(m.live, 1);
    assert.equal(m.result.place, betterHull === 0 ? 1 : 2);
    assert.equal(m.events.filter((e) => e.type === 'out').length, 1);
  }
});

test('two same-frame ring losses with equal hull favor the driver nearer the final zone', () => {
  const m = createMatch(11);
  m.rigs.length = m.live = 2;
  m.time = 205;
  m.supplies = [];
  m.destination = { x: m.rigs[0].x, z: m.rigs[0].z };
  m.rigs[0].hull = m.rigs[1].hull = .1;
  advance(m);
  assert.equal(m.result.place, 1);
  assert.equal(m.rigs[1].alive, false);
});
