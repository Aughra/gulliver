// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

// Le travail d'arrière-plan sur les discussions (fork pour macOS : sorti d'app.js) : leur titre écrit par le modèle,
// la compression des échanges anciens hors d'une question, la lecture d'avance du début d'une discussion (warmup),
// et le texte des erreurs du service.

import * as api from './api.js';
import { generations, renderComposerState } from './composer.js';
import { compact, conversationParts, imageTokensOf, keepStart, measured, requestMedia, systemParts } from './context.js';
import { deleted, persist } from './conversations.js';
import { markOutside } from './files.js';
import { compactions, currentVersion, settleCompaction } from './generation.js';
import { t } from './i18n.js';
import { state } from './state.js';
import { backgroundModel, backgroundTimeout, chatRole, roleCapabilities, roleModel, toolSet } from './status.js';
import { answeredElsewhere, refreshViews } from './tabs.js';
import { lockThread } from './thread.js';

/*
    Une erreur dans la langue de l'interface : une erreur du service par son code, une erreur de la lecture d'un
    document (documents.js) par son message, sinon son message tel quel.
*/
export function errorText(e) {
  const known = { model_not_found: 'errModelNotFound', context_length_exceeded: 'errContextLength', unloaded: 'errUnloaded',
    starting: 'errStarting', model_loading: 'modelLoading',
    too_many_images: 'errTooManyImages', invalid_image_format: 'errImageFormat',
    engine_busy: 'errEngineBusy', busy: 'errBusy', binary_content: 'errBinary', relay_refused: 'errRelayRefused', relay_failed: 'errRelayFailed',
    relay_no_answer: 'errRelayFailed', relay_not_interface: 'errRelayFailed', relay_unreachable: 'errRelayUnreachable',
    relay_proxy: 'errRelayUnreachable', relay_certificate: 'errRelayUnreachable', offline: 'errRelayOffline',
    relay_offline: 'errRelayOffline', relay_offline_remote: 'errRelayOffline', relay_offline_unresolved: 'errRelayOffline',
    pseudonymization_failed: 'errPseudonymization', relay_unavailable: 'errRelayUnavailable', out_of_memory: 'errOutOfMemory' };
  if (e && known[e.code]) return t(known[e.code]);
  // Les refus du moteur extérieur que relay.cpp nomme par leur statut HTTP (relay_http_*).
  if (e && typeof e.code === 'string' && e.code.startsWith('relay_http_')) return t('errRelayRefused');
  const reading = {
    'zip-invalid': 'errZipInvalid', 'zip-compression': 'errZipCompression', 'xml-invalid': 'errXmlInvalid'
  };
  if (e && Object.prototype.hasOwnProperty.call(reading, e.message)) return t(reading[e.message]);
  // fetch est rejeté avec une TypeError quand le service ne répond pas.
  if (e instanceof TypeError) return t('errService');
  return (e && e.message) || String(e);
}

// Le titre d'une discussion jusqu'à ce que le modèle la nomme : le début de sa première question.
export function provisionalTitle(m) {
  const first = m.content || ((m.attachments || [])[0] || (m.images || [])[0] || {}).name || t('untitled');
  return first.replace(/\s+/g, ' ').slice(0, 70);
}

// Le texte à partir duquel le modèle nomme une discussion : sa première question, avec les noms de ses documents et de
// ses images.
export function titleQuestionOf(m) {
  const names = (m.attachments || []).concat(m.images || []).map((a) => a.name);
  return keepStart((m.content || '') + (names.length ? '\n(' + names.join(', ') + ')' : ''), 1500);
}

// Vrai quand une discussion porte encore le début de sa première question comme titre.
export function needsTitle(c) {
  if (!c || deleted.has(c.id) || c.titleSource === 'user' || c.titleSource === 'model') return false;
  const first = (c.messages || []).find((m) => m.role === 'user');
  if (!first) return false;
  if (c.titleSource === 'question' || c.titleSource === 'pending') return true;
  return !c.title || c.title === provisionalTitle(first);
}

