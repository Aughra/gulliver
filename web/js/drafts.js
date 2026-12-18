// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

// Les brouillons de la zone de saisie (fork pour macOS : sortis d'app.js) : le texte tapé pour chaque discussion,
// gardé dans le profil, côté service, une fois que l'utilisateur cesse de taper, et les images en attente qu'ils
// retiennent.

import * as images from './images.js';
import { deleted } from './conversations.js';
import { state, ui } from './state.js';
import * as store from './store.js';

/*
    Les brouillons de la zone de saisie, un par discussion : le texte tapé et les documents et images en attente
    d'envoi.  La zone de saisie contient le brouillon de la discussion affichée (ui.input, state.pending), drafts ceux
    des autres discussions de cet onglet, par leur clé (draftKey).  La discussion qu'ouvre "New chat" garde son
    brouillon sous newDraft jusqu'à ce que sa première question crée la discussion.  Les textes restent d'un
    rechargement de la page à l'autre dans le profil (réglages de la page, une clé draft:<id> par discussion, 7.28.0),
    retirée une fois sa question envoyée ou la discussion supprimée ; les fichiers restent dans la mémoire de l'onglet.
    Une discussion privée ne garde aucun brouillon.  Avant la 7.28.0, les textes restaient dans le localStorage du
    navigateur, hors du profil : un autre profil ouvert sur le même navigateur relisait le brouillon « Nouvelle
    discussion », et la déconnexion ne l'effaçait pas.
*/
export const drafts = new Map();
const newDraft = 'new';
const draftPrefix = 'draft:';
// Les brouillons des versions d'avant la 7.28.0, dans le localStorage du navigateur, effacés au démarrage.
const legacyPrefix = 'gulliver-draft-';
// Les textes gardés dans le profil, par clé de brouillon, lus au démarrage (loadDrafts).
const texts = new Map();
// Le texte tapé est gardé ce nombre de millisecondes après la dernière touche.
const draftDelay = 400;
let draftTimer = 0;

// La clé du brouillon de c : son id, newDraft tant qu'elle n'est pas enregistrée, '' pour une discussion privée ou
// supprimée.
export function draftKey(c) {
  if (!c || c.incognito || deleted.has(c.id)) return '';
  return c.messages.length || state.conversations.some((x) => x.id === c.id) ? c.id : newDraft;
}

/*
    Prend les brouillons du profil dans ses réglages de la page (lus une fois au démarrage) et les retire de settings,
    où ils ne sont pas des réglages ; efface les brouillons que les versions d'avant gardaient dans le navigateur, dont
    on ne sait plus à quel profil ils appartenaient.
*/
export function loadDrafts(settings) {
  texts.clear();
  for (const k of Object.keys(settings || {})) {
    if (!k.startsWith(draftPrefix)) continue;
    if (typeof settings[k] === 'string' && settings[k].trim()) texts.set(k.slice(draftPrefix.length), settings[k]);
    delete settings[k];
  }
  try {
    for (let i = localStorage.length - 1; i >= 0; --i) {
      const k = localStorage.key(i);
      if (k && k.startsWith(legacyPrefix)) localStorage.removeItem(k);
    }
  } catch (e) {
    // Sans localStorage, rien n'y a été gardé.
  }
}

// Le texte du brouillon key gardé dans le profil, '' s'il n'y en a pas.
export function storedDraft(key) {
  return key ? texts.get(key) || '' : '';
}

// Garde le texte du brouillon key dans le profil, ou l'en retire quand le texte ne contient rien à envoyer ; leaving :
// la page se ferme, la requête part quand même.  Sans profil ou en discussion privée, rien n'est écrit (store).
export function storeDraft(key, text, leaving) {
  if (!key) return;
  const value = String(text || '').trim() ? String(text) : null;
  if ((texts.get(key) || null) === value) return;
  if (value) texts.set(key, value);
  else texts.delete(key);
  const sent = store.setSetting(draftPrefix + key, value, leaving);
  if (sent) sent.catch(() => {
    // Le service ne répond pas : le texte reste dans la mémoire de l'onglet.
  });
}

// Garde le texte de la zone de saisie pour la discussion affichée une fois que l'utilisateur cesse de taper, aussitôt
// avec now ; leaving quand la page se ferme.
export function saveDraft(now, leaving) {
  clearTimeout(draftTimer);
  draftTimer = 0;
  if (!now) {
    draftTimer = setTimeout(() => saveDraft(true), draftDelay);
    return;
  }
  if (ui.input) storeDraft(draftKey(state.current), ui.input.value, leaving);
}

// Arrête l'enregistrement du brouillon que saveDraft attend, sans l'enregistrer.
export function cancelDraftSave() {
  clearTimeout(draftTimer);
  draftTimer = 0;
}

// Les ids des images d'une liste de pièces jointes.
export function imageIdsOf(list) {
  return list.filter((a) => a.kind === 'image').map((a) => a.id);
}

// Les images en attente dans les brouillons qui restent une fois tout supprimé : celles de la zone de saisie et de "New
// chat".
export function waitingImages() {
  const d = drafts.get(newDraft);
  return new Set(imageIdsOf(state.pending.concat(d ? d.files : [])));
}

// Oublie le brouillon key, une fois sa question envoyée ou sa discussion supprimée, ici ou dans un autre onglet.
export function forgetDraft(key) {
  if (!key) return;
  const d = drafts.get(key);
  if (d) images.drop(imageIdsOf(d.files));
  drafts.delete(key);
  storeDraft(key, '');
}

// Oublie les brouillons des discussions enregistrées, une fois tout supprimé ; celui de "New chat" reste.
export function forgetStoredDrafts() {
  for (const key of Array.from(drafts.keys())) if (key !== newDraft) forgetDraft(key);
  for (const key of Array.from(texts.keys())) if (key !== newDraft) storeDraft(key, '');
}

// Retire les textes gardés pour des discussions qui n'existent plus, comme celles supprimées alors qu'aucun onglet
// n'était ouvert.
export function pruneDrafts() {
  const ids = new Set(state.conversations.map((c) => c.id));
  for (const key of Array.from(texts.keys())) if (key !== newDraft && !ids.has(key)) storeDraft(key, '');
}
