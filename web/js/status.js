// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

// L'état du service et des modèles vu par la page (fork pour macOS : sorti d'app.js) : la lecture régulière de
// /gulliver/v1/status, le modèle de chaque rôle et ce qu'il lit, le modèle d'arrière-plan et ses vitesses, les outils
// et l'accès au Web disponibles, et la ligne d'état du panneau latéral.

import * as api from './api.js';
import * as rag from './rag.js';
import * as tools from './tools.js';
import * as web from './web.js';
import { hintText, namePending, serviceReady } from './background.js';
import { generations, renderComposerState } from './composer.js';
import { imageTokenCache, measured, readRate, workingContext, writeRate } from './context.js';
import { dialog } from './dialogs.js';
import { documentAccept } from './documents.js';
import { fill, formatDecimal, formatNumber, h } from './dom.js';
import { language, t } from './i18n.js';
import { describePending, indexProjects, showIndexState } from './indexing.js';
import { rememberLater } from './memory.js';
import { modelSheetDialog } from './models.js';
import { settingsDialog } from './settings.js';
import { state, ui } from './state.js';
import { expireBusy, languageChanged, refreshViews } from './tabs.js';
import { lockThread } from './thread.js';

// État du service et modèles.
/*
    Le modèle d'un rôle : celui que le profil a choisi pour ce rôle quand il est chargé (onglet Profils, « Mes
    modèles »), sinon le modèle commun du rôle, sinon le modèle général (le sien, puis le commun).
*/
export function roleModel(role) {
  if (role === 'relay') return relayStatus() ? relayModel : null;
  const s = state.status;
  if (!s || !s.active) return null;
  const own = state.profileModels || {};
  const loaded = (id) => !!id && (s.loaded_models || []).includes(id);
  if (loaded(own[role])) return own[role];
  if (s.active[role]) return s.active[role];
  if (loaded(own.general)) return own.general;
  return s.active.general || null;
}

/*
    Le relais du service vers un moteur extérieur (status.relay, repris de l'original, Albireo 1.0.23), une fois prêt :
    une discussion l'allume par le cadenas de la zone de saisie, ouvert tant que ses questions quittent le Mac.  Son
    modèle, albireo-relay, tient lieu du modèle extérieur ; l'agent reste aux modèles du Mac, et le Web d'une discussion
    relayée est la recherche du modèle extérieur lui-même (Claude), sans les outils de la page.
*/
export const relayModel = 'gulliver-relay';

export function relayStatus() {
  const s = state.status;
  return s && s.relay && s.relay.ready ? s.relay : null;
}

/*
    Ce pour quoi une discussion a allumé le relais : le fournisseur, le modèle, la pseudonymisation et l'empreinte de
    l'adresse du relais d'alors.  Un autre réglage depuis éteint le relais de la discussion, jusqu'à un nouveau clic.
*/
export function relayKey(r) {
  return [r.provider, r.model, r.pseudonymize ? 1 : 0, r.scope || ''].join('|');
}

/*
    La fonction dont le modèle répond à c : la sienne, ou 'relay' tant que la discussion passe par le relais.  Les
    fonctions, leurs modèles, leurs entrées et leurs capacités prennent 'relay' comme l'une d'elles.
*/
export function chatRole(c) {
  const r = relayStatus();
  return c && r && c.relay === relayKey(r) ? 'relay' : (c ? c.role : 'general');
}

/*
    Si Web est allumé pour c avec le modèle qui lui répond : le choix fait pour le modèle extérieur du relais ne vaut que
    pour lui, et celui fait pour les modèles du Mac que pour eux, pour qu'un relais qui s'éteint ne confie aucune
    recherche à un modèle du Mac qui ne l'a pas demandée.
*/
export function webChosen(c) {
  return !!(c && c.web && (c.webRelay || '') === (chatRole(c) === 'relay' ? c.relay : ''));
}

// Le nom du modèle extérieur avec son fournisseur.
export function relayName(r) {
  return (r.name || r.model) + ' · ' + r.provider_name;
}

// Les vitesses d'un moteur extérieur, qui lit et écrit bien plus vite que le Mac, pour les parts de son contexte.
const relayReadRate = 2000;
const relayWriteRate = 60;

