// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Le tableau de bord du moteur, d'après l'organisation de la page de Basalt (https://github.com/jesdga95/basalt).  Le
    service pousse un instantané par seconde, et à chaque changement (follow, commun.js) ; la page ne fait que le montrer.
    Le journal a son propre flux, ouvert avec son onglet.  profile.js ajoute la session de la page aux demandes.
*/
import '../js/profile.js';
import { $, el, number, rate, seconds, clock, STATES, originOf, follow } from './commun.js';
import { drawExperts, drawMemory, drawBasalt, cellAt } from './carte.js';

const SVG = 'http://www.w3.org/2000/svg';
const WINDOW = 60, BARS = 30;
const HEAT = { nominal: 'normale', fair: 'assez chaude', serious: 'chaude', critical: 'critique' };
const PHASES = { reading: 'Lit', thinking: 'Réfléchit', answering: 'Répond', tool: 'Appelle un outil' };
const speeds = [];
let now = null, days = [], tab = 'req';

function svg(tag, attrs, text) {
  const e = document.createElementNS(SVG, tag);
  for (const [k, v] of Object.entries(attrs || {})) e.setAttribute(k, v);
  if (text !== undefined) e.textContent = text;
  return e;
}
// Les Go de la mémoire, comme macOS les compte (64 Go pour ce Mac).
const giga = (v) => number(v / 2 ** 30, 1) + ' Go';
const compact = (v) => v.toLocaleString('fr-FR', { notation: 'compact', maximumFractionDigits: 1 });
const computed = (r) => Math.max(0, r.prompt_tokens - r.cached_tokens);
const share = (part, all) => all > 0 ? number(100 * part / all) + ' %' : '–';
const finished = () => (now.requests || []).filter((r) => r.state === 'done');
const nameOf = (id) => ((now.models || []).find((m) => m.id === id) || {}).name || id;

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

// Une bulle sur une case, au pointeur comme au clavier.
function hint(node, text) {
  node.onpointermove = (e) => tip(e, text());
  node.onpointerleave = node.onblur = (e) => tip(e, '');
  node.onfocus = () => {
    const b = node.getBoundingClientRect();
    tip({ clientX: b.left, clientY: b.top }, text());
  };
}

// Le haut de l'échelle : 1, 2 ou 5 fois une puissance de dix.
function ceiling(v) {
  const p = 10 ** Math.floor(Math.log10(Math.max(v, 1)));
  return [1, 2, 5, 10].map((k) => k * p).find((k) => k >= v);
}

// Le cadre d'un graphique à la taille de sa boîte, avec son échelle de 0 à top.
function frame(box, top, label, show = compact) {
  const W = Math.max(box.clientWidth, 160), H = box.clientHeight, L = 48, R = 6, T = 8, B = 20;
  const root = svg('svg', { viewBox: `0 0 ${W} ${H}`, role: 'img', 'aria-label': label });
  const y = (v) => T + (H - T - B) * (1 - Math.min(v, top) / top);
  for (const v of [0, top / 2, top]) {
    root.append(svg('line', { class: 'grid', x1: L, x2: W - R, y1: y(v), y2: y(v) }),
      svg('text', { x: L - 6, y: y(v) + 4, 'text-anchor': 'end' }, show(v)));
  }
  return { root, W, H, L, R, T, B, y };
}

