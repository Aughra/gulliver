# Plan : la lecture des pages web au service (morceau 13, avec la règle anti-exfiltration du morceau 2)

**Conception changée le 22 décembre 2026 (9.9.0)** : la règle est faite sans mémoire des adresses dans le service ni
route `/web/links` ; chaque lecture joint sa liste. Raisons : étape 6 de `logs/plan-partie-a.md`. Reste, si on le
veut, l'analyse du HTML en C++.

Écrit le 14 décembre 2026, pendant la nuit autonome (`logs/nuit-2026-12-14.md`). Plan relu trois fois avant tout
code, selon la méthode de CLAUDE.md. **Aucun code n'est écrit à cette étape.**

## Ce que la page fait aujourd'hui (`web/js/web.js`, 758 lignes)

| Étape | Où | Ce qu'elle fait |
|---|---|---|
| Lire les octets | service, `POST /gulliver/v1/web/fetch` (`host/web_access.cpp`) | Adresse publique vérifiée (pas de réseau privé), redirections suivies, taille bornée ; rend `data` (base64), `content_type`, `charset`, `final_url`, `truncated` |
| Décoder le texte | page, `decodeText`, `metaCharset` | Jeu de caractères de l'en-tête, sinon de la balise `<meta>`, sinon UTF-8 |
| Tirer le texte du HTML | page, `htmlPage`, `elementText` (DOMParser) | Document inerte ; retire `script`, `style`, `nav`, `header`, `footer`, `aside`… ; un saut de ligne par bloc ; titre ; liens absolus (50 au plus) |
| Lire un PDF | service, `/extract` | Déjà au service |
| Contrôle d'entrée | service, `/web/guard` (7.28.0) | Caractères invisibles, signes d'injection |
| Garder les pages | page, `keepPage` | 30 pages par discussion, 60 en tout, 8 Mo |
| Pages liées | page, `crawl` | 5 par recherche, 4 par page, 2 à la fois, 25 s |
| **Règle anti-exfiltration** | page, `allowedAddresses`, `addressesIn`, `addressKey` | `fetch_page` ne lit que les adresses des questions de l'utilisateur, des résultats de ses recherches, et les liens et adresses finales des pages déjà lues |

## Pourquoi c'est le morceau de sécurité

La règle anti-exfiltration empêche un modèle détourné par une page piégée d'envoyer des données à une adresse
inventée (`https://pirate.example/?q=<secret>`). Elle vit seulement dans la page : `/web/fetch` accepte toute
adresse publique. Un client qui parle au service sans la page (le relais, un script, une autre interface) n'a pas
cette protection.

## Les deux difficultés, et ce que je décide

1. **L'analyse du HTML.** DOMParser suit l'algorithme HTML5 du navigateur. Le C++ n'a pas d'équivalent exact :
   - (a) **libxml2 de macOS** (`HTMLparser`, fourni par le système, comme SQLite et zlib) : rapide, sans fil
     d'exécution particulier, mais sa réparation des documents mal formés n'est pas celle de HTML5 ; le texte
     extrait différera sur des pages mal écrites.
   - (b) **WebKit** (`WKWebView` ou `NSAttributedString` depuis le HTML) : le moteur d'un vrai navigateur, mais il
     demande le fil principal et une boucle d'événements ; lourd et fragile dans un service.
   - (c) **Laisser l'analyse dans la page**, ne déplacer que la règle.
   **Décision : (c) d'abord, puis (a) mesuré.** La règle est la partie de sécurité, et elle ne dépend pas de
   l'analyse du HTML : les liens d'une page lue, que la règle permet ensuite, peuvent être rendus par la page au
   service, qui les garde (voir 2). L'analyse par libxml2 se décide ensuite, mesurée sur un corpus de vraies pages
   (texte identique ou non, page par page), et l'écart est montré à l'humain avant de remplacer DOMParser.
2. **Ce que la règle doit connaître.** Elle se calcule sur la discussion : ses questions (au service si elle n'est
   pas privée), et les pages lues pendant la réponse en cours (pas encore écrites). Le service ne peut pas la
   calculer seul à partir de sa base.
   **Décision :** le service garde lui-même, par session et par discussion, l'ensemble des adresses permises :
   - les adresses des questions, que la page lui donne avec chaque `fetch` (la question est du texte de
     l'utilisateur : la page ne peut pas en inventer sans que l'utilisateur les ait tapées) ;
   - les résultats de `/web/search` (le service les rend : il les note lui-même) ;
   - les liens et l'adresse finale de chaque page qu'il a lue (en (c), la page lui renvoie les liens qu'elle a
     tirés ; en (a), il les tire lui-même).
   Une adresse hors de cet ensemble est refusée par le service (403 `address_not_allowed`), quel que soit le client.
   La forme comparée est celle de `addressKey` : portée en C++ et vérifiée identique à `new URL()` sur un grand
   nombre d'adresses (schéma, hôte en minuscules, port par défaut retiré, fragment retiré, encodage des caractères).

