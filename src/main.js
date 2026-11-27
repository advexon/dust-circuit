import { MAPS, LEVELS, getMap } from './maps.js';
import { pointsFor, medalFor, tourPoints } from './career.js';
import { createPit, sessionId } from './pit.js';
import { Arena } from './arena.js';
import { STEP, IDLE, LIMIT, LIVERIES, createMatch, advance } from './simulation.js';
import { Sound, icon, hydrateIcons, minimap } from './instruments.js';

const $ = (id) => document.getElementById(id);
const clock = (seconds) => {
  const s = Math.max(0, Math.floor(seconds));
  return String(Math.floor(s / 60)).padStart(2, '0') + ':' + String(s % 60).padStart(2, '0');
};
function read(key, defaultValue) {
  try {
    return localStorage.getItem('dust-circuit:' + key) ?? defaultValue;
  } catch {
    return defaultValue;
  }
}
function save(key, value) {
  try {
    localStorage.setItem('dust-circuit:' + key, value);
    return true;
  } catch {
    return false;
  }
}
const audio = new Sound(),
  canvas = document.createElement('canvas'),
  overlay = $('overlay'),
  held = new Set();
const opts = {
  map: getMap(read('map', 'cinder')).id,
  difficulty: Object.hasOwn(LEVELS, read('difficulty', 'sport')) ? read('difficulty', 'sport') : 'sport',
  quality: read('quality', 'quality') === 'performance' ? 'performance' : 'quality',
  volume: Math.min(
    100,
    Math.max(0, Number.isFinite(+read('volume', '80')) ? +read('volume', '80') : 80),
  ),
  paint: Math.min(3, Math.max(0, Number.parseInt(read('paint', '0'), 10) || 0)),
  muted: read('muted', 'false') === 'true',
  hoodView: read('camera', 'chase') === 'hood',
};
let page = 'play',
  state = 'pit',
  arena,
  match,
  gridWait = 0,
  firing = false,
  accumulator = 0,
  previous = 0,
  hudAt = -1,
  hitUntil = 0,
  noticeUntil = 0,
  feed = [];
const keymap = [
  ['Accelerate', ['W', '↑']],
  ['Brake / reverse', ['S', '↓']],
  ['Steer left / right', ['A', 'D', '←', '→']],
  ['Boost', ['Shift']],
  ['Handbrake', ['Space']],
  ['Pulse emitter', ['F', 'LMB']],
  ['Tactical map / waypoint', ['M']],
  ['Change driving camera', ['C']],
  ['Pause / resume', ['Esc']],
];
const raceKeys = new Set([
  'KeyW',
  'KeyA',
  'KeyS',
  'KeyD',
  'ArrowUp',
  'ArrowDown',
  'ArrowLeft',
  'ArrowRight',
  'ShiftLeft',
  'ShiftRight',
  'Space',
  'KeyF',
]);
hydrateIcons();
const pit = createPit({
  opts,
  read,
  save,
  launch: start,
  quality: () => arena?.setQuality(opts.quality),
  volume: updateSound,
});
const markers = Array.from({ length: 3 }, () => {
  const tag = document.createElement('div');
  tag.className = 'contact';
  tag.innerHTML = '<span></span><i></i>';
  tag.hidden = true;
  $('contacts').append(tag);
  return tag;
});
$('bindings').innerHTML = keymap
  .map(
    ([action, keys]) =>
      '<div class="binding"><span>' +
      action +
      '</span><span>' +
      keys.map((k) => '<kbd>' + k + '</kbd>').join(' ') +
      '</span></div>',
  )
  .join('');