// La courbe de la dernière minute ; points : [{t, v}], say dit une valeur dans la bulle.
function curve(box, points, cls, name, top, say, show) {
  const end = points.length ? points[points.length - 1].t : Date.now() / 1000;
  const f = frame(box, top, name + ', dernière minute', show);
  const x = (t) => f.L + (f.W - f.L - f.R) * (1 - (end - t) / WINDOW);
  const seen = points.filter((p) => end - p.t <= WINDOW && typeof p.v === 'number');
  // Une coupure (page cachée, service arrêté) sépare la courbe en morceaux.
  const parts = [];
  seen.forEach((p, i) => {
    if (!i || p.t - seen[i - 1].t > 8) parts.push([]);
    parts[parts.length - 1].push(p);
  });
  for (const p of parts) {
    const d = p.map((s, i) => (i ? 'L' : 'M') + x(s.t).toFixed(1) + ' ' + f.y(s.v).toFixed(1)).join(' ');
    f.root.append(svg('path', { class: 'area ' + cls, d: `${d} L${x(p[p.length - 1].t).toFixed(1)} ${f.y(0)} L${x(p[0].t).toFixed(1)} ${f.y(0)} Z` }),
      svg('path', { class: 'line ' + cls, d }));
  }
  f.root.append(svg('text', { x: f.L, y: f.H - 5 }, 'il y a 1 min'),
    svg('text', { x: f.W - f.R, y: f.H - 5, 'text-anchor': 'end' }, 'maintenant'));
  const cross = svg('line', { class: 'cross', y1: f.T, y2: f.H - f.B, visibility: 'hidden' });
  f.root.append(cross);
  f.root.onpointermove = (e) => {
    const r = f.root.getBoundingClientRect();
    const t = end - WINDOW * (1 - ((e.clientX - r.left) * f.W / r.width - f.L) / (f.W - f.L - f.R));
    const s = seen.reduce((a, b) => !a || Math.abs(b.t - t) < Math.abs(a.t - t) ? b : a, null);
    cross.setAttribute('visibility', s && Math.abs(s.t - t) <= 5 ? 'visible' : 'hidden');
    if (!s || Math.abs(s.t - t) > 5) return tip(e, '');
    cross.setAttribute('x1', x(s.t));
    cross.setAttribute('x2', x(s.t));
    tip(e, clock(s.t) + '\n' + say(s.v));
  };
  f.root.onpointerleave = (e) => { cross.setAttribute('visibility', 'hidden'); tip(e, ''); };
  box.replaceChildren(f.root);
}

// ----- le bandeau

// En cours, la vitesse du moment ; au repos, celle de la dernière demande assez longue pour la mesurer (les seuils du service).
function showSpeed(id, live, key, enough) {
  const last = finished().find(enough), busy = now.live.active > (id === 'write' ? now.live.reading : 0) && live > 0.05 && (id === 'write' || now.live.reading > 0);
  $(id).textContent = rate(busy ? live : last ? last[key] : 0);
  $(id).classList.toggle('idle', !busy);
  $(id + '-note').textContent = busy ? 'en ce moment' : last ? 'dernière demande' : now.requests ? 'rien à mesurer encore' : '';
  curve($('chart-' + id), speeds.map((s) => ({ t: s.t, v: s[id] })), id, id === 'read' ? 'Lecture' : 'Écriture',
    ceiling(Math.max(10, ...speeds.map((s) => s[id]))), (v) => number(v, 1) + ' jetons/s');
}

hint($('write-box'), () => now ? `Meilleure depuis le démarrage : ${rate(now.best.generation_per_second)} jetons/s\n` +
  `${number(now.cache.conversations)} conversations gardées, ${giga(now.cache.bytes)}` : '');
hint($('read-box'), () => {
  if (!now) return '';
  const r = finished()[0];
  return `Meilleure depuis le démarrage : ${rate(now.best.prompt_per_second)} jetons/s` +
    (r ? `\nDernière question : ${number(r.prompt_tokens)} jetons, ${share(r.cached_tokens, r.prompt_tokens)} repris du cache` : '');
});

function key(name, text) {
  const k = el('span', '', 'key');
  k.style.background = `var(${name})`;
  return [k, ' ' + text + ' '];
}