function relayCapabilities() {
  const r = relayStatus() || {};
  const thinking = r.thinking || 'none';
  const context = r.context || 0;
  return { reasoning: thinking !== 'none', reasoningAlways: thinking === 'always', tools: false, context,
    working: context, read: relayReadRate, write: relayWriteRate, relay: true, webSearch: !!r.web,
    efforts: Array.isArray(r.efforts) ? r.efforts : [], defaultEffort: r.default_effort || '' };
}

/*
    Pourquoi le bouton Web d'une discussion relayée est éteint : '' quand son modèle extérieur cherche lui-même sur le
    web (Claude) et que le service donne l'accès au web, la raison sinon.
*/
function relayWebUnavailable(caps) {
  if (!caps.webSearch) return t('relayNoTools');
  const s = state.status;
  if (!s || !s.web || typeof s.web !== 'object') return t('webUnavailable');
  if (s.web.available) return '';
  return s.offline ? t('webOffline') : t('webOff');
}

function modelInfo(id) {
  if (!state.catalog || !id) return null;
  const same = (m) => m.id === id;
  return (state.catalog.models || []).find(same) || (state.catalog.embedding_models || []).find(same) || null;
}

export function modelName(id) {
  // Le modèle extérieur d'une réponse du relais garde le nom qu'il avait alors.
  if (typeof id === 'string' && id.startsWith('relay:')) return id.slice(6);
  if (id === relayModel) return relayStatus() ? relayName(relayStatus()) : id;
  const m = modelInfo(id);
  return m && m.name ? m.name : id;
}

export function loadedModel(id) {
  const list = (state.status && state.status.loaded_models) || [];
  return list.find((m) => m.id === id) || null;
}

// Ce que lit un modèle : "text", et "image" ou "audio" pour les modèles qui les lisent, comme le
// disent le moteur ou le catalogue.
function modelInputs(id) {
  if (id === relayModel) return relayStatus() && relayStatus().images ? ['text', 'image'] : ['text'];
  const loaded = loadedModel(id);
  if (loaded && Array.isArray(loaded.inputs) && loaded.inputs.length) return loaded.inputs;
  const m = modelInfo(id);
  return m && Array.isArray(m.inputs) && m.inputs.length ? m.inputs : ['text'];
}

// Ce que lit le modèle d'un rôle ; les pièces jointes suivent.
export function roleInputs(role) {
  return modelInputs(roleModel(role));
}

export function readsImages(role) {
  return roleInputs(role).includes('image');
}

export function inputsLabel(inputs) {
  return inputs.map((i) => t('input_' + i)).join(', ');
}

/*
    Le sélecteur de fichiers d'un rôle : les documents, lus comme du texte, et les médias que son
    modèle lit, les images tant que room, les places qui leur restent, n'est pas 0.
*/
export function acceptFor(role, room) {
  const inputs = roleInputs(role);
  let accept = documentAccept();
  if (inputs.includes('image') && room !== 0) accept += ',image/*';
  if (inputs.includes('audio')) accept += ',audio/*';
  return accept;
}

/*
    Les capacités du modèle d'une fonction : reasoning, reasoningAlways pour un modèle entraîné à raisonner avant chaque
    réponse (sans le raisonnement approfondi, le moteur termine aussitôt son raisonnement), tools, son contexte et son
    contexte de travail (workingContext), 0 tant qu'il n'est pas chargé, et ses vitesses de lecture et d'écriture
    (readRate, writeRate).  Le format d'un modèle chargé dans le moteur donne son raisonnement et ses outils, et son
    entrée dans la liste du service les restreint (repris de l'original, Albireo 1.0.16) : les entrées du catalogue et
    des modèles livrés avec Gulliver disent ce que fait chaque modèle, vérifié modèle par modèle, de sorte qu'un modèle
    dont le format offre des outils qu'il n'appelle pas (Qwen2.5 Coder) a les boutons Agent et Web éteints, et un modèle
    qui ne raisonne pas, celui du raisonnement approfondi.  Un modèle importé, ou ajouté depuis Hugging Face (fork pour
    macOS), dont l'entrée devine ses capacités, garde celles de son format ; un modèle qui raisonne avant chaque
    réponse garde son raisonnement approfondi, que ses outils attendent.
*/
export function roleCapabilities(role) {
  if (role === 'relay') return relayCapabilities();
  const id = roleModel(role);
  const loaded = loadedModel(id);
  const read = readRate(id);
  const write = writeRate(id);
  const m = modelInfo(id);
  if (loaded) {
    const context = loaded.context || 0;
    const entry = m && m.source !== 'import' && m.origin !== 'huggingface' ? m : null;
    const always = loaded.reasoning_always === true;
    return { reasoning: loaded.reasoning !== false && (always || !(entry && entry.reasoning === false)),
      reasoningAlways: always, tools: loaded.tools !== false && !(entry && entry.tools === false), context,
      working: context ? workingContext(id, context) : 0, read, write };
  }
  return { reasoning: m ? m.reasoning !== false : true, reasoningAlways: !!(m && m.reasoning_always === true),
    tools: m ? m.tools !== false : true, context: 0, working: 0, read, write };
}

