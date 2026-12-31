// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

// Ce que partagent le tableau de bord et l'écran « Demandes ».

export const $ = (id) => document.getElementById(id);
export const el = (tag, text, cls) => Object.assign(document.createElement(tag), { textContent: text === undefined ? '' : text, className: cls || '' });
export const number = (v, n = 0) => (v || 0).toLocaleString('fr-FR', { minimumFractionDigits: n, maximumFractionDigits: n });
export const rate = (v) => v > 0 ? number(v, v >= 100 ? 0 : 1) : '–';
export const seconds = (ms) => ms >= 60000 ? `${Math.floor(ms / 60000)} min ${number(ms % 60000 / 1000)} s` : number(ms / 1000, ms < 10000 ? 2 : 0) + ' s';
export const clock = (t) => new Date(t * 1000).toLocaleTimeString('fr-FR');
export const ORIGINS = { chat: 'Discussion', background: 'Travail de fond', evaluation: 'Évaluation', api: 'Autre programme' };
export const STATES = { active: 'en cours', done: 'finie', error: 'en erreur', cancelled: 'interrompue' };
export const originOf = (r) => r.private ? 'Discussion privée' : ORIGINS[r.origin] || 'Travail de fond';

/*
    Suit l'état du service : le flux tant que la page est visible, sinon rien.  Quand le flux est refusé (par Internet, ou
    huit pages déjà ouvertes), l'état est relu toutes les cinq secondes, et le flux redemandé toutes les 30 secondes.
    onState reçoit chaque instantané ; onLost, l'absence de réponse.
*/
export function follow(onState, onLost) {
  let source = null, reading = 0, asking = 0;
  const stop = () => {
    if (source) source.close();
    source = null;
    clearInterval(reading);
    clearTimeout(asking);
    reading = 0;
  };
  const read = async () => {
    try {
      const r = await fetch('/gulliver/v1/state', { cache: 'no-store' });
      if (!r.ok) throw new Error(String(r.status));
      onState(await r.json());
    } catch (e) {
      onLost();
    }
  };
  const start = () => {
    stop();
    if (document.hidden) return;
    source = new EventSource('/gulliver/v1/state/stream');
    source.onmessage = (e) => {
      clearInterval(reading);
      reading = 0;
      onState(JSON.parse(e.data));
    };
    source.onerror = () => {
      // Une coupure se répare seule (le navigateur se reconnecte) ; un refus ferme le flux.
      if (!source || source.readyState !== EventSource.CLOSED) return onLost();
      read();
      if (!reading) reading = setInterval(read, 5000);
      asking = setTimeout(start, 30000);
    };
  };
  document.addEventListener('visibilitychange', start);
  start();
}
