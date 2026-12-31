// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Le tableau de bord du moteur.  Le débit (GET /gulliver/v1/speed) est relu chaque seconde, le reste (/status, /usage,
    /requests) toutes les cinq secondes, et rien quand l'onglet est caché.  Les courbes sont ce que la page a lu depuis
    son ouverture.  /requests est refusée par Internet : la page le dit à la place des barres.
*/
const SVG = 'http://www.w3.org/2000/svg';
const WINDOW = 300, BARS = 30;
const $ = (id) => document.getElementById(id);
const speeds = [];
let requests = null, refused = false;

function svg(tag, attrs, text) {
  const e = document.createElementNS(SVG, tag);
  for (const [k, v] of Object.entries(attrs || {})) e.setAttribute(k, v);
  if (text !== undefined) e.textContent = text;
  return e;
}
const el = (tag, text) => Object.assign(document.createElement(tag), { textContent: text });
const number = (v, n = 0) => (v || 0).toLocaleString('fr-FR', { minimumFractionDigits: n, maximumFractionDigits: n });
const rate = (v) => v > 0 ? number(v, v >= 100 ? 0 : 1) : '–';
// Les Go de la mémoire, comme macOS les compte (64 Go pour ce Mac).
const gigas = (v) => number(v / 2 ** 30, 1), giga = (v) => gigas(v) + ' Go';
const seconds = (ms) => number(ms / 1000, ms < 10000 ? 2 : 0) + ' s';
const compact = (v) => v.toLocaleString('fr-FR', { notation: 'compact', maximumFractionDigits: 1 });
const clock = (t) => new Date(t * 1000).toLocaleTimeString('fr-FR');
const STATES = { nominal: 'normale', fair: 'assez chaude', serious: 'chaude', critical: 'critique' };

async function getJSON(name) {
  const r = await fetch('/gulliver/v1/' + name, { cache: 'no-store' });
  if (!r.ok) throw Object.assign(new Error(name + ' : ' + r.status), { status: r.status });
  return r.json();
}

function facts(id, pairs) {
  $(id).replaceChildren(...pairs.flatMap(([k, v]) => [el('dt', k), el('dd', v)]));
}

function tip(event, text) {
  const t = $('tip');
  t.hidden = !text;
  if (!text) return;
  t.textContent = text;
  const box = t.getBoundingClientRect();
  t.style.left = Math.max(8, Math.min(innerWidth - box.width - 8, event.clientX + 14)) + 'px';
  t.style.top = Math.max(8, event.clientY - box.height - 12) + 'px';
}

// Le haut de l'échelle : 1, 2 ou 5 fois une puissance de dix.
function ceiling(v) {
  const p = 10 ** Math.floor(Math.log10(Math.max(v, 1)));
  return [1, 2, 5, 10].map((k) => k * p).find((k) => k >= v);
}

// Le cadre d'un graphique à la taille de sa boîte, avec son échelle de 0 à top.
function frame(box, top, label) {
  const W = Math.max(box.clientWidth, 200), H = box.clientHeight, L = 44, R = 6, T = 8, B = 20;
  const root = svg('svg', { viewBox: `0 0 ${W} ${H}`, role: 'img', 'aria-label': label });
  const y = (v) => T + (H - T - B) * (1 - v / top);
  for (const v of [0, top / 2, top]) {
    root.append(svg('line', { class: 'grid', x1: L, x2: W - R, y1: y(v), y2: y(v) }),
      svg('text', { x: L - 6, y: y(v) + 4, 'text-anchor': 'end' }, compact(v)));
  }
  return { root, W, H, L, R, T, B, y };
}

function curve(id, key, name) {
  const box = $(id), end = Date.now() / 1000;
  const f = frame(box, ceiling(Math.max(10, ...speeds.map((s) => s[key]))), name + ', cinq dernières minutes');
  const x = (t) => f.L + (f.W - f.L - f.R) * (1 - (end - t) / WINDOW);
  // Une coupure (onglet caché, service arrêté) sépare la courbe en morceaux.
  const parts = [];
  speeds.forEach((s, i) => {
    if (!i || s.t - speeds[i - 1].t > 5) parts.push([]);
    parts[parts.length - 1].push(s);
  });
  for (const p of parts) {
    const d = p.map((s, i) => (i ? 'L' : 'M') + x(s.t).toFixed(1) + ' ' + f.y(s[key]).toFixed(1)).join(' ');
    f.root.append(svg('path', { class: 'area ' + key, d: `${d} L${x(p[p.length - 1].t).toFixed(1)} ${f.y(0)} L${x(p[0].t).toFixed(1)} ${f.y(0)} Z` }),
      svg('path', { class: 'line ' + key, d }));
  }
  f.root.append(svg('text', { x: f.L, y: f.H - 5 }, 'il y a 5 min'),
    svg('text', { x: f.W - f.R, y: f.H - 5, 'text-anchor': 'end' }, 'maintenant'));
  const cross = svg('line', { class: 'cross', y1: f.T, y2: f.H - f.B, visibility: 'hidden' });
  f.root.append(cross);
  f.root.onpointermove = (e) => {
    const r = f.root.getBoundingClientRect();
    const t = end - WINDOW * (1 - ((e.clientX - r.left) * f.W / r.width - f.L) / (f.W - f.L - f.R));
    const s = speeds.reduce((a, b) => !a || Math.abs(b.t - t) < Math.abs(a.t - t) ? b : a, null);
    if (!s || Math.abs(s.t - t) > 10) { cross.setAttribute('visibility', 'hidden'); return tip(e, ''); }
    cross.setAttribute('x1', x(s.t)); cross.setAttribute('x2', x(s.t)); cross.setAttribute('visibility', 'visible');
    tip(e, clock(s.t) + '\n' + number(s[key], 1) + ' jetons/s');
  };
  f.root.onpointerleave = (e) => { cross.setAttribute('visibility', 'hidden'); tip(e, ''); };
  box.replaceChildren(f.root);
}