/*
    Le titre que le modèle de fond écrit pour une question, demandé au service (Gulliver 7.35.0 : la demande, ses
    exemples, le nettoyage du titre et sa vérification sont dans host/titles.mm ; la page les faisait jusque-là).
*/
async function askTitle(question) {
  return (await api.postJSON('/gulliver/v1/title', { question })).title || '';
}

/*
    Les erreurs après lesquelles la demande d'un titre est renvoyée : pendant que le service démarre,
    pendant que son modèle se charge, manque ou est occupé avec des images, pendant que les corps
    qu'il lit d'un coup contiennent trop de valeurs, ou pendant que le service ne répond pas.  La
    tentative suivante attend au moins les secondes que donne l'en-tête Retry-After de la réponse
    (e.retryAfter, api.js).
*/
function retryable(e) {
  if (e instanceof TypeError) return true;
  return ['starting', 'model_loading', 'unloaded', 'model_not_found', 'engine_busy', 'busy'].includes(e && e.code)
    || /^5\d\d\b/.test(String(e && e.message));
}

// Les pauses entre les tentatives d'un titre, en secondes, environ deux minutes en tout.
const titleRetries = [2, 4, 8, 15, 30, 30, 30];

// Vrai quand le service répond et a un modèle, ce dont un titre a besoin.
export function serviceReady() {
  return !!state.status && !state.statusError && state.status.state !== 'starting' && !!roleModel('general');
}

/*
    Exécute fn sous un verrou que partagent les onglets, pour qu'un seul onglet fasse le travail ; ne
    fait rien quand un autre onglet le détient.  Là où le navigateur n'a pas de tels verrous, fn
    s'exécute.
*/
export function exclusive(name, fn) {
  if (!navigator.locks || typeof navigator.locks.request !== 'function') return fn();
  return navigator.locks.request(name, { ifAvailable: true }, (lock) => (lock ? fn() : null));
}

/*
    Les discussions que cet onglet est en train de nommer.  La marque reste hors des discussions,
    pour qu'aucune ne soit enregistrée avec elle, et qu'une discussion dont l'onglet s'est fermé
    pendant qu'on la nommait soit nommée lors d'une visite ultérieure.
*/
const naming = new Set();

/*
    Nomme une discussion d'après sa première question.  Le modèle d'arrière-plan écrit un titre
    court, dans la langue de la question, qui remplace le début de la question qui en tenait lieu
    jusque-là, sauf si l'utilisateur renomme la discussion entre-temps.  La requête attend le
    service et son modèle, et est renvoyée après une erreur passagère, un nombre limité de fois ;
    elle ne dépend ni de la discussion affichée, ni des questions qui suivent : le texte de la
    première question est celui gardé avec le titre provisoire (titleQuestion), qu'une
    modification ou une suppression de la question laisse tel qu'il était, sinon la première
    question d'une discussion enregistrée avant qu'il soit gardé.  Le titre s'affiche aussitôt dans
    le panneau latéral, la barre du haut et les autres onglets.
*/
export async function nameConversation(c) {
  if (naming.has(c.id)) return;
  naming.add(c.id);
  try {
    await exclusive('gulliver-title-' + c.id, async () => {
      // Les secondes que le dernier refus du service a demandé d'attendre (Retry-After), que la pause suivante dure au
      // moins.
      let asked = 0;
      for (let attempt = 0; attempt <= titleRetries.length; ++attempt) {
        if (attempt) await new Promise((r) => setTimeout(r, Math.max(titleRetries[attempt - 1], asked) * 1000));
        asked = 0;
        const now = await currentVersion(c).catch(() => null);
        if (!needsTitle(now)) return;
        if (!serviceReady()) continue;
        const question = typeof now.titleQuestion === 'string' && now.titleQuestion.trim() ? now.titleQuestion
          : titleQuestionOf(now.messages.find((m) => m.role === 'user'));
        let title = '';
        try {
          title = await askTitle(question);
        } catch (e) {
          if (!retryable(e)) return;
          asked = e.retryAfter || 0;
          continue;
        }
        // Sans titre, le début de la question reste, et une réponse ultérieure réessaie.
        const latest = await currentVersion(c).catch(() => null);
        if (!title || !needsTitle(latest)) return;
        latest.title = title;
        latest.titleSource = 'model';
        delete latest.titleQuestion;
        await persist(latest);
        refreshViews();
        return;
      }
    });
  } finally {
    naming.delete(c.id);
  }
}

