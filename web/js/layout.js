// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

// La mise en page (fork pour macOS : sortie d'app.js) : le panneau latéral, la barre du haut, la zone principale, la
// zone de saisie et leurs boutons, construits une fois au démarrage et de nouveau après un changement de langue.

import { hintText } from './background.js';
import { addPending, autoGrow, effortMenu, onSend, renderComposerState } from './composer.js';
import { persist } from './conversations.js';
import { h, iconButton, narrowScreen, toast } from './dom.js';
import { saveDraft } from './drafts.js';
import { attachMenu, pastedFiles } from './files.js';
import { t } from './i18n.js';
import { icon } from './icons.js';
import { searchDelay } from './lists.js';
import { escapeHtml } from './markdown.js';
import { markdownField } from './mdfield.js';
import { goHome, leaveCurrent, newChat, newConversation, showDiscussion } from './navigation.js';
import { currentAccount } from './profile.js';
import { agentHelp, renderSidebar } from './sidebar.js';
import { state, ui } from './state.js';
import { chatRole, relayKey, relayStatus, roleCapabilities, webChosen, webUnavailable } from './status.js';
import { refreshViews } from './tabs.js';
import { hideJump, jumpDelay, jumpTo, renderAll, threadScrolled, watchComposer } from './thread.js';

