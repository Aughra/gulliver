# Inventaire du JavaScript de la page de Gulliver

Première étape du chantier « Vider le JavaScript du navigateur » de la [feuille de route](feuille-de-route.md) : faire faire au service, en C++, ce que la page calcule ou décide encore, pour ne lui laisser que l'affichage et les clics. Le rendu du Markdown (7.9.0, `host/markdown.cpp`) est l'exemple de ce qu'on cherche.

État relevé le 28 novembre 2026, sur Gulliver 7.27.0, par lecture du code (`web/js/`, 16 298 lignes). Chaque morceau est revérifié dans le code au moment où on le déplace. Les numéros de ligne sont ceux de ce jour.

## Ce que la page fait encore elle-même

| Module | Ce qu'il calcule ou décide |
|---|---|
| `context.js` | Tout ce que voit le modèle : échappement des balises des documents (`asData`, `asAttr`, R34 du guide de l'ANSSI), prompt système (`systemPrompt`), messages (`userContent`, `apiMessages`), budgets estimés à 3,6 caractères par token (`estimateTokens`), résumé des longues discussions demandé au service (`compact`, 9.2.0) |
| `generation.js` | Quels échanges sortent du contexte (`fitContext`, `shortenOldest`) ; la boucle des outils de l'agent (`runTurn`) |
| `composer.js` | Préparation de la question (`prepareQuestion`), bloc `<excerpts>`, fusion de la recherche du service avec un BM25 de la page (`searchDocumentsOf`) |
| `documents.js` | Un BM25 complet (`terms`, `bm25Scores`, `passages`, `searchPassages`), en double de `host/rag_engine.cpp` |
| `rag.js` | Le vecteur de la question (`embed`, par `/v1/embeddings`) et les filtres des passages déjà donnés |
| `indexing.js` | Documents du projet lus en entier ou cherchés (`knowledgeMode`), descriptions d'images par le modèle d'arrière-plan |
| `memory.js` | La mémoire de l'utilisateur : règle des données sensibles (`sensitiveRule`), prompts, dédoublonnage, bail entre onglets |
| `web.js` | Règle anti-exfiltration de `fetch_page` (`allowedAddresses`, `addressesIn`), lecture du HTML (`htmlPage`, `DOMParser`), pages liées (`crawl`), cache des pages |
| `tools.js` | Garde des appels (`callGuard`), calculatrice, interpréteur JavaScript dans un cadre isolé, outils de documents |
| `files.js` | Envoi des fichiers à `/extract` ; les signes d'injection ne donnent qu'un message |
| `images.js` | Redimensionnement et réencodage des images dans un canvas |
| `store.js` | Garde `noWrite` (discussion privée), bail en `localStorage`, export et import d'une sauvegarde assemblés et validés dans la page |
| `profile.js` | Jeton de session en `localStorage`, ajouté à chaque requête |
| `drafts.js` | Texte des brouillons en `localStorage` (`gulliver-draft-<id>`) |
| `lists.js` | Recherche dans les discussions et les projets |
| `background.js` | Titres des discussions, résumé en arrière-plan, préchauffage |
| `status.js` | Choix du modèle et du relais, capacités, outils proposés |
| `models.js` | `assess` : « conseillé, possible, déconseillé » selon la mémoire du Mac |

Les autres modules n'affichent que. Aucune bibliothèque tierce n'est chargée par la page ; `web/vendor` ne garde que les thèmes de highlight, et marked et DOMPurify pour le carnet seul (`web/carnet/carnet.js`).

## L'ordre retenu

D'abord la sécurité et les données, du plus petit au plus gros :

| N° | Morceau | Pourquoi | Taille |
|---|---|---|---|
| 1 | ~~Brouillons dans le profil (`drafts.js`)~~ fait en 7.27.1 | Le texte tapé reste dans le navigateur, hors du profil ; la déconnexion ne l'efface pas, et le brouillon « Nouvelle discussion » d'un profil serait relu par un autre profil sur le même navigateur (déduit du code, à confirmer en essai). La route `/profile/page-settings` existe déjà | Petit |
| 2 | Règle anti-exfiltration dans `/web/fetch` | **Fait (9.9.0)** : chaque lecture joint la liste des adresses permises, et le service refuse les autres avant toute requête. La page dresse encore la liste, puisqu'elle lit le HTML : la règle protège d'un modèle détourné, pas d'un client malhonnête | Moyen |
| 3 | ~~Contrôle d'entrée du texte des pages web~~ fait en 7.28.0 (route `/web/guard` ; la lecture du HTML reste dans la page) | Seuls les PDF du web passent par le contrôle d'entrée (`content_guard`) ; le HTML et le texte brut arrivent au modèle sans lui | Moyen |
| 4 | **Écarté** (décision de l'humain, 2026-11-29 : « ne touche pas à la sauvegarde ») : import d'une sauvegarde par le service | La validation n'est que dans la page ; le texte des documents d'un projet importé ne passe pas par le contrôle d'entrée | Moyen |
| 5 | ~~Le vecteur de la question calculé par le service (`rag.js`)~~ fait en 7.29.0, avec les filtres skip et exclude | Le service a déjà `embed_texts` | Petit |
| 6 | ~~Le BM25 de la page retiré (`documents.js`)~~ fait en 7.30.0 (`/texts/search`, identique à la page sur 29 recherches) | En double du service | Petit à moyen |
| 7 | ~~Le bloc `<excerpts>` rendu par le service~~ fait en 7.31.0 (`block` de `/profile/search`, `host/spotlight.cpp`, identique à la page sur 1 555 cas) | Premier pas vers l'assemblage du contexte côté service | Petit à moyen |
| 8 | Mémoire de l'utilisateur, résumés et titres comme tâches du service : **titres faits en 7.35.0** (`/gulliver/v1/title`, `host/titles.mm`, identique à la page sur 3 890 cas) ; **mémoire faite en 7.36.0** (`/profile/memory/update`, `host/memory.mm`, identique à la page sur 4 541 cas, 737 faits acceptés comparés un à un ; la page garde les phrases de la mémoire pour ses réglages) ; **résumés faits en 9.2.0** (`/gulliver/v1/summary`, `host/summary.cpp` et `host/summary.swift`, identique à la page sur 1 824 cas ; la page garde la décision du moment où compacter, et `distinctLines`, dont l'indexation se sert) : **morceau fini** | Orchestration de modèles aujourd'hui dans la page | Gros |
| 9 | Le prompt entier assemblé par le service : **le message système fait en 9.2.1** (`host/prompt.cpp` : `estimate_tokens`, `whole_tokens`, `knowledge_mode`, `day_text`, `system_prompt`, identiques à la page sur 4 708 cas ; les trois consignes ne sont plus que dans le service depuis la 9.33.0) ; **`userContent`, `sentImages` et `apiMessages` faits en 9.2.2** (identiques à la page sur 12 806 cas, quinze branches couvertes ; les coupes de l'ajustement désignées par leur position, puisque la page les range sous des clés qui sont des objets) ; **les décisions de l'ajustement faites en 9.2.3** (`js_json_length`, `image_tokens`, `weigh`, `token_scale`, `estimated_tokens`, `kept_tokens`, `next_start`, `shorten_oldest`, identiques à la page sur 10 824 cas, les cinq listes de `shorten_oldest` couvertes ; positions des coupes rendues absolues) ; **la boucle de l'ajustement portée en 9.3.1** (`fit_context`, testée avec un compteur bouchon) ; **branchée en 9.3.2** : la route `POST /gulliver/v1/profile/prompt` rend la liste ajustée, et `fitContext` de la page l'appelle (`shortenOldest` retiré de la page ; `nextStart`, `keptTokens` et `tokenEstimate`, restés pour `background.js`, `status.js` et `preview.js`, sont retirés en 9.33.0) ; la compression, le déplacement du début et la réindexation restent à la page | Le cœur du chantier | Gros |

| 10 | La recherche dans les discussions et les projets (`lists.js` : `searchConversations`, `searchProjects`, repliage des accents) | Le service a déjà toutes les discussions du profil dans sa base ; la page les replie et les parcourt toutes à chaque touche. **À revoir** (14 décembre) : les discussions privées ne sont jamais au service, et la page les a déjà toutes en mémoire | Petit à moyen |
| 11 | Le redimensionnement et le réencodage des images (`images.js`, canvas du navigateur) | macOS le fait (ImageIO, CoreGraphics), et le service reçoit déjà les images ; une seule règle de taille au lieu d'une par navigateur. **À revoir** (14 décembre) : réduite par la page, une photo du téléphone traverse Cloudflare allégée ; au service, elle partirait entière | Petit à moyen |
| 12 | Le choix du modèle et le conseil « conseillé, possible, déconseillé » (`status.js` : capacités, outils proposés ; `models.js` : `assess`) : **l'avis fait en 9.5.0** (`host/model_assess.cpp`, champ `assessment` de `/gulliver/v1/models`, identique à la page sur 40 824 cas) ; **morceau fini** : les capacités et les outils proposés restent dans la page (`status.js` : quatre lignes qui combinent l'état en direct du moteur et l'entrée du catalogue, sans calcul à déplacer) | Le service connaît la mémoire du Mac et les modèles ; la page refait le calcul | Moyen |
| 13 | La lecture des pages web (`web.js` : HTML, pages liées, cache) | **Règle anti-exfiltration faite (9.9.0)**, voir le morceau 2. L'analyse du HTML reste dans la page : la passer au service est un choix de rangement, à mesurer (`logs/plan-web-service.md`) | Moyen à gros |
| 14 | ~~Les outils de l'agent (`tools.js` : calculatrice, outils de documents, garde des appels `callGuard`)~~ fait en 9.32.0 (`host/agent_tools.cpp`, `/gulliver/v1/agent/call` ; 38 000 appels comparés à la page, 36 différences attendues) ; l'interpréteur JavaScript, la date et les recherches restent | Préparent la boucle de l'agent au service | Moyen |
| 15 | ~~L'arrière-plan (`background.js` : décision de compresser une discussion, préchauffage) et le message système calculé par le service (fin du morceau 9)~~ fait en 9.33.0 (`measure_context`, `/gulliver/v1/profile/context` ; 4 000 discussions comparées à la page, aucune différence) ; le moment d'agir et l'attente entre onglets restent | Le service sait déjà résumer et ajuster ; la page garde la décision et le moment | Moyen |
| 16 | La boucle de l'agent (`generation.js` : `runTurn`, étapes, appels d'outils, arrêt des outils) | Le dernier gros morceau : après lui, la page n'envoie plus qu'une question et affiche la réponse | Gros |

**Ordre des morceaux 10 à 16** (ajoutés le 14 décembre 2026, à la demande de l'humain ; ordre décidé par l'agent ; le 12 fait en premier, les 10 et 11 à revoir) : du plus petit au plus gros, comme pour les premiers, et la boucle de l'agent en dernier, parce qu'elle s'appuie sur le web, les outils et l'arrière-plan, qui doivent être au service avant elle. La sauvegarde (`store.js`, morceau 4 écarté) et la mémoire du navigateur (jeton de session, brouillons) restent dans la page.

Restent dans la page : l'interpréteur JavaScript (le cadre isolé du navigateur est sa protection ; le service n'a pas d'interpréteur), et ce qui n'est que de l'affichage.