/*
    Nomme les discussions enregistrées qu'un onglet fermé, un rechargement ou un service hors de
    portée a laissées avec le début de leur question comme titre, les plus récentes d'abord, l'une
    après l'autre.  Une discussion dont la première réponse ne s'est pas terminée est nommée elle
    aussi : le titre ne suit que la question.
*/
let namingPending = false;

export async function namePending() {
  if (namingPending || state.incognito) return;
  namingPending = true;
  try {
    const waiting = state.conversations.filter((c) => needsTitle(c));
    for (const c of waiting.slice(0, 5)) {
      if (!serviceReady()) break;
      await nameConversation(c);
    }
  } finally {
    namingPending = false;
  }
}

/*
    Compresse en arrière-plan les échanges les plus anciens d'une discussion une fois qu'ils prennent trop de la place
    (compact_share, host/prompt.h) que leur laissent le message système et les outils, tels que la question suivante
    les recevra : après une
    réponse, et quand la discussion est ouverte.  La tâche prend aussitôt sa place dans compactions, avec son propre
    AbortController, dont se sert la suppression de la discussion (cancelCompaction) ; une question qui arrive avant que
    le résumé soit écrit ne l'attend que si elle ne tient pas sans lui (fitContext).  Un seul onglet compresse une
    discussion à la fois.
*/
export function compactLater(c) {
  if (!c || !c.messages.length || compactions.has(c.id) || !roleModel(c.role)) return;
  const abort = new AbortController();
  const job = { done: null, abort, always: false };
  const work = () => exclusive('gulliver-compact-' + c.id, () => compactInBackground(c, abort.signal));
  job.done = Promise.resolve().then(work).catch(() => {}).finally(() => {
    if (compactions.get(c.id) === job) compactions.delete(c.id);
  });
  compactions.set(c.id, job);
}

/*
    Le travail de compactLater, sur les messages de c tels qu'ils sont à son démarrage.  Le service mesure la
    conversation et dit où elle devrait commencer (host/prompt.h : measure_context), ou -1 quand ses échanges tiennent
    encore au large ; la dernière question reste avec sa réponse, qu'une nouvelle réponse peut remplacer (regenerate).
    Le résumé va à la discussion telle
    qu'elle est une fois écrit, quand les échanges qu'il a compressés sont encore là ; une réponse en cours d'écriture
    dans la discussion garde le début de son prompt, et le résumé s'applique à sa fin.
*/
async function compactInBackground(c, signal) {
  const view = Object.assign({}, c, { messages: c.messages.slice() });
  const role = view.role;
  const caps = roleCapabilities(role);
  const use = await measured(view, role, caps, toolSet(view, caps), { compaction: true }, signal);
  if (signal.aborted || !use || !use.context) return;
  const next = use.next_start;
  if (next <= (view.contextStart || 0)) return;
  cancelWarmup(c.id);
  const r = await compact(view, view.contextStart || 0, next, use.room, use.scale, signal);
  const now = await currentVersion(c);
  if (!now) return;
  const g = generations.get(now.id);
  if (g && g.answering) {
    g.compaction = r;
    return;
  }
  // Une réponse écrite dans un autre onglet garde le début de son prompt ; la discussion est compressée de nouveau plus
  // tard.
  if (answeredElsewhere(now)) return;
  if (!settleCompaction(now, r)) return;
  await persist(now);
  // Les images des échanges résumés ont quitté le contexte : leurs places vont à de nouvelles.
  if (state.current === now) {
    markOutside();
    renderComposerState();
    lockThread();
  }
  warmBeginning(now);
}