function showMap() {
  const models = now.models || [], loading = Object.entries(now.loading || {}).filter(([, s]) => s === 'loading').map(([id]) => id);
  if (!models.length) {
    $('map-title').textContent = 'Mémoire';
    $('map-note').textContent = loading.length ? 'Chargement de ' + loading.join(', ') + '…' : 'Aucun modèle chargé.';
    $('map-legend').replaceChildren();
    return drawBasalt();
  }
  const map = now.experts_map;
  $('about-experts').hidden = !map;
  if (map) {
    $('map-title').textContent = 'Experts';
    $('map-note').textContent = `${nameOf(map.model)} : ${number(map.total)} experts sur ${map.layers} couches, ${map.recent.length} montrés`;
    $('map-legend').replaceChildren(...key('--c-write', 'vient de servir'), ...key('--line', 'au repos'), '· 100 % dans la mémoire du Mac');
    $('map').setAttribute('aria-label', 'Experts qui viennent de servir');
    return drawExperts(map);
  }
  const h = now.hardware, weights = models.reduce((a, m) => a + (m.bytes || 0), 0);
  const used = Math.max(0, h.memory_used - weights - now.cache.bytes), free = Math.max(0, h.memory_total - h.memory_used);
  $('map-title').textContent = 'Mémoire';
  $('map-note').textContent = models.map((m) => m.name || m.id).join(', ');
  const parts = [['--c-write', weights, 'modèles'], ['--c-cached', now.cache.bytes, 'conversations'], ['--c-read', used, 'autres programmes'], ['--line', free, 'libre']];
  $('map-legend').replaceChildren(...parts.flatMap(([c, v, n]) => key(c, `${n} ${giga(v)}`)));
  $('map').setAttribute('aria-label', parts.map(([, v, n]) => `${n} ${giga(v)}`).join(', '));
  drawMemory(parts.map(([c, v, n]) => ({ color: c, bytes: v, name: `${n} : ${giga(v)}` })));
}
$('map').onpointermove = (e) => {
  const c = cellAt(e);
  tip(e, !c ? '' : c.name || (c.expert === undefined ? '' : `Couche ${c.layer + 1}, expert ${c.expert + 1}\n${number(c.routed, 1)} appels par seconde`));
};
$('map').onpointerleave = (e) => tip(e, '');

// ----- les onglets

function cells(values) {
  const tr = document.createElement('tr');
  tr.append(...values.map((v) => v instanceof Node ? v : el('td', v)));
  return tr;
}

function showRequests() {
  const queue = now.queue || [], list = now.requests || [];
  $('queue-card').hidden = !queue.length;
  $('queue').replaceChildren(...queue.map((q) => cells([nameOf(q.model), originOf(q), number(q.prompt_tokens) + ' jetons', seconds(q.elapsed_ms)])));
  $('rows-box').hidden = !list.length;
  $('rows-empty').textContent = !now.requests ? 'Les demandes ne se lisent que depuis le Mac ou la maison, jamais par Internet.'
    : list.length ? 'Appuyer sur l’heure montre la question et la réponse.' : 'Aucune demande depuis le démarrage de Gulliver.';
  const rows = list.map((r) => {
    const link = Object.assign(el('a', clock(r.started)), { href: 'demandes.html#id=' + r.id }), first = el('td');
    first.append(link);
    const slot = r.state === 'active' && (now.slots || []).find((s) => s.id === r.id);
    const q = slot || r, known = r.state === 'done';
    const took = known ? r.queued_ms + r.prompt_ms + r.generation_ms : 1000 * ((r.state === 'active' ? now.time : r.t) - r.started);
    return cells([first, nameOf(r.model), originOf(r), slot ? (PHASES[slot.phase] || '').toLowerCase() : STATES[r.state], seconds(took),
      number(q.prompt_tokens), share(q.cached_tokens, q.prompt_tokens), known ? rate(r.prompt_per_second) : '–',
      known ? seconds(r.queued_ms + r.prompt_ms) : '–', number(q.generated_tokens), known ? rate(r.generation_per_second) : '–']);
  });
  // Garder le lien au clavier d'une seconde à l'autre.
  const held = document.activeElement && $('rows').contains(document.activeElement) ? document.activeElement.getAttribute('href') : '';
  $('rows').replaceChildren(...rows);
  if (held) for (const a of $('rows').querySelectorAll('a')) if (a.getAttribute('href') === held) a.focus({ preventScroll: true });
}

