// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

// Le contexte que reçoit le modèle (fork pour macOS : sorti d'app.js) : les parts du contexte de travail (documents,
// extraits, résumé, images, mémoire), l'estimation des tokens, le message système et les messages envoyés au service.
// Le commentaire d'en-tête d'app.js (« LE CONTEXTE D'UNE QUESTION ») explique pourquoi le début du prompt ne change pas.

import * as api from './api.js';
import * as images from './images.js';
import { today } from './composer.js';
import { imageIds } from './files.js';
import { imageDocument, knowledgeMode } from './indexing.js';
import { projectById } from './lists.js';
import { state } from './state.js';
import { backgroundContext, backgroundRates, loadedModel, readsImages } from './status.js';

/*
    Le contexte de travail d'un modèle (workingContext) : le contexte que le moteur donne au modèle, déjà ramené par
    lui à ce que la mémoire de l'ordinateur contient (sa mémoire physique et son fichier d'échange ou swap), dans la
    limite de ce que l'ordinateur lit en workingSeconds à la vitesse mesurée pour le modèle (readRate),
    minWorkingContext tokens au moins, arrondi à une puissance de deux, pour qu'une nouvelle mesure ne change les choix
    suivants que lorsque la vitesse double ou diminue de moitié.  Les choix automatiques d'une discussion en prennent
    leurs parts : les documents d'un projet lus en entier, un document joint lu en entier, et les extraits donnés avec
    une question, chacun dans un temps de lecture lui aussi, puisqu'une question les attend ; au-delà des deux
    premiers, les documents sont l'objet d'une recherche.

    La fenêtre d'une discussion est le contexte de son modèle, celui pour lequel le modèle a été entraîné sauf si la
    mémoire de l'ordinateur l'a réduit, quelle que soit la vitesse de l'ordinateur (repris de l'original, Albireo
    1.0.17) : le moteur garde les clés et valeurs des discussions lues, de sorte qu'une discussion ne relit tout son
    contexte que dans les rares cas où elles ont quitté la mémoire, et les échanges les plus anciens sont compressés
    une fois qu'ils occupent la moitié de la place que le contexte laisse à côté de la réponse (compact_share).
*/
const workingSeconds = 240;
const minWorkingContext = 16384;
export const knowledgeShare = 0.3;
export const knowledgeSeconds = 60;
export const attachmentShare = 0.25;
export const attachmentSeconds = 40;
// Les extraits d'une question : excerptShare du contexte de travail, dans la limite de excerptSeconds de lecture, entre
// le minimum et le maximum de tokens ci-dessous ; un passage par passageTokens.
const excerptShare = 0.2;
const excerptSeconds = 20;
const leastExcerptTokens = 2000;
const mostExcerptTokens = 12000;
const passageTokens = 330;
/*
    La place des échanges est la place que le contexte du modèle laisse à côté de la réponse, moins le message système
    et les outils.  Quand les échanges les plus anciens partent, les échanges gardés, avec le résumé de ceux qui sont
    partis, prennent kept_share de cette place (30 %, host/prompt.h), pour qu'ils puissent croître de nouveau pendant plusieurs questions avant
    la coupe suivante.  Une fois une réponse terminée, ou une discussion ouverte, quand les échanges occupent
    compact_share de leur place (50 %), leur partie la plus ancienne est compressée en arrière-plan : les questions suivantes
    tiennent encore entre-temps, et trouvent le résumé écrit.  Une conversation qui dépasse d'un coup cette place perd
    alors ses échanges les plus anciens (fitContext).

    Le nombre maximal d'images que contient le contexte d'une discussion, de celles de son projet qu'une question reçoit
    avec leurs descriptions, les plus pertinentes d'abord, et de celles que contient un projet.  Une requête du service
    porte 16 images au plus.
*/
export const maxContextImages = 10;
export const maxQuestionProjectImages = 4;
export const maxProjectImages = 10;
// Les éléments de la connaissance d'un projet, ses documents et ses images ensemble.
export const maxProjectItems = 100;
/*
    Les tokens de la fin du raisonnement que le moteur écrit d'emblée pour un modèle qui raisonne toujours quand la
    requête ne demande pas de raisonnement : la phrase et le marqueur qui le terminent.
*/
const closedReasoningTokens = 32;

/*
    Les tokens qu'une discussion garde libres pour la réponse du modèle de caps, avec ou sans son raisonnement : la
    réponse la plus longue des réglages, sinon de la place pour un raisonnement avant la réponse, un quart du contexte
    au plus au-delà de 2048 tokens.
*/
export function answerReserve(caps, reasoning) {
  const answer = state.settings.maxTokens || (reasoning ? 8192 : 2048);
  const context = caps.context || 8192;
  return Math.min(answer, Math.max(2048, Math.floor(context / 4)))
    + (caps.reasoningAlways && !reasoning ? closedReasoningTokens : 0);
}

