import { MAPS, LEVELS, getMap } from './maps.js';
import { freshCareer, restoreCareer, newTour, recordRound, tourPoints, medalFor } from './career.js';
import { icon } from './instruments.js';

const el = (id) => document.getElementById(id);
const art = (map) => 'url("assets/venue-' + map.id + '.webp")';
export const sessionId = () =>
  globalThis.crypto?.randomUUID?.() ??
  Date.now().toString(36) + '-' + Math.random().toString(36).slice(2);
function line(primary, secondary, value) {
  const row = document.createElement('div');
  row.className = 'record-row';
  const detail = document.createElement('div'),
    title = document.createElement('strong'),
    sub = document.createElement('small'),
    score = document.createElement('b');
  title.textContent = primary;
  sub.textContent = secondary;
  score.textContent = value;
  detail.append(title, sub);
  row.append(detail, score);
  return row;
}

export function createPit({ opts, read, save, launch, quality, volume }) {
  let career = restoreCareer(read('career-v1', null)),
    volatile = false;
  const cards = MAPS.map((map) => {
    const button = document.createElement('button');
    button.className = 'venue-card';
    button.setAttribute('aria-label', map.name);
    button.style.setProperty('--venue-art', art(map));
    button.innerHTML =
      '<span class="venue-photo"></span><span class="venue-check" aria-hidden="true">✓</span><span class="venue-meta"><small></small><strong></strong></span>';
    button.querySelector('small').textContent = map.region;
    button.querySelector('strong').textContent = map.name;
    button.onclick = () => {
      opts.map = map.id;
      save('map', map.id);
      updateSelection();
    };
    el('venues').append(button);
    return button;
  });
  function updateSelection() {
    const map = getMap(opts.map);
    cards.forEach((c, i) => c.setAttribute('aria-pressed', MAPS[i] === map));
    el('play-hero').style.backgroundImage = map.id === 'cinder' ? '' : art(map);
    el('lobby-code').textContent = map.code + ' / ' + map.name.toUpperCase();
    el('lobby-brief').textContent =
      map.id === 'cinder'
        ? 'Twelve buggies. One shrinking arena. Outdrive the dust and be the last rig running.'
        : map.brief;
    el('match-level').textContent = '12 RIGS  /  ' + LEVELS[opts.difficulty].name.toUpperCase();
  }
  function updateTour() {
    const tour = career.tour,
      n = tour?.rounds.length ?? 0,
      complete = n === MAPS.length,
      next = MAPS[complete ? MAPS.length - 1 : n];
    const score = tour ? tourPoints(tour) : 0;
    el('tour-poster').style.setProperty('--venue-art', art(next));
    el('tour-start').innerHTML =
      icon('flag') +
      (complete ? 'Start a new tour' : tour ? 'Resume tour' : 'Start tour') +
      icon('arrow');
    el('tour-status').textContent = complete
      ? medalFor(score) + ' finish · ' + score + ' total points.'
      : 'Event ' +
        (n + 1) +
        ' of 4 · ' +
        next.name +
        ' · ' +
        LEVELS[tour?.difficulty ?? opts.difficulty].name;
    el('tour-score').textContent = score;
    el('tour-rounds').replaceChildren(
      ...MAPS.map((map, i) => {
        const round = tour?.rounds[i];
        const row = line(
          map.name,
          round ? 'Placement #' + round.place + ' · ' + round.kills + ' eliminations' : map.region,
          round ? '+' + round.points : i === n ? 'UP NEXT' : '—',
        );
        row.classList.toggle('up-next', i === n);
        const thumb = document.createElement('i');
        thumb.className = 'venue-thumb';
        thumb.style.backgroundImage = art(map);
        row.prepend(thumb);
        return row;
      }),
    );
  }
  function updateRecords() {
    const total = career.total;
    const blocks = [
      ['Matches', total.starts],
      ['Wins', total.wins],
      ['Eliminations', total.kills],
      ['Tours finished', career.tours],
      ['Best tour', career.bestTour + ' pts'],
    ];
    el('record-totals').replaceChildren(
      ...blocks.map(([label, value]) => {
        const box = document.createElement('div');
        box.innerHTML = '<small></small><strong></strong>';
        box.firstChild.textContent = label;
        box.lastChild.textContent = value;
        return box;
      }),
    );
    el('record-venues').replaceChildren(
      ...MAPS.map((m) => {
        const item = career.venues[m.id];
        const row = line(m.name, (item?.starts ?? 0) + ' matches', item?.best ? '#' + item.best : '—');
        const thumb = document.createElement('i');
        thumb.className = 'venue-thumb';
        thumb.style.backgroundImage = art(m);
        row.prepend(thumb);
        return row;
      }),
    );
    el('recent-runs').replaceChildren(
      ...career.recent
        .slice(0, 6)
        .map((r) =>
          line(
            getMap(r.map).name,
            LEVELS[r.difficulty].name + ' · ' + r.kills + ' elims · ' + r.accuracy + '% accuracy',
            '#' + r.place,
          ),
        ),
    );
    if (!career.recent.length)
      el('recent-runs').textContent = 'Finish a match to add your first result.';
    if (volatile)
      el('recent-runs').append(
        document.createTextNode(' Browser storage is unavailable. Records last for this session.'),
      );
  }
  function refresh() {
    updateSelection();
    updateTour();
    updateRecords();
  }
  async function editCareer(edit) {
    const commit = () => {
      if (!volatile) career = restoreCareer(read('career-v1', JSON.stringify(career)));
      const changed = edit(career);
      if (changed) volatile = !save('career-v1', JSON.stringify(career));
      refresh();
      return changed;
    };
    if (navigator.locks?.request) {
      let entered = false;
      try {
        return await navigator.locks.request('dust-circuit-career', () => {
          entered = true;
          return commit();
        });
      } catch (error) {
        if (entered) throw error;
      }
    }
    return commit();
  }
  async function launchTour() {
    el('tour-start').disabled = true;
    try {
      await editCareer((c) => {
        if (c.tour && c.tour.rounds.length < MAPS.length) return false;
        c.tour = newTour(sessionId(), opts.difficulty);
        return true;
      });
      const tour = career.tour,
        index = tour.rounds.length;
      launch({ id: tour.id, index, map: MAPS[index].id, difficulty: tour.difficulty });
    } finally {
      el('tour-start').disabled = false;
    }
  }
  el('tour-start').onclick = launchTour;
  el('difficulty').value = opts.difficulty;
  el('quality').value = opts.quality;
  el('volume').value = opts.volume;
  el('volume-level').textContent = opts.volume + '%';
  el('difficulty').onchange = (e) => {
    opts.difficulty = e.target.value;
    save('difficulty', opts.difficulty);
    refresh();
  };
  el('quality').onchange = (e) => {
    opts.quality = e.target.value;
    save('quality', opts.quality);
    quality();
  };
  el('volume').oninput = (e) => {
    opts.volume = Number(e.target.value);
    save('volume', opts.volume);
    el('volume-level').textContent = opts.volume + '%';
    volume();
  };
  window.addEventListener('storage', (e) => {
    if (e.key === 'dust-circuit:career-v1' && !volatile) {
      career = e.newValue ? restoreCareer(e.newValue) : freshCareer();
      refresh();
    }
  });
  refresh();
  return {
    launchTour,
    refresh,
    get tour() {
      return career.tour;
    },
    bank: (round, ticket) => editCareer((career) => recordRound(career, round, ticket)),
  };
}