/*
    Si les outils de l'agent et du web peuvent accompagner les questions à un modèle aux capacités caps, reasoning
    disant si le raisonnement approfondi de la discussion est activé : un modèle capable de raisonner ne les appelle
    qu'avec son raisonnement approfondi, pour qu'il raisonne avant chaque appel ; un modèle incapable de raisonner les
    appelle au fil de sa réponse.
*/
export function toolsAvailable(caps, reasoning) {
  return !!caps.tools && (!caps.reasoning || !!reasoning);
}

/*
    Pourquoi l'accès au web ne peut pas servir une discussion dont le modèle a les capacités caps, reasoning disant si
    son raisonnement approfondi est activé, '' quand il le peut : un modèle qui n'appelle aucun outil, un modèle capable
    de raisonner sans son raisonnement approfondi, un service mis hors ligne, un accès au web que l'administrateur a
    coupé (le membre "web" de l'état), ou un état qui ne le contient pas.
*/
export function webUnavailable(caps, reasoning) {
  if (caps.relay) return relayWebUnavailable(caps);
  if (!caps.tools) return t('webNoTools');
  if (!toolsAvailable(caps, reasoning)) return t('webNeedsReasoning');
  const s = state.status;
  if (!s || !s.web || typeof s.web !== 'object') return t('webUnavailable');
  if (s.web.available) return '';
  return s.offline ? t('webOffline') : t('webOff');
}

/*
    Le fournisseur de la recherche web du service, Wikipédia, dans la langue de l'interface ; '' tant que l'accès au web
    est indisponible ou ne donne pas de recherche (web.search "none").  L'aide du mode agent et la fenêtre « À propos »
    le nomment.
*/
export function searchProvider() {
  const w = state.status && state.status.web;
  if (!w || typeof w !== 'object' || !w.available || w.search !== 'wikipedia') return '';
  return t('provider_wikipedia');
}

/*
    Les outils des requêtes de c et les parties de son message système qui les accompagnent : ceux de l'agent tant qu'il
    est activé, puis ceux du web tant que Web est activé et que le service le propose, web_search quand le service
    propose la recherche dans Wikipédia.  La liste et son ordre restent les mêmes tant que les interrupteurs et le
    fournisseur ne changent pas, pour que le début du prompt reste le même d'une question à la suivante.
*/
export function toolSet(c, caps) {
  const reasoning = !!(c.reasoning && caps.reasoning);
  const agent = !!(c.agent && toolsAvailable(caps, reasoning));
  const webOn = !!(webChosen(c) && !webUnavailable(caps, reasoning));
  // Le relais ne prend aucun outil : son Web est la recherche du modèle extérieur (web_search de la requête).
  if (caps.relay) return { agent: false, web: false, search: false, definitions: null, webSearch: webOn };
  const search = webOn && state.status.web.search === 'wikipedia';
  const definitions = (agent ? tools.definitions : []).concat(webOn ? web.definitions(search) : []);
  return { agent, web: webOn, search, definitions: definitions.length ? definitions : null };
}

/*
    Le travail fait en arrière-plan (titres, résumés, mémoire) va au modèle livré avec Gulliver,
    que le service garde chargé, sans raisonnement ; le service le confie au modèle général quand
    il n'y en a pas.  Un modèle qui raisonne toujours voit son raisonnement terminé aussitôt par le
    moteur, hors de la réponse et de son max_tokens.
*/
export const backgroundModel = 'gulliver-background';