const describe = (r) => `${clock(r.t)} · ${nameOf(r.model)}\n${number(r.cached_tokens)} repris du cache\n${number(computed(r))} lus à ` +
  `${rate(r.prompt_per_second)} jetons/s\n${number(r.generated_tokens)} écrits à ${rate(r.generation_per_second)} jetons/s`;

function bars() {
  const box = $('chart-requests'), shown = finished().slice(0, BARS).reverse();
  $('legend').hidden = !shown.length;
  if (!shown.length) return box.replaceChildren(el('p', now.requests ? 'Aucune réponse depuis le démarrage de Gulliver.'
    : 'Le détail des demandes ne se lit que depuis le Mac ou la maison, jamais par Internet.', 'faint'));
  const f = frame(box, ceiling(Math.max(...shown.map((r) => r.prompt_tokens + r.generated_tokens))), 'Jetons des dernières demandes');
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
    hint(hit, () => describe(r));
    f.root.append(hit);
  });
  f.root.append(svg('text', { x: f.L, y: f.H - 5 }, 'plus ancienne'));
  if (shown.length > 6) f.root.append(svg('text', { x: f.L + slot * shown.length, y: f.H - 5, 'text-anchor': 'end' }, 'dernière'));
  box.replaceChildren(f.root);
}

const add = (k) => days.reduce((a, d) => a + d[k], 0);
let barsOf = '';
function showStats() {
  const r = finished()[0], t = now.totals;
  // Les barres ne sont redessinées qu'à une demande de plus : la bulle ouverte reste en place.
  const mark = [r ? r.id : 0, $('chart-requests').clientWidth, !!now.requests].join('/');
  if (mark !== barsOf) bars();
  barsOf = mark;
  facts('last', r ? [['Fin', clock(r.t)], ['Modèle', nameOf(r.model)], ['Question', number(r.prompt_tokens) + ' jetons'],
    ['Repris du cache', share(r.cached_tokens, r.prompt_tokens)], ['Attente', seconds(r.queued_ms)],
    ['Lecture', `${seconds(r.prompt_ms)}, ${rate(r.prompt_per_second)} jetons/s`],
    ['Écriture', `${seconds(r.generation_ms)}, ${rate(r.generation_per_second)} jetons/s`], ['Réponse', number(r.generated_tokens) + ' jetons']]
    : [['–', 'rien à montrer']]);
  facts('best', [['Écriture', rate(now.best.generation_per_second) + ' jetons/s'], ['Lecture', rate(now.best.prompt_per_second) + ' jetons/s']]);
  facts('cache', [['Conversations', number(now.cache.conversations)], ['Place prise', giga(now.cache.bytes)], ['Place permise', giga(now.cache.budget)]]);
  const line = (n, p, g) => `${number(n)} demandes, ${compact(p)} jetons lus, ${compact(g)} écrits`;
  const totals = [['Depuis le ' + new Date(now.started_at * 1000).toLocaleString('fr-FR', { dateStyle: 'short', timeStyle: 'short' }),
    line(t.requests, t.prompt_tokens, t.generated_tokens)]];
  if (days.length) totals.push([`${days.length} derniers jours servis`, line(add('requests'), add('prompt_tokens'), add('generated_tokens'))]);
  facts('totals', totals);
  showCost();
}