/*
    Les tokens d'un texte, estimés d'après ses caractères : 3,6 caractères par token dans les alphabets latins, trois
    tokens pour quatre caractères pour les idéogrammes, les kana et le hangul, et 2,2 caractères par token pour les
    autres écritures (cyrillique, grec, arabe, hébreu, écritures indiennes).
*/
const tokenEstimates = new Map();

export function estimateTokens(text) {
  const s = String(text || '');
  // Les documents ne sont mesurés qu'une fois : leurs textes ne changent pas.
  if (s.length > 8192 && tokenEstimates.has(s)) return tokenEstimates.get(s);
  let latin = 0, wide = 0, other = 0;
  for (let i = 0; i < s.length; ++i) {
    const c = s.charCodeAt(i);
    if (c < 0x370) ++latin;
    else if ((c >= 0x3040 && c <= 0x30ff) || (c >= 0x3400 && c <= 0x9fff) || (c >= 0xac00 && c <= 0xd7af)
      || (c >= 0xf900 && c <= 0xfaff)) ++wide;
    else if (c >= 0xd800 && c <= 0xdfff) ++latin;
    else ++other;
  }
  const tokens = Math.ceil(latin / 3.6 + wide * 0.75 + other / 2.2);
  if (s.length > 8192) {
    if (tokenEstimates.size >= 64) tokenEstimates.delete(tokenEstimates.keys().next().value);
    tokenEstimates.set(s, tokens);
  }
  return tokens;
}

/*
    Les vitesses d'un modèle mesurées par le moteur sur ses réponses, en tokens par seconde : sa lecture des prompts,
    arrondie à la puissance de deux inférieure, pour que les choix qu'elle dimensionne restent tant qu'elle varie de
    moins de moitié, et son écriture des réponses.  Tant que le modèle n'a pas répondu, celles du processeur d'un Mac.
*/
export function readRate(id) {
  const loaded = loadedModel(id);
  const rate = loaded && loaded.prompt_tokens_per_second > 0 ? loaded.prompt_tokens_per_second : 128;
  return Math.pow(2, Math.floor(Math.log2(Math.max(1, rate))));
}

export function writeRate(id) {
  const loaded = loadedModel(id);
  if (loaded && loaded.generation_tokens_per_second > 0) return loaded.generation_tokens_per_second;
  return 10;
}

// Le contexte de travail d'un modèle de context tokens (voir workingSeconds).
export function workingContext(id, context) {
  const wanted = Math.max(minWorkingContext, workingSeconds * readRate(id));
  return Math.min(context || 8192, Math.pow(2, Math.round(Math.log2(wanted))));
}

// Les tokens des documents qu'un modèle aux capacités caps lit en entier : ceux d'un projet, ou ceux d'une question.
export function wholeTokens(caps, share, seconds) {
  return Math.min(share * (caps.working || 8192), seconds * (caps.read || 128));
}

// Les extraits d'une question pour un modèle aux capacités caps : {budget, limit}, en caractères et en passages.
export function excerptBudget(caps) {
  const most = Math.max(leastExcerptTokens, Math.min(mostExcerptTokens, excerptSeconds * (caps.read || 128)));
  const tokens = Math.max(leastExcerptTokens, Math.min(most, excerptShare * (caps.working || 8192)));
  return { budget: Math.floor(tokens * 3.6), limit: Math.max(4, Math.min(24, Math.round(tokens / passageTokens))) };
}

/*
    La mémoire des discussions : de courtes phrases sur l'utilisateur, l'une après l'autre, que le modèle écrit à partir
    des discussions, sauf les privées, et que chaque discussion reçoit à son début.  Sa taille suit le contexte de
    travail du modèle d'arrière-plan : memoryShare de celui-ci, memoryWords mots au plus.
*/
export const memoryWords = 400;
const memoryShare = 0.04;

export function memoryLimitWords(contextTokens) {
  return Math.max(30, Math.min(memoryWords, Math.floor(memoryShare * (contextTokens || 8192) * 0.7)));
}

// Le contexte que reçoit le modèle.
export function documentsOf(c) {
  const docs = [];
  const p = c.projectId ? projectById(c.projectId) : null;
  if (p) for (const f of p.files || []) docs.push({ name: f.name, text: f.text });
  if (p) for (const img of p.images || []) docs.push({ name: img.name, text: imageDocument(img).text });
  for (const m of c.messages) if (m.role === 'user') for (const a of m.attachments || []) docs.push({ name: a.name, text: a.text });
  return docs;
}