LIVERIES.forEach((color, i) => {
  const b = document.createElement('button');
  b.className = 'swatch';
  b.style.setProperty('--paint', color.color);
  b.setAttribute('aria-label', color.name);
  b.title = color.name;
  b.addEventListener('click', () => {
    opts.paint = i;
    save('paint', i);
    updatePaint();
  });
  $('paints').append(b);
});
function updatePaint() {
  const selected = LIVERIES[opts.paint];
  $('paint-name').textContent = selected.name;
  [...$('paints').children].forEach((b, i) => b.setAttribute('aria-pressed', i === opts.paint));
}
function updateSound() {
  audio.volume = opts.volume / 100;
  audio.mute(opts.muted);
  document.querySelectorAll('.sound').forEach((b) => {
    const label = opts.muted ? 'Unmute sound' : 'Mute sound';
    b.setAttribute('aria-label', label);
    b.title = label;
    b.innerHTML = icon(opts.muted ? 'muted' : 'volume');
    b.firstChild.style.width = '18px';
  });
}
function getArena() {
  if (!arena) {
    arena = new Arena(canvas);
    arena.hoodView = opts.hoodView;
    arena.setQuality(opts.quality);
  }
  return arena;
}
function navigate(next) {
  page = next;
  state = 'pit';
  $('pit').hidden = false;
  $('race').hidden = true;
  document.querySelectorAll('.page').forEach((p) => (p.hidden = p.id !== page));
  document.querySelectorAll('.nav').forEach((b) => {
    const active = b.dataset.page === page;
    b.classList.toggle('active', active);
    if (active) b.setAttribute('aria-current', 'page');
    else b.removeAttribute('aria-current');
  });
  audio.engine(null, false);
  clearInput();
  window.scrollTo(0, 0);
  if (page === 'garage') {
    try {
      getArena();
      $('turntable').append(canvas);
    } catch {
      if (!$('turntable').querySelector('.render-error')) {
        const p = document.createElement('p');
        p.className = 'render-error';
        p.textContent = 'Enable WebGL 2 in your browser to see the chassis preview.';
        $('turntable').append(p);
      }
    }
  }
}
function message(kicker, title, body, actions, stats = []) {
  $('dialog-kicker').textContent = kicker;
  $('dialog-title').textContent = title;
  $('dialog-text').textContent = body;
  $('stats').replaceChildren();
  for (const [label, value] of stats) {
    const box = document.createElement('div'),
      small = document.createElement('small'),
      b = document.createElement('strong');
    small.textContent = label;
    b.textContent = value;
    box.append(small, b);
    $('stats').append(box);
  }
  $('modal-actions').replaceChildren();
  actions.forEach(([label, fn], i) => {
    const btn = document.createElement('button');
    btn.className = i ? 'secondary' : 'primary';
    btn.textContent = label;
    btn.onclick = () => {
      overlay.close();
      fn();
    };
    $('modal-actions').append(btn);
  });
  if (!overlay.open) overlay.showModal();
  $('modal-actions').firstChild.focus();
}
function backToPit() {
  const inTour = !!match?.ticket;
  match = null;
  gridWait = 0;
  $('grid-intro').hidden = true;
  navigate(inTour ? 'tour' : 'play');
  (inTour ? $('tour-start') : document.querySelector('#play .deploy')).focus({ preventScroll: true });
}
function start(ticket = null) {
  try {
    getArena();
  } catch {
    message(
      'Graphics setup',
      '3D UNAVAILABLE',
      'Dust Circuit needs WebGL 2. Enable hardware acceleration in your desktop browser or open the game in another WebGL 2 browser.',
      [['Return to pit', backToPit]],
    );
    return;
  }
  $('track').append(canvas);
  $('pit').hidden = true;
  $('race').hidden = false;
  window.scrollTo(0, 0);
  match = createMatch(Date.now(), ticket?.map ?? opts.map, ticket?.difficulty ?? opts.difficulty);
  match.ticket = ticket;
  match.roundId = sessionId();
  $('hud-venue').textContent = match.map.name;
  $('intro-map').textContent =
    match.map.name + ' / ' + (ticket ? 'Event ' + (ticket.index + 1) + ' of 4' : 'Solo royale');
  gridWait = 2.5;
  $('grid-intro').hidden = false;
  $('intro-count').textContent = '3';

  const startingMatch = match;
  startingMatch.loading = true;
  $('intro-count').textContent = '...';
  arena
    .reset(match, LIVERIES[opts.paint].color)
    .then(() => {
      if (match !== startingMatch) return;
      startingMatch.loading = false;
      $('intro-count').textContent = '3';
    })
    .catch(() => {
      if (match !== startingMatch) return;
      backToPit();
      message(
        'Graphics setup',
        'ARENA COULD NOT LOAD',
        'Reopen the game from its extracted folder and try the venue again.',
        [['Return to pit', backToPit]],
      );
    });
  state = 'race';
  accumulator = 0;
  previous = performance.now();
  clearInput();
  feed = [];
  $('feed').replaceChildren();
  hitUntil = 0;
  hudAt = -1;
  notice('', 0);
  $('flash').style.opacity = 0;
  audio.wake();
  audio.tone(225, 450, 0.18, 'triangle');
  paintFrame(0);
  refreshHud();
  document.activeElement?.blur();
}
function clearInput() {
  held.clear();
  firing = false;
}
function inputs() {
  const any = (...keys) => keys.some((k) => held.has(k));
  return {
    throttle: Number(any('KeyW', 'ArrowUp')) - Number(any('KeyS', 'ArrowDown')),
    steer: Number(any('KeyA', 'ArrowLeft')) - Number(any('KeyD', 'ArrowRight')),
    brake: any('Space'),
    boost: any('ShiftLeft', 'ShiftRight'),
    fire: firing || any('KeyF'),
  };
}
function resume() {
  if (!match || match.result) return;
  clearInput();
  state = 'race';
  previous = performance.now();
  accumulator = 0;
  audio.wake();
  document.activeElement?.blur();
}
function pause() {
  if (state !== 'race') return;
  clearInput();
  state = 'pause';
  accumulator = 0;
  audio.engine(null, false);
  message(
    match.map.name + ' / ' + (match.ticket ? 'Circuit tour' : 'Solo royale'),
    'PIT STOP.',
    'Match paused. WASD to drive, Shift to boost, Space for the handbrake and F to fire.',
    [
      ['Resume match', resume],
      ['Return to pit', backToPit],
    ],
  );
}
async function finish() {
  state = 'result';
  clearInput();
  audio.engine(null, false);
  const r = match.result,
    p = match.rigs[0],
    won = r.place === 1,
    ticket = match.ticket;
  const round = {
    id: match.roundId,
    map: match.map.id,
    difficulty: match.difficulty,
    place: r.place,
    kills: r.kills,
    seconds: Math.floor(r.time),
    accuracy: p.shotsFired ? Math.round((100 * p.hits) / p.shotsFired) : 0,
    points: pointsFor(r.place, r.kills),
  };
  audio.tone(won ? 330 : 165, won ? 740 : 44, 0.55, 'triangle');
  const banked = await pit.bank(round, ticket);
  let reason = won
    ? 'Your Scout is the last rig running in ' + match.map.name + '.'
    : r.source === 'heat'
      ? 'Your Scout overheated in a thermal vent.'
      : r.cause < 0
        ? 'The race ring disabled your Scout.'
        : match.rigs[r.cause].name +
          (r.source === 'ram' ? ' disabled your Scout in a collision.' : ' landed the final pulse.');
  let title = won ? 'LAST RIG STANDING.' : 'RIG DISABLED.';
  const stats = [
    ['Placement', '#' + r.place + ' / 12'],
    ['Elims', r.kills],
    ['Accuracy', round.accuracy + '%'],
    ['Survived', clock(r.time)],
    ['Event points', '+' + round.points],
  ];
  let actions = [
    ['Deploy again', () => start()],
    ['Return to pit', backToPit],
  ];
  if (ticket) {
    const score = tourPoints(pit.tour ?? { rounds: [] });
    stats.push(['Tour points', score]);
    const complete = pit.tour?.rounds.length === MAPS.length;
    if (!banked) {
      reason = 'This tour event was already settled in another window.';
      actions = [['Tour schedule', backToPit]];
    } else if (complete) {
      title = medalFor(score).toUpperCase() + ' FINISH.';
      reason = 'Four events complete. Your final score is ' + score + ' points.';
      actions = [
        [
          'View driver records',
          () => {
            match = null;
            navigate('records');
          },
        ],
        ['Tour schedule', backToPit],
      ];
    } else {
      reason += ' Next event: ' + MAPS[ticket.index + 1].name + '.';
      actions = [
        ['Next event', pit.launchTour],
        ['Tour schedule', backToPit],
      ];
    }
  }
  message(
    match.map.name + ' / ' + (ticket ? 'Circuit tour' : 'Solo royale'),
    title,
    reason,
    actions,
    stats,
  );
}
const board = $('tactical'),
  chart = $('tactical-chart');