const store = (k, v) => { try { return v === undefined ? localStorage.getItem(k) || '' : localStorage.setItem(k, v); } catch (e) { return ''; } };
function showCost() {
  const a = Number($('price-in').value) || 0, b = Number($('price-out').value) || 0;
  const euros = (p, g) => a || b ? ((p * a + g * b) / 1e6).toLocaleString('fr-FR', { style: 'currency', currency: 'EUR' }) : 'tapez un prix';
  const out = [['Depuis le démarrage', euros(now.totals.prompt_tokens, now.totals.generated_tokens)]];
  if (days.length) out.push([`${days.length} derniers jours servis`, euros(add('prompt_tokens'), add('generated_tokens'))]);
  facts('cost', out);
}
for (const id of ['price-in', 'price-out']) {
  $(id).value = store('gulliver.' + id);
  $(id).addEventListener('input', () => { store('gulliver.' + id, $(id).value); if (now) showCost(); });
}

function showSlots() {
  const box = $('slots');
  if (!now.slots) return box.replaceChildren(el('p', 'Les places ne se lisent que depuis le Mac ou la maison, jamais par Internet.', 'faint'));
  const out = [];
  for (const m of (now.models || []).filter((x) => !x.embedding)) {
    const busy = now.slots.filter((s) => s.model === m.id), row = el('div', '', 'row small');
    out.push(el('h2', `${m.name || m.id} : ${busy.length} place${busy.length > 1 ? 's' : ''} prise${busy.length > 1 ? 's' : ''} sur ${m.max_sequences}`, 'part'));
    for (const s of busy) {
      const card = el('section', '', 'card'), list = el('dl'), done = s.phase === 'reading' ? s.prompt_done / Math.max(1, s.prompt_tokens) : 1;
      const bar = el('div', '', 'gauge'), fill = el('span');
      fill.style.width = 100 * done + '%';
      bar.append(fill);
      const pairs = [['Question', `${number(s.prompt_done)} sur ${number(s.prompt_tokens)} jetons`], ['Repris du cache', share(s.cached_tokens, s.prompt_tokens)],
        ['Écrits', number(s.generated_tokens) + ' jetons'], ['Contexte pris', number(100 * (s.prompt_done + s.generated_tokens) / (m.context || 1), 1) + ' %'], ['Depuis', seconds(s.elapsed_ms)]];
      list.append(...pairs.flatMap(([k, v]) => [el('dt', k), el('dd', v)]));
      card.append(el('h2', s.ahead ? 'Relecture d’avance' : `${originOf(s)} · ${PHASES[s.phase] || ''}`), bar, list);
      row.append(card);
    }
    const last = finished().find((r) => r.model === m.id), free = el('section', '', 'card');
    free.append(el('h2', busy.length ? 'Places libres' : 'Au repos'), el('p', `${m.max_sequences - busy.length} libres` +
      (last ? `. Dernière demande à ${clock(last.t)} : ${number(last.prompt_tokens)} jetons lus, ${number(last.generated_tokens)} écrits.` : '.'), 'faint'));
    if (m.drafted_total) free.append(el('p', `Brouillons gardés : ${share(m.draft_kept_total, m.drafted_total)}`, 'faint'));
    row.append(free);
    out.push(row);
  }
  box.replaceChildren(...(out.length ? out : [el('p', 'Aucun modèle chargé.', 'faint')]));
}

const GAUGES = [['gpu', 'GPU', 'write', (v) => number(v) + ' %', () => 100], ['cpu', 'Processeur', 'read', (v) => number(v) + ' %', () => 100],
  ['watts', 'Puissance du Mac', 'write', (v) => number(v) + ' W', (m) => ceiling(Math.max(50, m))],
  ['chip', 'Puce', 'write', (v) => number(v) + ' °C', () => 110],
  ['memory_used', 'Mémoire prise', 'cached', giga, () => now.hardware.memory_total, (v) => number(v / 2 ** 30)],
  ['disk_read', 'Lecture du disque', 'read', (v) => number(v / 1e6, v < 1e7 ? 1 : 0) + ' Mo/s', (m) => 1e6 * ceiling(Math.max(10, m / 1e6)), (v) => number(v / 1e6)]];
