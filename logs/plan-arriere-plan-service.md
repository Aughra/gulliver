# Plan — l'arrière-plan et le message système calculés par le service (morceau 15)

> Écrit le 2026-12-23. Étape 14 du plan commun, deuxième des trois derniers morceaux de
> [l'inventaire du JavaScript](../docs/inventaire-javascript.md). Relu trois fois ci-dessous.
> À coder après la livraison de la 9.32.0 (morceau 14).

## Où on en est

Le service sait déjà tout faire (`host/prompt.{h,cpp}` : `system_prompt`, `api_messages`, `weigh`,
`next_start`, `fit_context`). La page garde une seconde copie de ces calculs, pour quatre usages : le message
système de chaque réponse, la compaction en arrière-plan, le préchauffage, la ligne de contexte et l'aperçu.
Deux copies d'une même règle finissent par se contredire : le morceau retire celle de la page.

## Ce qui part, ce qui reste

| Dans la page aujourd'hui | Après |
|---|---|
| `systemPrompt`, `userContent`, `sentImages`, `apiMessages` (`context.js`) | service |
| `weigh`, `tokenEstimate`, `estimateMedia` | service |
| `nextStart`, `keptTokens` (`generation.js`) : où couper une discussion | service |
| Le moment de compacter ou de préchauffer, les verrous entre onglets, les titres | page : elle seule sait ce que l'utilisateur fait |
| `estimateTokens`, `wholeTokens`, `knowledgeMode`, `keepStart`, `distinctLines` | page : d'autres modules s'en servent |
| `measureImages`, `requestMedia`, `imageTokenCache` | page : les images y sont, et leur mesure se garde |
| Le jour du message système | page : le fuseau est celui de l'appareil |

## Les routes

**A. `POST /gulliver/v1/profile/prompt`** (existe) : `system` accepte, en plus du texte d'aujourd'hui, un objet
`{project, settings: {userName, systemPrompt, memoryEnabled}, caps: {working, read},
tools: {agent, web, search} | null, stopped | null, today}`. Le service compose alors le message lui-même. Le
texte reste accepté : une page déjà déployée continue de marcher.

**B. `POST /gulliver/v1/profile/context`** (neuve) : mêmes `conversation`, `system`, `measured`, avec la réserve
de la réponse. Réponse : les messages sans leurs images (aperçu), leur poids chacun et au total, l'échelle, la
place, et `next_start`, le message où couper (`-1` : rien à compacter). Aucune mémoire côté service, aucun texte
écrit dans le journal.

La discussion et le projet viennent toujours de la page : une discussion privée n'est jamais rangée au service.

## Les fichiers, dans l'ordre

1. `host/prompt.{h,cpp}` : lecture de l'objet `system`, avec types et tailles vérifiés ; le calcul de la route B.
2. `tests/test_prompt.cpp` : objet complet, champs absents, types faux, discussion vide, rien à compacter.
3. Comparaison à l'ancienne page, exécutée par Node hors du dépôt, sur des milliers de discussions.
   **Critère** : même message système et même décision de couper, sans aucune différence non expliquée.
4. `host/server.cpp`, `web/openapi.json`, classement dans `cloudflare/`.
5. Les quatre usages de la page, un par un : `generation.js`, `background.js`, `status.js`, `preview.js`.
6. `context.js` : retrait de l'ancien code, une fois sans appelant (recherche de chaque nom dans `web/js` et
   dans les scénarios du banc de la page).
7. ESLint, banc de la page, service redémarré aussitôt après la construction, puis test complet.

## Ce qui pourrait casser

- **Le cache du modèle** : un message système différent d'un seul caractère fait relire toute la discussion.
  C'est le but de la comparaison du point 3, au caractère près.
- **Le préchauffage** doit produire le même début que la vraie demande : il passe par la route A, comme elle.
- **La ligne de contexte** : une route en échec la laisse vide, comme aujourd'hui, sans message d'erreur.
- **Les images** : leur poids mesuré s'ajoute au compte du texte ; ne pas les compter deux fois.
- **`test_prompt`** compare des consignes du service à celles de `context.js`, `tools.js` et `web.js` : retirer la
  comparaison seulement pour les textes qui quittent la page.
- **La réponse arrêtée** (`closing`) emploie les outils de `stopped`, non ceux de `tools`.
- **Une réponse reçue trop tard** : la discussion a pu changer pendant l'appel ; la page vérifie avant d'appliquer
  une coupe, comme elle le fait déjà pour le résumé.

## Les trois relectures

1. **Retiré** : une troisième route pour le préchauffage (la route A suffit) ; le projet relu dans la base (une
   discussion privée n'y est pas). **Ajouté** : l'ancien format de `system`, gardé pour les pages déployées.
2. **Ajouté** : la réponse reçue trop tard et le cache du modèle dans les risques. **Changé** : les quatre usages
   de la page passent un par un, le retrait dans `context.js` vient en dernier.
3. **Changé** : le critère vise le caractère près et non « le même sens ». **Retiré** : les images dans la réponse
   de la route B, que la page a déjà. **Ajouté** : la recherche de chaque nom jusque dans les scénarios du banc.
