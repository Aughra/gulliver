// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Les demandes et leurs réponses, avec les quatre vues du moniteur de Basalt.  Le flux de l'état (commun.js) dit quand
    une demande arrive ou finit ; la liste avec ses questions et la demande ouverte ne sont relues qu'à ce moment, et la
    demande ouverte chaque seconde tant qu'elle est en cours.  profile.js ajoute la session de la page : le service la veut
    depuis la maison.  Les textes sont posés tels quels, jamais comme du HTML.
*/
import '../js/profile.js';
import { $, el, number, rate, seconds, clock, STATES, originOf, follow } from './commun.js';

const ROLES = { system: 'Consignes', user: 'Question', assistant: 'Réponse du modèle', tool: 'Résultat d’un outil' };
let list = null, mark = '', show = '', view = 'read', chosen = 0, detail = null, drawn = '';

async function get(path) {
  const r = await fetch('/gulliver/v1/requests' + path, { cache: 'no-store' });
  if (!r.ok) throw Object.assign(new Error(String(r.status)), { status: r.status });
  return r.json();
}

const pretty = (v) => JSON.stringify(v, null, 2);
const titleOf = (r) => {
  // La page de Gulliver fait relire la discussion d'avance, avec un point pour question (web/js/background.js).
  if (r.origin === 'background' && r.question === '.') return '(relecture d’avance d’une discussion, pour répondre plus vite)';
  return (r.question || '').trim() || '(sans texte)';
};

function visible() {
  const words = $('search').value.trim().toLowerCase(), origin = $('origin').value;
  return (list || []).filter((r) => (!show || r.state === show || (show === 'error' && r.state === 'cancelled')) && (!origin || r.origin === origin)
    && (!words || [r.id, r.model, r.question, originOf(r)].join(' ').toLowerCase().includes(words)));
}

function showList() {
  if (!list) return;
  const shown = visible(), busy = list.filter((r) => r.state === 'active').length;
  $('state').textContent = !list.length ? 'Aucune demande depuis le démarrage de Gulliver.'
    : `${shown.length} demande${shown.length > 1 ? 's' : ''}, la plus récente en premier${busy ? `, ${busy} en cours` : ''}.`;
  const box = $('list'), top = box.scrollTop;
  box.replaceChildren(...shown.map((r) => {
    const row = Object.assign(el('div', '', 'exchange ' + r.state), { id: 'r' + r.id });
    row.setAttribute('role', 'option');
    row.setAttribute('aria-selected', String(r.id === chosen));
    row.dataset.id = r.id;
    row.append(el('span', titleOf(r), 'line'), el('span', `${clock(r.started)} · ${originOf(r)}` + (r.state === 'done'
      ? ` · ${number(r.generated_tokens)} jetons écrits` : ` · ${STATES[r.state]}`), 'faint'));
    return row;
  }));
  box.scrollTop = top;
  if (chosen) box.setAttribute('aria-activedescendant', 'r' + chosen);
}

function block(name, text, cls) {
  const box = el('div', '', 'said ' + (cls || ''));
  box.append(el('h3', name), el('div', text, 'words'));
  return box;
}

const textOf = (content) => typeof content === 'string' ? content
  : (Array.isArray(content) ? content : []).map((p) => p.type === 'text' ? p.text : pretty(p)).join('\n');
const callOf = (c) => `${c.name || (c.function && c.function.name) || ''}\n${typeof (c.arguments || (c.function && c.function.arguments)) === 'string'
  ? c.arguments || c.function.arguments : pretty(c.arguments || (c.function && c.function.arguments) || {})}`;

const VIEWS = {
  read(d) {
    const out = [], messages = d.request.messages || (d.request.prompt ? [{ role: 'user', content: d.request.prompt }] : []);
    const last = messages.map((m) => m.role).lastIndexOf('user');
    // Les échanges d'avant la dernière question sont repliés : la page s'ouvre sur ce qui vient d'être demandé.
    if (last > 0) {
      const before = el('details', '', 'before');
      before.append(el('summary', `Avant la question : ${last} message${last > 1 ? 's' : ''}`),
        ...messages.slice(0, last).map((m) => block(ROLES[m.role] || m.role, textOf(m.content) + (m.tool_calls || []).map((c) => '\n' + callOf(c)).join(''), m.role)));
      out.push(before);
    }
    for (const m of messages.slice(Math.max(0, last)))
      out.push(block(ROLES[m.role] || m.role, textOf(m.content) + (m.tool_calls || []).map((c) => '\n' + callOf(c)).join(''), m.role === 'user' ? 'asked' : m.role));
    if (d.thinking) out.push(block('Réflexion', d.thinking, 'thought'));
    for (const c of d.tool_calls) out.push(block('Appel d’un outil', callOf(c), 'tool'));
    if (d.answer || !d.tool_calls.length) out.push(block('Réponse', d.answer || (d.state === 'active' ? '…' : '(sans texte)'), 'told'));
    if (d.state === 'error') out.push(block('Erreur', [d.error_code, d.error_message].filter(Boolean).join(' : '), 'failed'));
    return out;
  },
  tools(d) {
    const tools = d.request.tools || [];
    if (!tools.length) return [el('p', 'Aucun outil n’était proposé au modèle.', 'faint')];
    return tools.map((t) => {
      const f = t.function || t;
      return block(f.name || '', (f.description || '') + (f.parameters ? '\n\n' + pretty(f.parameters) : ''));
    });
  },
  request: (d) => [el('pre', pretty(d.request), 'words')],
  response: (d) => [el('pre', pretty({ state: d.state, finish_reason: d.finish_reason, reasoning_content: d.thinking || undefined, content: d.answer,
    tool_calls: d.tool_calls.length ? d.tool_calls : undefined, usage: d.done && d.done.usage, timings: d.done && d.done.timings,
    error: d.state === 'error' ? { code: d.error_code, message: d.error_message } : undefined }), 'words')]
};

