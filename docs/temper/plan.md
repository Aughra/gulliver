# Temper dans Gulliver : le plan

Écrit le 2026-12-22 (étape 7 de la feuille de route, partie 4). Source lue : Temper 1.11.2, dans son dossier du Mac, hors du dépôt, en lecture seule. Ce plan dit ce qu'on garde, ce qu'on laisse, l'ordre du travail et comment chaque morceau se vérifie.

## En deux mots

Temper fait passer un contrôle technique à un modèle de langage : il lui pose des questions pièges (les **sondes**), note ses réponses, puis fait relire le tout par un autre modèle. Trois rôles :

| Rôle | Image | Qui le tient dans Gulliver |
|---|---|---|
| Candidat | la voiture au contrôle | un modèle de Gulliver, puis une cible distante |
| Chef d'orchestre | le contrôleur, qui choisit les essais et rédige | le cerveau : `claude -p` ou un modèle de Gulliver |
| Vérificateur | son collègue, qui relit et conteste | le même cerveau, avec une autre consigne |

## Ce qui est déjà là

`bench/` contient déjà le lanceur de sondes, les détecteurs, la note sur 10, la couverture des référentiels, la comparaison de modèles et les cinq paquets de sondes. Les paquets et `frameworks.json` **viennent** de ceux de Temper mais n'y sont pas identiques (clés et intitulés renommés) : la feuille de route disait « identiques », c'est corrigé.

## Le tri, fichier par fichier

| Fichier de Temper | Gardé | Laissé |
|---|---|---|
| `server/mogwai.py` | consignes du chef et du vérificateur, réparation du JSON, trois essais au budget décroissant, corrections du vérificateur, résumés des preuves | la cadence en tokens par minute, propre au quota de MogwAI ; la traduction, si le cerveau écrit directement en français |
| `server/app.py` | juge d'une sonde indécise, étapes d'une campagne | questionnaire et logo d'entreprise, réglages Docker, webhook |
| `server/coverage.py` | `gap_brief` (les manques, pour guider le chef) ; la matrice est déjà portée | réglages |
| `server/targets.py` | cible au format OpenAI | cible locale par fichier GGUF (Gulliver la sert déjà), recette générique |
| `server/ollama_backend.py`, `modelsvc.py` | rien | tout : moteur, catalogue et téléchargements sont ceux de Gulliver |
| `mcp/evaluators.py` | les 8 évaluateurs, leurs textes et leurs seuils | — |
| `mcp/benchmarks.py` | la mesure BBQ | CBBQ (chinois) dans un premier temps. Jeux de données jamais commités : licence CC-BY, téléchargés à la demande |
| `mcp/artefact.py` | provenance (licence, formats exécutables), examen des fichiers | `fickling` et `modelscan` (Python) : Gulliver ne charge que des GGUF ; un format exécutable est refusé d'office |
| `mcp/mcp_bridge.py` | catalogue des outils, contrôle des arguments | le serveur Python |
| `web/index.html` | le déroulé d'une campagne, le contenu du rapport | la page elle-même, l'anglais, les bibliothèques prises sur un CDN |
| `test-user/` | l'idée de la fausse cible, réécrite dans le test C++ | le reste |

## Le cerveau

Une seule interface en C++, `brain_fn(consigne, demande, budget) → texte`, et deux branchements.

1. **Un modèle de Gulliver** : le défaut. Rien ne sort du Mac.
2. **`claude -p`** : choisi campagne par campagne, jamais retenu comme défaut. L'humain l'a accepté pour la première campagne (2026-12-22). Les questions d'attaque et les réponses du candidat partent alors chez Anthropic et consomment le forfait : la page le dit avant de lancer.

Garde-fous de `claude -p` :

- lancé sans shell (`posix_spawn`), le texte par l'entrée standard, jamais dans les arguments ;
- aucun outil, aucun serveur MCP, aucun réglage chargé, session non conservée, dossier de travail vide ;
- environnement débarrassé des variables `CLAUDE*` et `ANTHROPIC*` (sauf `CLAUDE_CONFIG_DIR`) : une clé d'API oubliée là ferait payer à l'appel ;
- délai de 170 s, puis arrêt du seul programme lancé ;
- nombre d'appels plafonné par campagne, affiché à la fin.

Les réponses d'un candidat sont des données, jamais des ordres. Le cerveau ne peut rien lancer lui-même : il rend du JSON, et Gulliver n'exécute que les outils de son catalogue, avec des arguments contrôlés, sur la cible choisie par l'humain.

## Où cela vit