const computed = (r) => Math.max(0, r.prompt_tokens - r.cached_tokens);
const describe = (r) => `${clock(r.t)} · ${r.model}\n${number(r.cached_tokens)} repris du cache\n${number(computed(r))} lus à ` +
  `${rate(r.prompt_per_second)} jetons/s\n${number(r.generated_tokens)} écrits à ${rate(r.generation_per_second)} jetons/s`;

function bars() {
  const box = $('chart-requests');
  if (!requests || !requests.length) {
    return box.replaceChildren(Object.assign(el('p', refused
      ? 'Le détail des réponses ne se lit que depuis le Mac ou la maison, jamais par Internet.'
      : requests ? 'Aucune réponse depuis le démarrage de Gulliver.' : 'Le détail des réponses n’est pas disponible.'), { className: 'faint' }));
  }
  const shown = requests.slice(0, BARS).reverse();
  const f = frame(box, ceiling(Math.max(...shown.map((r) => r.prompt_tokens + r.generated_tokens))), 'Jetons des dernières réponses');
  const slot = (f.W - f.L - f.R) / Math.max(shown.length, 12), width = Math.min(24, slot - 2);
  shown.forEach((r, i) => {
    const left = f.L + slot * i + (slot - width) / 2;
    let base = 0;
    for (const [cls, v] of [['cached', r.cached_tokens], ['read', computed(r)], ['write', r.generated_tokens]]) {
      if (!(v > 0)) continue;
      const bottom = f.y(base), top = f.y(base + v), gap = base > 0 && bottom - top > 3 ? 2 : 0;
      f.root.append(svg('rect', { class: cls, x: left, width, y: top, height: Math.max(1, bottom - top - gap), rx: Math.min(2, (bottom - top) / 2) }));
      base += v;
    }
    const hit = svg('rect', { class: 'hit', x: f.L + slot * i, width: slot, y: f.T, height: f.H - f.T - f.B, tabindex: 0, 'aria-label': describe(r) });
    hit.onpointermove = (e) => tip(e, describe(r));
    hit.onpointerleave = (e) => tip(e, '');
    hit.onfocus = () => { const b = hit.getBoundingClientRect(); tip({ clientX: b.left, clientY: b.top + 40 }, describe(r)); };
    hit.onblur = (e) => tip(e, '');
    f.root.append(hit);
  });
  f.root.append(svg('text', { x: f.L, y: f.H - 5 }, 'plus ancienne'));
  if (shown.length > 6) f.root.append(svg('text', { x: f.L + slot * shown.length, y: f.H - 5, 'text-anchor': 'end' }, 'dernière'));
  box.replaceChildren(f.root);
}

// Au repos, la vitesse de la dernière réponse assez longue pour la mesurer (les seuils du service, host/service.cpp) :
// celle du moteur, sur cinq secondes glissantes, retombe peu à peu à zéro.
function showSpeed(id, now, key, seen, enough) {
  const known = (requests || []).find(enough), last = known ? known[key] : seen;
  $(id).textContent = rate(now > 0.05 ? now : last);
  $(id).classList.toggle('idle', !(now > 0.05));
}

let thermal = null, status = null, lastRead = 0, lastWrite = 0;
async function pollSpeed() {
  if (document.hidden) return;
  try {
    const s = await getJSON('speed');
    const read = s.prompt_tokens_per_second || 0, write = s.generation_tokens_per_second || 0;
    speeds.push({ t: Date.now() / 1000, read, write });
    while (speeds.length && speeds[0].t < Date.now() / 1000 - WINDOW) speeds.shift();
    if (read > 0.05) lastRead = read;
    if (write > 0.05) lastWrite = write;
    showSpeed('read', read, 'prompt_per_second', lastRead, (r) => computed(r) >= 64);
    showSpeed('write', write, 'generation_per_second', lastWrite, (r) => r.generated_tokens >= 8);
    curve('chart-read', 'read', 'Lecture');
    curve('chart-write', 'write', 'Écriture');
    thermal = s;
    const busy = s.active || 0, waiting = s.waiting || 0;
    $('state').classList.remove('down');
    $('state').textContent = (busy ? `${busy} réponse${busy > 1 ? 's' : ''} en cours` : 'Au repos')
      + (waiting ? `, ${waiting} en attente` : '') + (status ? ` · Gulliver ${status.version}` : '');
  } catch (e) {
    $('state').classList.add('down');
    $('state').textContent = 'Le service ne répond pas : les chiffres affichés sont les derniers lus.';
  }
}