function showDetail() {
  $('reader').hidden = !detail;
  if (!detail) return;
  const d = detail, text = view + JSON.stringify(d);
  // Sans nouveauté, rien n'est redessiné : un texte sélectionné ou la place dans une longue réponse resteraient sinon perdus.
  if (text === drawn) return;
  drawn = text;
  $('title').textContent = `Demande ${d.id} · ${originOf(d)} · ${d.model}`;
  $('facts').textContent = d.state === 'done' ? `Premier jeton après ${seconds(d.queued_ms + d.prompt_ms)}, dont ${seconds(d.prompt_ms)} de lecture : ` +
    `${number(d.prompt_tokens)} jetons, ${number(d.cached_tokens)} repris du cache. ${number(d.generated_tokens)} jetons écrits à ${rate(d.generation_per_second)} jetons/s.`
    : `Commencée à ${clock(d.started)}, ${STATES[d.state]}.`;
  for (const b of $('views').querySelectorAll('[data-view]')) b.setAttribute('aria-selected', String(b.dataset.view === view));
  const unfolded = $('view').querySelector('.before[open]');
  $('view').replaceChildren(...VIEWS[view](d));
  if (unfolded && $('view').querySelector('.before')) $('view').querySelector('.before').open = true;
}

function complain(e) {
  $('state').textContent = e.status === 401 ? 'Ouvrez d’abord Gulliver sur cet appareil, puis rechargez cette page.'
    : e.status === 403 ? 'Les demandes ne se lisent que depuis le Mac ou la maison, par l’administrateur, jamais par Internet.'
      : 'Le service ne répond pas.';
}

async function readDetail() {
  const id = chosen;
  if (!id) return;
  try {
    const d = await get('/' + id);
    if (id !== chosen) return;
    detail = d;
  } catch (e) {
    if (e.status !== 404) return complain(e);
    if (id !== chosen) return;
    // Plus de cent demandes sont passées depuis : ce qui est affiché reste, ou la page le dit.
    if (!detail) $('state').textContent = 'Cette demande n’est plus gardée.';
  }
  showDetail();
}

function choose(id, scroll) {
  if (!id || id === chosen && detail) return;
  chosen = id;
  detail = null;
  drawn = '';
  history.replaceState(null, '', '#id=' + id);
  showList();
  const row = $('r' + id);
  if (scroll && row) row.scrollIntoView({ block: 'nearest' });
  readDetail();
}

let running = false;
async function update(s) {
  if (!s.requests) return complain({ status: 403 });
  if (running) return;
  running = true;
  try {
    const now = s.started_at + '/' + s.requests.map((r) => r.id + r.state[0]).join(',');
    if (now !== mark) {
      // Les numéros repartent de un après un redémarrage.
      if (mark && !now.startsWith(mark.split('/')[0] + '/')) { chosen = 0; detail = null; }
      list = (await get('?texts=1')).requests;
      mark = now;
      if (!chosen && list.length && innerWidth > 900) choose(list[0].id);
      showList();
      if (detail && detail.state === 'active') await readDetail();
    } else if (detail && detail.state === 'active') await readDetail();
  } catch (e) {
    complain(e);
  } finally {
    running = false;
  }
}

$('list').addEventListener('click', (e) => {
  const row = e.target.closest('.exchange');
  if (!row) return;
  choose(Number(row.dataset.id));
  if (innerWidth <= 900) $('reader').scrollIntoView();
});
$('filters').addEventListener('click', (e) => {
  const b = e.target.closest('button');
  if (!b) return;
  show = b.dataset.show;
  for (const o of $('filters').children) o.setAttribute('aria-pressed', String(o === b));
  showList();
});
$('origin').addEventListener('change', showList);
$('search').addEventListener('input', showList);
$('views').addEventListener('click', (e) => {
  const b = e.target.closest('[data-view]');
  if (!b) return;
  view = b.dataset.view;
  showDetail();
});
async function copy() {
  try {
    await navigator.clipboard.writeText([...$('view').children].map((n) => n.innerText).join('\n\n'));
    $('copy').textContent = 'Copié';
  } catch (e) {
    // Le presse-papiers demande une adresse sûre : par le Wi-Fi en http, le texte se sélectionne à la main.
    $('copy').textContent = 'Copie impossible ici';
  }
  setTimeout(() => { $('copy').textContent = 'Copier'; }, 2000);
}
$('copy').addEventListener('click', copy);
document.addEventListener('keydown', (e) => {
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  if (e.target.closest('input, select')) {
    if (e.key === 'Escape') e.target.blur();
    return;
  }
  const k = e.key.toLowerCase(), step = { j: 1, arrowdown: 1, k: -1, arrowup: -1 }[k];
  if (step && (k.length === 1 || $('list').contains(document.activeElement))) {
    const shown = visible(), at = shown.findIndex((r) => r.id === chosen);
    const next = shown[Math.max(0, Math.min(shown.length - 1, at + step))];
    if (next) choose(next.id, true);
  } else if (/^[1-4]$/.test(k)) {
    view = ['read', 'tools', 'request', 'response'][k - 1];
    showDetail();
  } else if (k === 'c' && detail) copy();
  else if (k === '/') $('search').focus();
  else return;
  e.preventDefault();
});

const fromAddress = () => { const m = /id=(\d+)/.exec(location.hash); if (m) choose(Number(m[1]), true); };
addEventListener('hashchange', fromAddress);
fromAddress();
follow(update, () => complain({}));
