// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Les fichiers joints à une discussion ou à un projet.  L'extraction du texte des documents
    (PDF, Word, Excel, PowerPoint, OpenDocument, RTF, HTML, texte brut et code) est désormais
    faite par le service C++, comme le dessin des pages des PDF numérisés en images pour un modèle
    de vision (route /gulliver/v1/extract/pages, fork, 2026-11-25) ; leur code dans le navigateur
    a été retiré, pdf.js compris.  Ne restent ici que :

    - les mots d'une question (terms ; la recherche par les mots est faite par le service depuis la
      7.30.0, le plan et la lecture partie par partie des documents depuis la 9.32.0) ;
    - les utilitaires des fichiers (fileKind, extension, documentAccept, maxFileBytes).
*/

// La taille maximale d'un document, vérifiée avant la lecture du fichier.
export const maxFileBytes = 100 * 1024 * 1024;

const textExtensions = new Set(('txt md markdown rst csv tsv json jsonl ndjson xml yaml yml toml ini cfg conf log env ' +
  'c h cc cpp cxx hpp hh hxx inl cu cuh py pyw pyi js mjs cjs ts tsx jsx java kt kts scala go rs swift m mm cs fs vb ' +
  'php rb pl pm lua r jl sh bash zsh fish ps1 psm1 bat cmd sql graphql proto cmake mk make gradle properties tex bib ' +
  'css scss less vue svelte dart hs ml clj ex exs erl asm s v sv vhd tf hcl dockerfile gitignore editorconfig nix srt ' +
  'vtt diff patch').split(' '));

// Les formats que lit ce module, pour les sélecteurs de fichiers : ses documents et les fichiers texte.
export function documentAccept() {
  const office = ['pdf', 'docx', 'docm', 'dotx', 'pptx', 'pptm', 'ppsx', 'potx', 'xlsx', 'xlsm', 'xltx', 'odt', 'ods',
    'odp', 'rtf', 'html', 'htm', 'xhtml'];
  return office.concat(Array.from(textExtensions)).map((e) => '.' + e).join(',') + ',text/*';
}

/*
    Ce qu'un fichier apporte à un modèle : "image", "audio" ou "video" selon son type ou son
    extension, "document" sinon, dont le service lit le texte.
*/
export function fileKind(file) {
  const type = (file.type || '').toLowerCase();
  const ext = extension(file.name);
  if (type.startsWith('image/') && type !== 'image/svg+xml') return 'image';
  if (type.startsWith('audio/')) return 'audio';
  if (type.startsWith('video/')) return 'video';
  if (['png', 'jpg', 'jpeg', 'gif', 'webp', 'bmp', 'tif', 'tiff', 'heic', 'avif'].includes(ext)) return 'image';
  if (['mp3', 'wav', 'ogg', 'oga', 'flac', 'm4a', 'aac', 'opus', 'wma'].includes(ext)) return 'audio';
  if (['mp4', 'mov', 'avi', 'mkv', 'webm', 'wmv'].includes(ext)) return 'video';
  return 'document';
}

export function extension(name) {
  const base = String(name).toLowerCase();
  if (base === 'dockerfile' || base === 'makefile' || base === 'cmakelists.txt') return 'txt';
  const i = base.lastIndexOf('.');
  return i < 0 ? '' : base.slice(i + 1);
}

const stopWords = new Set(('the a an and or of to in on for with is are was were be by as at it this that from not ' +
  'le la les un une des et ou de du en dans pour par sur avec est sont au aux ce cette qui que ' +
  'der die das und oder ein eine zu im mit ist sind von den dem il lo gli e di da per con che ' +
  'el los las y o del para por con es son que').split(' '));

export function terms(s) {
  return String(s).toLowerCase().normalize('NFKD').replace(/[̀-ͯ]/g, '').split(/[^\p{L}\p{N}_]+/u)
    .filter((w) => w.length > 1 && !stopWords.has(w));
}

// La recherche par les mots dans les documents joints en entier (BM25, passages de 1 200 caractères) est faite par
// le service depuis la 7.30.0 (host/text_search.cpp, route /gulliver/v1/texts/search), à l'identique.