let cursor = { x: 0, z: 0 };
function drawBoard() {
  minimap(chart, match, true);
  const c = chart.getContext('2d'),
    scale = chart.width / (2 * (LIMIT + 10));
  const x = chart.width * 0.5 + cursor.x * scale,
    y = chart.height * 0.5 + cursor.z * scale;
  c.strokeStyle = '#fff2ba';
  c.lineWidth = 1;
  c.beginPath();
  c.moveTo(x - 7, y);
  c.lineTo(x + 7, y);
  c.moveTo(x, y - 7);
  c.lineTo(x, y + 7);
  c.stroke();
  $('map-clear').disabled = !match.waypoint;
}
function openBoard() {
  if (state !== 'race') return;
  state = 'map';
  clearInput();
  accumulator = 0;
  audio.engine(null, false);
  const p = match.waypoint ?? match.rigs[0];
  cursor = { x: p.x, z: p.z };
  $('tactical-title').textContent = match.map.name;
  board.showModal();
  drawBoard();
  chart.focus();
}
function markWaypoint() {
  const r = Math.hypot(cursor.x, cursor.z),
    factor = r > LIMIT ? LIMIT / r : 1;
  match.waypoint = { x: cursor.x * factor, z: cursor.z * factor };
  drawBoard();
}
function closeBoard() {
  board.close();
  resume();
  refreshHud();
}
$('map-open').onclick = openBoard;
$('map-return').onclick = closeBoard;
$('map-clear').onclick = () => {
  match.waypoint = null;
  drawBoard();
};
chart.onclick = (e) => {
  const b = chart.getBoundingClientRect();
  cursor = {
    x: ((e.clientX - b.left) / b.width - 0.5) * 2 * (LIMIT + 10),
    z: ((e.clientY - b.top) / b.height - 0.5) * 2 * (LIMIT + 10),
  };
  markWaypoint();
};
chart.onkeydown = (e) => {
  if (e.code === 'Enter') {
    e.preventDefault();
    markWaypoint();
    return;
  }
  const dirs = { ArrowUp: [0, -1], ArrowDown: [0, 1], ArrowLeft: [-1, 0], ArrowRight: [1, 0] };
  if (!dirs[e.code]) return;
  e.preventDefault();
  const [dx, dz] = dirs[e.code];
  cursor.x = Math.max(-LIMIT, Math.min(LIMIT, cursor.x + dx * 6));
  cursor.z = Math.max(-LIMIT, Math.min(LIMIT, cursor.z + dz * 6));
  drawBoard();
};
board.addEventListener('cancel', (e) => {
  e.preventDefault();
  closeBoard();
});
function notice(text, seconds = 1.7) {
  $('notice').textContent = text;
  noticeUntil = match.time + seconds;
}
function tickEvents() {
  for (const e of match.events) {
    arena.emit(e);
    audio.event(e, match.rigs[0]);
    if (e.type === 'impact' && e.owner === 0 && e.id !== undefined) hitUntil = match.time + 0.2;
    if (e.type === 'supply' && e.id === 0)
      notice(e.supply === 'repair' ? 'HULL REPAIRED' : 'BOOST RECHARGED');
    if (e.type === 'ram' && e.owner === 0) notice('RAM IMPACT', 1.1);
    if (e.type === 'out') {
      const by =
        e.owner < 0
          ? e.source === 'heat'
            ? 'Thermal vent'
            : 'Race ring'
          : e.owner === 0
            ? 'You'
            : match.rigs[e.owner].name;
      feed.push({ text: by + '  ›  ' + match.rigs[e.id].name, until: match.time + 4.8 });
      if (e.owner === 0) notice('RIVAL DISABLED   /   ' + match.rigs[e.id].name.toUpperCase(), 2.1);
    }
  }
}
function refreshHud() {
  const p = match.rigs[0],
    z = match.zone,
    out = z.final || Math.hypot(p.x - z.x, p.z - z.z) > z.radius;
  const wp = match.waypoint;
  $('waypoint-hud').hidden = !wp;
  if (wp) {
    const d = Math.hypot(wp.x - p.x, wp.z - p.z),
      ang = Math.atan2(wp.x - p.x, wp.z - p.z) - p.yaw;
    $('waypoint-hud').textContent =
      '◇ ' +
      Math.round(d) +
      ' m  ' +
      (d < 5
        ? 'ARRIVED'
        : Math.cos(ang) > 0.85
          ? 'AHEAD'
          : Math.cos(ang) < -0.85
            ? 'BEHIND'
            : Math.sin(ang) > 0
              ? 'LEFT'
              : 'RIGHT');
  }
  $('surface-hud').hidden = !p.surface;
  $('surface-hud').textContent = p.surface ?? '';
  $('surface-hud').classList.toggle('hot', !!p.surface && match.map.terrain.damage > 0);
  $('live').textContent = match.live;
  $('kills').textContent = p.kills;
  $('hull').textContent = Math.ceil(p.hull);
  $('charge').textContent = Math.ceil(p.charge);
  $('hullbar').style.width = p.hull + '%';
  $('boostbar').style.width = p.charge + '%';
  $('hullbar').style.background = p.hull < 30 ? '#ef7047' : '#b3d895';
  $('speed').textContent = Math.round(Math.hypot(p.vx, p.vz) * 3.6);
  $('ring-label').textContent = out ? 'Outside ring' : z.closing ? 'Ring closing' : 'Ring holds';
  $('ring-time').textContent = z.final ? 'FINAL' : clock(Math.ceil(z.remaining));
  $('ring-hud').classList.toggle('danger', out);
  const deg = (Math.round(((Math.PI - p.yaw) * 180) / Math.PI) + 360) % 360;
  $('compass').textContent =
    ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW'][Math.round(deg / 45) % 8] +
    '   ' +
    String(deg).padStart(3, '0') +
    '°';
  $('flash').style.opacity = p.hit > 0 ? 0.48 : out ? 0.16 : 0;
  $('reticle').classList.toggle('hit', match.time < hitUntil);
  if (match.time > noticeUntil) $('notice').textContent = '';
  feed = feed.filter((f) => f.until > match.time).slice(-3);
  const feedText = feed.map((f) => f.text).join('|');
  if ($('feed').dataset.last !== feedText) {
    $('feed').dataset.last = feedText;
    $('feed').replaceChildren(
      ...feed.map((f) => {
        const d = document.createElement('div');
        d.textContent = f.text;
        return d;
      }),
    );
  }
  minimap($('map'), match);
  hudAt = match.time;
}
function paintFrame(dt) {
  const aim = arena.draw(match, dt);
  $('reticle').style.left = aim.x + '%';
  $('reticle').style.top = aim.y + '%';
  const contacts = arena.contacts(match);
  markers.forEach((tag, i) => {
    const c = contacts[i];
    tag.hidden = !c;
    if (!c) return;
    tag.style.left = c.x + '%';
    tag.style.top = c.y + '%';
    tag.style.setProperty('--integrity', c.hull + '%');
    const label = c.name + '  ' + Math.round(c.range) + 'm';
    if (tag.firstChild.textContent !== label) tag.firstChild.textContent = label;
  });
}
function frame(now) {
  const elapsed = Math.min(0.2, Math.max(0, (now - previous) / 1000));
  previous = now;
  if (state === 'pit' && page === 'garage' && arena)
    arena.preview(LIVERIES[opts.paint].color, now / 1000);
  const raceReady = state === 'race' && !match.loading;
  if (raceReady && gridWait > 0) {
    const previousLight = Math.ceil(gridWait);
    gridWait = Math.max(0, gridWait - elapsed);
    const light = Math.ceil(gridWait);
    $('intro-count').textContent = String(light);
    if (light !== previousLight) audio.tone(light ? 330 : 660, light ? 360 : 880, 0.12, 'triangle');
    if (gridWait === 0) {
      $('grid-intro').hidden = true;
      notice('GO', 0.85);
    }
    paintFrame(0);
  } else if (raceReady) {
    accumulator += elapsed;
    const controls = held.size || firing ? inputs() : IDLE;
    while (accumulator >= STEP && !match.result) {
      advance(match, controls, STEP);
      tickEvents();
      accumulator -= STEP;
    }
    paintFrame(elapsed);
    audio.engine(match.rigs[0], true);
    if (match.time - hudAt >= 0.085 || match.result) refreshHud();
    if (match.result) finish();
  }
  requestAnimationFrame(frame);
}
document.querySelectorAll('[data-page]').forEach((b) => (b.onclick = () => navigate(b.dataset.page)));
document.querySelectorAll('.deploy').forEach((b) => (b.onclick = () => start()));
document.querySelectorAll('.sound').forEach(
  (b) =>
    (b.onclick = () => {
      audio.wake();
      opts.muted = !opts.muted;
      save('muted', opts.muted);
      updateSound();
      if (!opts.muted) audio.tone(360, 580, 0.12);
    }),
);
$('fullscreen').onclick = async () => {
  try {
    if (document.fullscreenElement) await document.exitFullscreen();
    else await document.documentElement.requestFullscreen();
  } catch {
    message('Display', 'FULLSCREEN', 'Use your browser’s fullscreen command (usually F11).', [
      ['Back', () => {}],
    ]);
  }
};
document.addEventListener('fullscreenchange', () => {
  const label = document.fullscreenElement ? 'Exit fullscreen' : 'Enter fullscreen';
  $('fullscreen').setAttribute('aria-label', label);
  $('fullscreen').title = label;
});
$('pause').onclick = pause;
overlay.addEventListener('cancel', (e) => {
  e.preventDefault();
  if (state === 'pause') {
    overlay.close();
    resume();
  } else if (state === 'pit') overlay.close();
});
window.addEventListener('keydown', (e) => {
  if (e.code === 'KeyC' && state === 'race' && !e.repeat) {
    e.preventDefault();
    arena.hoodView = !arena.hoodView;
    opts.hoodView = arena.hoodView;
    save('camera', arena.hoodView ? 'hood' : 'chase');
    arena.snap = true;
    notice(arena.hoodView ? 'HOOD CAMERA' : 'CHASE CAMERA', 1);
    return;
  }
  if (e.code === 'KeyM' && !e.repeat && (state === 'map' || state === 'race')) {
    e.preventDefault();
    if (state === 'map') closeBoard();
    else openBoard();
    return;
  }
  if (state !== 'race') return;
  if (e.code === 'Escape') {
    e.preventDefault();
    if (!e.repeat) pause();
    return;
  }
  if (raceKeys.has(e.code)) {
    e.preventDefault();
    held.add(e.code);
  }
});
window.addEventListener('keyup', (e) => held.delete(e.code));
canvas.addEventListener('pointerdown', (e) => {
  if (state === 'race' && e.button === 0) {
    firing = true;
    canvas.setPointerCapture(e.pointerId);
  }
});
window.addEventListener('pointerup', () => (firing = false));
window.addEventListener('pointercancel', () => (firing = false));
window.addEventListener('blur', () => {
  clearInput();
  pause();
});
document.addEventListener('visibilitychange', () => {
  if (document.hidden) pause();
});
canvas.addEventListener('webglcontextlost', (e) => {
  e.preventDefault();
  if (state === 'race') pause();
});
updatePaint();
updateSound();
navigate('play');
requestAnimationFrame(frame);
