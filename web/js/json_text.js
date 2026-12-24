// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Le corps JSON d'une requête, sans caractère nul : le service refuse un texte qui en contient (binary_content), et un
    document ou un collage peut en porter un.  JSON.stringify l'écrit « \u0000 » ; il part en U+FFFD, le signe d'un
    caractère illisible.  L'expression lit les échappements deux par deux, pour laisser une barre oblique inverse suivie
    des lettres u0000, qui est du texte.
*/
export function jsonText(value) {
  const text = JSON.stringify(value);
  if (!text || !text.includes('\\u0000')) return text;
  return text.replace(/\\(?:u0000|[^])/g, (m) => (m === '\\u0000' ? '\ufffd' : m));
}