/*
    Les préchauffes du début d'une discussion après une compression, une par discussion au plus : id de la discussion ->
    AbortController.  Une question envoyée dans la discussion, sa suppression et une nouvelle compression de celle-ci
    arrêtent la préchauffe.
*/
export const warmups = new Map();

export function cancelWarmup(id) {
  const abort = warmups.get(id);
  if (!abort) return;
  warmups.delete(id);
  abort.abort();
}

/*
    Lit d'avance, en arrière-plan, le début du prompt de la question suivante de c une fois qu'un résumé l'a changé : le
    message système, le résumé et les échanges gardés, tels que le service les assemble pour une question (fitPrompt),
    suivis d'une question d'un caractère, pour que le moteur rende la dernière réponse comme un tour de l'historique,
    comme le fera la question suivante.  La requête va au modèle d'arrière-plan, que le service sert derrière les
    réponses, sans raisonnement et pour un token ; le moteur garde les clés et valeurs qu'il a lues, que la question
    suivante reprend, et ne calcule alors que ses propres tokens.  Le moteur lit de lui-même d'avance l'historique de
    chaque réponse ; la page ne le lui demande qu'après un résumé, qui change le début.  La requête est envoyée quand le
    modèle d'arrière-plan est le modèle de la fonction de c, dont la question suivante lit les clés et valeurs, par
    l'onglet qui a appliqué le résumé, tant qu'aucune réponse n'est en cours d'écriture dans c.  Son échec n'est signalé
    que dans la console.
*/
export async function warmBeginning(c) {
  if (!c || deleted.has(c.id) || generations.has(c.id) || !c.messages.length || !serviceReady()) return;
  // Le moteur extérieur du relais garde ses prompts lui-même.
  if (chatRole(c) === 'relay') return;
  const model = roleModel(c.role);
  const s = state.status;
  if (!model || ((s && s.background) || roleModel('general')) !== model) return;
  cancelWarmup(c.id);
  const abort = new AbortController();
  warmups.set(c.id, abort);
  let limit = null;
  try {
    const caps = roleCapabilities(c.role);
    const set = toolSet(c, caps);
    const media = await requestMedia(c, c.role);
    if (abort.signal.aborted) return;
    const counted = 'gulliver-' + c.role;
    const built = await api.fitPrompt({ model: counted,
      conversation: conversationParts(c, caps, c.messages.concat([{ id: 'next', role: 'user', content: '.' }])),
      system: systemParts(c, caps, set), media: { read: media.read, urls: Object.fromEntries(media.urls || []) },
      measured: imageTokensOf(counted), tools: set.definitions || undefined, probe: true }, abort.signal);
    if (abort.signal.aborted) return;
    const body = { model: backgroundModel, reasoning: false, max_tokens: 1, stream: false, messages: built.messages, private: !!c.incognito };
    if (set.definitions) body.tools = set.definitions;
    limit = api.limitedSignal(abort.signal, backgroundTimeout);
    await api.postJSON('/v1/chat/completions', body, limit.signal);
  } catch (e) {
    if (!abort.signal.aborted) console.info('Gulliver: the beginning of a discussion was not read ahead', e);
  } finally {
    if (limit) limit.done();
    if (warmups.get(c.id) === abort) warmups.delete(c.id);
  }
}

// La ligne sous la zone de saisie : ce que sont les réponses ; la version et le copyright sont dans « À propos ».
export function hintText() {
  return t('aiNotice');
}
