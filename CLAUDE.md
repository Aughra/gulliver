# CLAUDE.md — Gulliver

Service de chat local et moteur GGUF pour **Mac Apple Silicon seulement**, avec Pseudalis (anonymisation de documents) à l'intérieur. Issu d'un fork d'Albireo, détaché de l'original.

Ce fichier est l'autorité sur les autres documents du dépôt : contradiction avec l'un d'eux, la signaler puis la résoudre ici. Il porte les règles ; le détail est dans `docs/consignes-detaillees.md` : **chercher la section par son titre (`grep -n '^#'`) et ne lire qu'elle.**

**Au début de chaque session : lire `logs/reprise.md`.**

## Historique : JAMAIS dans ce fichier

- **INTERDIT d'écrire de l'historique dans `CLAUDE.md`** : ni date, ni récit, ni « avant c'était… », ni liste de ce qui a été fait. Il dit seulement les règles et l'état actuel.
- **Une info périmée se remplace, elle ne s'empile pas.** Une règle nouvelle tient en une ou deux lignes ; son détail va dans `docs/consignes-detaillees.md`, qui n'est pas un historique non plus.
- **Ce qui a été fait, et pourquoi** : `logs/journal-modifications.md`.
- **Où on en est, ce qui reste à faire** : `logs/reprise.md`, réécrit au fil du travail.
- **Le détail du code** : git. Ne pas le recopier.

## Langue et réponses

- **Tout en français**, y compris les messages entre deux actions et après une reprise de contexte, même si le résumé est en anglais. Ton doux et concis.
- Expliquer simplement, avec une comparaison de la vie courante pour chaque mot technique. Sections courtes.
- Dire l'intention avant le détail, nommer les fichiers touchés. Options : pour, contre, et laquelle est recommandée. Une seule question si c'est ambigu. Pas de flatterie.
- Commentaires de code, interface, commits et documents en français. En anglais : identifiants, messages de log, consignes internes au modèle.

## Autonomie

- Mener le travail demandé jusqu'au bout sans attendre de validation. Trancher selon l'intérêt du projet, noter le choix et sa raison dans `logs/reprise.md`.
- S'arrêter pour un vrai blocage, un risque de perte de données ou de sécurité, ou un impact financier.

## Décisions à respecter

- **Pur Apple** : NEON, Accelerate, Metal, Swift, C++23. Pas de code Windows, Linux, x86 ni CUDA.
- **Rien de dlib** : il est à l'étiquette `archive/dlib-2026-12-03`, qui se lit et ne se modifie pas.
- **Pas d'Objective-C neuf** (Swift appelé par `@_cdecl`) **ni de Python neuf** (C++). Seuls juges en Python : `tools/justesse_reference.py`, `tests/reference_forward.py`, `tools/perplexity_mlx.py`.
- **Noms** : le service est Gulliver ; « Pseudalis » garde son nom et partage la version de Gulliver ; « Albireo » désigne seulement l'original.
- **Priorité : la vitesse, sans rien perdre en justesse.** Apprendre de MLX en le citant, sans l'embarquer.
- La connexion des comptes est suspendue (`login_suspended`, `host/server.cpp`) : ne la remettre que sur demande.

## Construire et tester

- Construire : `cmake -S . -B build/macos-gulliver -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64`, puis `cmake --build build/macos-gulliver`
- Test complet : `GULLIVER_TEST_PORT=18473 bash tools/test_macos_copie.sh`
- Tout va sous `build/`, jamais commité, comme les `.gguf` et les `.dat`. Compilations longues en arrière-plan.

| Changement | Test |
|---|---|
| Page web | `bash tools/page_test/page_test.sh` |
| Pseudalis seul | `PSEUDALIS_TEST_PORT=18474 bash pseudalis/tools/test_macos.sh` |
| Comptes, mails, routes `profile` | `build/macos-gulliver/tests/test_comptes` |
| Recherche dans les documents | `build/macos-gulliver/bin/test_rag` |
| Bibliothèque externe | `test_external_library` et `test_comptes` |
| Mesure de la semaine | `build/macos-gulliver/tests/test_bench_conseil_cli` |
| Surveillant | `build/macos-gulliver/tests/test_surveillant` |
| Routes, OpenAPI | `build/macos-gulliver/tests/test_openapi .` |
| Discussion en ligne | `node --test cloudflare/test/` |

## Le service en marche

- L'agent launchd `fr.fork.gulliver.service` le lance et le relance. Ne pas l'arrêter sans savoir si l'humain s'en sert. Ne pas installer l'agent pendant que le service tourne.
- Un surveillant arrête les programmes qui chargent trop le Mac pendant 30 min : pas de long calcul de plus de 2 cœurs hors des programmes protégés.
- « sitelog » : vérifier que Gulliver tourne avec son accès réseau, puis donner `http://<adresse du Mac>:8444/carnet/` sans autre question. Adresse : `ipconfig getifaddr $(route -n get default | awk '/interface/{print $2}')`.