/*
    Ce qu'il faut au service pour composer le message système d'une discussion (host/prompt.h : system_prompt), pour un
    modèle aux capacités caps ; set, issu de toolSet(), dit quels outils accompagnent la question.  La dernière étape
    d'une réponse dont les outils se sont arrêtés s'en passe (set null) et garde les règles de citation quand les étapes
    précédentes avaient les outils web (stopped, leur jeu).  Les textes des documents du projet ne partent que lorsque
    le modèle les lit en entier.
*/
export function systemParts(c, caps, set, stopped) {
  const p = c.projectId ? projectById(c.projectId) : null;
  const whole = knowledgeMode(p, caps, c) === 'whole';
  const { userName, systemPrompt, memoryEnabled } = state.settings;
  const kinds = (x) => (x ? { agent: !!x.agent, web: !!x.web, search: !!x.search } : null);
  return {
    project: p ? {
      name: p.name, description: p.description, instructions: p.instructions,
      files: (p.files || []).map((f) => ({ name: f.name, format: f.format, text: whole ? f.text : undefined })),
      images: (p.images || []).map((x) => ({ name: x.name }))
    } : null,
    settings: { userName, systemPrompt, memoryEnabled },
    caps: { working: caps.working, read: caps.read },
    tools: kinds(set),
    stopped: kinds(stopped),
    today: today()
  };
}

/*
    Une discussion telle que le service la reçoit pour assembler son contexte, avec les messages donnés.  C'est la page
    qui dit si les documents du projet sont cherchés (knowledgeMode) : elle n'en envoie alors pas les textes.
*/
export function conversationParts(c, caps, messages) {
  const p = c.projectId ? projectById(c.projectId) : null;
  return {
    messages: messages || c.messages, contextStart: c.contextStart || 0, summary: c.summary || undefined,
    day: c.day, memory: c.memory, incognito: !!c.incognito, knowledgeSearch: knowledgeMode(p, caps, c) === 'search'
  };
}

/*
    Le contexte de la discussion c mesuré par le service pour le modèle de role, avec les outils de set ; more complète
    la requête (compaction).
*/
export function measured(c, role, caps, set, more, signal) {
  const model = 'gulliver-' + role;
  return api.measureContext(Object.assign({
    model, conversation: conversationParts(c, caps), system: systemParts(c, caps, set), images: readsImages(role),
    measured: imageTokensOf(model), reserve: answerReserve(caps, !!(c.reasoning && caps.reasoning)),
    tools: (set && set.definitions) || undefined
  }, more), signal);
}

/*
    Les images d'une liste de messages que reçoit le modèle : les maxContextImages plus récentes, celles des questions
    et celles du projet trouvées pour elles.
*/
function sentImages(messages) {
  const out = [];
  for (let i = messages.length - 1; i >= 0; --i) {
    const m = messages[i];
    if (m.role !== 'user') continue;
    const list = (m.images || []).concat((m.projectImages || []).slice(0, maxQuestionProjectImages));
    for (let k = list.length - 1; k >= 0; --k) {
      if (out.length >= maxContextImages) return out;
      out.push(list[k]);
    }
  }
  return out;
}

/*
    Les images que porte la requête d'une question de c, sous forme d'URL de données lues depuis
    leurs Blob au moment de l'envoi : celles des questions de son contexte et celles du projet
    trouvées pour elles, pour un modèle de role qui lit les images.  Renvoie {read, urls, url(id)}, urls les URL par
    identifiant (que le service reçoit), url donnant null pour une image que ce navigateur ne contient pas.
*/
export async function requestMedia(c, role) {
  const read = readsImages(role);
  const urls = new Map();
  if (read) {
    const kept = c.messages.slice(c.contextStart || 0);
    const ids = imageIds(kept);
    for (const x of kept) for (const img of x.projectImages || []) ids.add(img.id);
    for (const id of ids) urls.set(id, await images.dataUrl(id).catch(() => null));
  }
  return { read, urls, url: (id) => urls.get(id) || null };
}

// Les tokens de chaque image pour un modèle, mesurés par le service : modèle -> Map(image -> tokens).
export const imageTokenCache = new Map();

// Les mesures d'un modèle telles que les routes du service les reçoivent : {image: tokens}.
export function imageTokensOf(model) {
  return Object.fromEntries(imageTokenCache.get(model) || []);
}