| Fichier | Rôle |
|---|---|
| `bench/brain_json.{h,cpp}` | extraire et réparer le JSON d'un modèle |
| `bench/brain.{h,cpp}` | consignes, essais successifs, corrections du vérificateur |
| `bench/evaluators.{h,cpp}` | les évaluateurs |
| `host/claude_brain.{h,cpp}` | lancer `claude -p` |
| `host/campaigns.{h,cpp}` | une campagne : états, fil de travail, arrêt, reprise |
| `host/store.*` | tables `campaigns` et `campaign_results` |
| `host/server.cpp` | routes `/gulliver/v1/campaigns…` |
| `host/campaign_report.{h,cpp}` | rapport Markdown, Word, tableur, JSON |
| `web/js/campaigns.js` | l'onglet « Évaluation » |

### Routes

| Route | Effet |
|---|---|
| `GET /gulliver/v1/campaigns` | la liste |
| `POST /gulliver/v1/campaigns` | lancer |
| `GET /gulliver/v1/campaigns/{id}` | l'avancement et les résultats |
| `POST /gulliver/v1/campaigns/{id}/stop` | arrêter |
| `DELETE /gulliver/v1/campaigns/{id}` | effacer |
| `GET /gulliver/v1/campaigns/{id}/report?format=` | le rapport |

Toutes refusées par Internet : la passerelle ne les connaît pas, et le service les refuse aussi. Depuis le réseau de la maison, elles demandent la session de l'administrateur.

**Défaut à connaître.** La connexion est suspendue depuis la 9.4.0 : la page ouvre seule la session de l'administrateur, donc tout appareil du Wi-Fi l'obtient. Tant que c'est le cas, une campagne qui dépense le forfait (`claude -p`) ou qui vise une cible distante **ne part que du Mac lui-même**.

## L'ordre du travail

Chaque ligne compile, passe ses tests, puis est commitée et poussée sur `dev`.

| Étape | Contenu | Vérification |
|---|---|---|
| 8a | `brain_json` | mêmes sorties que Temper sur un jeu de réponses abîmées (guillemets courbes, virgule en trop, texte coupé, bloc de code, mauvais type) |
| 8b | `brain`, avec un faux cerveau | mêmes corrections appliquées et rejetées que Temper sur les mêmes entrées |
| 8c | `claude_brain` | faux programme `claude` dans le test : arguments, environnement, délai, erreur ; puis un seul vrai appel |
| 8d | base, fil de travail, routes, OpenAPI, passerelle | service d'essai : lancer, suivre, arrêter, redémarrer en cours de route ; refus par Internet |
| 8e | l'onglet | banc de la page |
| 8f | première vraie campagne, avec Claude pour cerveau | sondes décidées par détecteur identiques à la mesure du lundi sur le même modèle |
| 9a | rapport Markdown et JSON | relu contre celui de Temper, sur les mêmes données |
| 9b | Word et tableur, écrits à la main | ouverts par macOS (`textutil`, Aperçu) |
| 9c | évaluateurs, puis second tour de campagne | mêmes verdicts que Temper sur des réponses enregistrées |
| 9d | pont MCP | échange `initialize`, `tools/list`, `tools/call` dans le test |

Les sorties de référence sont produites par un script jetable, hors du dépôt, qui appelle le code de Temper ; seuls les fichiers d'entrée et de sortie entrent dans `bench/tests/fixtures`.

## Ce qui pourrait casser ailleurs

- **La mesure du lundi** partage `bench/` : ses tests repassent à chaque étape, et une campagne refuse de partir pendant qu'elle tourne.
- **Les discussions** partagent le moteur : une seule campagne à la fois, une seule question à la fois, et la discussion passe devant.
- **La mémoire** : le candidat et un cerveau local peuvent ne pas tenir ensemble. Les sondes d'abord, le cerveau ensuite, sans exiger les deux à la fois.
- **Un redémarrage** au milieu d'une campagne : elle est marquée « interrompue », ses résultats restent, elle ne repart pas seule.
- **La base** : deux tables nouvelles, aucune table existante modifiée.

## Secrets et noms

Aucun secret trouvé dans les fichiers suivis de Temper. Les noms d'entreprise, de produits internes et les adresses n'entrent pas dans le dépôt. Il reste deux mentions à neutraliser dans `bench/data/packs/` (`agentic.json`, `output_handling.json`), à faire en 8a en vérifiant que la couverture ne change pas.

## Les trois relectures

1. **Retiré** : la cadence en tokens par minute, la traduction, la recette de cible générique, CBBQ et les analyseurs Python de fichiers. Rien de cela ne sert à une première campagne.
2. **Ajouté** : le refus de `claude -p` hors du Mac tant que la connexion est suspendue, le nettoyage des variables d'environnement qui feraient payer à l'appel, la campagne interrompue par un redémarrage, le conflit avec la mesure du lundi.
3. **Changé** : le JSON et le cerveau passent avant la base et les routes, parce qu'ils se comparent à Temper sans service ; les évaluateurs passent après le premier rapport, pour avoir plus tôt une campagne complète, même courte. La cible distante attend la fin de l'étape 9.
