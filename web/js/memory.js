// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

// La mémoire des discussions (fork pour macOS : sortie d'app.js) : les faits sur l'utilisateur que le modèle
// d'arrière-plan tire des questions, leur réécriture dans les limites de sa taille et en français, le bail qui laisse
// un seul onglet la mettre à jour, et l'identifiant de cet onglet (tabId).

import * as store from './store.js';
import { generations } from './composer.js';
import { toast } from './dom.js';
import { t, tn } from './i18n.js';
import { settingSaved } from './preferences.js';
import { state } from './state.js';
import { backgroundContext, backgroundRates } from './status.js';
import { broadcast } from './tabs.js';

/*
    La mémoire est tenue par le service depuis Gulliver 7.36.0 (route /gulliver/v1/profile/memory/update, règles dans
    host/memory.mm, morceau 8 de docs/inventaire-javascript.md) : il lit les questions que la mémoire n'a pas lues, en
    tire les faits nouveaux par le modèle de fond, les vérifie contre les mots de l'utilisateur, les fusionne,
    enregistre la mémoire et marque les discussions lues, une mise à jour à la fois par profil.  La page la demande
    quand l'utilisateur est inactif depuis memoryIdle, applique ce que le service a enregistré à ses copies et aux autres
    onglets, et dit combien de faits ont rejoint la mémoire.  Elle garde les phrases de la mémoire (memorySentences,
    memoryParagraph), dont se servent les réglages quand l'utilisateur la modifie lui-même.
*/
const memoryIdle = 20000;
export const tabId = store.uid();
let memoryTimer = null;
export let memoryRunning = false;
export let memoryAbort = null;   // la mise à jour en cours, qu'une nouvelle question arrête

export function rememberLater() {
  if (!state.settings.memoryEnabled) return;
  clearTimeout(memoryTimer);
  memoryTimer = setTimeout(() => {
    memoryTimer = null;
    updateMemory().catch(() => {});
  }, memoryIdle);
}

// Les identifiants de connexion, les clés et les identifiants de paiement, que la mémoire ne garde que quand les
// réglages gardent les informations sensibles, quoi que le modèle ait écrit.
const secretPatterns = [
  /\b(mots? de passe|passwords?|passw[o\u00f6]rt|kennwort|contrase[n\u00f1]as?|parol[ae] d'ordine|passphrase|passcode)\b/i,
  /\b(pin|cvv|cvc|iban|bic|swift)\b/i,
  /\b(api[ _-]?keys?|cl[e\u00e9]s? d'api|access[ _-]?tokens?|bearer|secret[ _-]?keys?|private[ _-]?keys?|cl[e\u00e9]s? priv[e\u00e9]es?)\b/i,
  /\b(?:\d[ -]?){13,19}\b/,
  /[A-Za-z0-9+\/=_-]{32,}/
];

// Un fait sous forme de phrase de la mémoire : sans les marques d'une liste ni guillemets autour, sa première lettre en
// majuscule, avec son point final.
function sentenceOf(text) {
  let x = String(text || '').replace(/\s+/g, ' ').trim().replace(/^[-*\u2022]\s*/, '')
    .replace(/^["'\u00ab\u201c\u201e]+|["'\u00bb\u201d]+$/g, '').trim();
  if (!x) return '';
  x = x.charAt(0).toLocaleUpperCase() + x.slice(1);
  return /[.!?\u2026]$/.test(x) ? x : x + '.';
}

/*
    Les phrases d'une mémoire : les lignes des notes écrites sous forme de liste par une version antérieure, chacune
    devenant une phrase, ou les phrases d'un paragraphe, sans les secrets sauf si les réglages gardent les informations
    sensibles.
*/
export function memorySentences(text, sensitive) {
  const out = [];
  for (const line of String(text || '').split('\n').map((l) => l.trim()).filter(Boolean)) {
    if (/^[-*\u2022]\s*\S/.test(line)) out.push(sentenceOf(line));
    else for (const x of line.split(/(?<=[.!?\u2026])\s+(?=\S)/)) out.push(sentenceOf(x));
  }
  return out.filter((x) => x && (sensitive || !secretPatterns.some((re) => re.test(x))));
}

const wordCount = (lines) => lines.join(' ').split(/\s+/).filter(Boolean).length;

/*
    La mémoire telle qu'elle est gardée : ses phrases l'une après l'autre, dans la limite de words mots, les plus
    anciennes partant d'abord, sauf les phrases que l'utilisateur a écrites (pinned, un Set).
*/
export function memoryParagraph(sentences, words, pinned) {
  const list = sentences.slice();
  while (list.length > 1 && wordCount(list) > words) {
    const k = list.findIndex((x) => !(pinned && pinned.has(x)));
    if (k < 0) break;
    list.splice(k, 1);
  }
  return list.join(' ');
}

// Vrai quand une mémoire contient des notes écrites sous forme de liste, qui deviennent des phrases (memorySentences).
export function listMemory(text) {
  return /^\s*[-*\u2022]\s*\S/m.test(String(text || ''));
}

// Les copies d'une discussion dans cet onglet : celle qui est affichée et celle des listes.
function copiesOf(id) {
  const out = state.conversations.filter((x) => x.id === id);
  if (state.current && state.current.id === id && !out.includes(state.current)) out.push(state.current);
  return out;
}

// Les copies des discussions dans cet onglet, après une remise à zéro de la mémoire dans cet onglet ou dans un autre.
export function forgetMemory() {
  const all = state.conversations.slice();
  if (state.current && !all.includes(state.current)) all.push(state.current);
  for (const c of all) {
    delete c.memory;
    c.memoryMark = c.messages.length;
  }
  clearTimeout(memoryTimer);
  memoryTimer = null;
}

/*
    Demande au service de mettre la mémoire à jour avec les questions qu'elle n'a pas encore lues, quand elles sont
    assez nombreuses ou que force est vrai, puis prend ce qu'il a enregistré : la mémoire et ses réglages, et les
    marques des discussions lues, sur les copies de cet onglet (que leur prochain enregistrement les garde) et dans les
    autres onglets.  Les réponses en cours passent d'abord.
*/
async function updateMemory(force) {
  if (memoryRunning || !state.settings.memoryEnabled || state.incognito) return;
  if (generations.size) {
    rememberLater();
    return;
  }
  memoryRunning = true;
  memoryAbort = new AbortController();
  try {
    const r = await store.updateMemory({ force: !!force, context: backgroundContext(),
      read_rate: backgroundRates().read || 0 }, memoryAbort.signal);
    if (!r || !r.ran) return;
    if (typeof r.proposed === 'number') {
      console.info('Gulliver: memory: ' + r.proposed + ' facts proposed, ' + r.discarded
        + ' left out, unsupported by the words of the user');
    }
    if (r.settings) for (const [key, value] of Object.entries(r.settings)) settingSaved(key, value);
    for (const item of r.marks || []) {
      copiesOf(item.id).forEach((x) => {
        const to = Math.min(item.to, Array.isArray(x.messages) ? x.messages.length : 0);
        if ((x.memoryMark || 0) < to) x.memoryMark = to;
      });
      broadcast({ type: 'conversation', id: item.id });
    }
    if (r.added) toast(tn('memoryLearned', r.added), false, 4500);
    else if (r.rewritten) toast(t('memoryRewritten'), false, 4500);
  } finally {
    memoryRunning = false;
    memoryAbort = null;
  }
}
