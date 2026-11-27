import { TAU, LIMIT, hasSight } from './simulation.js';

const shapes = {
  cup: '<path d="M7 3h10v6c0 4-2 6-5 6s-5-2-5-6zM7 5H3c0 4 1 6 5 6m9-6h4c0 4-1 6-5 6m-4 4v4m-5 2h10m-8-2h6"/>',
  records: '<path d="M3 20h18M5 16v-4h3v4m3 0V8h3v8m3 0V4h3v12"/>',
  settings:
    '<path d="M3 7h7m5 0h6M3 17h2m5 0h11"/><circle cx="12.5" cy="7" r="2.5"/><circle cx="7.5" cy="17" r="2.5"/>',

  brand:
    '<path fill="currentColor" stroke="none" fill-rule="evenodd" d="M3 28 16 5h12L15 28zm15 0L31 5h5c7 0 10 5 6 12l-3 5c-2.1 3.8-5.7 6-11 6zm13-8h1.5c1.4 0 2.6-.9 3.5-2.4l1.5-2.6c.8-1.4.4-2.2-1.1-2.2H35z"/>',
  flag: '<path d="M4 21V4m1 1c5-3 8 3 15-1v10c-7 4-10-2-15 1"/><path fill="currentColor" stroke="none" d="m6 5 3-.3v3L6 8zm3 3 4 .7v3l-4-.7zm4-2.3 3 .4v3l-3-.4zm3 3.4 3-1v3l-3 1z"/>',
  garage: '<path d="m3 9 9-6 9 6v11H3zM7 20v-8h10v8M8 15h8m-8 3h8"/>',
  book: '<path d="M3 5c4-1 7 0 9 2 2-2 5-3 9-2v14c-4-1-7 0-9 2-2-2-5-3-9-2zM12 7v14"/>',
  volume: '<path d="m3 9 4 0 5-4v14l-5-4H3zM16 8c2 2 2 6 0 8m3-11c4 4 4 10 0 14"/>',
  muted: '<path d="m3 9 4 0 5-4v14l-5-4H3zM16 9l6 6m0-6-6 6"/>',
  expand: '<path d="M4 9V4h5m6 0h5v5m0 6v5h-5M9 20H4v-5"/>',
  arrow: '<path d="M3 12h17m-6-6 6 6-6 6"/>',
  diagonal: '<path d="M5 19 19 5M8 5h11v11"/>',
  pause: '<path stroke-width="3" d="M8 4v16m8-16v16"/>',
  keyboard:
    '<rect x="2" y="5" width="20" height="14" rx="1"/><path d="M5 9h1m2 0h1m2 0h1m2 0h1m2 0h2M5 12h1m2 0h1m2 0h1m2 0h1m2 0h2m-12 3h10"/>',
  ring: '<circle cx="12" cy="12" r="9" stroke-dasharray="4 2"/><circle cx="12" cy="12" r="4"/>',
  pulse: '<path d="m2 15 6-1 3-9 3 14 3-9 5-1"/>',
  supply: '<path d="m12 2 10 10-10 10L2 12zM8 12h8m-4-4v8"/>',
  gridart:
    '<g stroke="#697571" stroke-width=".8"><path d="m10 53 54-32m-41 39 49-29M22 28l45 27" stroke-dasharray="2 3"/></g><g stroke="#d1a185" stroke-width="1.25" fill="#3e3931"><path d="m44 15 8 4-8 5-8-4zM31 23l8 4-8 5-8-4zM53 27l8 4-8 5-8-4zM18 31l8 4-8 5-8-4zM40 35l8 4-8 5-8-4zM27 43l8 4-8 5-8-4z"/></g><path fill="#ee7945" stroke="none" d="m14 51 8 4-8 5-8-4z"/><path stroke="#ed8251" stroke-width=".8" d="m55 49 8 4m-5-7 8 4M13 19l7 4m-4-7 7 4"/>',
  buggy:
    '<g stroke-width="1.65" stroke-linejoin="round"><path fill="#403b32" d="m9 41 4-7 11-2 8-12h17l8 11 9 4 3 7H9z"/><path d="m23 32 29 1-7-11H33l-7 10m12-11-4 12m7 0 9-1M11 35l12 1m35 0 9 2M21 43l29 1m-20-7 14 1-4 4H28z"/><g fill="#202323"><circle cx="20" cy="43" r="7.5"/><circle cx="57" cy="43" r="8"/><circle cx="20" cy="43" r="3.2"/><circle cx="57" cy="43" r="3.4"/></g><path d="m32 19 15 0m6 7 8-4m-2 2 2 8M8 53h17m24 0h17" stroke-width="1"/></g>',
};
export function icon(name) {
  const bounds =
    name === 'brand' ? '0 0 46 34' : ['buggy', 'gridart'].includes(name) ? '0 0 80 72' : '0 0 24 24';
  return (
    '<svg viewBox="' +
    bounds +
    '" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="1.65" stroke-linecap="round" stroke-linejoin="round">' +
    shapes[name] +
    '</svg>'
  );
}
export function hydrateIcons() {
  document.querySelectorAll('[data-icon]').forEach((el) => (el.innerHTML = icon(el.dataset.icon)));
}
export function topology(canvas) {
  const c = canvas.getContext('2d'),
    w = canvas.width,
    h = canvas.height;
  c.lineWidth = 1.3;
  for (let level = 0; level < 11; level++) {
    c.strokeStyle = level % 3 === 0 ? '#8b9078' : '#52645a';
    c.beginPath();
    for (let i = 0; i <= 160; i++) {
      const a = (i * TAU) / 160,
        r =
          (8 + level * 7.6) *
          (1 + 0.17 * Math.sin(a * 3 + 0.48) + 0.12 * Math.cos(a * 5 - 0.5) + 0.06 * Math.sin(a * 8));
      const x = w * 0.48 + Math.cos(a) * r * 1.53,
        y = h * 0.51 + Math.sin(a) * r;
      if (i === 0) c.moveTo(x, y);
      else c.lineTo(x, y);
    }
    c.closePath();
    c.stroke();
  }
  const x = w * 0.49,
    y = h * 0.46;
  c.strokeStyle = '#e78d5c';
  c.lineWidth = 2;
  c.strokeRect(x - 7, y - 7, 14, 14);
  c.beginPath();
  c.moveTo(x - 15, y);
  c.lineTo(x + 15, y);
  c.moveTo(x, y - 15);
  c.lineTo(x, y + 15);
  c.stroke();
}
export function minimap(canvas, m, fullArena = false) {
  const c = canvas.getContext('2d'),
    n = canvas.width,
    center = n / 2;
  const radius = fullArena
    ? LIMIT + 10
    : Math.max(
        47,
        Math.min(
          LIMIT + 10,
          Math.max(
            m.zone.radius + Math.hypot(m.zone.x, m.zone.z) + 17,
            Math.hypot(m.rigs[0].x, m.rigs[0].z) + 9,
          ),
        ),
      );
  const s = n / (2 * radius);
  c.clearRect(0, 0, n, n);
  c.fillStyle = '#282f2c';
  c.fillRect(0, 0, n, n);
  c.save();
  c.translate(center, center);
  c.scale(s, s);
  c.lineWidth = 0.8 / s;
  c.strokeStyle = '#424d44';
  c.beginPath();
  for (let i = -1000; i <= 1000; i += 200) {
    c.moveTo(i, -1000);
    c.lineTo(i, 1000);
    c.moveTo(-1000, i);
    c.lineTo(1000, i);
  }
  c.stroke();
  c.strokeStyle='#85938b';c.lineWidth=1.1/s;c.beginPath();
  for(const [[x,z],[a,b]] of m.map.district.routes){c.moveTo(x,z);c.lineTo(a,b);}
  c.stroke();
  if(fullArena){
    c.font=(11/s)+'px sans-serif';c.textAlign='center';c.fillStyle='#fff0c5';
    for(const [name,x,z] of m.map.district.sites)c.fillText(name,x,z-7/s);
  }
  c.fillStyle = m.map.patchColor;
  c.globalAlpha = 0.44;
  for (const p of m.map.patches) {
    c.beginPath();
    c.ellipse(p.x, p.z, p.rx, p.rz, 0, 0, TAU);
    c.fill();
  }
  c.globalAlpha = 1;
  c.fillStyle = '#6e6d57';
  for (const rock of m.map.rocks) {
    c.beginPath();
    c.arc(rock.x, rock.z, rock.r, 0, TAU);
    c.fill();
  }
  c.fillStyle = '#e75d2426';
  c.beginPath();
  c.rect(-radius, -radius, radius * 2, radius * 2);
  c.arc(m.zone.x, m.zone.z, m.zone.radius, 0, TAU, true);
  c.fill('evenodd');
  c.strokeStyle = '#ff995a';
  c.lineWidth = 1.8 / s;
  c.beginPath();
  c.arc(m.zone.x, m.zone.z, m.zone.radius, 0, TAU);
  c.stroke();
  c.strokeStyle = '#dfebd5';
  c.lineWidth = 1 / s;
  c.setLineDash([4 / s, 4 / s]);
  c.beginPath();
  c.arc(m.zone.nextX, m.zone.nextZ, m.zone.nextRadius, 0, TAU);
  c.stroke();
  c.setLineDash([]);
  for (const b of m.supplies) {
    if (b.wait > 0) continue;
    c.fillStyle = b.type === 'repair' ? '#bad995' : '#7bcac7';
    c.fillRect(b.x - 1.25 / s, b.z - 1.25 / s, 2.5 / s, 2.5 / s);
  }
  const player = m.rigs[0];
  if (m.waypoint) {
    const w = m.waypoint;
    c.save();
    c.translate(w.x, w.z);
    c.rotate(Math.PI / 4);
    c.strokeStyle = '#f4dd72';
    c.lineWidth = 2 / s;
    c.strokeRect(-3 / s, -3 / s, 6 / s, 6 / s);
    c.restore();
  }
  for (const r of m.rigs) {
    if (!r.alive || !r.id) continue;
    const range = Math.hypot(r.x - player.x, r.z - player.z);
    if (!(range <= 80 && hasSight(player, r, m.map.rocks)) && !(r.signal > m.time && range < 110))
      continue;
    c.fillStyle = '#ff946d';
    c.beginPath();
    c.arc(r.x, r.z, 2.25 / s, 0, TAU);
    c.fill();
  }
  const p = m.rigs[0];
  c.translate(p.x, p.z);
  c.rotate(-p.yaw);
  c.scale(1 / s, 1 / s);
  c.fillStyle = '#fff3cc';
  c.strokeStyle = '#232c26';
  c.lineWidth = 1.3;
  c.beginPath();
  c.moveTo(0, 7);
  c.lineTo(-5, -4);
  c.lineTo(0, -2);
  c.lineTo(5, -4);
  c.closePath();
  c.fill();
  c.stroke();
  c.restore();
  c.fillStyle = '#ebead6';
  c.font = '11px monospace';
  c.fillText('N', 5, 13);
}