// Le contexte de travail du modèle d'arrière-plan, et ses vitesses de lecture et d'écriture.
export function backgroundContext() {
  const s = state.status;
  const loaded = s && s.background ? loadedModel(s.background) : null;
  if (loaded && loaded.context) return workingContext(loaded.id, loaded.context);
  return roleCapabilities('general').working || 8192;
}

export function backgroundRates() {
  const s = state.status;
  const id = s && s.background && loadedModel(s.background) ? s.background : roleModel('general');
  return { read: readRate(id), write: writeRate(id) };
}

// Vrai quand le modèle d'arrière-plan lit les images, ce dont les descriptions des images des projets ont besoin.
export function backgroundReadsImages() {
  const s = state.status;
  return modelInputs((s && s.background) || roleModel('general')).includes('image');
}

/*
    Le temps que peut prendre une requête du modèle d'arrière-plan : au-delà, la requête se termine par une
    TimeoutError, ce qui libère le travail qui attend derrière elle (les descriptions des images, la question suivante
    après une compression).
*/
export const backgroundTimeout = 10 * 60 * 1000;

/*
    Le texte que le modèle d'arrière-plan écrit après une liste de messages ; signal, quand il est donné, l'arrête
    aussi.  Sans température, le moteur échantillonne comme le conseillent les auteurs du modèle, sans la pénalité de
    présence que certains d'entre eux donnent : les titres, les résumés et les citations de la mémoire reprennent les
    mots de la discussion.
*/
export async function backgroundChat(messages, maxTokens, signal, temperature) {
  const body = { model: backgroundModel, reasoning: false, max_tokens: maxTokens, messages, presence_penalty: 0 };
  if (temperature != null) body.temperature = temperature;
  let text = '';
  let finish = null;
  const limit = api.limitedSignal(signal, backgroundTimeout);
  try {
    for await (const ev of api.streamChat(body, limit.signal)) {
      const choice = ev.type === 'chunk' && ev.data.choices && ev.data.choices[0];
      if (!choice) continue;
      if (choice.delta && choice.delta.content) text += choice.delta.content;
      if (choice.finish_reason) finish = choice.finish_reason;
    }
  } finally {
    limit.done();
  }
  return { text: text.trim(), finish };
}

// La lecture de l'état en cours, que partagent les appels faits entre-temps.
let statusPoll = null;

export function refreshStatus() {
  if (!statusPoll) statusPoll = pollStatus().finally(() => { statusPoll = null; });
  return statusPoll;
}

// Si le service était prêt à la lecture précédente de son état (serviceReady).
let serviceWasReady = false;

/*
    Lit l'état du service, avec les modèles des fonctions, que la fenêtre de la zone de
    notification peut changer, et si le service répond.  Un changement redessine aussitôt les
    affichages qui le montrent.  Quand le service devient prêt, à l'ouverture pendant qu'il démarre,
    ou après qu'il n'a pas répondu, le travail qu'une visite précédente ou un onglet fermé a laissé
    reprend : les titres laissés en attente, la mémoire, et les descriptions des images.
*/
// Si la dernière lecture de la liste des modèles a échoué, pour que la lecture suivante de l'état la redemande.
let catalogMissed = false;

/*
    Lit la liste des modèles du service dans la langue de l'interface (state.catalog), dont les entrées donnent les noms,
    les entrées et les capacités des modèles ; un échec garde la liste lue avant.
*/
async function readCatalog() {
  try {
    state.catalog = await api.models(language());
    catalogMissed = false;
  } catch (e) {
    catalogMissed = true;
  }
}

