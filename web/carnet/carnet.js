// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le carnet du portage (fork pour macOS, demande de l'humain du 2026-11-15 : « Gulliver affiche lui-même les
    documents ») : le sommaire et les documents du dépôt du fork, que le service lit dans sa liste fermée
    (GET /gulliver/v1/carnet, GET /gulliver/v1/carnet/file).  L'adresse dit ce qui est lu : #/ pour le sommaire,
    #/chemin/du/document.md (et #ancre) pour un document.  Les Markdown sont mis en page par marked et nettoyés
    par DOMPurify ; leurs liens relatifs mènent aux autres documents du carnet.
*/

import { Marked } from '../vendor/marked/marked.esm.js';
import DOMPurify from '../vendor/dompurify/purify.es.mjs';

const main = document.getElementById('carnet');
const fileUrl = (path) => '/gulliver/v1/carnet/file?path=' + encodeURIComponent(path);

function el(tag, props, ...children) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(props || {})) {
    if (k === 'class') e.className = v;
    else e.setAttribute(k, v);
  }
  for (const c of children.flat()) if (c != null) e.append(c);
  return e;
}

// Le thème, partagé avec la page de l'interface : système, clair, sombre.
(function themeButton() {
  const themes = ['auto', 'light', 'dark'];
  const names = { auto: 'Thème : système', light: 'Thème : clair', dark: 'Thème : sombre' };
  let choice = 'auto';
  try { choice = localStorage.getItem('docs.theme') || 'auto'; } catch (e) { /* stockage indisponible */ }
  const button = document.getElementById('theme');
  const apply = () => {
    const dark = choice === 'dark' || (choice === 'auto' && window.matchMedia('(prefers-color-scheme: dark)').matches);
    document.documentElement.classList.toggle('dark', dark);
    button.textContent = names[choice];
  };
  button.addEventListener('click', () => {
    choice = themes[(themes.indexOf(choice) + 1) % themes.length];
    try { localStorage.setItem('docs.theme', choice); } catch (e) { /* stockage indisponible */ }
    apply();
  });
  window.matchMedia('(prefers-color-scheme: dark)').addEventListener('change', apply);
  apply();
}());

async function showIndex() {
  document.title = 'Gulliver · documents du portage';
  const r = await fetch('/gulliver/v1/carnet', { cache: 'no-store' });
  const index = r.ok ? await r.json() : null;
  if (!index || !index.found) {
    main.replaceChildren(el('h1', null, 'Documents du portage'),
      el('p', { class: 'faint' }, 'Le dépôt du fork est introuvable : le service le cherche là où il a été construit, ' +
        'ou dans la variable ALBIREO_FORK_ROOT.'));
    return;
  }
  const out = [el('h1', null, 'Documents du portage'),
    el('p', { class: 'faint' }, 'Dlib Transformer Extensions sur macOS : Gulliver, Pseudalis et leur portage, à lire depuis le canapé.')];
  for (const s of index.sections) {
    if (!s.entries.length) continue;
    out.push(el('div', { class: 'section-title' }, s.title));
    for (const e of s.entries) {
      out.push(el('a', { class: 'card', href: '#/' + e.path }, el('b', null, e.title), el('span', null, e.desc)));
    }
  }
  for (const b of index.blogs) {
    out.push(el('div', { class: 'section-title' }, b.title + ' (' + b.episodes.length + ' épisodes)'));
    out.push(el('ol', { class: 'episodes' }, b.episodes.map((e) =>
      el('li', { value: String(e.number) }, el('a', { href: '#/' + e.path }, e.title)))));
  }
  main.replaceChildren(...out);
  window.scrollTo(0, 0);
}