// Mise en page.
export function buildLayout() {
  const app = document.getElementById('app');
  // La question en cours de saisie reste quand la mise en page est reconstruite dans une autre langue.
  const draft = ui.input ? ui.input.value : '';
  app.replaceChildren();
  // Sur un écran étroit, le panneau latéral recouvrirait la page : il part fermé, quel que soit le réglage.
  ui.sidebar = h('aside', {
    class: 'sidebar' + (state.settings.sidebar === false || narrowScreen() ? ' collapsed' : '')
  });
  ui.sideScroll = h('div', { class: 'side-scroll' });
  ui.statusLine = h('div', { class: 'status-line' });
  // La version du service, sous le nom ; renderStatusLine la remplit dès que l'état du service arrive.
  ui.brandVersion = h('small', { class: 'brand-version' });
  ui.speedLine = h('div', { class: 'speed-line', title: 'Tokens par seconde du moteur, en direct : lus (prompts, documents) et écrits (réponses)' });
  ui.contextLine = h('div', { class: 'context-line hidden' });
  const search = h('input', { type: 'search', placeholder: t('search'), value: state.search });
  let searchTimer = 0;
  search.addEventListener('input', () => {
    clearTimeout(searchTimer);
    searchTimer = setTimeout(() => {
      state.search = search.value;
      renderSidebar();
    }, searchDelay);
  });
  ui.incognitoButton = h('button', {
    class: 'incognito-toggle' + (state.incognito ? ' on' : ''), type: 'button', title: t('incognitoStart'), html: icon('incognito'),
    onclick: () => {
      state.incognito = !state.incognito;
      leaveCurrent();
      showDiscussion(newConversation(null));
      state.view = 'chat';
      if (location.hash !== '#/') history.pushState(null, '', '#/');
      renderAll();
    }
  });
  ui.sidebar.append(
    h('div', { class: 'brand' },
      h('button', { class: 'brand-home', type: 'button', title: t('home'), 'aria-label': t('home'), onclick: goHome },
        h('img', { src: 'img/gulliver-mark.svg', alt: '' }),
        h('div', { class: 'name' }, h('span', null, 'Gulliver'), ui.brandVersion)),
      h('div', { class: 'spacer' })),
    appSwitch(),
    h('div', { class: 'sidebar-actions' },
      h('button', {
        class: 'new-chat', type: 'button', html: icon('plus') + '<span>' + escapeHtml(t('newChat')) + '</span>',
        onclick: () => { state.incognito = false; newChat(null); }
      }), ui.incognitoButton),
    h('div', { class: 'search' }, h('span', { html: icon('search') }), search),
    ui.sideScroll,
    // Les paramètres et la page de l'interface s'ouvrent par la barre du haut (fork pour macOS).
    h('div', { class: 'sidebar-footer' }, profileLine(), ui.statusLine, ui.speedLine, ui.contextLine));

  ui.topbar = h('header', { class: 'topbar' });
  ui.banner = h('div', { class: 'banner hidden', html: icon('incognito') + '<span>' + escapeHtml(t('incognitoBanner')) + '</span>' });
  ui.content = h('div', { class: 'scroller' });
  ui.input = markdownField({ label: t('placeholder') });
  ui.input.value = draft;
  ui.input.addEventListener('input', () => {
    autoGrow();
    saveDraft();
  });
  ui.input.addEventListener('keydown', (e) => {
    if (e.key === 'Enter' && !e.shiftKey && !e.isComposing && state.settings.sendOnEnter) {
      e.preventDefault();
      onSend();
    }
  });
  ui.input.addEventListener('paste', (e) => {
    const files = pastedFiles(e);
    if (files.length) { e.preventDefault(); addPending(files); }
  });
  const fileInput = h('input', { type: 'file', multiple: true, class: 'hidden' });
  fileInput.addEventListener('change', () => { addPending(Array.from(fileInput.files)); fileInput.value = ''; });
  ui.fileInput = fileInput;
  ui.reasonButton = h('button', {
    class: 'toggle reason', type: 'button', title: t('reasoningHint'), html: icon('spark') + '<span>' + escapeHtml(t('reasoning')) + '</span>',
    onclick: async (e) => {
      const c = state.current;
      // Le modèle extérieur du relais qui prend des niveaux d'effort : leur menu.
      const caps = roleCapabilities(chatRole(c));
      if (caps.relay && (caps.efforts || []).length) return effortMenu(e.currentTarget, c, caps);
      c.reasoning = !c.reasoning;
      // L'agent et le web d'un modèle capable de raisonner se terminent avec son raisonnement approfondi ; la recherche
      // du modèle extérieur d'une discussion relayée n'en dépend pas.
      if (!c.reasoning && chatRole(c) !== 'relay') {
        c.agent = false;
        c.web = false;
      }
      renderComposerState();
      if (c.messages.length) await persist(c);
      refreshViews();
    }
  });
  ui.agentButton = h('button', {
    class: 'toggle', type: 'button', title: t('agentHint'), html: icon('tool') + '<span>' + escapeHtml(t('agent')) + '</span>',
    onclick: async () => {
      const c = state.current;
      const caps = roleCapabilities(chatRole(c));
      if (!caps.tools) return toast(caps.relay ? t('relayNoTools') : t('agentNoTools'), true);
      c.agent = !c.agent;
      // Un modèle qui raisonne avant d'agir : l'agent allume son raisonnement approfondi.
      if (c.agent && caps.reasoning && !c.reasoning) {
        c.reasoning = true;
        toast(t('reasoningTurnedOn'));
      }
      renderComposerState();
      if (c.messages.length) await persist(c);
      refreshViews();
    }
  });
  /*
      L'accès au web de la discussion affichée, désactivé dans chaque nouvelle discussion comme le sont le raisonnement
      approfondi et l'agent : le choix appartient à sa discussion et ne devient jamais la valeur par défaut des
      suivantes.
  */
  /*
      La bibliothèque (documents perso et communs du Mac), cherchée à chaque question : allumée par défaut, le choix
      appartient à sa discussion.  Éteinte d'office quand la discussion passe par le relais, pour qu'aucun document
      ne quitte le Mac sans qu'on l'ait joint.
  */
  ui.libraryButton = h('button', {
    class: 'toggle library', type: 'button', title: t('libraryHint'), 'aria-label': t('library'), 'aria-pressed': 'true',
    html: icon('book') + '<span>' + escapeHtml(t('library')) + '</span>',
    onclick: async () => {
      const c = state.current;
      if (!c) return;
      if (chatRole(c) === 'relay') return toast(t('libraryRelay'), true);
      c.library = c.library === false;
      renderComposerState();
      if (c.messages.length) await persist(c);
      refreshViews();
    }
  });
  ui.webButton = h('button', {
    class: 'toggle web', type: 'button', title: t('webHint'), 'aria-label': t('webAccess'), 'aria-pressed': 'false',
    html: icon('globe') + '<span>' + escapeHtml(t('web')) + '</span>',
    onclick: async () => {
      const c = state.current;
      const caps = roleCapabilities(chatRole(c));
      const blocked = webUnavailable(caps, true);
      if (blocked) return toast(blocked, true);
      // Le choix vaut pour le modèle qui répond : celui du relais, ou ceux du Mac (webChosen()).
      c.web = !webChosen(c);
      c.webRelay = c.web && caps.relay ? c.relay : '';
      // Un modèle qui raisonne avant de chercher : le web allume son raisonnement approfondi (pas le relais).
      if (c.web && !caps.relay && caps.reasoning && !c.reasoning) {
        c.reasoning = true;
        toast(t('reasoningTurnedOn'));
      }
      renderComposerState();
      if (c.messages.length) await persist(c);
      refreshViews();
    }
  });
  // Ce que font le mode agent et l'accès au web, et les outils qu'ils donnent, depuis un bouton à côté d'eux.
  ui.agentHelp = h('button', {
    class: 'help-button', type: 'button', title: t('agentHelpTitle'), 'aria-label': t('agentHelpTitle'),
    html: icon('info'), onclick: (e) => agentHelp(e.currentTarget)
  });
  /*
      Le relais de la discussion affichée, éteint dans chaque nouvelle discussion : le cadenas s'ouvre, rouge, tant que
      ses questions vont au modèle extérieur ; l'agent reste aux modèles du Mac, et le Web de chacun se rallume à part.
  */
  ui.relayButton = h('button', {
    class: 'toggle relay hidden', type: 'button', 'aria-pressed': 'false',
    onclick: async () => {
      const c = state.current;
      const r = relayStatus();
      c.relay = chatRole(c) === 'relay' || !r ? '' : relayKey(r);
      if (c.relay) c.agent = false;
      c.web = false;
      renderComposerState();
      if (c.messages.length) await persist(c);
      refreshViews();
    }
  });
  ui.sendButton = h('button', { class: 'send', type: 'button', onclick: onSend });
  ui.pendingBox = h('div', { class: 'composer-attachments hidden' });
  ui.attachButton = iconButton('clip', t('attach'), (e) => attachMenu(e.currentTarget, fileInput, addPending));
  const composer = h('div', { class: 'composer' }, ui.pendingBox, ui.input, h('div', { class: 'row' },
    ui.attachButton, fileInput, ui.reasonButton, ui.agentButton, ui.webButton, ui.libraryButton, ui.agentHelp,
    h('span', { class: 'grow' }), ui.relayButton, ui.sendButton));
  for (const ev of ['dragenter', 'dragover']) composer.addEventListener(ev, (e) => { e.preventDefault(); composer.classList.add('drag'); });
  for (const ev of ['dragleave', 'drop']) composer.addEventListener(ev, () => composer.classList.remove('drag'));
  composer.addEventListener('drop', (e) => {
    e.preventDefault();
    if (e.dataTransfer && e.dataTransfer.files.length) addPending(Array.from(e.dataTransfer.files));
  });
  ui.hint = h('div', { class: 'hint' }, hintText());
  ui.composerWrap = h('div', { class: 'composer-wrap' }, composer, ui.hint);
  ui.toasts = h('div', { class: 'toast-zone' });
  // Les boutons qui mènent au début et à la fin du fil, par-dessus son coin inférieur droit.
  ui.jumpStart = iconButton('toStart', t('scrollStart'), () => jumpTo(false), 'icon-button jump-start');
  ui.jumpEnd = iconButton('toEnd', t('scrollEnd'), () => jumpTo(true), 'icon-button jump-end');
  ui.jump = h('div', { class: 'jump-buttons' }, ui.jumpStart, ui.jumpEnd);
  const later = () => {
    clearTimeout(ui.jumpTimer);
    ui.jumpTimer = setTimeout(hideJump, jumpDelay);
  };
  ui.jump.addEventListener('mouseleave', later);
  ui.jump.addEventListener('focusout', later);
  ui.stick = true;
  ui.ownTop = 0;
  ui.content.addEventListener('scroll', threadScrolled, { passive: true });
  ui.main = h('main', { class: 'main' }, ui.topbar, ui.banner, ui.content, ui.jump, ui.composerWrap);
  app.append(ui.sidebar, ui.main, ui.toasts);
  ui.composerHeight = -1;
  watchComposer();
}