async function pollStatus() {
  let changed = false;
  let back = false;
  try {
    const s = await api.status();
    // L'accès au web et le mode hors ligne changent le bouton Web de la zone de saisie et les outils de la question
    // suivante ; le relais, son cadenas, son modèle et ses capacités (pas les compteurs de sa mémoire, qui bougent).
    const relay = (r) => r ? [r.ready, r.provider, r.model, r.name, r.context, r.thinking, r.pseudonymize,
      r.keep_substitutes, r.image_mode, r.web, r.scope] : null;
    // Un catalogue plus récent change aussi les capacités que la liste des modèles donne aux modèles (original 1.0.16).
    const key = (x) => JSON.stringify([x.active, x.loaded_models, x.state, x.background, x.web, x.offline,
      relay(x.relay), x.catalog ? x.catalog.updated : null]);
    changed = !state.status || key(state.status) !== key(s);
    back = state.statusError;
    state.status = s;
    state.statusError = false;
    let listed = false;
    if (changed || !state.catalog || catalogMissed) {
      await readCatalog();
      listed = true;
    }
    // Les boutons de la zone de saisie suivent le modèle de la fonction et son entrée, avant la première discussion aussi.
    if (changed || listed) renderComposerState();
    // Les tokens des images ont été mesurés pour les modèles des fonctions tels qu'ils étaient.
    if (changed) imageTokenCache.clear();
    // Une langue choisie entre-temps dans Gulliver, que cette interface suit.
    await languageChanged();
    renderHint();
    // Le modèle d'embedding de la recherche dans les documents ; les documents qui n'ont pas encore
    // reçu de vecteurs sont indexés dès qu'il est là.
    const embedder = (s.loaded_models || []).find((m) => m.embedding && s.active && m.id === s.active.embedding);
    const previous = rag.embeddingModel();
    rag.setEmbeddingModel(embedder ? { id: embedder.id, dimensions: embedder.dimensions } : null);
    if (embedder && (!previous || previous.id !== embedder.id)) indexProjects();
    // Les documents affichés avant que le modèle d'embedding soit connu, ou avec un autre, réaffichent leur état.
    if ((previous ? previous.id : null) !== (embedder ? embedder.id : null)) {
      for (const el of document.querySelectorAll('[data-index-doc]')) showIndexState(el);
    }
  } catch (e) {
    changed = !state.statusError;
    state.statusError = true;
  }
  if ((changed || back || expireBusy()) && state.current) {
    refreshViews();
    lockThread();
  } else {
    renderStatusLine();
  }
  const ready = serviceReady();
  const became = ready && !serviceWasReady;
  serviceWasReady = ready;
  if (became) {
    namePending();
    rememberLater();
  }
  if (back || changed || became) describePending();
}

export function renderStatusLine() {
  if (!ui.statusLine) return;
  const s = state.status;
  if (ui.brandVersion) ui.brandVersion.textContent = s && s.version ? 'version ' + s.version : '';
  let led = 'error', text = t('serviceDown');
  if (s && !state.statusError) {
    const stats = s.engine && s.engine.stats;
    const loading = Object.values(s.models_state || {}).some((v) => v === 'loading');
    const model = roleModel(state.current ? chatRole(state.current) : 'general');
    if (s.state === 'starting') {
      led = 'busy';
      text = t('serviceStarting');
    } else if (!model) {
      led = 'error';
      text = t('noModel');
    } else if (loading) {
      led = 'busy';
      text = t('modelLoading');
    } else {
      led = stats && stats.active > 0 ? 'busy' : 'ok';
      const tps = stats ? stats.generation_tokens_per_second : 0;
      // Le modèle extérieur du relais calcule hors du Mac : ni GPU ni débit du moteur local.
      text = model === relayModel ? modelName(model) + ' · hors du Mac' : modelName(model) + ' · ' + computeUnit(model)
        + (tps > 0.05 ? ' · ' + t('tokensPerSecond', { n: formatDecimal(tps, 1) }) : '');
    }
  }
  const model = s && roleModel('general');
  ui.statusLine.replaceChildren(h('span', { class: 'led ' + led }), h('span', { class: 'grow', title: text }, text),
    model && modelInfo(model) ? modelHelp(model) : null);
  renderHint();
  renderContextLine();
}

/*
    La part du contexte de son modèle qu'occupe la discussion affichée, sous la ligne d'état (repris de l'original,
    Albireo 1.0.14 et 1.0.17) : les tokens de l'historique que porte la question suivante, message système et outils
    compris, tels que le service les compte, ses images par leurs tokens (context.js : measured), sur le contexte que le moteur
    donne au modèle, qui est la fenêtre de la discussion.  La discussion est mesurée de nouveau quand elle, sa
    fonction, son modèle ou ses boutons changent, une fois la réponse en cours terminée ; la ligne garde entre-temps la
    dernière mesure de la discussion.  Une mesure qui échoue, service absent ou modèle en chargement, est retentée pour
    cette discussion 30 secondes plus tard au plus tôt.
*/
const contextUse = { id: '', key: '', tokens: 0, context: 0, pending: false, failed: 0 };
const contextRetry = 30000;