// Un lien ou une image relatifs au document, en chemin du dépôt ; null pour une adresse absolue ou une ancre.
function resolve(href, folder) {
  if (/^([a-z][a-z0-9+.-]*:|#|\/)/i.test(href)) return null;
  const u = new URL(href, 'http://carnet/' + folder);
  return { path: decodeURIComponent(u.pathname.slice(1)), anchor: u.hash };
}

/*
    La visionneuse des images liées d'un document (fork, demande de l'humain du 2026-11-29 : « suivant, précédent
    sur les captures, de chaque côté ») : un lien vers une image l'ouvre par-dessus le document, avec l'image
    précédente et la suivante de sa série.  Dans un tableau, la série est la colonne du lien (les captures de
    l'ordinateur d'un côté, celles du téléphone de l'autre) ; hors tableau, ce sont les images liées hors tableau.
    Flèches du clavier, Échap pour fermer, glissé du doigt sur un téléphone.
*/
const isPicture = (path) => /\.(png|jpe?g|gif|webp|svg)$/i.test(path);

function seriesOf(a, pictures) {
  const cell = a.closest('td, th');
  const table = cell && cell.closest('table');
  if (!table) return pictures.filter((x) => !x.closest('table'));
  return pictures.filter((x) => {
    const c = x.closest('td, th');
    return c && c.closest('table') === table && c.cellIndex === cell.cellIndex;
  });
}

// La légende d'une image : dans un tableau, la première case de sa ligne et le titre de sa colonne.
function captionOf(a) {
  const cell = a.closest('td');
  const row = cell && cell.parentElement;
  if (!row || cell.cellIndex === 0) return a.textContent.trim();
  const head = row.closest('table').querySelector('thead th:nth-child(' + (cell.cellIndex + 1) + ')');
  return row.cells[0].textContent.trim() + (head ? ' · ' + head.textContent.trim() : '');
}

let viewer = null;

function openViewer(series, start) {
  if (!viewer) {
    const img = el('img', { alt: '' });
    const text = el('div', { class: 'caption' });
    const prev = el('button', { class: 'prev', type: 'button', 'aria-label': 'Image précédente' }, '‹');
    const next = el('button', { class: 'next', type: 'button', 'aria-label': 'Image suivante' }, '›');
    const close = el('button', { class: 'close', type: 'button', 'aria-label': 'Fermer' }, '✕');
    /*
        L'étiquette du haut (demande de l'humain, 2026-11-29 : « je confonds avec la vraie appli ») : une capture
        d'écran se dit capture, et le liseré pointillé de l'image la distingue de la vraie page.
    */
    const badge = el('div', { class: 'badge' });
    const root = el('div', { class: 'viewer', role: 'dialog', 'aria-modal': 'true', hidden: '' },
      badge, prev, el('figure', null, img), next, text, close);
    document.body.append(root);
    viewer = { root, img, text, prev, next, series: [], at: 0 };
    const show = (at) => {
      if (at < 0 || at >= viewer.series.length) return;
      viewer.at = at;
      const a = viewer.series[at];
      badge.textContent = /captures?(\/|%2F)/i.test(a.href) ? '📷 Capture d’écran — ce n’est pas l’application'
        : 'Image du document';
      img.src = a.href;
      img.alt = captionOf(a);
      text.replaceChildren(captionOf(a), el('span', null, (at + 1) + ' / ' + viewer.series.length));
      prev.disabled = at === 0;
      next.disabled = at === viewer.series.length - 1;
    };
    const hide = () => { root.hidden = true; img.removeAttribute('src'); };
    viewer.show = show;
    viewer.hide = hide;
    prev.addEventListener('click', () => show(viewer.at - 1));
    next.addEventListener('click', () => show(viewer.at + 1));
    close.addEventListener('click', hide);
    // Un clic sur le fond noir ferme ; un clic sur l'image ou un bouton, non.
    root.addEventListener('click', (e) => { if (e.target === root || e.target.tagName === 'FIGURE') hide(); });
    document.addEventListener('keydown', (e) => {
      if (root.hidden) return;
      if (e.key === 'ArrowLeft') show(viewer.at - 1);
      else if (e.key === 'ArrowRight') show(viewer.at + 1);
      else if (e.key === 'Escape') hide();
      else return;
      e.preventDefault();
    });
    let x0 = null;
    root.addEventListener('touchstart', (e) => { x0 = e.touches.length === 1 ? e.touches[0].clientX : null; }, { passive: true });
    root.addEventListener('touchend', (e) => {
      if (x0 === null) return;
      const dx = e.changedTouches[0].clientX - x0;
      x0 = null;
      if (Math.abs(dx) > 50) show(viewer.at + (dx < 0 ? 1 : -1));
    });
    // Le document change (lien, retour) : la visionneuse se ferme.
    window.addEventListener('hashchange', hide);
  }
  viewer.series = series;
  viewer.root.hidden = false;
  viewer.show(Math.max(0, series.indexOf(start)));
  viewer.next.focus();
}

const slug = (text) => text.trim().toLowerCase().replace(/[^\p{L}\p{N}\s-]/gu, '').replace(/\s/g, '-');

async function showDocument(path, anchor) {
  main.replaceChildren(el('p', { class: 'faint' }, 'Chargement…'));
  if (!path.endsWith('.md')) { location.href = fileUrl(path); return; }
  const r = await fetch(fileUrl(path), { cache: 'no-store' });
  if (!r.ok) {
    main.replaceChildren(el('h1', null, 'Introuvable'), el('p', { class: 'faint' }, path + ' n’est pas dans le carnet.'));
    return;
  }
  const folder = path.includes('/') ? path.slice(0, path.lastIndexOf('/') + 1) : '';
  const box = el('article');
  box.innerHTML = DOMPurify.sanitize(new Marked({ gfm: true }).parse(await r.text()));
  const pictures = [];
  for (const a of box.querySelectorAll('a[href]')) {
    const href = a.getAttribute('href');
    const target = resolve(href, folder);
    if (target && isPicture(target.path)) pictures.push(a);
    if (target) a.href = target.path.endsWith('.md') ? '#/' + target.path + target.anchor : fileUrl(target.path);
    else if (href.startsWith('#')) a.href = '#/' + path + href;
    else if (/^https?:/i.test(href)) { a.target = '_blank'; a.rel = 'noopener'; }
  }
  for (const img of box.querySelectorAll('img[src]')) {
    const target = resolve(img.getAttribute('src'), folder);
    if (target) img.src = fileUrl(target.path);
  }
  for (const a of pictures) {
    a.addEventListener('click', (e) => {
      if (e.metaKey || e.ctrlKey || e.shiftKey || e.button !== 0) return;
      e.preventDefault();
      openViewer(seriesOf(a, pictures), a);
    });
  }
  for (const h of box.querySelectorAll('h1, h2, h3, h4')) h.id = slug(h.textContent);
  const h1 = box.querySelector('h1');
  document.title = (h1 ? h1.textContent : path) + ' · Gulliver';
  main.replaceChildren(el('div', { class: 'path' }, path), box);
  const target = anchor && document.getElementById(decodeURIComponent(anchor));
  if (target) target.scrollIntoView(); else window.scrollTo(0, 0);
}

function route() {
  const hash = location.hash.replace(/^#\/?/, '');
  if (!hash) return showIndex();
  const at = hash.indexOf('#');
  const path = decodeURIComponent(at < 0 ? hash : hash.slice(0, at));
  return showDocument(path, at < 0 ? '' : hash.slice(at + 1));
}

document.getElementById('home').addEventListener('click', (e) => { e.preventDefault(); location.hash = '#/'; });
window.addEventListener('hashchange', route);
route();
