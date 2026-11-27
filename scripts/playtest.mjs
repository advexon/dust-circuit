import { MAPS, LEVELS, patchAt } from '../src/maps.js';
import { createMatch, advance, hasSight, IDLE } from '../src/simulation.js';

// A fixed player policy, independent of the rival controller and difficulty settings.
// Observe nearby visible or transmitting rivals and choose digital inputs five times per second.
function playerControls(match, memory) {
  const [player, ...rivals] = match.rigs;
  const { map, zone } = match;
  const distance = (point) => Math.hypot(player.x - point.x, player.z - point.z);
  const bearing = (point) => Math.atan2(point.x - player.x, point.z - player.z);
  const wrap = (angle) => Math.atan2(Math.sin(angle), Math.cos(angle));
  const byRange = (a, b) => distance(a) - distance(b);
  const enemy = rivals
    .filter(
      (r) =>
        r.alive &&
        ((distance(r) <= 80 && hasSight(player, r, map.rocks)) ||
          (r.signal > match.time && distance(r) < 110)),
    )
    .sort(byRange)[0];
  const repair = match.supplies
    .filter((s) => !s.wait && s.type === 'repair' && distance(s) < 50)
    .sort(byRange)[0];
  const range = enemy ? distance(enemy) : Infinity;
  const rotate = distance(zone) > Math.max(5, zone.radius - 9);
  const next = { x: zone.nextX, z: zone.nextZ };
  const goal = rotate ? next : player.hull < 65 && repair ? repair : enemy || next;
  let heading = bearing(goal);
  if (!rotate && goal === enemy && range < 8) heading += 1.12;

  const speed = Math.hypot(player.vx, player.vz);
  const horizon = 10 + speed * 0.65;
  let lowestCost = Infinity,
    planned = heading;
  for (const offset of [0, 0.48, -0.48, 0.97, -0.97, 1.48, -1.48, 2.1, -2.1]) {
    const angle = heading + offset,
      dx = Math.sin(angle),
      dz = Math.cos(angle);
    let cost = Math.abs(offset) + 0.12 * Math.abs(wrap(angle - player.yaw));
    for (const rock of map.rocks) {
      const rx = rock.x - player.x,
        rz = rock.z - player.z;
      const along = Math.min(horizon, Math.max(0, rx * dx + rz * dz));
      if (along > 0.05 && Math.hypot(rx - dx * along, rz - dz * along) < rock.r + 2.35)
        cost += 5 + 4 * (1 - along / horizon);
    }
    const x = player.x + dx * horizon,
      z = player.z + dz * horizon;
    if (map.terrain.damage && patchAt(map, x, z)) cost += 2.6;
    if (cost < lowestCost) {
      lowestCost = cost;
      planned = angle;
    }
  }

  const error = wrap(planned - player.yaw);
  memory.check += 0.2;
  if (memory.check > 1.5) {
    if (memory.last && distance(memory.last) < 1.7) memory.back = 0.85;
    memory.check = 0;
    memory.last = { x: player.x, z: player.z };
  }
  if (memory.back > 0) {
    memory.back -= 0.2;
    return { ...IDLE, throttle: -1, steer: error > 0 ? -1 : 1 };
  }
  return {
    throttle: speed < (range < 18 ? 15 : 25) ? 1 : 0,
    steer: Math.abs(error) > 0.12 ? Math.sign(error) : 0,
    brake: Math.abs(error) > 1.02,
    boost: rotate && player.charge > 32 && Math.abs(error) < 0.28,
    fire: range < 70 && Math.abs(wrap(bearing(enemy) - player.yaw)) < 0.24,
  };
}

function play(seed, map, level, totals) {
  const match = createMatch(seed, map.id, level);
  const memory = { check: 0, back: 0, last: null };
  const travel = match.rigs.map((r) => ({ x: r.x, z: r.z, slow: 0 }));
  let controls = IDLE;
  for (let frame = 0; !match.result && match.time < 220; frame++) {
    if (frame % 12 === 0) controls = playerControls(match, memory);
    advance(match, controls);
    if ((frame + 1) % 30 !== 0) continue;
    for (const rig of match.rigs) {
      if (!rig.id || !rig.alive) continue;
      const previous = travel[rig.id];
      const moved = Math.hypot(rig.x - previous.x, rig.z - previous.z);
      previous.slow = moved < 0.8 ? previous.slow + 0.5 : 0;
      previous.x = rig.x;
      previous.z = rig.z;
      if (match.time <= 4) continue;
      totals.samples++;
      const clearance = (rock) => Math.hypot(rock.x - rig.x, rock.z - rig.z) - rock.r;
      if (map.rocks.some((r) => clearance(r) < 1.65)) totals.overlaps++;
      if (previous.slow >= 3 && map.rocks.some((r) => clearance(r) < 4.8)) totals.pinned++;
    }
  }
  if (!match.result) throw new Error('Unfinished match on ' + map.name + ', seed ' + seed);
  return match.result;
}

const [countArg = '48', startArg = '101', levelArg = 'all'] = process.argv.slice(2);
const count = Number(countArg),
  start = Number(startArg);
if (
  !Number.isSafeInteger(count) ||
  count < 1 ||
  !Number.isSafeInteger(start) ||
  (levelArg !== 'all' && !Object.hasOwn(LEVELS, levelArg))
)
  throw new Error(
    'Usage: node scripts/playtest.mjs [matchesPerMap] [firstSeedIndex] [all|rookie|sport|ace]',
  );

const results = [];
for (const level of levelArg === 'all' ? Object.keys(LEVELS) : [levelArg]) {
  for (const map of MAPS) {
    let wins = 0,
      places = 0;
    const totals = { samples: 0, pinned: 0, overlaps: 0 };
    const times = [];
    for (let i = 0; i < count; i++) {
      const seed = Math.imul(start + i, 2654435761) >>> 0;
      const { place, time } = play(seed, map, level, totals);
      times.push(time);
      if (place === 1) wins++;
      places += place;
    }
    times.sort((a, b) => a - b);
    const medianTime = (times[Math.floor((count - 1) / 2)] + times[Math.floor(count / 2)]) / 2;
    results.push({
      map: map.name,
      level,
      wins,
      starts: count,
      meanPlace: +(places / count).toFixed(2),
      medianSeconds: +medianTime.toFixed(1),
      ...totals,
    });
  }
}
console.table(results);