## Mesurer la vitesse

- Avant : noter `sysctl -n vm.loadavg` et vérifier que `pmset -g | grep powermode` donne `0` (sur le M2, `lowpowermode`).
- Comparer en alternance A, B, A, B dans la même séance. Garder une optimisation seulement si elle gagne **et** si la perplexité est identique (`tools/justesse_moteurs.sh`) ; si les calculs changent, passer aussi `tools/justesse_reference.py`.
- La justesse du GPU se vérifie avec `perplexity_runtime … metal`, jamais en lecture d'un coup.
- Tout mesurer : `bash tools/bench_macos.sh`. Ne pas mesurer pendant les agents du lundi (1 h et 8 h). Détail et autres bancs : « Construire sur Mac ».

## Méthode

- **Un plan avant tout code, relu trois fois** : fichiers, ordre, vérifications, risques. Chaque passe retire, ajoute, change, et le dit. Le consigner dans `logs/reprise.md`, puis coder sans attendre. Exception, à dire : une correction d'une ligne.
- Fixer un critère vérifiable. Écrire le minimum. Ne rien toucher hors sujet. Signaler toute dépendance.
- « Ça marche » seulement si c'est vérifié sur le Mac ; sinon « compilé, pas testé ». Dire franchement les défauts.

## Sécurité

- Jamais de secret affiché, journalisé ni commité : `~/keys/`, jetons, mots de passe, celui du Bridge compris.
- Mails de la bibliothèque externe : pour l'administrateur principal seulement, jamais par Internet. Ne jamais en afficher, journaliser ni commiter le texte, l'objet ou l'expéditeur.
- Chaque route du service est classée, permise ou refusée, dans `cloudflare/`.
- Ne pas regénérer ni re-signer les clés et les `*.sig` de l'original. Moindre privilège.
- **Dépôt public** : le seul nom de l'humain est « papy cyber », jamais son vrai nom ni son compte macOS. Fichier neuf : `// Copyright (C) 2026  papy cyber`.

## Git

- Travail sur **`dev`**, poussé sur `origin` (`Aughra/gulliver`). Deux branches seulement, `dev` et `main`. État à garder : tag `archive/<sujet>-<date>`.
- **`dev` → `main` seulement à la demande de l'humain**, valable une fois. Jamais de commit ni de push direct sur `main`.
- Commiter et pousser après chaque unité vérifiée, en français, à l'impératif. Jamais de `--force`, ni de PR vers l'original.
- Ne jamais fusionner l'original ni rajouter `upstream` ; reprendre une idée à la main et le dire au journal. Ne rien pousser sur `Aughra/gulliver-ancien`.
- Aucun workflow GitHub Actions sans vrai besoin, jamais à chaque push ou PR, deux fois par jour au plus.

## Documents à tenir, dans la même sous-étape

| Quand | Quoi |
|---|---|
| Chaque sous-étape | `logs/reprise.md`, réécrit, le plus récent en haut |
| Chaque intervention | `logs/journal-modifications.md`, entrée en tête : `## AAAA-MM-JJ — titre`, puis Quoi, Fichiers, Pourquoi, Étapes |
| Commit qui modifie Gulliver | `build/macos-gulliver/tools/bump_version patch\|minor\|major` (pas pour la doc ou le blog) |
| Fonction, bouton, réglage | `docs/manuel-gulliver.md` |
| Route | `web/openapi.json`, écrit à la main |
| Réglage | sa fiche dans l'onglet Service et `validate_settings` : lire « La page des réglages » |
| Recherche, accès, routes, hébergement | `docs/securite-anssi-pa-119.md` |
| Build ou état constaté | `docs/memo-portage-macos-arm64.md` |
| Pseudalis | `docs/pseudalis/guide.md` |
| Écart avec l'original | `docs/differences-mac-windows.md` |
| Erreur de l'original ou gain de vitesse | `docs/notes-pour-l-auteur.md` : lire « Les notes pour l'auteur » |
| Document ajouté | `macos/site-docs/sommaire.json` |
| Grande étape | un épisode de blog et `web/changelog.md`, même commit |

## Blog

Avant d'écrire un épisode, lire « Le blog du portage » dans `docs/consignes-detaillees.md` (titre, repère de vitesse, sections, marmotte, carnet de bord). Toujours vrai :

- `blog/NN-titre-court.md`, ajouté à `blog/README.md`. Un épisode paru ne se réécrit pas, sauf erreur de fait.
- Chiffres et extraits réels ; dire ce qui n'est pas vérifié. Ni e-mail, ni chemin `/Users/`, ni moment de la journée pour situer le travail.
- Formule exacte sur la rédaction, sans variante : « Chaque sujet est proposé par l'humain. Le premier jet vient de l'humain, et relu par l'IA. L'humain répond de ce qui est publié et le corrige. »
- À chaque mise à jour du blog, dire à l'humain quelle page, quoi, et donner le lien.