/*
    Le passage à Pseudalis (fork pour macOS) : un sélecteur « Gulliver | Pseudalis » sous le logo, quand le service dit
    que Pseudalis tourne (GET /gulliver/v1/pseudalis).  Ouvert dans ce service (7.38.0, « inside ») : sa page est
    /pseudalis/, dans le même onglet, depuis le Mac ou, pour l'administrateur seul, depuis la maison (le service la
    réserve ainsi) ; son propre sélecteur ramène ici.  Le service séparé de Pseudalis n'existe plus (7.46.0).
*/
function appSwitch() {
  const box = h('div', { class: 'app-switch', hidden: true, role: 'group', 'aria-label': 'Application' },
    h('span', { class: 'on', 'aria-current': 'page' }, 'Gulliver'));
  const local = location.hostname === 'localhost' || location.hostname === '127.0.0.1';
  fetch('/gulliver/v1/pseudalis', { cache: 'no-store' }).then((r) => r.json()).then((p) => {
    const me = currentAccount();
    if (!p || !p.inside || !(local || (me && me.admin))) return;
    box.append(h('a', { href: '/pseudalis/', title: 'Protéger les données personnelles de vos documents' }, 'Pseudalis'));
    box.hidden = false;
  }).catch(() => { /* Pseudalis absent */ });
  return box;
}

/*
    Le profil connecté, en bas de la barre latérale (fork pour macOS, comptes) : son nom, et un clic ouvre l'onglet
    Profils (mot de passe, déconnexion, et la gestion des profils pour l'administrateur).
*/
function profileLine() {
  const me = currentAccount();
  if (!me) return null;
  return h('button', { class: 'profile-line', type: 'button', title: 'Votre profil : mot de passe, déconnexion',
    onclick: () => import('./settings.js').then((m) => m.settingsDialog('accountsTab')) },
  h('span', { class: 'profile-dot', 'aria-hidden': 'true' }, me.name.slice(0, 1).toUpperCase()),
  h('span', { class: 'grow' }, me.name + (me.admin ? ' · administrateur' : '')));
}