/*
    Mesure avec le service les tokens des images d'une liste de messages qu'il n'a pas encore
    mesurées pour model : les tokens d'une question qui contient l'image, moins ceux de la même
    question sans elle.  media donne leurs données (requestMedia).  Une image que le service ne peut
    pas compter garde son estimation, qu'il fait d'après sa taille.
*/
export async function measureImages(model, messages, media) {
  let known = imageTokenCache.get(model);
  if (!known) imageTokenCache.set(model, known = new Map());
  const wanted = sentImages(messages).filter((img) => !known.has(img.id) && media.url(img.id));
  if (!wanted.length) return;
  const base = await api.count(model, [{ role: 'user', content: '.' }]).catch(() => null);
  if (!base || typeof base.tokens !== 'number') return;
  for (const img of wanted) {
    if (known.has(img.id)) continue;
    const part = { type: 'image_url', image_url: { url: media.url(img.id), detail: 'auto' } };
    const r = await api.count(model, [{ role: 'user', content: [part, { type: 'text', text: '.' }] }]).catch(() => null);
    if (r && typeof r.tokens === 'number') known.set(img.id, Math.max(1, r.tokens - base.tokens));
  }
}

// Là où text peut être coupé : après la fin d'une phrase suivie d'une espace, ou une ligne vide.
const sentenceBreak = /[.!?\u2026\u3002\uff01\uff1f]["'\u00bb\u201d)\]]*\s+|\n\s*\n/g;

// Le début de text, au plus max caractères, se terminant par sa dernière phrase entière.
export function keepStart(text, max) {
  text = String(text || '');
  if (text.length <= max) return text;
  const head = text.slice(0, max);
  let end = 0;
  sentenceBreak.lastIndex = 0;
  for (let m; (m = sentenceBreak.exec(head)); ) end = m.index + m[0].length;
  if (end < max / 2) end = Math.max(head.lastIndexOf(' '), max / 2);
  return head.slice(0, end).trim() + ' \u2026';
}

/*
    Les lignes d'un texte écrit par un modèle qui a bouclé, comparées sans tenir compte de la casse et des espaces : une
    ligne de 24 caractères ou plus qui revient trois fois ou plus garde seulement sa première place, et une suite de
    lignes vides une seule d'entre elles.  Les lignes de code entre balises, les courtes et celles qui reviennent deux
    fois restent, comme un résumé ou une description les écrit.
*/
export function distinctLines(text) {
  const lines = String(text || '').split('\n');
  const keyOf = (line) => line.trim().replace(/\s+/g, ' ').toLowerCase();
  const fenced = [];
  let inCode = false;
  for (const line of lines) {
    const fence = /^\s*(```|~~~)/.test(line);
    fenced.push(inCode || fence);
    if (fence) inCode = !inCode;
  }
  const times = new Map();
  lines.forEach((line, i) => {
    const key = keyOf(line);
    if (!fenced[i] && key.length >= 24) times.set(key, (times.get(key) || 0) + 1);
  });
  const seen = new Set();
  const out = [];
  lines.forEach((line, i) => {
    const key = keyOf(line);
    if (!fenced[i] && (times.get(key) || 0) >= 3) {
      if (seen.has(key)) return;
      seen.add(key);
    } else if (!key && !fenced[i] && (!out.length || !out[out.length - 1].trim())) {
      return;
    }
    out.push(line);
  });
  return out.join('\n').trim();
}

/*
    Compresse les échanges [from, to) d'une discussion dans son résumé : le service les confie au
    modèle d'arrière-plan, qui réécrit le résumé avec eux, par parties qui tiennent dans son contexte,
    les plus anciennes d'abord (9.2.0, morceau 8 de l'inventaire du JavaScript ; la page le faisait
    elle-même).  Renvoie {summary, to}, qu'applyCompaction donne à la discussion, qui commence alors à
    to, son résumé donné avec sa première question.  Un résumé qui a grandi au-delà de sa part de la
    place perd ses points les plus anciens, non ici mais à l'assemblage du contexte (host/prompt.cpp).
*/
export async function compact(c, from, to, room, scale, signal) {
  const r = await api.postJSON('/gulliver/v1/summary', {
    messages: c.messages.slice(from, to), from: 0, to: to - from,
    previous: (c.summary && c.summary.text) || '', room, scale,
    context: backgroundContext(), write_rate: backgroundRates().write, conversation: c.id || ''
  }, signal);
  const summary = r.summary || '';
  if (!summary) throw new Error('empty summary');
  // Le résumé reste tel qu'il est écrit : sa longueur est bornée par les tokens de sa requête.
  return { summary: { text: summary, upTo: to, updated: Date.now() }, to,
    last: c.messages[to - 1] && c.messages[to - 1].id };
}