function showHardware() {
  const h = now.hardware, box = $('hardware');
  for (const [k, name, cls, say, top, show] of GAUGES) {
    let card = $('hw-' + k);
    if (!card) {
      card = Object.assign(el('section', '', 'card'), { id: 'hw-' + k });
      card.append(el('h2', name), el('p', '', 'mid'), el('div', '', 'chart'));
      box.append(card);
    }
    // Une mesure que ce Mac ne donne pas ne s'affiche pas.
    card.hidden = !h.history.some((s) => typeof s[k] === 'number');
    if (card.hidden) continue;
    card.children[1].textContent = (typeof h[k] === 'number' ? say(h[k]) : '–') + (k === 'chip' ? `, ${HEAT[h.thermal_state] || h.thermal_state}` : '');
    const points = h.history.map((s) => ({ t: s.t, v: s[k] }));
    curve(card.children[2], points, cls, name, top(Math.max(0, ...points.map((p) => p.v || 0))), say, show);
  }
  facts('models', (now.models || []).map((m) => [m.name || m.id, [giga(m.bytes || 0), m.quantization, m.embedding ? 'recherche' : `contexte ${compact(m.context || 0)}`,
    m.experts ? `${number(m.experts)} experts par couche` : ''].filter(Boolean).join(' · ')]));
}

// ----- le journal

let logging = null, warnings = false, waitLog = 0;
const lines = [];
const serious = (l) => /\[(warning|error)\]/.test(l.slice(0, 40));
function showLog(more) {
  const box = $('log'), low = box.scrollHeight - box.scrollTop - box.clientHeight < 40;
  const shown = (more || lines).filter((l) => !warnings || serious(l)).map((l) => el('div', l, serious(l) ? 'warn' : ''));
  if (more) box.append(...shown); else box.replaceChildren(...shown);
  while (box.childElementCount > 1000) box.firstChild.remove();
  if (low || !more) box.scrollTop = box.scrollHeight;
}

async function followLog() {
  if (logging || tab !== 'logs' || document.hidden) return;
  const mine = logging = new AbortController();
  clearTimeout(waitLog);
  let again = 3000;
  try {
    const r = await fetch('/gulliver/v1/logs/stream', { signal: mine.signal, cache: 'no-store' });
    if (!r.ok) {
      $('log-state').textContent = r.status === 401 ? 'Ouvrez d’abord Gulliver sur cet appareil, puis rechargez cette page.'
        : r.status === 503 ? 'Trop de pages suivent déjà le journal ; nouvel essai dans 30 secondes.'
          : 'Le journal ne se lit que depuis le Mac ou la maison, par l’administrateur, jamais par Internet.';
      again = r.status === 503 ? 30000 : 0;
      return;
    }
    // Le flux recommence par toutes les lignes en mémoire.
    lines.length = 0;
    showLog();
    $('log-state').textContent = '';
    const reader = r.body.pipeThrough(new TextDecoderStream()).getReader();
    for (let text = ''; ;) {
      const { value, done } = await reader.read();
      if (done) break;
      text += value;
      const parts = text.split('\n\n');
      text = parts.pop();
      for (const p of parts) {
        if (!p.startsWith('data: ')) continue;
        const o = JSON.parse(p.slice(6)), more = (o.lost ? [`… ${o.lost} lignes perdues …`] : []).concat(o.lines);
        lines.push(...more);
        lines.splice(0, Math.max(0, lines.length - 1000));
        showLog(more);
      }
    }
    $('log-state').textContent = 'Le service s’est arrêté ; nouvel essai…';
  } catch (e) {
    if (!mine.signal.aborted) $('log-state').textContent = 'Le service ne répond pas ; nouvel essai…';
  } finally {
    if (logging === mine) logging = null;
    if (!mine.signal.aborted && again) waitLog = setTimeout(followLog, again);
  }
}
function leaveLog() {
  clearTimeout(waitLog);
  if (logging) logging.abort();
  logging = null;
}
document.addEventListener('visibilitychange', () => document.hidden ? leaveLog() : followLog());
$('tab-logs').addEventListener('click', (e) => {
  const b = e.target.closest('button[data-log]');
  if (!b) return;
  warnings = b.dataset.log === 'warnings';
  for (const o of $('tab-logs').querySelectorAll('button[data-log]')) o.setAttribute('aria-pressed', String(o === b));
  showLog();
});