function contextKey(c) {
  const last = c.messages[c.messages.length - 1];
  // Les outils et le raisonnement que permettent les capacités du modèle changent le prompt, comme les boutons.
  const role = chatRole(c);
  const caps = roleCapabilities(role);
  return [c.id, role, roleModel(role), c.messages.length, last ? last.id : '',
    last && last.steps ? last.steps.length : 0, c.contextStart || 0, c.agent ? 1 : 0, webChosen(c) ? 1 : 0,
    c.reasoning ? 1 : 0, caps.tools ? 1 : 0, caps.reasoning ? 1 : 0, c.updated || 0].join('|');
}

async function measureContext(c, key) {
  contextUse.pending = true;
  let tokens = 0, context = 0;
  try {
    const role = chatRole(c);
    const caps = roleCapabilities(role);
    const r = await measured(c, role, caps, toolSet(c, caps));
    if (r && r.context) {
      tokens = Math.round(r.estimated);
      context = r.context;
    }
  } catch (e) {
    // Un service hors d'atteinte : la ligne reste vide jusqu'à la mesure suivante.
  } finally {
    Object.assign(contextUse, { id: c.id, key: context ? key : '', tokens, context, pending: false,
      failed: context ? 0 : Date.now() });
  }
  renderContextLine();
}

export function renderContextLine() {
  if (!ui.contextLine) return;
  const c = state.view === 'chat' ? state.current : null;
  const ready = !!(c && serviceReady() && roleModel(chatRole(c)));
  const waiting = ready && contextUse.id === c.id && Date.now() - contextUse.failed < contextRetry;
  if (ready && !contextUse.pending && !generations.has(c.id) && !waiting) {
    const key = contextKey(c);
    if (key !== contextUse.key) measureContext(c, key);
  }
  const shown = ready && contextUse.id === c.id && contextUse.context > 0;
  ui.contextLine.classList.toggle('hidden', !shown);
  if (!shown) return;
  const share = Math.min(1, contextUse.tokens / contextUse.context);
  // Orange à partir des trois quarts, rouge à partir de 90 %.
  const level = share >= 0.9 ? ' full' : share >= 0.75 ? ' high' : '';
  const label = formatNumber(contextUse.tokens) + ' / ' + formatNumber(contextUse.context);
  ui.contextLine.title = t('contextUse', { n: formatNumber(contextUse.tokens), total: formatNumber(contextUse.context),
    p: Math.round(100 * share) });
  ui.contextLine.replaceChildren(h('span', { class: 'label' }, t('contextLabel')),
    h('div', { class: 'meter' + level, role: 'meter', 'aria-valuemin': 0, 'aria-valuemax': contextUse.context,
      'aria-valuenow': contextUse.tokens, 'aria-valuetext': ui.contextLine.title, 'aria-label': t('contextLabel') },
    h('div', { style: { width: (100 * share).toFixed(1) + '%' } })), h('span', { class: 'count' }, label),
    helpButton('Le contexte', contextHelp));
}

/*
    Les « ? » de la ligne du contexte et du débit (fork pour macOS) : une fenêtre qui explique ce que montre la ligne,
    avec la même image simple que les fiches des réglages.
*/
function helpButton(title, text) {
  return h('button', { type: 'button', class: 'svc-help', title, 'aria-label': title,
    onclick: () => dialog((box, close) => {
      box.append(h('h2', null, title), ...text().map((p) => h('p', null, p)), h('div', { class: 'actions' },
        h('button', { class: 'button primary', type: 'button', onclick: () => close(true) }, 'Compris')));
    }, true) }, '?');
}