export class Sound {
  init() {
    if (this.ctx) return;
    try {
      this.ctx = new AudioContext();
      this.master = this.ctx.createGain();
      this.master.connect(this.ctx.destination);
      this.motor = this.ctx.createOscillator();
      const harmonics = new Float32Array([0, 1, 0.61, 0.3, 0.36, 0.16, 0.09, 0.13, 0.04]);
      this.motor.setPeriodicWave(
        this.ctx.createPeriodicWave(new Float32Array(harmonics.length), harmonics),
      );
      this.motorGain = this.ctx.createGain();
      this.motorGain.gain.value = 0;
      const filter = this.ctx.createBiquadFilter();
      filter.type = 'lowpass';
      filter.frequency.value = 270;
      this.motor.connect(filter).connect(this.motorGain).connect(this.master);
      this.motor.start();
      this.engineFilter = filter;
      const buffer = this.ctx.createBuffer(1, this.ctx.sampleRate * 2, this.ctx.sampleRate);
      const samples = buffer.getChannelData(0);
      let last = 0;
      for (let i = 0; i < samples.length; i++) {
        last = (last + 0.26 * (Math.random() * 2 - 1)) / 1.17;
        samples[i] = last;
      }
      this.roadSource = this.ctx.createBufferSource();
      this.roadSource.buffer = buffer;
      this.roadSource.loop = true;
      this.roadFilter = this.ctx.createBiquadFilter();
      this.roadFilter.type = 'bandpass';
      this.roadFilter.Q.value = 0.65;
      this.roadGain = this.ctx.createGain();
      this.roadGain.gain.value = 0;
      this.roadSource.connect(this.roadFilter).connect(this.roadGain).connect(this.master);
      this.roadSource.start();
      this.gear = 0;
      this.mute(this.muted);
    } catch {
      this.ctx = null;
    }
  }
  wake() {
    this.init();
    if (this.ctx?.state === 'suspended') this.ctx.resume().catch(() => {});
  }
  mute(value) {
    this.muted = value;
    if (this.ctx)
      this.master.gain.setTargetAtTime(
        value ? 0 : 0.7 * (this.volume ?? 0.8),
        this.ctx.currentTime,
        0.025,
      );
  }
  engine(r, active) {
    if (!this.ctx) return;
    const t = this.ctx.currentTime;
    this.motorGain.gain.setTargetAtTime(active ? 0.066 : 0, t, 0.055);
    if (!active) {
      this.roadGain.gain.setTargetAtTime(0, t, 0.045);
      this.gear = 0;
      return;
    }
    const speed = Math.abs(r.speed),
      up = [8, 15, 23, 32],
      ratios = [8.8, 5.6, 4.15, 3.24, 2.57];
    if (this.gear < 4 && speed > up[this.gear] + 0.7) this.gear++;
    if (this.gear > 0 && speed < up[this.gear - 1] - 1.4) this.gear--;
    this.motor.frequency.setTargetAtTime(29 + speed * ratios[this.gear] + (r.boost ? 10 : 0), t, 0.085);
    this.engineFilter.frequency.setTargetAtTime(240 + speed * 10 + (r.boost ? 190 : 0), t, 0.11);
    const slip = Math.abs(r.vx * Math.cos(r.yaw) - r.vz * Math.sin(r.yaw));
    const wet = r.surface === 'Floodwater',
      sand = r.surface === 'Soft sand',
      ice = r.surface === 'Sheet ice';
    this.roadFilter.frequency.setTargetAtTime(
      wet ? 2200 : ice ? 1800 : sand ? 530 : 810 + Math.min(slip * 90, 1400),
      t,
      0.12,
    );
    this.roadGain.gain.setTargetAtTime(
      Math.min(1, speed / 17) *
        ((wet ? 0.24 : ice ? 0.075 : sand ? 0.16 : 0.09) + Math.min(0.16, slip * 0.017)),
      t,
      0.08,
    );
  }
  tone(from, to, duration, type = 'sine', volume = 0.12) {
    if (!this.ctx || this.muted) return;
    const t = this.ctx.currentTime,
      o = this.ctx.createOscillator(),
      g = this.ctx.createGain();
    o.type = type;
    o.frequency.setValueAtTime(from, t);
    o.frequency.exponentialRampToValueAtTime(to, t + duration);
    g.gain.setValueAtTime(volume, t);
    g.gain.exponentialRampToValueAtTime(0.001, t + duration);
    o.connect(g).connect(this.master);
    o.start(t);
    o.stop(t + duration + 0.02);
    o.onended = () => {
      o.disconnect();
      g.disconnect();
    };
  }
  event(e, p) {
    const distance = Math.hypot(e.x - p.x, e.z - p.z),
      v = Math.max(0, 1 - distance / 55);
    if (!v) return;
    if (e.type === 'pulse') this.tone(430, 96, 0.11, 'triangle', v * 0.13);
    if (e.type === 'impact' || e.type === 'ram') this.tone(104, 36, 0.12, 'square', v * 0.065);
    if (e.type === 'supply' && e.id === 0) this.tone(350, 920, 0.22);
    if (e.type === 'out') this.tone(140, 24, 0.43, 'sawtooth', v * 0.15);
  }
}
