// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Pseudalis ouvert dans Gulliver (Pseudalis 3.10.0, Gulliver 7.38.0) : servie sous /pseudalis/, la page porte la
    séance de Gulliver, que le service demande depuis le réseau de la maison (en-tête X-Gulliver-Session).  Le jeton
    est celui que la page de Gulliver garde dans localStorage, à la même origine.  Servie par le service séparé de
    Pseudalis, la page n'a pas de séance : rien ne change.
*/
(function () {
  if (location.pathname.indexOf('/pseudalis/') !== 0) return;
  const token = function () {
    try {
      return localStorage.getItem('gulliver.session') || '';
    } catch (e) {
      return ''; // stockage indisponible
    }
  };
  const nativeFetch = window.fetch.bind(window);
  window.fetch = function (input, init) {
    const url = typeof input === 'string' ? input : (input && input.url) || '';
    // Une adresse de cette origine : relative, ou qui commence par l'origine de la page.
    const same = url.indexOf(location.origin + '/') === 0 || (!/^[a-z][a-z0-9+.-]*:/i.test(url) && url.indexOf('//') !== 0);
    const value = token();
    if (same && value) {
      const headers = new Headers((init && init.headers) || (typeof input === 'string' ? undefined : input.headers));
      if (!headers.has('X-Gulliver-Session')) headers.set('X-Gulliver-Session', value);
      init = Object.assign({}, init, { headers: headers });
    }
    return nativeFetch(input, init);
  };
})();