function contextHelp() {
  const tokens = contextUse.tokens || 0, total = contextUse.context || 0;
  return [
    'Le contexte, c’est la mémoire de travail du modèle : tout ce qu’il relit pour écrire le mot suivant, ' +
      'c’est-à-dire la discussion, les documents joints et sa réponse. Il se compte en jetons, des morceaux de mots ' +
      '(un mot français fait en moyenne un peu plus d’un jeton).',
    'Ici, la discussion affichée occupe ' + formatNumber(tokens) + ' jetons sur les ' + formatNumber(total) +
      ' que ce modèle peut garder en tête' + (total ? ' (' + Math.round(100 * Math.min(1, tokens / total)) + ' %)' : '') +
      '. La barre devient orange aux trois quarts et rouge à 90 %.',
    'Au-delà de la moitié, Gulliver résume les échanges les plus anciens pour garder de la place à la réponse ; ' +
      'le modèle en garde l’essentiel, pas chaque détail. Pour un nouveau sujet, une nouvelle discussion repart ' +
      'd’un contexte vide.',
    'Image : c’est la taille du bureau du modèle. Il ne travaille que sur ce qui tient dessus ; quand le bureau ' +
      'se remplit, il range les plus vieilles feuilles dans un résumé.'
  ];
}

function speedHelp() {
  return [
    'Ce que montrent les deux cases : combien de jetons le moteur lit et écrit par seconde, en ce moment. Ce n’est ' +
      'pas une moyenne de la session : seules comptent les cinq dernières secondes.',
    'Comment c’est mesuré. Le moteur travaille par passes : à chaque passe, il lit un morceau de prompt et écrit ' +
      'au plus un jeton par réponse en cours. À la fin de chaque passe, il note l’heure et le nombre de jetons lus et ' +
      'écrits. Le débit est la somme des jetons des passes des cinq dernières secondes, divisée par le temps écoulé ' +
      'depuis la plus ancienne de ces passes (une seconde au moins). La page le relit chaque seconde ' +
      '(GET /gulliver/v1/speed).',
    'Lecture : les jetons de prompt que le moteur calcule, c’est-à-dire la question, la discussion et les documents, ' +
      'y compris la relecture de l’historique en arrière-plan (réglage « Préparer la question suivante »). Les jetons ' +
      'déjà en mémoire, repris d’une lecture précédente, ne sont pas relus, donc pas comptés. C’est rapide, surtout ' +
      'sur le GPU, parce que tout un morceau se calcule d’un coup.',
    'Écriture : les jetons des réponses. C’est plus lent, parce que chaque jeton demande de relire tous les poids du ' +
      'modèle. Plusieurs réponses écrites ensemble s’additionnent.',
    'Au tout début d’un travail, le chiffre se stabilise en une ou deux secondes. Quand plus rien ne passe, il ' +
      'retombe à zéro au bout de cinq secondes ; la dernière valeur mesurée reste alors affichée, en plus pâle.',
    'Image : la lecture, c’est parcourir une page d’un coup d’œil ; l’écriture, c’est la recopier à la main, lettre ' +
      'par lettre. Le compteur regarde les cinq dernières secondes, comme le compteur de vitesse d’une voiture, pas ' +
      'la moyenne du trajet.',
    'Puce : la température de la sonde la plus chaude de la puce du Mac (le survol donne la moyenne des sondes), ' +
      'relue toutes les deux secondes. Elle sert à comprendre un ralentissement : une puce Apple ne réduit sa cadence ' +
      'que bien plus haut, vers 95 à 105 °C. La case passe en orange quand macOS juge la machine « assez chaude », en ' +
      'rouge quand il la juge « chaude » : c’est alors qu’il commence à freiner. Mesuré sur le Mac mini surélevé : ' +
      '23 °C au repos, 43 °C au plus après une minute de calcul continu sur le GPU. Un clic sur la case ouvre la ' +
      'courbe des sept derniers jours (un relevé toutes les cinq minutes).',
    'Un clic sur Lecture ou Écriture, ou le bouton « Tableau » en haut de la page, ouvre le tableau de bord : les vitesses en courbe, la mémoire et les dernières réponses.'
  ];
}

// Où calcule le modèle : le GPU du Mac quand ses passes y vont, le processeur sinon (état du moteur).
function computeUnit(id) {
  const stats = state.status && state.status.engine && state.status.engine.stats;
  const m = stats && (stats.models || []).find((x) => x.id === id);
  return m && m.gpu && m.gpu.state === 'on' ? 'GPU' : 'processeur';
}

