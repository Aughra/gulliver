# CLAUDE.md — Gulliver (fork Mac)

## Langue et communication

- **Répondre exclusivement en français, sur un ton doux et concis.**
- **Tout en français, sans exception** (demande de l'humain, 2026-11-14) : les réponses, mais aussi les messages intermédiaires entre deux actions, les comptes rendus d'avancement, les descriptions des commandes et les explications en cours de travail. Ne jamais passer à l'anglais, même au fil d'une longue tâche ; les citations de code, de logs ou de messages d'erreur restent telles quelles.
- **Même après une reprise de contexte** (rappel de l'humain, 2026-11-28, après plusieurs dérives) : quand la conversation est résumée ou reprise, le résumé est souvent écrit en anglais ; ne jamais s'y caler. La première réponse après la reprise, et toutes les suivantes, s'écrivent en français.
- Expliquer simplement : chaque mot technique avec une comparaison de la vie courante, comme pour un ado. Sections courtes, tableaux quand ça aide.
- Expliquer brièvement l'intention d'une modification avant d'en montrer les détails, et nommer les fichiers et sections exacts qu'elle touche.
- Les messages de commit sont en français. Les fichiers propres au fork (ce fichier, `logs/`, le mémo de portage) sont en français ; le blog est en français seulement. **Les commentaires du code de Gulliver (Pseudalis compris) sont en français** (décision de l'humain, 2026-11-11) : tout commentaire nouveau ou modifié s'y écrit en français. Restent en anglais : les consignes internes envoyées au modèle, les identifiants, les messages de log, le code copié de dlib, et les autres documents de l'original. Les README de Gulliver et de Pseudalis sont traduits en français (demande de l'humain, 2026-11-15) : ils s'écrivent en français.
- Si une question est ambiguë, poser **une seule** question de clarification, précise.
- Quand il y a plusieurs options, les présenter avec leurs pour et leurs contre, et dire laquelle est recommandée.
- Pas de flatterie, pas de résumé de la question avant de répondre.

---

## Le projet

Ce dépôt est un **fork** de [`Cydral/Dlib-Transformer-extensions`](https://github.com/Cydral/Dlib-Transformer-extensions) : dlib, des extensions Transformer (modèles de langage, GGUF, LoRA, distillation, vision) et deux applications Windows 11 construites dessus, chez l'original **Albireo** (moteur GGUF et service de chat) et **Pseudalis** (anonymisation de documents). **Le fork a renommé Albireo en « Gulliver »** (2026-11-17) : dans ce dépôt, le service de chat s'appelle **Gulliver** (code à la racine du dépôt depuis le 2026-12-18, routes `/gulliver/v1`, `GULLIVER_HOME`, base `gulliver.db`) ; « Albireo » ne désigne plus que l'original de Cydral et ses versions. **Le module d'anonymisation de documents garde son nom, « Pseudalis »** : il l'avait perdu le 2026-12-03 (Gulliver 8.0.0, renommé « l'anonymisation » de Gulliver), et **l'a repris le 2026-12-08** sur décision de l'humain du 2026-12-06. Ce renommage-là n'avait pas été demandé : sa demande du 2026-12-03 à 5 h 41 était « profite en pour renommer les variable nommes pseudalis, temper, dlib en gulliver » — les **variables**, et **en gulliver** ; le choix du mot « anonymisation », et son extension au dossier, aux routes, à la page, aux sels et au nom affiché, était un choix de l'agent. Depuis le retour : dossier `pseudalis/`, espace de noms `gulliver::pseudalis`, page et interface `/pseudalis/`, en-têtes `X-Pseudalis-*`, données dans `pseudalis/` sous `GULLIVER_HOME` (un dossier `anonymisation/` laissé par les versions 8.0.0 à 8.11.2 est renommé au démarrage, base comprise), une seule version. Pseudalis fait partie de Gulliver : il n'a ni version ni service à lui. Le mot « anonymisation » garde son sens ordinaire, celui de l'action.

**But du fork : faire tourner le projet sur Mac Apple Silicon (arm64), et seulement là.** Machine actuelle (depuis le 2026-11-19) : Mac mini M5 Pro (6 cœurs « Super » et 12 « Performance », 64 Go). Le MacBook Air M2 (8 cœurs, 24 Go) reste joignable par `ssh m2` (dépôt `~/dev/Dlib-Transformer-extensions`) pour les mesures comparées. **Du pur Apple** (décision de l'humain, 2026-11-11) : dans Gulliver (Pseudalis compris), le code propre à Windows, à Linux, aux processeurs x86 (AVX2, VNNI), à CUDA et à OpenVINO est retiré, ainsi que `dist/` (installateurs et flux signés Windows de l'original). **dlib est retiré du dépôt depuis le 2026-12-03** (décision de l'humain), avec les exemples d'entraînement (`examples/`), leurs modèles (`models/`) et `sync_examples.sh` : Gulliver n'en lisait plus rien. Leur dernier état, avec les changements du fork (code de dlib ramené à macOS seul, backend Metal des tenseurs), est à l'étiquette `archive/dlib-2026-12-03` ; on l'en ressort hors du dépôt (`git worktree add ../dlib-archive archive/dlib-2026-12-03`), par exemple pour réentraîner les modèles de Pseudalis, et rien n'y est plus modifié. Le code neuf n'écrit que pour macOS sur Apple Silicon.

**Gulliver devient indépendant de dlib** (décision de l'humain, 2026-11-19) : il en reprend le code petit à petit, un morceau à la fin de chaque chantier, dans l'ordre du fil rouge de [docs/feuille-de-route.md](docs/feuille-de-route.md), pour le faire sien et l'optimiser ; l'atelier d'entraînement se construit dans Gulliver de la même façon. Rien n'est reporté dans dlib : la copie de Gulliver est la seule qui vit. **Depuis Gulliver 6.12.0 (2026-11-20), Gulliver ne lit plus rien de dlib** (lecture des GGUF, tokenizer, ZIP et enveloppe de SQLite repris ; SQLite, zlib, le décodage des images et le TLS sont ceux de macOS : Mbed TLS, libpng et libjpeg retirés en 6.11.0 à 6.14.1 ; PDFium retirée en 7.3.0 au profit de PDFKit et CoreGraphics ; **depuis la 7.3.0, Gulliver n'embarque plus que cpp-httplib** en HTTP, tout le reste est fourni par macOS)  ; reste à construire l'atelier dans Gulliver, à partir du code de dlib gardé à l'étiquette `archive/dlib-2026-12-03`. **Le moteur de Pseudalis ne prend plus rien à dlib depuis Pseudalis 4.0.7** (phase 2 de la fusion, 2026-12-02 : copie de `dlib/privacy` et de ce qu'il emploie dans `engine/`, outils de macOS, marqueur de séquences et transformer calculés par lui, identiques au bit près) ; ses tests de comparaison gardent l'empreinte des résultats de dlib, sans lui (4.0.8) ; **depuis Pseudalis 4.0.9, sa construction ne lit plus rien de dlib** (poids des modèles copiés dans `engine/modeles/`, SQLite de macOS). Depuis Pseudalis 4.0.10 (fusion, phase 3), son code vit dans `pseudalis/` (`pseudalis/` depuis Gulliver 8.0.0) ; depuis Pseudalis 4.0.11, sa construction fait partie de celle de Gulliver (`build/macos-gulliver`).

Les solutions propres au Mac sont la règle (instructions NEON, `__fp16`, Accelerate, Metal, Swift, un standard C++ plus récent).

**Swift à la place de l'Objective-C** (décision de l'humain, 2026-12-01 : « tout objectif c en swift », dlib compris ; fini le 2026-12-01) : chaque fichier `.mm` ou `.m` du dépôt passe en Swift, un à la fois, vérifié avant d'être gardé (mêmes sorties sur les bancs de comparaison ; pour le moteur GPU, mesures alternées sans perte et perplexité identique). Aucun code neuf n'est écrit en Objective-C. Le C++ appelle Swift par des fonctions C (`@_cdecl`, `host/swift_bridge.h`) ; les textes restent des `NSString` de bout en bout (les opérations propres aux `String` de Swift réparent les moitiés d'emoji). Avancement dans `logs/reprise.md`.

**Tout en C++** (décision de l'humain, 2026-11-28) : le Python du dépôt (outils et tests de `tools/`) est remplacé par du C++, un fichier à la fois, chacun vérifié contre la sortie du Python sur des données réelles avant le retrait (travail mené par la session Gulliver seule depuis le 2026-11-28 : demande de l'humain, « je veux pas deux parties » ; ordre dans la feuille de route). Aucun nouvel outil ne s'écrit en Python, par aucune session : le code neuf est en C++ (C++23 depuis Gulliver 7.13.1). Les outils à côté qui servent de juges restent ce qu'ils sont, puisque PyTorch et MLX ne se pilotent qu'en Python : `tools/justesse_reference.py` et `tests/reference_forward.py` (PyTorch), `tools/perplexity_mlx.py` (MLX). Les exemples Python de dlib venus de l'original (`examples/slm_tools/`) sont partis avec dlib le 2026-12-03 (étiquette `archive/dlib-2026-12-03`).

**Priorité : le Gulliver le plus rapide possible sur le Mac mini** (décision de l'humain, 2026-11-21, qui lève l'arrêt des mesures de vitesse du 2026-11-20). Le but est que Gulliver devance llama.cpp et MLX en lecture et en écriture, sur les modèles des tests, **sans rien perdre en justesse**. Méthode : la rubrique « Tests de vitesse » ([docs/mesures/tests-de-vitesse.md](docs/mesures/tests-de-vitesse.md)) donne les écarts et l'ordre des chantiers (chantier « Vitesse » de la feuille de route) ; on **apprend de MLX** (licence MIT : on lit ses noyaux Metal et on reprend ses techniques dans le moteur de Gulliver, en le citant), sans l'embarquer, pour garder Gulliver indépendant. Chaque optimisation est mesurée en alternance contre la version d'avant (règle de mesure ci-dessous) **et** sa perplexité vérifiée identique (`tools/justesse_moteurs.sh`) avant d'être gardée ; pour un changement qui touche aux calculs, le juge de référence (`build/torch-venv/bin/python tools/justesse_reference.py <gguf> build/hf-models/<modèle>`, le modèle d'origine calculé par PyTorch, outil à côté dont Gulliver ne dépend pas) doit garder son accord avec l'origine.

### Un seul dépôt distant

| Nom | Dépôt | Rôle |
|---|---|---|
| `origin` | `Aughra/gulliver` | Le dépôt de Gulliver (public), où l'on pousse. Recréé le 2026-12-18 hors du réseau de forks de GitHub (demande de l'humain) ; l'ancien, resté fork de l'original, est `Aughra/gulliver-ancien`, gardé en secours : ne rien y pousser. Le compte `gh` connecté sur le Mac est `Aughra`. |

### Détaché de l'original (depuis le 2026-11-11)

Décision de l'humain : l'original avance trop vite pour être suivi (16 commits en deux jours), et le moteur Metal demande des changements profonds. **Le fork ne fusionne plus l'original** ; la dernière fusion est `535a6fb` (original à `184ea00`, Albireo 1.0.12). Donc :

- Les fichiers de l'original peuvent être modifiés quand le travail le demande, sans la règle du plus petit changement sous `#ifdef __APPLE__`. Rester propre et lisible : ne pas reformater ni réorganiser sans raison.
- Préférer encore un fichier neuf pour un module nouveau (le moteur Metal, par exemple).
- **Mises à jour de l'original bloquées** (décision de l'humain, 2026-12-18 : « pour ne pas le faire par erreur ») : la liaison `upstream` est retirée et la branche `main` de `origin` refuse les « force push » et la suppression. Ne pas rajouter `upstream`. On peut reprendre une idée ou une correction de l'original **à la main**, en la lisant sur GitHub et en le disant dans le journal.
- **Deux branches seulement** (décision de l'humain, 2026-12-18) : `main`, où l'on travaille, et `dev`, créée comme copie de `main`, en local et sur `origin`. La branche `original` est retirée : les fichiers de l'original se lisent sur GitHub (`Cydral/Dlib-Transformer-extensions`, commit `1ef71913` pour le dernier état copié).
- Gulliver ne garde que macOS (voir « Le projet ») ; ne jamais regénérer ni re-signer les flux ou clés de l'original.

---

## Construire sur Mac

La référence des commandes et des résultats est [docs/memo-portage-macos-arm64.md](docs/memo-portage-macos-arm64.md). En bref :

- **dlib** : retiré du dépôt le 2026-12-03 ; ses commandes de construction (exemples, `dtest`, backend Metal `DLIB_USE_METAL`) restent dans le mémo et l'archive, à l'étiquette `archive/dlib-2026-12-03`.
- **Gulliver** : `cmake -S gulliver -B build/macos-gulliver -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64` : une seule construction, Pseudalis compris (`pseudalis/CMakeLists.txt` en fait partie ; son moteur dans `bin/lib/libgulliver-pseudalis.dylib`, ses tests `tests/test_pseudalis_*`, ses outils `tools/pseudalis_*`).
- **Pseudalis** (fusionné dans Gulliver : [docs/pseudalis/fusion-plan.md](docs/pseudalis/fusion-plan.md)) : Gulliver l'ouvre quand le dossier `pseudalis/` existe sous `GULLIVER_HOME` (sur le Mac : `build/gulliver-home/pseudalis`), et le sert sous `/pseudalis/` (sélecteur « Gulliver | Pseudalis ») ; un verrou (`service.lock`) réserve le dossier à un seul programme ; un service d'essai, qui a son propre dossier de données, ne l'ouvre pas. Un seul code : `gulliver::pseudalis` prend le JSON, le journal, la plate-forme, les erreurs et le chiffrement de Gulliver (ne garde à lui que son journal et son dossier, `pseudalis/common/commun.h`). Son test complet (41 étapes) fait partie de celui de Gulliver ; seul : `PSEUDALIS_TEST_PORT=18474 bash pseudalis/tools/test_macos.sh`. Détails : [docs/pseudalis/guide.md](docs/pseudalis/guide.md).
- **Sonde Metal** (GPU du Mac, hors moteur) : `macos/metal-sonde/`, propre au fork ; commandes dans son README.
- **Banc des modèles en C++** (`bench/`, depuis 7.15.0) : note de cybersécurité des modèles et cœur du conseil de la semaine, qui remplacent peu à peu les outils Python ; tests `build/macos-gulliver/tests/test_bench_*` (dans le test complet). Commencé par la session Temper (7.15.0 à 7.19.0), continué par la session Gulliver seule depuis la 7.20.0.
- **Documents du portage** (lecture sur le Mac, le téléphone ou l'iPad) : servis par Gulliver lui-même, page `/carnet/` (menu ☰, « Documents du portage ») ; leur sommaire est `macos/site-docs/sommaire.json`, à mettre à jour quand un document du fork est ajouté. Détails dans `macos/site-docs/README.md`.
- **Mot-clé « sitelog »** : quand l'humain l'écrit, vérifier qu'Gulliver tourne avec son accès réseau ouvert et lui donner l'adresse du carnet, `http://<adresse du Mac>:8444/carnet/` (adresse lue sur l’interface de la route par défaut : `ipconfig getifaddr $(route -n get default | awk '/interface/{print $2}')` ; ce n’est pas toujours `en0`), sans autre question.
- **Page d'Gulliver** : `bash tools/page_test/page_test.sh` (ESLint et scénarios dans Chrome sans fenêtre, sur un service d'essai isolé) après tout changement de la page ; détails dans son README.
- **Test complet de Gulliver** : `GULLIVER_TEST_PORT=18473 bash tools/test_macos_copie.sh` (sur une copie des programmes : une recompilation pendant le test ne le fausse plus ; la seule commande des tests complets depuis 7.47.0 : elle enchaîne celui de Pseudalis sur la même copie, au port suivant) ; `build/macos-gulliver/tests/test_bench_conseil_cli` (en C++ depuis 7.19.0) après tout changement de la mesure de la semaine ; `build/macos-gulliver/bin/test_rag` (en C++ depuis 7.22.0, service d'essai isolé, quelques minutes) après tout changement de la recherche dans les documents ; depuis la 9.3.0, `--corpus DOSSIER` le mesure sur des documents réels à la place du blog (le corpus de référentiels est dans `~/ressources-tortuetech/referentiels/`, hors du dépôt, avec son `index.json` et ses questions), et `--questions N` ouvre le nombre de questions que `--generate` écrit. La justesse du GPU se vérifie avec `perplexity_runtime … metal` (paquets de 8 tokens, sur le GPU), jamais en lecture d'un coup.
- **Discussion en ligne** (Cloudflare Pages, calcul sur le Mac) : dossier `cloudflare/` ; `node --test cloudflare/test/` après tout changement des routes du service (chaque route doit y être classée, permise ou refusée), `bash cloudflare/build.sh` pour assembler la page, `bash cloudflare/tunnel/install_tunnel.sh` pour le tunnel (jeton dans `~/keys/cloudflare-tunnel-gulliver.token`, jamais affiché) ; mode d'emploi dans `cloudflare/README.md`.
- **Service d'Gulliver** : lancement et réglages dans le mémo ; **un agent launchd le lance et le relance** depuis le 2026-12-10 (`macos/service/install.sh`, `fr.fork.gulliver.service`) : lancé à l'ouverture de session, relancé s'il s'arrête **mal**, un arrêt **voulu** respecté (le service sort avec le code 0 sur `SIGTERM`, et `KeepAlive`/`SuccessfulExit false` laisse cette sortie tranquille) ; pour un arrêt durable, retirer l'agent (`--retirer`), car `RunAtLoad` le relancerait à la prochaine ouverture de session. Avant lui, un arrêt laissait `gulliver.tortuetech.com` répondre 502 jusqu'à un relancement à la main. **Ne pas installer l'agent pendant que le service tourne** (launchd ne reprend pas un processus existant ; le script refuse) ni arrêter le service sans savoir si l'humain s'en sert. les réglages se changent dans l'onglet « Service » de la page, et l'accès depuis le réseau de la maison (http, port 8444) s'y ouvre. **Comptes** (6.31.0) : **connexion suspendue partout depuis la 9.4.0** (demande de l'humain, 2026-12-14 : « enlever : on le remettera plus tard ») : la page ouvre la session de l'administrateur principal sans rien demander (`login_suspended` dans `host/server.cpp`, à repasser à `false` pour la remettre) ; ce qui suit vaut quand elle est remise. Chaque profil a une adresse mail et un mot de passe ; depuis la 7.0.0, on se connecte par l'adresse et le mot de passe, puis par le code à 8 chiffres reçu par mail, et chacun choisit son mot de passe (oublié ou premier) par le lien d'un mail, envoyé par Proton Mail Bridge sur le Mac (rubrique « Mail des comptes » de l'onglet Service ; le mot de passe du Bridge n'est jamais affiché ni commité) ; le premier profil est l'administrateur principal (l'humain), qui gère les autres (nom, adresse, mot de passe) dans l'onglet « Profils » et peut nommer un administrateur de secours (7.7.0), qui ne touche pas à son profil ; chaque profil y choisit ses modèles de discussion (« Mes modèles »), l'embedding restant commun ; et le seul à changer depuis le réseau de la maison les modèles, les réglages et le journal du service (6.33.0 ; libres depuis le Mac lui-même) ; `build/macos-gulliver/tests/test_comptes` (en C++ depuis 7.18.0, 100 contrôles) après tout changement des comptes, des mails ou des routes `/gulliver/v1/profile…` (faux serveur d'envoi intégré au test, jamais le vrai Bridge). Un mot de passe oublié se retrouve seulement par le lien « Mot de passe oublié » reçu par mail (l'outil `tools/mot_de_passe.py` est retiré depuis la 7.4.0, demande de l'humain).

Tous les dossiers de build vont sous `build/`, que `.gitignore` ignore déjà. Un dossier par configuration. Avec Ninja, `-- -k 0` relève toutes les erreurs en un seul passage. Les compilations longues tournent en arrière-plan.

Outils présents sur le Mac : AppleClang (Xcode), CMake et Ninja (Homebrew), `gh`, `gstat` (coreutils).

**Mesurer la vitesse.** Avant toute mesure, noter la charge (`sysctl -n vm.loadavg`). Sur le M2 (sans ventilateur), `pmset -g | grep lowpowermode` doit aussi donner `0` (sinon le demander à l'humain : en mode économie d'énergie, le moteur va environ dix fois moins vite). Le Mac mini a aussi ce mode : `pmset -g | grep powermode` doit donner `0` (`1`, économie d'énergie : vitesses divisées par deux, constaté le 2026-12-26 ; la mesure du lundi attend alors). Pour comparer deux versions, les mesurer en alternance (A, B, A, B) dans la même séance, jamais une version aujourd'hui et l'autre demain. Une optimisation n'est gardée que si elle gagne dans ces conditions. Toutes les mesures du moteur en une commande, en alternance processeur / GPU, avec la machine relevée : `bash tools/bench_macos.sh [essais]` (tableau Markdown dans `build/bench/`) ; à lancer en premier sur une nouvelle machine. Ce qu'un apprenti fait gagner à un grand modèle : `bash tools/mesure_apprenti.sh modele.gguf [apprenti.gguf …]` (40 questions de l'épreuve, réponses gloutonnes, configurations alternées sur plusieurs tours, avec et sans raisonnement ; tableau et charge relevée). Contre les autres moteurs (llama.cpp, MLX), vitesse et justesse, à la main : `tools/bench_moteurs.sh` et `tools/justesse_moteurs.sh` (l'Albireo d'origine n'est plus mesuré, décision de l'humain du 2026-11-22). **Chaque semaine** (décisions de l'humain, 2026-11-22 : « avoir le plus rapide toutes les semaines » ; 2026-11-23 : chaque nouveauté prévenue par mail, l'humain décide de ce qu'on garde ; créneaux hors de ses heures : du lundi au vendredi de 8 h à 20 h l'humain est au travail, le samedi et le dimanche de 10 h à 21 h l'humain essaie Gulliver) : le lundi à 1 h, l'agent `macos/modeles-semaine/` tient les modèles de Gulliver à jour (catalogue, nouvelles versions, nouveaux modèles qui tiennent dans le Mac) et envoie ce qu'il a trouvé par mail à l'administrateur ; le lundi à 8 h, l'agent `macos/bench-hebdo/` mesure Gulliver sur tous ses modèles installés, avec llama.cpp et MLX sur le modèle de référence, comparés au choix de la semaine précédente (`tools/bench_modeles.sh`), fait passer à chaque modèle l'épreuve de 40 questions en français (programme `epreuve`, note sur 100, base du conseil ; rôle « cybersécurité » pour les modèles abliterated), puis les 32 sondes de cybersécurité, une par une depuis la 9.16.1 (note sur 10 rangée dans le conseil, depuis 7.21.0), écrit le conseil que l'onglet Modèles applique d'un clic, retire le dernier du classement (programme `retrait_modeles`, liste `build/bench/hebdo/retires.json` que la veille ne retélécharge pas et que le menu « Modèles retirés » remet d'un clic), met à jour la section de la semaine de `docs/mesures/tests-de-vitesse.md` et envoie le conseil par mail ; aucun des deux n'a d'heure limite (décision de l'humain, 2026-11-24 : « enlève toutes les limites d'heure pour tout »). Ne pas mesurer pendant qu'ils tournent, et lire `build/bench/hebdo/mesures.md` (semaines datées, la plus récente en tête) en reprenant. Les mails partent par le programme `mail_admin` (`build/macos-gulliver/bin/`, Bridge du Mac, réglages « Mail des comptes »). **Surveillant** (demande de l'humain, 2026-11-23) : `macos/surveillance/` fait tourner en continu le programme `build/macos-gulliver/bin/surveillant` (C++ depuis 7.24.0), qui arrête les programmes de l'utilisateur qui gardent le Mac en souci (processeur ≥ 80 % ou puce ≥ 95 °C pendant 30 min) et prévient par mail (`build/macos-gulliver/tests/test_surveillant` après tout changement du surveillant) ; ne jamais lancer de calcul de plus de 2 cœurs pendant 30 min hors de ses protections (programmes de `build/macos-gulliver/bin/`, llama.cpp, MLX, mesure du lundi) sans le savoir : il serait arrêté.

---

## Méthode de travail

- **Au début de chaque session : lire [logs/reprise.md](logs/reprise.md) en premier**.
- **Chantier Gulliver en cours (depuis le 2026-11-17)** : le projet est renommé **Albireo → Gulliver**, avec un stockage par profil côté service puis le RAG en C++. Pour le reprendre ou le continuer, **lire d'abord l'avancement [logs/chantier-gulliver.md](logs/chantier-gulliver.md) (où on en est, quoi ensuite) et le plan [docs/chantier-gulliver-plan.md](docs/chantier-gulliver-plan.md)**. Mettre à jour l'avancement **à la fin de chaque sous-étape**, avant la suivante. Tant que le chantier n'est pas fini, le nom « Albireo » reste présent dans beaucoup de documents (dont ce fichier) : la mise à jour du nom suit les sous-étapes du bloc 0.
- **Mener le chantier Gulliver jusqu'au bout sans s'arrêter** (demande de l'humain, 2026-11-17 : « tu continues tout le projet sans t'arrêter, vraiment tout le projet pas les étapes ») : enchaîner **toutes** les sous-étapes des blocs 0, A et B sans rendre la main entre elles ni attendre de validation. **Trancher soi-même** les choix de conception (y compris ceux qui auraient été des questions) selon ce qui sert le mieux le projet, les noter dans l'avancement avec leur raison, et continuer. Garder les garde-fous : chaque sous-étape compile/teste, est commitée et poussée, l'avancement et la non-régression sont tenus à jour. Ne s'arrêter que pour un vrai blocage technique (ne compile pas, test échoue sans correction évidente) ou un risque de perte de données/sécurité réel — et même alors, tenter d'abord de le résoudre.
- **Un plan de codage avant d'écrire du code, repassé trois fois** (demande de l'humain, 2026-12-06) : ne jamais se mettre à coder directement. D'abord un plan **assez long** : ce que le changement touche fichier par fichier, dans quel ordre, ce qui se vérifie à chaque étape et comment, les critères vérifiables, et ce qui pourrait casser ailleurs. Puis **le relire trois fois** pour l'améliorer, en disant à chaque passe ce qu'elle a changé : **retirer** ce qui ne sert pas, **ajouter** ce qui manque, **changer** ce qui est mal ordonné ou mal posé. Le plan d'une sous-étape de chantier est consigné là où vit son avancement (`logs/reprise.md`, le carnet du jour) ; un plan court pour une correction d'une ligne reste une exception à dire.
- **Le plan n'est pas envoyé en relecture** : on ne s'arrête pas pour le faire valider ni pour attendre une réponse ; on l'écrit, on le reprend trois fois, et on continue, comme le veut « Mener le chantier Gulliver jusqu'au bout sans s'arrêter ». L'humain le lit s'il le veut, dans la réponse ou dans l'avancement.
- Énoncer ses hypothèses et traduire la demande en **critère vérifiable** avant de coder (par exemple « `cmake --build` finit sans erreur et `test_host` affiche *all tests passed* »).
- Écrire le minimum qui résout le problème. Ne pas toucher aux fichiers hors du sujet de la demande.
- Signaler toute dépendance ajoutée, et pourquoi.
- Ne déclarer « ça marche » que ce qui a été vérifié sur le Mac. Ce qui a compilé sans avoir été lancé se dit « compilé, pas testé ».
- Les analyses techniques vont au fond : dire clairement quand une architecture a un défaut.

### Sécurité

- Ne jamais afficher, journaliser ni commiter de secrets : clés (`~/keys/`, clés privées des flux de mises à jour), jetons, mots de passe.
- Ne pas regénérer ni re-signer les fichiers `*.sig` et les clés publiques de l'original.
- Moindre privilège dans toute proposition d'architecture ; signaler tout anti-pattern de sécurité repéré.

---

## Reprise, journal et documentation

### `logs/reprise.md` : l'état vivant du chantier

[logs/reprise.md](logs/reprise.md) dit où en est le chantier : objectif, fait, en cours, à faire, décisions, problèmes ouverts, commandes pour reprendre. Il est **réécrit** en continu, et son but est qu'une coupure (session fermée, contexte perdu, changement de machine) ne fasse jamais perdre plus d'une sous-étape.

- **Le mettre à jour à chaque fin de sous-étape**, avant de passer à la suivante.
- **Le lire en premier** au début de chaque session.
- **Du plus récent au plus ancien** (demande de l'humain, 2026-11-14) : l'état actuel, ce qui est en cours et à faire, puis « Fait » groupé par jour et « Décisions », chacun antéchronologique (l'entrée nouvelle en tête), puis les problèmes ouverts et les commandes. Un « Fait » ne reste pas éparpillé dans une autre section.

### `logs/journal-modifications.md` : l'historique

Un seul fichier, où chaque intervention **ajoute une entrée en tête** (le plus récent en haut), sans réécrire les précédentes :

```markdown
## AAAA-MM-JJ — <titre court à l'impératif>

- **Quoi** : résumé du changement.
- **Fichiers** : chemins touchés.
- **Pourquoi** : intention.
- **Étapes** : actions réalisées (build, tests, commit…).
```

Ce fichier-ci (CLAUDE.md) décrit l'**état actuel** des règles et du projet : quand une section devient fausse, on la réécrit. Les dates et l'historique vont au journal.

### La documentation suit le code

Documents du fork qui doivent toujours rester **vrais** :

- [docs/manuel-gulliver.md](docs/manuel-gulliver.md) : le **manuel d'utilisation** de Gulliver (demande de l'humain, 2026-11-27, comme les autres projets qui en ont un) ; il suit le code : toute fonction, tout bouton, tout réglage ou toute règle d'usage ajouté, changé ou retiré y est réécrit dans le même commit, et sa ligne « Version décrite » suit la version ;
- [docs/securite-anssi-pa-119.md](docs/securite-anssi-pa-119.md) : la conformité au guide RAG de l'ANSSI (demande de l'humain, 2026-11-27) ; tout changement de la recherche dans les documents, de l'ingestion, des accès, des routes ou de l'hébergement y met à jour le statut des recommandations concernées, dans le même commit ;
- [docs/memo-portage-macos-arm64.md](docs/memo-portage-macos-arm64.md) : commandes de build pour Mac et section « État constaté » (ce qui compile, ce qui passe les tests, les problèmes restants) ;
- ce fichier CLAUDE.md ;
- [logs/reprise.md](logs/reprise.md) ;
- [docs/notes-pour-l-auteur.md](docs/notes-pour-l-auteur.md) (voir ci-dessous).
- [docs/differences-mac-windows.md](docs/differences-mac-windows.md) (voir ci-dessous).
- les documents de Pseudalis : [docs/pseudalis/guide.md](docs/pseudalis/guide.md), [docs/pseudalis/notes-pour-l-auteur.md](docs/pseudalis/notes-pour-l-auteur.md), [docs/pseudalis/differences-mac-windows.md](docs/pseudalis/differences-mac-windows.md), ses notes de version (voir « La documentation de Pseudalis »).

**À la fin de chaque sous-étape**, avant de la déclarer terminée : relire ces documents et corriger ce que le changement rend faux ou incomplet. Une doc qui décrit un état dépassé est un défaut, au même titre qu'un test qui ment. Critère vérifiable : aucune commande, option, cible ou résultat cité dans ces documents ne contredit le code ni le dernier build.

Les documents de l'original (les articles de `docs/` en anglais, la documentation d'origine (`docs/albireo-original.md`), le README de Pseudalis ; le `README.md` de la racine présente le fork depuis le retrait de dlib) ne sont modifiés que si un changement du fork les rend faux, et le plus légèrement possible (règle de fusion).

### Les notes pour l'auteur (à transmettre à l'auteur de l'original)

[docs/notes-pour-l-auteur.md](docs/notes-pour-l-auteur.md) recense, en français et **de façon très explicite**, ce que le portage révèle sur le code de l'original. L'humain le transmet à l'auteur : il est écrit pour lui, sans jargon propre au fork, et doit pouvoir se lire seul.

- **Chaque fois qu'on trouve une erreur de l'original**, l'y ajouter dans la même sous-étape. Une erreur, c'est un bug sur toute plateforme, un test fragile, un avertissement du compilateur, un réglage de serveur suspect, ou un code propre à Linux ou à x86 qui casse sur Mac. Ranger l'entrée dans la bonne partie : bugs et tests fragiles, portabilité macOS, ou remarques. Mettre à jour le tableau du résumé.
- **Chaque entrée donne** :
  - l'endroit exact dans l'original (fichier et ligne au commit de référence, indiqué en tête du document) ;
  - ce qui se passe, avec le message d'erreur copié ;
  - comment le reproduire ;
  - la correction du fork, avec son commit, ou une suggestion marquée **non testée** ;
  - ce qui est vérifié et ce qui ne l'est pas ;
  - une ligne **« Mac ou Windows »** : « aussi sous Windows » quand le défaut est dans du code ou un service communs (l'humain en fait alors une PR vers l'original), « propre au Mac » (ou à Linux) quand il tient au système. Faute de machine Windows, dire que c'est déduit du code, non vérifié. Reporter le classement dans la colonne « Mac ou Windows » du résumé.
  - pour une entrée « aussi sous Windows » qui se corrige dans le code : le **nom du fichier**, l'**extrait du code avant** (avec ses numéros de ligne dans l'original, au commit de référence) et le **code après la correction**, **corrigé dans le fork** dans la même sous-étape (le fork est détaché : plus de copie hors du dépôt), avec le commit, et marqué non testé sous Windows.
- **Chaque gain de vitesse** y est consigné dans la partie « Vitesse » : les temps d'avant, le changement (quoi, exactitude, commit) et les temps d'après, en mesures alternées selon la règle de mesure. Mettre aussi à jour le tableau « Bilan ».
- Quand l'original corrige un point après une fusion, le marquer comme corrigé, avec le commit de l'original, plutôt que de l'effacer.
- Ni secret, ni chemin privé (`/Users/...`), ni adresse e-mail.
- **Registre de dlib** (clos le 2026-12-03, dlib retiré du dépôt) : la partie « Ce que le fork change dans dlib » recense chaque changement du fork dans dlib jusqu'à son retrait ; l'état final est à l'étiquette `archive/dlib-2026-12-03`.
- Critère vérifiable : chaque correction du fork qui touche un fichier de l'original, et chaque noyau ou optimisation du fork, a son entrée dans ce document.

### Le tableau des différences avec Windows

[docs/differences-mac-windows.md](docs/differences-mac-windows.md) résume, en tableaux par thème (vitesse du moteur ; modèles ; système et sécurité ; interface), **tout ce que le fork fait autrement que l'original Windows** : ce que fait l'original, ce que fait le fork, pourquoi, le gain mesuré, et où trouver le détail (changement N des notes pour l'auteur, version des notes de version). Demande de l'humain (2026-11-12) : un seul endroit pour voir d'un coup d'œil ce qui a changé et pourquoi.

- **Chaque changement qui distingue le fork de l'original** (gain de vitesse, fonction ajoutée ou retirée, choix de sécurité, portage système) y ajoute ou met à jour sa ligne, dans la même sous-étape que le changement.
- Les gains viennent des mesures alternées (règle de mesure) ; un changement sans mesure le dit (« — »).
- La ligne « Dernière mise à jour » en tête donne la version d'Gulliver.
- Critère vérifiable : chaque « Changement N » de la partie Vitesse des notes pour l'auteur et chaque version des notes de version qui ajoute ou retire une fonction a sa ligne dans le tableau.

### Le blog du portage (un épisode par grande étape, en français)

Le blog raconte le portage **épisode par épisode**, comme un billet de carnet, pour un lecteur curieux qui n'est pas forcément développeur. Il vit dans [blog/](blog/), un dossier propre au fork (aucun conflit avec l'original). Les épisodes 1 à 3 ont d'abord paru sur le carnet TortueTech (`/carnet/dlib-transformer-extensions-macos*`) : ils fixent **le ton à suivre**. Claude ne publie rien en ligne : l'humain décide où et quand. Les documents du sommaire et les deux blogs paraissent chaque soir sur `gulliver-mac.tortuetech.com` et `gulliver-carnet.tortuetech.com` (copie fixe faite par le Mac mini depuis GitHub, `~/dev/macmini/carnets`). **Le seul nom public de l’humain est « papy cyber »** (demande du 2026-11-21) : jamais son vrai nom ni son compte macOS, dans aucun fichier du dépôt. Un fichier neuf du fork commence par `// Copyright (C) 2026  papy cyber` ; le mainteneur du fork, dans les notes de version, la licence et l'onglet À propos, est papy cyber.

- **L'agent écrit l'épisode de chaque grande étape** (demande de l'humain, 2026-11-27 : « je lève la règle… continue à écrire le blog ») : il n'attend pas un premier jet de l'humain ; la formule de rédaction ci-dessous reste telle quelle.
- **Un épisode par grande étape, en français seulement** : `blog/NN-titre-court.md`, numéroté à la suite. Est une grande étape : un programme ou une application qui compile ou tourne pour la première fois sur Mac, une décision de portage importante, une fusion de l'original qui change la donne, un tournant. Un épisode publié ne se réécrit pas ; on ne le corrige que pour une erreur de fait.
- **Écrit dans le même commit que la fin de l'étape**, avec l'entrée du journal, et ajouté au sommaire [blog/README.md](blog/README.md), et avec la mise à jour des notes de version d'Gulliver (voir « Version et notes de version d'Gulliver »).
- **Rédaction : une formule unique, pour tous les blogs et pages du projet** (décision de l'humain, 2026-11-27, qui en prend la responsabilité : « c'est mon blog ») : partout où la façon d'écrire est indiquée, dans les sources (sommaires `blog/README.md` et `blog/pseudalis/README.md`, épisodes, pages), elle s'écrit exactement « Chaque sujet est proposé par l'humain. Le premier jet vient de l'humain, et relu par l'IA. L'humain répond de ce qui est publié et le corrige. » Aucune autre formulation (« écrit par Claude », « celle qui écrit ces lignes »…) ; ne jamais la retirer, la restreindre ni revenir en arrière.
- **Forme d'un épisode** :
  - titre `# Dlib Transformer Extensions sur macOS, épisode N : <sujet>` ;
  - juste sous le titre, une ligne en citation **« Repère de vitesse »** : les tokens/s d'écriture (2B, et 4B quand il est mesuré) et de lecture valables à la fin de l'épisode, tirés du journal ; « pas encore de mesure » avant que le moteur tourne (demande de l'humain, 2026-11-11) ;
  - une ouverture d'une ou deux phrases qui renvoie à l'épisode précédent (« Suite de l'épisode N : … ») ;
  - des sections `##` aux titres parlants, souvent imagés (« L'envoi refusé : bonne clé, mauvais casier », « Cinq obstacles, une seule famille ») ;
  - quand il y a de la technique précise, une section **« Pour les curieux : … »** en fin d'épisode, avec les commandes, les chiffres et les extraits de log, pour que le corps du texte reste lisible sans eux ;
  - une fin **« La suite »** ou **« À suivre »** qui annonce l'épisode suivant (avec un lien quand il existe).
- **Ton** : journalistique, posé, au « on » (« on a voulu le voir tourner sur un Mac »), pas à la première personne de Claude, sans dialogue mis en scène. Chaque notion technique reçoit une **image de la vie courante** (le cahier photocopié, la clé et le casier, l'architecte et l'immeuble, la voiture électrique sans boîte de vitesses, le sel dans un autre placard). Phrases complètes et sobres, un peu d'humour discret, aucune emphase. Pas de moment de la journée pour situer le travail (nuit, jour, soir, matin, sieste, heure) : on parle d'**étapes** (« à cette étape », « l'étape d'avant ») ; les horaires de fonctionnement du système (agent du lundi à 1 h, par exemple) et les durées techniques restent (demande de l'humain, 2026-11-27). Les erreurs commises se disent franchement (« l'erreur est facile à commettre et qu'on l'a commise »), et le mérite est rendu à qui il revient (« le mérite revient à l'amont, pas au portage »).
- **Exactitude** : chaque chiffre vient du journal, des commits ou d'une sortie réelle ; un extrait de code, de log ou de commande est copié, jamais inventé. Distinguer ce qui est vérifié de ce qui ne l'est pas (« compilé, pas encore lancé »).
- **Tableaux** pour comparer (applications, options, relevés de build), listes à puces pour énumérer des causes ou des choix.
- **Aucun secret ni donnée privée** : pas d'adresse e-mail, de chemin privé (`/Users/...`), de clé ni de jeton. Les noms des comptes GitHub du fork peuvent apparaître, comme dans l'épisode 1.
- **Pour les nouveaux épisodes seulement** (demande de l'humain, 2026-12-18 ; les épisodes déjà parus ne se réécrivent pas) : après le corps (« Pour les curieux » et « La suite » compris) viennent, dans cet ordre, la marmotte puis le Carnet de bord.
  - **« Explication de la marmotte »**, une section à la fin du corps. Modèle : <https://tortuetech.com/personnes/marmotte/>. Contrat : **incomplète, jamais fausse** ; on peut omettre, arrondir ou remplacer un mécanisme par une image proche, jamais par une analogie trompeuse. Public : un élève de seconde, ou un adulte qui n'a jamais ouvert un terminal. Aucun sigle sans développement, tout mot technique expliqué à son apparition, images en « imagine que… » abandonnées dès qu'elles deviennent trompeuses, ton d'adulte à adulte (ni émoticône ni félicitation). Ce n'est pas un résumé : c'est une traduction. Trois à quatre courts paragraphes ; sans explication simple et honnête, ne rien inventer.
  - **« Carnet de bord »**, un encadré de fin (en citation) de quatre puces : Résultat, Choix (ce qui a été tranché et pourquoi), Difficulté, Conseil (une leçon réutilisable).
  - **Méfiance de méthode** : douter de ses propres résultats et le dire (deux mesures identiques : soupçonner d'abord le banc). Une hypothèse non vérifiée est écrite comme telle. Un résultat se montre par un chiffre ou un fait, jamais par un adjectif.
  - **Avant chaque commit**, se demander : ce que je viens de faire est-il un jalon ? Une mesure qui confirme ou infirme une hypothèse, ou une erreur de l'IA qui a coûté du travail, mérite aussi un épisode.
  - **À chaque mise à jour du blog, le dire à l'humain** : quelle page, ce qui a changé, et le lien.
- Critère vérifiable : chaque `blog/NN-*.md` figure au sommaire, commence par le titre « Dlib Transformer Extensions sur macOS, épisode N » suivi de sa ligne « Repère de vitesse », et ne contient ni adresse e-mail ni chemin `/Users/`.

### La documentation de Pseudalis

Pseudalis fait partie de Gulliver depuis la 8.0.0 : le journal (`logs/journal-modifications.md`), la reprise, ce fichier, la version et les notes de version sont ceux de Gulliver. Quelques documents restent à elle :

- **Guide** : [docs/pseudalis/guide.md](docs/pseudalis/guide.md) : construire, lancer, utiliser, interface, données, tests, sécurité ; il suit le code.
- **Notes pour l'auteur** : [docs/pseudalis/notes-pour-l-auteur.md](docs/pseudalis/notes-pour-l-auteur.md), entrées numérotées P1, P2…, sur le code de Pseudalis chez l'original (qui garde ce nom), avec les mêmes exigences que les notes générales ; les points communs restent dans les notes générales, avec un renvoi.
- **Différences avec Windows** : [docs/pseudalis/differences-mac-windows.md](docs/pseudalis/differences-mac-windows.md), mêmes règles que le tableau général.
- **Histoire** : les notes de version de Pseudalis ([pseudalis/web/changelog.md](pseudalis/web/changelog.md), de 2.0.0 à 4.1.1) et le blog de Pseudalis ([blog/pseudalis/](blog/pseudalis/README.md), épisodes 1 à 8) sont clos : ils ne se réécrivent pas, sauf erreur de fait. Les changements de Pseudalis vont dans les notes de version et le blog de Gulliver.
- Critère vérifiable : chaque `blog/pseudalis/NN-*.md` est au sommaire et commence par son titre « Pseudalis sur macOS, épisode N » et sa ligne « Repère de débit » ; le sommaire du carnet (`macos/site-docs/sommaire.json`) liste les documents de Pseudalis.

### Version et notes de version d'Gulliver

Le fork numérote Gulliver à part de l'original, à partir de **2.0.0** (2026-11-11), en gestion sémantique des versions.

- **Format toujours `x.y.z`** (trois nombres, sans suffixe). Le choix de l'incrément revient à Claude, selon la règle ci-dessous (accord de l'humain, 2026-11-11).
- **Un incrément à chaque modification d'Gulliver** (code, page, service, moteur) livrée par un commit : `build/macos-gulliver/tools/bump_version patch|minor|major` (en C++ depuis 7.16.0) met à jour `common/version.h`, `project()` du `CMakeLists.txt` et la version de `web/openapi.json`, que le build compare, et celle de `pseudalis/web/openapi.json` (Pseudalis porte la version de Gulliver depuis la 8.0.0). `web/openapi.json` s'écrit à la main : toute route ajoutée, changée ou retirée y est décrite dans le même commit, et `build/macos-gulliver/tests/test_openapi .` (dans le test complet) vérifie que routes et description se répondent. Correctif (`patch`) pour une correction ou un texte, mineur (`minor`) pour une fonction ou un réglage nouveau, majeur (`major`) pour une rupture. Les commits qui ne touchent que la doc du fork, le journal ou le blog ne changent pas la version.
- **Les notes de version** ([web/changelog.md](web/changelog.md), en français, affichées par le lien « Notes de version » de l'onglet « À propos ») ont une section par version, **de la plus récente à la plus ancienne**, séparées par un grand trait (`---`). Elles remontent jusqu'au premier commit du fork (2026-11-04) : avant 2.0.0, les sections portent le numéro de la version de l'original sur laquelle reposait le fork (1.0.8, 1.0.11, 1.0.12). Elles sont **mises à jour à chaque fois que le blog l'est**, dans le même commit, et la version du fork y est alors arrêtée. Leur ton est **professionnel** : phrases neutres et factuelles, sans image ni humour, rubriques « Plateforme », « Performances », « Réglages », « Accès et documents », « Sécurité », « Corrections » selon le cas, chiffres tirés du journal.
- Critère vérifiable : le numéro de `common/version.h` a sa section dans `web/changelog.md` dès qu'un épisode du blog le mentionne ou le suit.

### Français seulement

Le fork ne fait que du français (décision de l'humain, 2026-11-11) : l'interface d'Gulliver est en français seulement, sans choix de langue (la lecture à voix haute a été retirée en 3.0.0). Tout nouveau texte visible par l'utilisateur s'écrit en français, sans traduction. Pseudalis est en français seulement, comme le reste de Gulliver (demande de l'humain, 2026-11-15 : « ne fais pas d'anglais, tout en français »), pages de l'interface (API) comprises ; ses détecteurs de données personnelles, venus de dlib (copiés dans son moteur), reconnaissent toujours les autres langues. Les commentaires du code sont en français (voir « Langue et communication ») ; les consignes internes envoyées au modèle restent en anglais.

### La page des réglages d'Gulliver

L'onglet « Service » des paramètres d'Gulliver ([web/js/service.js](web/js/service.js), qui assemble les fiches des modules `web/js/service_<groupe>.js` : moteur, documents, modeles, reseau, internet, mail, externe, et `service_commun.js` ; fichiers du fork, en français) expose les réglages du service à l'humain, qui s'en sert depuis le Mac ou depuis son téléphone.

- **Tout réglage qui peut s'exposer y est** : quand le programme gagne ou change un réglage (service, moteur, GPU, réseau), l'ajouter à l'onglet dans la même sous-étape, s'il peut se changer depuis la page (en direct, ou par « Appliquer et redémarrer »), avec sa validation côté service (`validate_settings` dans `host/server.cpp`) et sa description dans `web/openapi.json`.
- **Chaque réglage a sa fiche** : effet en une ligne, principe, avantages, inconvénients, au moins un schéma, puis l'explication normale, celle du hibou 🦉 (très technique), de la marmotte 🦫 (pour un ado) et de l'abeille 🐝 (ce qui arrive si on pousse trop ou qu'on s'en passe). Chaque fait d'une fiche est vérifié dans le code, le journal du service ou une mesure, comme pour le blog.
- **Les réglages conseillés suivent les mesures** : l'objet `recommended` de `service.js` donne les valeurs que le bouton « Revenir aux réglages conseillés » remet. À chaque mesure qui change le meilleur choix, le mettre à jour, avec sa source en commentaire et dans le journal.
- Critère vérifiable : chaque clé acceptée par `validate_settings` (sauf celles d'un autre usage : `engine`, `device_mb`, et `language`, que le français seul rend sans objet) a sa carte dans l'onglet.

### Autorité

CLAUDE.md est le document d'autorité du fork. En cas de contradiction avec un autre document, la signaler puis la résoudre ici.

---

## Git

- **On travaille sur `dev`** (décision de l'humain, 2026-12-18). Pour garder un état, poser un tag (`archive/<sujet>-<date>`).
- **La promotion `dev` → `main` se fait seulement quand l'humain la demande** : ne jamais la décider seul, même en autonomie, ni pousser ou commiter directement sur `main`. Une demande de promotion vaut pour cette fois seulement.
- **Commit de soi-même** après chaque unité de travail cohérente et **vérifiée** (build ou test réussi), avec son entrée dans le journal. Messages en français, concis, à l'impératif : le *quoi* et le *pourquoi*.
- **Push vers `origin` seulement**, branche `dev`, après chaque commit. Jamais de `--force`, jamais de PR vers l'original sans demande explicite.
- **Ne jamais fusionner l'original** (voir « Détaché de l'original »).
- Ne jamais commiter `build/`, les modèles `.gguf` ni les `.dat` (déjà ignorés).
- **GitHub Actions au minimum** (demande de l'humain, 2026-11-27, répétée : « surtout » ; forfait épuisé) : ce dépôt n'a aucun workflow, et n'en prend un que s'il sert vraiment ; jamais de déclenchement à chaque push ni à chaque PR, mais un lancement à la main ou planifié, **deux fois par jour au plus**. Un workflow superflu se remplace par un simple commit et push. La même règle vaut pour tous ses projets (`~/.claude/CLAUDE.md`).
