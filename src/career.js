import { MAPS, LEVELS } from './maps.js';

const placements = [25, 20, 17, 15, 13, 11, 9, 7, 5, 3, 2, 1];
export const pointsFor = (place, kills) => placements[place - 1] + kills * 2;
export const medalFor = (points) =>
  points >= 90 ? 'Gold' : points >= 64 ? 'Silver' : points >= 40 ? 'Bronze' : 'Finisher';
export const tourPoints = (tour) => tour.rounds.reduce((sum, r) => sum + r.points, 0);
export const newTour = (id, difficulty) => ({ id, difficulty, rounds: [] });
const natural = (n) => Number.isSafeInteger(n) && n >= 0;
const knownMap = (id) => MAPS.some((map) => map.id === id);
const freshStats = () => ({ starts: 0, wins: 0, kills: 0, best: 0 });
export function freshCareer() {
  return { total: freshStats(), venues: {}, recent: [], tour: null, tours: 0, bestTour: 0 };
}
function readStats(value = {}) {
  const stats = freshStats();
  for (const key of Object.keys(stats)) if (natural(value?.[key])) stats[key] = value[key];
  return stats;
}
function validRound(r) {
  return (
    r &&
    typeof r.id === 'string' &&
    knownMap(r.map) &&
    Object.hasOwn(LEVELS, r.difficulty) &&
    Number.isInteger(r.place) &&
    r.place >= 1 &&
    r.place <= 12 &&
    natural(r.kills) &&
    r.kills < 12 &&
    natural(r.seconds) &&
    natural(r.accuracy) &&
    r.accuracy <= 100 &&
    r.points === pointsFor(r.place, r.kills)
  );
}
export function restoreCareer(json) {
  const career = freshCareer();
  try {
    const raw = JSON.parse(json);
    if (!raw || typeof raw !== 'object') return career;
    career.total = readStats(raw.total);
    for (const m of MAPS) career.venues[m.id] = readStats(raw.venues?.[m.id]);
    career.recent = Array.isArray(raw.recent) ? raw.recent.filter(validRound).slice(0, 10) : [];
    career.tours = natural(raw.tours) ? raw.tours : 0;
    career.bestTour = natural(raw.bestTour) ? raw.bestTour : 0;
    const tour = raw.tour;
    if (
      tour &&
      typeof tour.id === 'string' &&
      Object.hasOwn(LEVELS, tour.difficulty) &&
      Array.isArray(tour.rounds) &&
      tour.rounds.length <= MAPS.length &&
      tour.rounds.every(
        (r, i) => validRound(r) && r.map === MAPS[i].id && r.difficulty === tour.difficulty,
      )
    )
      career.tour = tour;
  } catch {
    /* A missing or damaged save opens a fresh driver record. */
  }
  return career;
}
export function recordRound(career, round, ticket = null) {
  if (!validRound(round) || career.recent.some((r) => r.id === round.id)) return false;
  const tour = career.tour;
  // Two windows may finish the same tour event. Only the active event can bank points.
  if (
    ticket &&
    (!tour ||
      ticket.id !== tour.id ||
      ticket.index !== tour.rounds.length ||
      MAPS[ticket.index]?.id !== round.map ||
      round.difficulty !== tour.difficulty)
  )
    return false;
  if (ticket) {
    tour.rounds.push(round);
    if (tour.rounds.length === MAPS.length) {
      career.tours++;
      career.bestTour = Math.max(career.bestTour, tourPoints(tour));
    }
  }
  const venue = (career.venues[round.map] ??= freshStats());
  for (const stats of [career.total, venue]) {
    stats.starts++;
    stats.wins += Number(round.place === 1);
    stats.kills += round.kills;
    stats.best = stats.best ? Math.min(stats.best, round.place) : round.place;
  }
  career.recent.unshift(round);
  career.recent.length = Math.min(career.recent.length, 10);
  return true;
}
