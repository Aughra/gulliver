// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Les dernières demandes et leurs réponses.  La liste sans ses textes est relue toutes les cinq secondes ; les textes
    (GET /gulliver/v1/requests?texts=1) seulement quand une réponse est arrivée.  profile.js ajoute la session de la page
    aux demandes : le service la veut depuis la maison.  Les textes sont posés tels quels, jamais comme du HTML.
*/
import '../js/profile.js';

const $ = (id) => document.getElementById(id);
const ORIGINS = { chat: 'Discussion', background: 'Travail de fond', evaluation: 'Évaluation', api: 'Autre programme' };
const opened = new Set();
let list = null, origin = '', seen = null;

const el = (tag, cls, text) => Object.assign(document.createElement(tag), { className: cls || '', textContent: text || '' });
const number = (v, n = 0) => (v || 0).toLocaleString('fr-FR', { maximumFractionDigits: n });
const clock = (t) => new Date(t * 1000).toLocaleTimeString('fr-FR');

async function get(query) {
  const r = await fetch('/gulliver/v1/requests' + query, { cache: 'no-store' });
  if (!r.ok) throw Object.assign(new Error(String(r.status)), { status: r.status });
  return r.json();
}

function block(name, text) {
  const box = el('div', 'said ' + (name === 'Question' ? 'asked' : 'told'));
  box.append(el('h3', '', name), el('div', 'words', text));
  return box;
}

function card(r) {
  const d = el('details', 'card exchange');
  // La page de Gulliver fait relire la discussion d'avance, avec un point pour question (web/js/background.js).
  const ahead = r.origin === 'background' && r.question === '.';
  const first = ahead ? '(relecture d’avance d’une discussion, pour répondre plus vite)' : (r.question || '').trim() || '(sans texte)';
  const top = el('summary');
  top.append(el('span', 'line', first.slice(0, 300)),
    el('span', 'faint', `${clock(r.t)} · ${r.private ? 'Discussion privée' : ORIGINS[r.origin] || r.origin} · ${number(r.prompt_tokens)} jetons lus, ${number(r.generated_tokens)} écrits` +
      (r.generation_per_second > 0 ? ` à ${number(r.generation_per_second, 1)} jetons/s` : '')));
  d.append(top);
  d.append(block('Question', r.question || '(sans texte)'), block('Réponse', r.answer || '(sans texte : appel d’un outil, ou raisonnement seul)'));
  d.append(el('p', 'faint', r.model));
  d.open = opened.has(r.id);
  d.addEventListener('toggle', () => { if (d.open) opened.add(r.id); else opened.delete(r.id); });
  return d;
}

const chosen = () => list.filter((r) => !origin || r.origin === origin);

function count() {
  const shown = chosen();
  $('state').textContent = shown.length ? `${shown.length} demande${shown.length > 1 ? 's' : ''}, la plus récente en premier. Appuyer sur une ligne montre la réponse.`
    : list.length ? 'Aucune demande de cette sorte.' : 'Aucune demande depuis le démarrage de Gulliver.';
}

function show() {
  if (!list) return;
  count();
  $('exchanges').replaceChildren(...chosen().map(card));
}

let running = false;
async function poll() {
  if (document.hidden || running) return;
  running = true;
  try {
    const light = await get('');
    const mark = light.started_at + '/' + (light.requests.length ? light.requests[0].id : 0);
    if (mark !== seen) {
      const full = await get('?texts=1');
      if (list && !mark.startsWith(seen.split('/')[0] + '/')) opened.clear();
      list = full.requests;
      seen = full.started_at + '/' + (list.length ? list[0].id : 0);
      show();
    } else {
      // L'état seul : redessiner la liste perdrait un texte sélectionné ou la place dans une longue réponse.
      count();
    }
  } catch (e) {
    $('state').textContent = e.status === 401 ? 'Ouvrez d’abord Gulliver sur cet appareil, puis rechargez cette page.'
      : e.status === 403 ? 'Les demandes ne se lisent que depuis le Mac ou la maison, par l’administrateur, jamais par Internet.'
        : 'Le service ne répond pas.';
  } finally {
    running = false;
  }
}

$('filters').addEventListener('click', (e) => {
  const b = e.target.closest('button');
  if (!b) return;
  origin = b.dataset.origin;
  for (const o of $('filters').children) o.setAttribute('aria-pressed', String(o === b));
  show();
});
document.addEventListener('visibilitychange', poll);
poll();
setInterval(poll, 5000);