## Fichier par fichier, dans cet ordre

1. `host/web_rule.{h,cpp}` : `address_key`, `addresses_in` (portage exact de la page), et l'ensemble des
   adresses permises par (session, discussion), borné comme le cache des pages (30 pages par discussion, 60 en
   tout), oublié avec la session.
2. `tests/test_web_rule.cpp` : contrôles, et mode de comparaison sur un fichier de cas ; un script node du
   scratchpad compare à `addressKey`/`addressesIn` de la page (extraits de `web.js`) sur des milliers d'adresses
   générées (accents, ports, IPv6, crochets, ponctuation finale, `www.`).
3. `host/web_access.cpp` et `host/server.cpp` : `/web/search` note ses résultats ; `/web/fetch` prend
   `conversation` (identifiant) et `addresses` (celles des questions), refuse une adresse hors de l'ensemble, et
   note l'adresse finale ; une route `/web/links` (ou un champ de `/web/fetch`) reçoit les liens tirés par la page.
4. `web/openapi.json`, `cloudflare/lib/routes.js` et son test (toute route nouvelle doit y être classée).
5. `web/js/web.js` : envoie l'identifiant de la discussion et les adresses des questions, puis les liens tirés ;
   `allowedAddresses` reste dans la page tant qu'elle filtre aussi (double contrôle), puis part.
6. Documents : guide ANSSI (R25 et suivantes), manuel (rien de visible), inventaire (morceaux 2 et 13), notes
   de version, différences.

## Ce qui se vérifie, et comment

- `addressKey` et `addressesIn` : 0 écart sur le corpus généré.
- Le service refuse une adresse inventée même quand la page est contournée (`curl` direct) : contrôle dans
  `test_comptes` ou un test du web (service d'essai, hors ligne, avec `web_allow_loopback_for_tests`).
- Une recherche puis la lecture d'un résultat, puis d'un lien de ce résultat : permises ; une adresse tirée d'un
  texte de page mais qui n'est pas un lien : refusée.
- Banc de la page et test complet.

## Ce qui pourrait casser ailleurs

- Le relais pseudonymisé et les autres clients de `/web/fetch` : ils devront donner leurs adresses permises, ou
  être refusés. À recenser avant (grep des appels).
- Le cache des pages de la page sert sans redemander : une page gardée dans la page mais oubliée par le service
  (redémarrage) reste lisible côté page ; ses liens doivent alors être redonnés au service.
- Les discussions privées : l'ensemble vit en mémoire seulement, jamais dans la base.

## Première relecture

**Retiré** — le portage de `keepPage` (le cache des pages) dans cette étape : il ne protège rien, il évite des
lectures. Il suit l'analyse du HTML, pas la règle.
**Ajouté** — la question des autres clients de `/web/fetch` : la règle au service les touche tous, c'est son but,
mais il faut les connaître avant de les refuser.

## Deuxième relecture

**Changé** — l'ordre : la comparaison de `address_key` à `new URL()` passe avant tout branchement. Une forme qui
diffère d'un caractère refuserait une adresse permise (la réponse échoue) ou en permettrait une autre ; c'est la
pièce dont tout dépend.
**Ajouté** — la mémoire seule pour l'ensemble des adresses : écrire dans la base les adresses d'une discussion
privée serait une fuite.

## Troisième relecture

**Retiré** — l'idée de faire calculer `allowedAddresses` au service à partir de la discussion envoyée par la page :
la page pourrait y mettre n'importe quoi, et la règle ne vaudrait rien contre un client qui contourne la page. Le
service ne fait confiance qu'à ce qu'il a vu lui-même (résultats de recherche, pages lues), plus les adresses
des questions.
**Reste ouvert, pour l'humain** — les adresses des questions viennent de la page : un client qui contourne la page
peut en déclarer. C'est la limite de ce plan : il protège contre le modèle détourné (le vrai risque, R25), pas
contre un client malveillant qui a déjà une session. Le noter dans le guide ANSSI tel quel.