// Le « ? » du modèle choisi : sa fiche, comme celles des paramètres.
function modelHelp(id) {
  return h('button', { type: 'button', class: 'svc-help', title: 'Le modèle utilisé', 'aria-label': 'Le modèle utilisé',
    onclick: () => modelSheetDialog(modelInfo(id), { h, dialog, status: () => state.status,
      openModels: () => settingsDialog('modelsTab') }) }, '?');
}

// Sous la zone de saisie : le modèle qui répond, son « ? », et l'avertissement.
function renderHint() {
  if (!ui.hint) return;
  // Le modèle général, ou le modèle extérieur quand la discussion affichée passe par le relais.
  const relayed = !!(state.current && chatRole(state.current) === 'relay');
  const model = state.status && !state.statusError ? roleModel(relayed ? 'relay' : 'general') : null;
  fill(ui.hint, model ? [h('span', { class: 'hint-model' }, modelName(model)), ' ', modelInfo(model) ? modelHelp(model) : null,
    ' · '] : null, hintText());
}

/*
    Le débit du moteur en direct (fork pour macOS), sous la ligne d'état : les tokens lus (prompts, documents) et
    écrits (réponses) par seconde, sur les cinq dernières secondes (GET /gulliver/v1/speed), relus chaque seconde
    pendant que la page est visible.  Au repos, les dernières valeurs mesurées restent, en plus pâle.
*/
const lastSpeed = { read: 0, write: 0 };
async function pollSpeed() {
  if (!ui.speedLine || document.hidden) return;
  let s;
  try {
    s = await api.getJSON('/gulliver/v1/speed');
  } catch (e) {
    ui.speedLine.replaceChildren();
    return;
  }
  const read = s.prompt_tokens_per_second || 0, write = s.generation_tokens_per_second || 0;
  const live = read > 0.05 || write > 0.05 || (s.active || 0) > 0;
  if (read > 0.05) lastSpeed.read = read;
  if (write > 0.05) lastSpeed.write = write;
  const value = (now, last) => now > 0.05 ? formatDecimal(now, now >= 100 ? 0 : 1) : last > 0 ? formatDecimal(last, last >= 100 ? 0 : 1) : '–';
  ui.speedLine.classList.toggle('live', live);
  // Un clic ouvre le tableau de bord (web/tableau/).
  const board = { href: 'tableau/', target: '_blank', rel: 'noopener', title: 'Ouvrir le tableau de bord du moteur' };
  ui.speedLine.replaceChildren(
    h('a', { class: 'gauge' + (read > 0.05 ? ' on' : ''), ...board }, h('span', { class: 'label' }, 'Lecture'),
      h('b', null, value(read, lastSpeed.read)), h('span', { class: 'unit' }, 'jetons/s')),
    h('a', { class: 'gauge' + (write > 0.05 ? ' on' : ''), ...board }, h('span', { class: 'label' }, 'Écriture'),
      h('b', null, value(write, lastSpeed.write)), h('span', { class: 'unit' }, 'jetons/s')),
    chipGauge(s),
    helpButton('Le débit', speedHelp));
}

// La température de la puce (fork pour macOS, 2026-11-22), lue avec le débit : la sonde la plus chaude, et l'état
// thermique de macOS en couleur (orange : assez chaud ; rouge : chaud ou critique).
function chipGauge(s) {
  if (typeof s.chip_temp_max !== 'number') return null;
  const level = s.thermal_state === 'fair' ? ' warm' : s.thermal_state === 'serious' || s.thermal_state === 'critical' ? ' hot' : '';
  // Un clic ouvre la courbe dans le temps (web/temperature/).
  return h('a', { class: 'gauge chip' + level, href: 'temperature/', target: '_blank', rel: 'noopener',
    title: 'Moyenne des sondes : ' + formatDecimal(s.chip_temp_mean || 0, 1) + ' °C. Cliquer pour la courbe dans le temps.' },
    h('span', { class: 'label' }, 'Puce'), h('b', null, formatDecimal(s.chip_temp_max, 0)), h('span', { class: 'unit' }, '°C'));
}

export function startSpeed() {
  pollSpeed();
  setInterval(pollSpeed, 1000);
  document.addEventListener('visibilitychange', pollSpeed);
}
