# Plan — les outils de l'agent calculés par le service (morceau 14)

> Écrit le 2026-12-23. Étape 14 du plan commun, premier des trois derniers morceaux de
> [l'inventaire du JavaScript](../docs/inventaire-javascript.md). Relu trois fois ci-dessous.

## Ce qui part, ce qui reste

| Dans `web/js/tools.js` aujourd'hui | Après |
|---|---|
| Calculatrice (`calculate`, `normalizeExpression`) | service |
| Plan et lecture d'un document (`outline`, `partText`, `documentByName`) | service |
| Garde des appels répétés (`callGuard`, `callKey`, `refusalText`, `duplicateText`) | service |
| Nom d'un fichier créé (`fileNameOf`, extensions exécutables) | service |
| Interpréteur JavaScript | page : son cadre isolé est sa protection |
| Date et heure | page : le fuseau est celui de l'appareil, non celui du Mac |
| Recherches (documents, discussions, web) | page : elles appellent déjà le service ou lisent ce que lui seul n'a pas |
| Descriptions des outils, consignes de l'agent | page : `test_prompt` les compare déjà au service |

## Une route : `POST /gulliver/v1/agent/call`

Sans mémoire côté service : la page envoie l'appel et ce qui permet d'en décider.

- `name`, `arguments` (texte JSON du modèle), `offered` (l'outil est proposé dans la réponse) ;
- `step` : les appels déjà faits de la même étape `{name, arguments}` ;
- `calls` : les appels exécutés de la réponse, dans l'ordre `{name, arguments, ok, seen}` ;
- `documents` : `{name, text?}`, les noms d'abord, le texte d'un seul document si le service le demande.

Réponse `{status, ok, text, file?}`. `status` : `done` (exécuté), `duplicate`, `repeat`, `budget` (non
exécutés), `page` (permis, à exécuter par la page), `document` (le service a besoin du texte du document dont il
donne le rang ; la page repose sa demande avec ce texte).

## Les fichiers, dans l'ordre

1. `host/agent_tools.h`, `host/agent_tools.cpp` (neufs), copie exacte de la page.
2. `tests/test_agent_tools.cpp` (neuf) : contrôles fixes, et comparaison à un fichier de cas.
3. Comparaison à l'ancien `tools.js` de la page, exécuté par Node hors du dépôt, sur des milliers de cas.
   **Critère** : aucune différence.
4. `host/server.cpp`, `web/openapi.json`, classement dans `cloudflare/`.
5. `web/js/tools.js`, `generation.js`, `documents.js`, `thread.js` : l'ancien code retiré.
6. Page : ESLint, banc de la page. Puis test complet.

## Ce qui pourrait casser

- **Les nombres** : JavaScript et C++ n'écrivent pas un nombre de la même façon (`1e+21`, `1e-7`).
- **Les longueurs** : JavaScript compte en unités UTF-16 ; un emoji coupé en deux devient U+FFFD.
- **Le `|| 6000` et le `| 0`** de JavaScript sur des arguments mal typés, qu'un petit modèle écrit souvent.
- **Un service injoignable** : l'appel échoue, la réponse continue avec un texte d'erreur, comme pour le web.
- **L'arrêt** de la réponse pendant l'appel : la requête doit suivre le signal.

---

## Première relecture

**Retiré** : garder l'état du garde-fou au service, par réponse. Deux onglets, un redémarrage ou une réponse
abandonnée laisseraient des états orphelins ; rejouer la liste coûte des microsecondes.

**Ajouté** : `offered`, sinon un outil non proposé serait exécuté par le service avant que la page refuse.

## Deuxième relecture

**Changé** : la comparaison à la page (3) passe avant la route et la page (4, 5). Une différence trouvée une fois
l'ancien code retiré se corrigerait à l'aveugle.

**Ajouté** : des limites d'entrée (nombre de documents, taille du texte, nombre d'appels, profondeur des
parenthèses). La calculatrice est récursive : une expression de mille parenthèses fait planter un programme C++,
là où le navigateur lève une erreur.

## Troisième relecture

**Ajouté** : le coût. Envoyer tous les textes à chaque appel serait lourd par le tunnel : la page n'envoie que les
noms, et le service demande le seul texte utile (état `document`). `fitContext` envoie
déjà la discussion entière à chaque étape, et le morceau 16 supprimera les deux.

**Retiré** : le déplacement de la date, qui donnerait l'heure du Mac à un téléphone en voyage.

## Résultat (9.32.0)

38 000 appels comparés à l'ancienne page : 36 différences, toutes attendues (noms du prototype d'`Object`, arguments
`null`, longueur illisible ramenée à 6 000, dernier chiffre de fonctions mathématiques, texte des erreurs de JSON).
Banc de la page : tous les scénarios passent ; `tabs` a échoué une fois sur quatre (« tab 2 sees the answer… »),
Mac chargé à 33, cause non établie.