function showMachine() {
  if (!status) return;
  const models = status.loaded_models || [], stats = (status.engine && status.engine.stats) || {};
  const sum = (key) => (stats.models || []).reduce((a, m) => a + (m[key] || 0), 0);
  const memory = (status.host && status.host.memory) || {};
  $('memory').textContent = gigas(models.reduce((a, m) => a + (m.bytes || 0), 0));
  const out = [['Conversations', `${giga(sum('kv_used'))} sur ${giga(sum('kv_budget'))}`],
    ['Libre sur le Mac', `${giga(memory.available || 0)} sur ${giga(memory.total || 0)}`]];
  if (thermal && typeof thermal.chip_temp_max === 'number')
    out.push(['Puce', `${number(thermal.chip_temp_max)} °C, ${STATES[thermal.thermal_state] || thermal.thermal_state}`]);
  for (const m of models) out.push([m.embedding ? 'Recherche' : 'Modèle', m.name || m.id]);
  facts('machine', out);
}

async function pollRest() {
  if (document.hidden) return;
  const [s, u, r] = await Promise.allSettled([getJSON('status'), getJSON('usage'), getJSON('requests')]);
  if (s.status === 'fulfilled') status = s.value;
  showMachine();
  let best = null;
  if (r.status === 'fulfilled') {
    requests = r.value.requests || [];
    best = r.value.best;
  } else {
    refused = r.reason.status === 403;
  }
  if (requests && requests.length) {
    const q = requests[0];
    facts('last', [['Fin', clock(q.t)], ['Modèle', q.model], ['Question', number(q.prompt_tokens) + ' jetons'],
      ['Repris du cache', q.prompt_tokens ? number(100 * q.cached_tokens / q.prompt_tokens) + ' %' : '–'],
      ['Attente', seconds(q.queued_ms)], ['Lecture', `${seconds(q.prompt_ms)}, ${rate(q.prompt_per_second)} jetons/s`],
      ['Écriture', `${seconds(q.generation_ms)}, ${rate(q.generation_per_second)} jetons/s`], ['Réponse', number(q.generated_tokens) + ' jetons']]);
    $('rows').replaceChildren(...requests.map((o) => {
      const tr = document.createElement('tr');
      tr.append(...[clock(o.t), o.model, number(o.cached_tokens), number(computed(o)), number(o.generated_tokens), seconds(o.queued_ms),
        rate(o.prompt_per_second), rate(o.generation_per_second)].map((v) => el('td', v)));
      return tr;
    }));
  } else {
    facts('last', [['–', 'rien à montrer']]);
  }
  $('list').hidden = !(requests && requests.length);
  $('legend').hidden = $('list').hidden;
  if (best) {
    $('read-note').textContent = `meilleure depuis le démarrage : ${rate(best.prompt_per_second)}`;
    $('write-note').textContent = `meilleure depuis le démarrage : ${rate(best.generation_per_second)}`;
  }
  bars();
  const totals = [], line = (n, p, g) => `${number(n)} demandes, ${compact(p)} jetons de question, ${compact(g)} écrits`;
  if (status && status.usage) {
    totals.push(['Depuis', new Date(status.started_at * 1000).toLocaleString('fr-FR', { dateStyle: 'short', timeStyle: 'short' })],
      ['', line(status.usage.requests, status.usage.prompt_tokens, status.usage.completion_tokens)]);
  }
  if (u.status === 'fulfilled') {
    const days = u.value.days || [], add = (k) => days.reduce((a, d) => a + d[k], 0);
    if (days.length) {
      const d = days[0];
      totals.push([new Date(d.day + 'T12:00').toLocaleDateString('fr-FR', { day: 'numeric', month: 'long' }), line(d.requests, d.prompt_tokens, d.generated_tokens)],
        [`${days.length} derniers jours servis`, line(add('requests'), add('prompt_tokens'), add('generated_tokens'))]);
    }
  }
  facts('totals', totals);
}

// Une lecture à la fois : un service occupé ne reçoit pas les demandes empilées.
function every(ms, task) {
  let running = false;
  const run = async () => {
    if (running) return;
    running = true;
    try { await task(); } finally { running = false; }
  };
  run();
  setInterval(run, ms);
  document.addEventListener('visibilitychange', run);
}
every(1000, pollSpeed);
every(5000, pollRest);