// ----- l'ensemble

const SHOW = { req: showRequests, stats: showStats, slots: showSlots, hw: showHardware, logs: () => {} };
function show() {
  if (!now) return;
  showSpeed('read', now.live.read, 'prompt_per_second', (r) => computed(r) >= 64);
  showSpeed('write', now.live.write, 'generation_per_second', (r) => r.generated_tokens >= 8);
  showMap();
  SHOW[tab]();
}

function open(name) {
  tab = SHOW[name] ? name : 'req';
  for (const b of $('tabs').children) {
    const mine = b.dataset.tab === tab;
    b.setAttribute('aria-selected', String(mine));
    b.tabIndex = mine ? 0 : -1;
    $('tab-' + b.dataset.tab).hidden = !mine;
  }
  if (tab === 'logs') followLog(); else leaveLog();
  show();
}
const choose = (name) => { history.replaceState(null, '', '#tab=' + name); open(name); };
$('tabs').addEventListener('click', (e) => { const b = e.target.closest('button'); if (b) choose(b.dataset.tab); });
$('tabs').addEventListener('keydown', (e) => {
  const list = [...$('tabs').children], step = { ArrowRight: 1, ArrowLeft: -1 }[e.key];
  if (!step) return;
  const next = list[(list.indexOf(document.activeElement) + step + list.length) % list.length];
  choose(next.dataset.tab);
  next.focus();
});
document.addEventListener('keydown', (e) => {
  if (e.ctrlKey || e.metaKey || e.altKey || e.target.closest('input, textarea')) return;
  const b = e.key.toLowerCase() === 'l' ? $('tabs').lastElementChild : /^[1-5]$/.test(e.key) ? $('tabs').children[e.key - 1] : null;
  if (b) choose(b.dataset.tab);
});
const fromAddress = () => open((/tab=(\w+)/.exec(location.hash) || [])[1]);
addEventListener('hashchange', fromAddress);
addEventListener('resize', show);

async function readDays() {
  if (document.hidden) return;
  try {
    const r = await fetch('/gulliver/v1/usage', { cache: 'no-store' });
    if (r.ok) days = (await r.json()).days || [];
  } catch (e) {
    // Les totaux par jour attendent la prochaine lecture.
  }
}
readDays();
setInterval(readDays, 60000);
fromAddress();

follow((s) => {
  now = s;
  speeds.push({ t: Date.now() / 1000, read: s.live.active ? s.live.read : 0, write: s.live.active ? s.live.write : 0 });
  while (speeds.length && speeds[0].t < Date.now() / 1000 - WINDOW - 5) speeds.shift();
  const busy = s.live.active, waiting = s.live.waiting;
  $('phase').hidden = !PHASES[s.live.phase];
  $('phase').textContent = PHASES[s.live.phase] || '';
  $('state').classList.remove('down');
  $('state').textContent = (s.state === 'starting' ? 'Gulliver démarre' : busy ? `${busy} réponse${busy > 1 ? 's' : ''} en cours` : 'Au repos')
    + (waiting ? `, ${waiting} en attente` : '') + ` · Gulliver ${s.version}`;
  show();
}, () => {
  $('phase').hidden = true;
  $('state').classList.add('down');
  $('state').textContent = 'Le service ne répond pas : les chiffres affichés sont les derniers lus.';
});
