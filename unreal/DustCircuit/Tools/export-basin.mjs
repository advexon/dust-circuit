// Run with Node from any directory. Export the same playable road and obstacles as the Windows game.
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { MAPS } from '../../../src/maps.js';
import { roadHeight } from '../../../src/topography.js';

const map = MAPS.find(entry => entry.id === 'cinder');
const relief = readFileSync(new URL('../../../assets/rally/cinder-relief.dem', import.meta.url));
const size = Math.sqrt(relief.length / 2);
const sourceIndex = distance => Math.round(Math.max(0, Math.min(1, distance / 1020 + 0.5)) * (size - 1));
const axis = Array.from({length: 201}, (_, index) => {
  const d = index - 100;
  return Math.sign(d) * (Math.min(72, Math.abs(d)) * 2.5 + Math.max(0, Math.abs(d) - 72) * 12);
});
const samples = axis.flatMap(y => axis.map(x => {
  const height = relief.readUInt16LE((sourceIndex(y) * size + sourceIndex(x)) * 2);
  const angle = Math.atan2(y,x);
  const foot = 160 + 30*Math.sin(3*angle+.4) + 15*Math.cos(5*angle);
  const t = Math.max(0, Math.min(1, (Math.hypot(x,y) - foot) / 143));
  const blend = t*t*(3-2*t);
  return Math.round(100 * (roadHeight(map,x,y)*(1-blend) + blend*Math.max(2,(height - 1545)*0.094)));
}));
const rocks = map.rocks.map(({x,z,r}) => [x,z,r,roadHeight(map,x,z)]);
const path = new URL('../Saved/Authoring/',import.meta.url);
mkdirSync(path,{recursive:true});
writeFileSync(new URL('layout.json',path),JSON.stringify({axis,samples,rocks,spawn:[-40,-72,roadHeight(map,-40,-72)]}));
