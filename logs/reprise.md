# Reprise — portage Mac de Dlib-Transformer-extensions

> À lire en premier à chaque session (règle de CLAUDE.md). Dernière mise à jour : 2026-12-31, sur le **Mac mini M5 Pro** (machine actuelle ; le M2 reste joignable par `ssh m2`). Ce fichier va **du plus récent au plus ancien** : l'état actuel, ce qui est en cours et à faire, puis ce qui est fait et les décisions (antéchronologiques), les problèmes ouverts et les commandes. Le détail de chaque étape est dans `logs/journal-modifications.md`.

## État actuel

- **2026-12-31 : 9.41.0, tableau complet d'après Basalt**, étapes 1 à 4 de `docs/plan-monitoring.md`. En service, vérifié par une vraie question.
  Test complet sans échec, épisode 104 écrit.
  **Vitesse mesurée au calme** : tableau fermé 63,16 jetons/s, ouvert 63,04 (médianes, Realtime1), soit 0,2 % de perte ; critère tenu.
  **Reste l'étape 5, la carte des experts** : codée et juste, à l'étiquette `archive/carte-experts-2026-12-31`, test compris. À faire
  après la mesure du lundi 4 janvier : l'appliquer, mesurer tableau fermé puis ouvert dans le service (perte permise 1 %), passer
  `tools/justesse_moteurs.sh`, puis garder ou retirer. Déjà mesuré hors du service : de -0,04 à +0,21 % par étape sur quatre modèles.
- **2026-12-31 : 9.40.0, écran « Demandes »** (`/tableau/demandes.html`) : textes des cent dernières demandes, discussions privées comprises,
  choix de l'humain. Tests sans échec. Mise en service avec la 9.41.0.
- **2026-12-31 : 9.39.1, tableau de bord du moteur** (`/tableau/`, bouton « Tableau » en haut de la page, plan : `docs/plan-tableau-de-bord.md`). Test complet et page sans échec,
  épisode 103 écrit. Décidé seul : les recherches dans les documents ne sont pas dans la liste des réponses. En service, vérifié par une
  vraie question. Le service relancé en 9.39.1 sert déjà la page de la 9.39.2 (texte élargi).
- **2026-12-31 : 9.38.3, la mesure du lundi interroge le service en marche** au lieu d'ouvrir une seconde copie de 20 Go. Essayée en
  entier, prête pour le 4 janvier. Le service tourne encore en 9.38.2 : seul le banc a changé, pas de relance.
  Conseil donné à l'humain : Realtime1 pour tout faire, Gemma 4 26B pour les documents, LFM2.5 24B pour aller vite (le conseil
  automatique dit Olala, 82 sur 100).
- **2026-12-31 : 9.38.2, Qwen4 du catalogue ouvert, Realtime1 écrit à 51,5 jetons/s après 32 768 jetons (28,0 avant)**. Détail au journal,
  chiffres au changement 96 des notes pour l'auteur. Pistes, à décider par l'humain : la lecture de Realtime1 (1,7 fois plus lente que
  llama.cpp dès 512 jetons) ; le GPU limité au premier tome d'un modèle en plusieurs fichiers.
- **2026-12-31 : 9.38.1, réponses interrompues reposées, 40 questions sur documents**. En service, test complet vert, épisode 102 écrit.
  Notes rangées pour le lundi 4 janvier (51, et 11 sur documents) : ne plus toucher aux fichiers de `GRADING`
  (`tools/bench_modeles.sh`), sinon tout repasse. Conseil : Realtime1 pour tout faire, Gemma 4 26B pour les documents.
  Décidé seul, à relire par l'humain : pas de note s'il reste une réponse interrompue ; aucun retrait groupé si plus de 5 modèles
  tombent sous 50 ; dix questions plus dures ; épreuve repassée à 47 modèles (2 notes changées).
  À faire : Time Machine à remettre par l'humain. Ensuite : leçons du maître (380 restantes).
- **2026-12-30 : 9.38.0, mesure du lundi allégée**. Mesure de la semaine faite ce jour (`build/bench/hebdo/mesures.md`). Plan et décisions :
  `logs/plan-epreuve-documents.md`.
- **2026-12-28 : 9.37.1, seuils de la bibliothèque reliée relevés** (0,55 ; mails 0,60). Copie complète (142 591 passages), seuils
  confirmés, test complet vert, service relancé en 9.37.1 à 21 h 39, épisode 101 écrit. Limite connue : NIS 1 passe devant NIS 2
  (`logs/plan-bibliotheque-externe.md`). Ensuite : leçons du maître (380 restantes, après 20 min de calme).
- **2026-12-28 : 9.37.0, bibliothèque reliée à Tortue Tech et à Robby (mails compris)**. Plan et décisions :
  `logs/plan-bibliotheque-externe.md`. Agent `fr.fork.gulliver.bibliotheque` (toutes les heures), journal
  `build/gulliver-home/externe/journal.log`, état : `build/macos-gulliver/bin/bibliotheque_externe etat build/gulliver-home`. Première copie
  lancée à 19 h 10. Reste : relancer le service en 9.37.0, essayer de vraies questions, test complet, épisode de blog.
- **2026-12-28 : pas de mesure du lundi cette semaine** (décision de l'humain : « c'est eux le prioritaire »). Ne pas la lancer à la
  main avant qu'il le redemande. L'agent est déchargé à 8 h ce jour, puis rechargé pour les lundis suivants
  (`launchctl bootstrap gui/$(id -u) ~/Library/LaunchAgents/fr.fork.gulliver.bench-hebdo.plist`). La veille des modèles de 1 h
  n'a pas eu lieu (Mac éteint). Leçons : 380 réponses restantes, reprises après 20 min de calme.
- **2026-12-26 : 9.36.2, limites du maire** dans ses 200 demandes, comme le jeu 0.68.1 ; elles s'écrivent après les réponses
  tirées de documents : `bash build/themes/outils/lecons.sh build/themes/eux/maire.jsonl build/themes/eux/maire-rep.bin 700`.
- **2026-12-26 : 9.36.1, tri plus sévère des réponses tirées de documents** (terme de la question absent des extraits : écartée).
  536 réponses écrites sur 916, 385 gardées ; la boucle du maître reprend seule après 20 min de calme. **Realtime1 reste le
  modèle du service** (décision de l'humain). Ensuite : les 200 décisions du maire, puis le fine-tuning du 4B.
- **2026-12-26 : 9.36.0, notation des sondes corrigée, épreuve difficile écrite.** Mistral 5 et Huihui 35B mesurés ce jour, avec
  l'accord donné pour le lundi 28, qui a donc servi : lundi, les modèles trop gros seront passés sans nouvel accord. Chiffres dans
  le journal. Épreuve difficile passée, service arrêté avec accord : Realtime1 40 sur 40, Mistral 5 39 sur 40 ; elle ne les départage pas
  (`epreuve MODELE --questions tools/epreuve_difficile.json --budget 2048 --timeout 2400`). Le service, relancé, sert la 9.36.0.
  24 modèles retirés ; ne toucher ni à la réserve ni aux doublons de `build/models` (humain). Maître : 469 réponses sur 916,
  boucle `lecons.sh` jusqu'au dimanche 27 à 23 h, pour laisser la place aux agents du lundi.
- **2026-12-23 : travail en autonomie jusqu'à la mesure du lundi 28** (demande de l'humain). Livrés : 9.25.1 (DOMPurify),
  9.26.0 (m8 : Mistral 5 sur le GPU au-delà de 2 048 positions, 370 tokens/s en lecture et 33 en écriture à 4 096).
  La mesure du lundi construit l'arbre tel quel : ne pas laisser le moteur à moitié changé. Suite : Qwen4 (reste g5).
  9.27.0 : modèles en plusieurs fichiers dans le service, Qwen 4 y répond (10h).
  9.28.0 : Olala 1.0 mini calculé sur le processeur et servi (`logs/plan-olala.md`, 11a à 11e).
  9.29.0 : Olala calculé sur le GPU (11f).
  9.30.0 : l'atelier garde le meilleur élève ; moyennes des poids en réglage éteint (`logs/plan-atelier.md`). Entraînement
  entier fini (élève 9) : les moyennes gagnent 0,001 de perte, dans le bruit ; elles restent éteintes.
  9.31.0 : LoRA, base compressée dépliée couche par couche, Qwen3 dense, écriture en Q8_0 (`logs/plan-lora.md`). **Reste** : un
  entraînement LoRA entier ; R7 (adaptateur dans le moteur) seulement après la mesure du lundi. Puis étape 13, amincissement.
  9.32.0 : outils de l'agent au service (morceau 14, `logs/plan-outils-service.md`).
  9.33.0 : message système et mesure du contexte au service (morceau 15, `logs/plan-arriere-plan-service.md`). Suite :
  morceau 16, la boucle de l'agent : 16a faite (`host/agent_loop`, rien de branché) ; 16b et 16c après le lundi 28.
  9.33.1 : sans modèle de recherche, les documents se cherchent par les mots ; `test_comptes` est dans le test complet.
  9.34.0 : leçons à thèmes (`atelier_eux`, `atelier_sources`), retrait de blocs (`atelier_eleve blocs`), deux défauts du
  surveillant corrigés. LoRA mesuré sur le 350M : apprend presque autant que le fine-tuning complet, oublie bien moins
  (tableau dans `logs/plan-lora.md`).
  9.34.2 : la consigne du maire suit le jeu ; 546 avis gardés sur 600, 200 demandes au maire prêtes.
  Décisions de la nuit du 23 au 24 : `logs/nuit-2026-12-23.md`.
  9.34.3 : le maître ne dit plus que la réponse manque avant de la donner ; réponses tirées des sources recommencées.
  9.34.4 : le tri retire la phrase finale « Il manque… » (`atelier_sources trier lecons.bin reponses.jsonl gardees.bin maitre.gguf`).
  Le Mac a redémarré le 2026-12-24 à 8 h 54 et 15 h 29 : maître coupé à 414 réponses sur 916, relancé à 18 h 25 ; après une
  coupure : `bash build/themes/outils/lecons.sh build/themes/sourcees.jsonl build/themes/sourcees-rep.bin 400`. Le service
  est en 9.34.4 depuis ce redémarrage.
  9.35.0 : données binaires refusées (`binary_content`), un message du journal par ligne (`logs/plan-binaire-journal.md`),
  idées de l'original 1.1.9 ; son atelier et sa note d'un texte (1.1.8) ne sont pas repris. Le service tourne en 9.34.4.
  La mesure du lundi n'arrête plus le service sans accord : les modèles trop gros sont passés, sauf accord
  (`touch build/bench/hebdo/arret-accepte`, valable une fois). **Accord donné par l'humain le 2026-12-24 pour le lundi 28** :
  utilisé le samedi 26, à la demande de l'humain.
  **Eux est prioritaire** (humain, 2026-12-24) : rien de lourd pendant qu'il joue, ni maître, ni test complet, ni mesure.
  `build/themes/outils/garde.sh` n'écrit de leçons qu'après 20 min sans requête ni jeu ouvert, et s'arrête à la première.
  **Ne jamais arrêter le service** (humain, 2026-12-23) : Eux et Kate en dépendent. Si la mémoire manque, arrêter les essais.
  Étape 13 (`logs/plan-allegement.md`) : 350M à 24 blocs écrit et mesuré (9.34.1) ; reste
  13c, le réparer par un fine-tuning, une fois les leçons à thèmes écrites (un seul travail lourd à la fois).
  **Fine-tuning sur les thèmes de l'humain** (cyber, IA, ville d'Eux), sa priorité pour LoRA : `logs/plan-themes.md`.
  Prévu : un épisode de blog après le résultat du lundi, avec les chiffres de m8.
- **2026-12-23 : pause levée par l'humain, service relancé.** Partie C, étape 10, Qwen4 35B A3B, en cours. Faites :
  10a, 10b (9.17.0), 10c, 10d (9.18.0), 10f (9.18.1), g1 du GPU (9.19.0 : IQ4_XS), g2 et g3 (9.19.1 : noyaux), g4 (9.20.0 : branchement). Mistral 5 : m1 et m2 faits (9.21.0), m3 fait (9.22.0 : calcul sur le processeur, jugé sur un petit modèle), m4 fait (vrai fichier, dans `build/essais-mistral5/` : perplexité 10,03 contre 10,06 pour llama.cpp), m5 fait (9.23.0 : formats des experts sur le GPU), m6 fait (9.24.0 : calcul sur le GPU, perplexité 10,06, écriture 35 à 36 tokens/s), m7 fait (9.25.0 : place en mémoire, page, mesure du lundi, épisode 95) (`logs/plan-mistral5.md`). **Ne jamais charger Mistral 5 à côté du gros modèle du service** : le Mac déborde sur le disque. Qwen4 (`logs/plan-qwen4.md`). Le modèle tourne sur le GPU, avec la même justesse que
  llama.cpp ; pas d’images. Reste : la réponse gloutonne face à llama.cpp, la mesure alternée
  sur un Mac au calme (g5), (10h est faite, 9.27.0). Détail : `logs/plan-qwen4.md`.
  **Mistral 5 Nano est prêt pour la mesure du lundi 28 décembre 2026** (demande de l'humain, 2026-12-23) ; lire son
  résultat dans `build/bench/hebdo/mesures.md`. Elle ne part que si la charge du Mac descend sous 3.
  Mémoire : ne jamais charger Qwen4 dans deux moteurs à la fois, ni à côté du gros modèle du service sans regarder
  `sysctl vm.swapusage` (le 23 décembre, le Mac a débordé de 34 Go sur le SSD).
  Ensuite : fin de Qwen4, Olala ; 11, l'atelier (garder le meilleur élève) ; 12, LoRA puis QLoRA ; 13, amincissement ;
  partie D, morceaux 14 à 16 du JavaScript.
- **2026-12-22 : partie B, Temper, commencée.** Étape 7 faite : `docs/temper/plan.md` (tri fichier par fichier,
  ordre 8a à 9d, garde-fous). Cerveau de la première campagne : `claude -p`, « pour cette fois » (humain) ; le
  défaut reste un modèle de Gulliver. Décidé seul : `claude -p` et les cibles distantes ne partent que du Mac
  lui-même tant que la connexion est suspendue. Service relancé en 9.9.0 à la demande de l'humain.
  8a faite (9.9.1) : `bench/brain_json`, 1 764 comparaisons identiques à Temper.
  8b fait (9.9.2) : `bench/brain`, 907 contrôles contre l’outil d’origine.
  8c fait (9.9.3) : `host/claude_brain`, 60 contrôles et un vrai appel réussi. 
  8d fait (9.10.0) : `host/campaigns`, les campagnes sur le service (base, fil de travail, 5 routes). Essai réel
  sur un service isolé : coupure nette, reprise en « interrompue », campagne entière avec Claude. Le service
  de l'humain est encore en 9.9.0.
  8e fait (9.11.0) : l'onglet « Évaluation » (`web/js/campaigns.js`, `web/js/probes.js`), le manuel, un scénario
  du banc.
  9a fait (9.12.0) : le rapport d'un modèle en Markdown et en JSON (`host/campaign_report`), par la route et par
  deux boutons.
  9b fait (9.13.0) : le même rapport en Word et en classeur (`host/office_file`).
  9c1 fait (9.14.0) : `bench/evaluators` (neuf outils), les deux tours d'essais d'une évaluation, la page, le
  rapport.
  9c2 fait (9.15.0) : `host/model_check` (empreinte du fichier avant les sondes), `host/benchmarks` et l'outil
  `bias.benchmark` (questionnaire public BBQ).
  9d fait (9.16.0) : `bin/gulliver_mcp` (pont MCP), un outil d'évaluation à la fois pour un assistant du Mac.
  8f fait (9.16.1) : première vraie campagne (trois modèles, Claude pour cerveau, 36 min), bilan dans
  `docs/temper/plan.md`. À la demande de l'humain, la mesure du lundi pose les 32 sondes une par une ; l'épreuve
  de 40 questions reste groupée (décidé seul). À regarder lundi 28 : durée (environ 5 h de plus, estimation).
  **Partie B finie. Prochain : partie C, étape 10 (Qwen4 35B A3B, Mistral 5 Nano, puis Olala).** Reste à éprouver : le
  téléchargement de BBQ par le service. Le service de l'humain est encore en 9.9.0.
- **2026-12-22 : partie A du plan « finir et protéger », en autonomie** (demande de l'humain : « lance comme
  ça et en autonomie »). Six étapes, chacune commitée et poussée sur `dev` : (1) Realtime1 se charge (9.5.3) ;
  (2) Pseudalis cache les mots de passe, clés et jetons ; (3) tableaux ; (4) champs Word et curseur de
  sensibilité ; (5) relais : blocs typés de Mistral, question vide ; (6) lecture des pages web par le service
  (morceau 13). Plans et relectures : `logs/plan-partie-a.md`. Ordre complet : `docs/feuille-de-route.md`.
  **Fait : 1, 2 (9.6.0), 3 (9.7.0), 4 (9.8.0), 5 (9.8.1), 6 (9.9.0). Bilan rendu.**
- **2026-12-15 : Gemma 4 26B-A4B se charge (9.5.1).** Son projecteur standardise sa sortie (`v.std_bias`,
  `v.std_scale`) ; le moteur l'applique désormais (`project_gemma` de `engine/vision_encoder.cpp`) au lieu
  de refuser tout le modèle. Demande relayée par la session TortueTech, pour la fonction general (conseil
  du 2026-12-14) et `/v1/chat/completions`.
- **2026-12-14 : morceau 12 en partie (9.5.0) : l'avis sur les modèles calculé par le service**
  (`host/model_assess.cpp`, `assessment` de `/gulliver/v1/models`, identique à la page sur 40 824 cas).
  Morceau 12 fini (les capacités restent dans la page : rien à calculer). Morceaux 10 et 11 marqués « à
  revoir » (raisons dans `logs/nuit-2026-12-14.md`). Morceau 13 : la règle des adresses est faite en 9.9.0
  (`logs/plan-partie-a.md`, étape 6) ; l'analyse du HTML reste dans la page.
  Service réel en 9.5.0 depuis le 14 décembre à 21 h 41 (agent launchd réenregistré).
- **2026-12-14 : connexion suspendue partout (9.4.0, TEMPORAIRE).** Demande de l'humain (« enlever : on le
  remettera plus tard », choix « la connexion, partout »). Interrupteur `login_suspended` dans
  `host/server.cpp` ; la page ouvre la session de l'administrateur principal par `/login` `{open: true}`.
  **Pour la remettre : `login_suspended = false`**, une version, et le service redémarré. Par Internet,
  seul Cloudflare Access protège l'entrée ; l'administration reste refusée par la passerelle.
- **2026-12-14 au soir : nuit autonome** (« tu es le chef… tu enchaînes ») : morceaux 10 à 16 ajoutés à
  `docs/inventaire-javascript.md` (ordre : 10 recherche des discussions, 11 images, 12 choix du modèle,
  13 web avec l'anti-exfiltration, 14 outils, 15 arrière-plan et message système, 16 boucle de l'agent).
  Décisions dans `logs/nuit-2026-12-14.md`. Le morceau en cours y est noté.
- **2026-12-14 : l'ajustement du prompt est branché (9.3.2).** Route `POST /gulliver/v1/profile/prompt`
  (décrite dans OpenAPI, classée par le test de la passerelle) ; `fitContext` de la page l'appelle : un
  sondage (`probe`), puis l'ajustement complet ; la compression, le déplacement du début et la
  réindexation restent dans la page (chemin A). `shortenOldest` est parti de la page. **Vérifié** :
  `test_prompt`, `test_openapi`, test complet (0 échec), banc de la page (69 scénarios, vrai modèle, dont un
  qui appelle la route sur une liste qui tient et sur des listes trop grandes). **Non vérifié** : une vraie
  discussion qui déclenche la compression par `next_start` ; le coût du transport de la discussion entière à
  chaque étape (si trop lourd, prendre la discussion par son id) ; `test_comptes` à la main garde six
  échecs de recherche de documents, à comparer à l'état d'avant. **Le service réel tourne encore l'ancienne
  version** : redémarrage à demander à l'humain. Suite : relever le compte de tokens d'une longue discussion
  avant/après (mesure en service réel du plan).
- **2026-12-10 : la recherche dans les documents cherche désormais par le sens, avec le tri fin (9.3.0).**
  Travail en cours. **Qui a demandé quoi** : les quatre points (charger un corpus réel, activer
  `rag_rerank`, un cross-encoder, Qwen3-Embedding-4B) sont **un conseil de l'agent**, réponse à sa
  question « avec la puissance du mac, tu me conseillerais quoi comme embeding ? » ; l'humain l'a recollé
  en écrivant « donc fait tout ca », donc il l'a approuvé. De lui seul : cette approbation, et l'endroit
  du corpus (« la bib des docs sera dans `~/ressources-tortuetech/referentiels/<fichier>` »). **Ne pas
  écrire que le tri fin ou le reste est « sa demande »** : il l'a demandé le 2026-12-10 (« je t'ai fait
  activer tri fin ? »), et la confusion avait été faite trois fois. Plan et ses relectures :
  `logs/plan-recherche-documents.md`.
  **Fait** : (1) `rag_rerank` activé sur son service ; (2) le corpus réel téléchargé — douze documents,
  10,9 Mo, dans `~/ressources-tortuetech/referentiels/` avec son `index.json` (titre, URL, licence,
  langue, taille, SHA-256) ; (3) le banc `test_rag` étendu (`--corpus`, `--questions`, `--embedder`), car
  **il existait déjà** et il ne lui manquait que le corpus ; (4) les deux corpus mesurés, et les réglages
  par défaut changés en conséquence : `rag_engine` de `hybrid` à `dense`, `rag_rerank` de `false` à
  `true`, dans `settings.h`, dans les réglages conseillés de la page, et appliqués à son service (sans
  redémarrage).
  **Les chiffres qui tranchent** (référentiels, 120 questions en français) : `dense` + tri fin donne 0,76
  de rappel à 6 extraits et 0,60 de rang réciproque, contre 0,55 et 0,26 pour l'ancien défaut. Le tri fin
  vaut à lui seul +0,24 à +0,32 de rang réciproque, sur les deux corpus : c'était le plus gros gain de la
  recherche, et il était éteint. `lexical` tombe à 0,37 sur ce corpus, parce qu'une question en français
  ne partage presque aucun mot avec un document en anglais : c'est sa part dans la fusion qui tirait
  `hybrid` vers le bas.
  **Qwen3-Embedding-4B : mesuré, puis écarté** (six passes, deux tours identiques au millième). Dans la
  configuration de la 9.3.0, il gagne quatre questions sur 120 au corpus des référentiels (0,79 contre
  0,76 de rappel@6) et en perd deux sur 40 au blog (0,85 contre 0,90), pour 6,7 fois la taille et 4,5 fois
  le temps d'indexation (311 s contre 70 s). Rien n'établit un gain, le coût est certain. Le fichier a été
  retiré de `build/` ; pour le reprendre : révision `f4602530db1d980e16da9d7d3a70294cf5c190be` du dépôt
  `Qwen/Qwen3-Embedding-4B-GGUF`, sha256
  `b60ae5ce2dd6a0b77f82cadf21def1f310a3e10cde380ad0081b07a9d416949d`, 2 560 dimensions.
  **Et la leçon qui vaut plus** : avec le 4B sur le blog, `hybrid` seul devance `dense` + tri fin, et
  `hybrid` + tri fin s'effondre — l'inverse du même corpus avec le 0.6B. **Le corpus du blog, à
  40 questions, ne départage pas** des écarts de cet ordre ; c'est le corpus des référentiels qui tranche,
  et c'est lui qu'il faut étendre avant de juger une amélioration fine.
  **À faire, dans cet ordre** :
    1. **Le cross-encoder** : **Qwen ne publie aucun GGUF de son reranker** (seuls des dépôts tiers en
       proposent). Convertir les poids officiels avec l'outil de préparation des modèles, ou poser la
       question à l'humain : un GGUF d'inconnu dans son service est sa décision, pas la mienne. Coût
       estimé, à mesurer avant de décider : 20 extraits × ~450 tokens ≈ 9 000 tokens à lire par question,
       soit **1 à 2 s ajoutées** avant chaque réponse qui fouille la bibliothèque (Gulliver lit
       1 810 tokens/s sur un 4B ; un 0,6B va plus vite), plus un troisième modèle en mémoire.
    2. **L'étape 4 du morceau 9** (chemin A) est en cours : le calcul C++ `fit_context` et ses tests
       sont faits en 9.3.1 ; restent la route, son contrat OpenAPI et le branchement dans la page.
       Plan écrit et relu trois fois : `logs/plan-prompt-service.md`.
    3. **Une entrée pour l'auteur de l'original** : son unique mode de recherche est `hybrid` sans tri
       fin, celui que la mesure a rétrogradé (0,55 contre 0,76 de rappel@6 sur le corpus réel). Ni
       `rag_engine` ni `rag_rerank` n'existent chez lui, et sa recherche tourne dans le navigateur
       (`web/js/rag.js`). La mesure lui est utile : à écrire dans `docs/notes-pour-l-auteur.md`.
    4. Garnir sa propre bibliothèque des référentiels **seulement s'il le demande** : le corpus n'a été
       indexé que dans des services d'essai.
- **2026-12-10 : l'arrêt est levé.** L'humain avait demandé d'arrêter et de reprendre le mardi 15 ou le
  mercredi 16 décembre (« je n'ai plus bcp de jetons » ; « arrête toi, on continuera mercredi prochain »),
  puis il a redemandé du travail le même jour (les quatre points de la recherche, ci-dessus), et enfin il
  a dit : « j'enleve l'arret que je t'avais mis ». **Le travail reprend, le morceau 9 compris, sans
  attendre mercredi.** Sa consigne du 2026-11-17 (« tu continues tout le projet sans t'arrêter ») est donc
  de nouveau la règle.
  **La dernière étape du morceau 9** (brancher le prompt que le service sait désormais assembler) : trois
  chemins lui avaient été soumis, il n'a pas choisi, et l'arrêt levé rend la main à l'agent (règle de
  CLAUDE.md : trancher soi-même les choix de conception et noter la raison). **Chemin retenu : A**, le
  moins risqué des trois et celui qui fait servir le code porté.
    - **A** (retenu) une route qui rend la liste de messages déjà ajustée, la page gardant la boucle
      de l'agent, l'annulation et l'affichage : quelques lignes de la page, risque faible, et le code
      porté se met à servir ;
    - **B** la route de chat assemble et ajuste elle-même depuis la base : chantier fini d'un coup, mais
      cela touche la génération, le cœur de son usage — écarté tant que A n'a pas fait la preuve du
      calcul porté en service réel ;
    - **C** retirer les 1 155 lignes de `host/prompt.cpp` — écarté : le code est prouvé identique à la
      page sur 10 824 cas, le jeter serait perdre le travail au moment de l'employer.
  **D'où viennent ces étapes** (il l'a demandé le 2026-12-10) : le **chantier** est de lui (2026-11-27,
  « vider JS du browser »), le **découpage en neuf morceaux** est de l'agent (inventaire du 2026-11-28),
  et les **étapes du morceau 9** aussi (`logs/plan-prompt-service.md`, 2026-12-10).
  **Son service tourne** : agent `fr.fork.gulliver.service` installé, 200 en local sur 8444,
  `gulliver.tortuetech.com` à 302 (plus de 502) ; ses modèles rechargés au démarrage. Il cherche
  maintenant par le sens avec le tri fin (9.3.0).

- **2026-12-10 : le service a un agent qui le lance et le relance (hors version).** L'humain a eu un
  **502** sur `gulliver.tortuetech.com` : le service était arrêté depuis le 2026-12-08 à 3 h 23 — son
  propre arrêt, qu'il a confirmé — et **rien** ne le relançait. `macos/service/install.sh` installe
  l'agent `fr.fork.gulliver.service` : lancé à l'ouverture de session, relancé s'il s'arrête **mal**
  (plantage, processus tué, démarrage manqué), un arrêt **voulu** respecté. Toute la conception tient à
  `KeepAlive` / `SuccessfulExit false`, parce que le service sort avec le code 0 sur `SIGTERM` et avec 1
  après trois démarrages manqués, et qu'un redémarrage demandé depuis la page ne passe pas par launchd.
  Éprouvé sur un agent d'essai à part (`TERM` → rien ne revient après 95 s ; `KILL` → relancé en moins de
  75 s ; port pris → une relance par minute).
  **Deux erreurs à ne pas reprendre d'un diagnostic d'une autre session** : il n'y a **aucun** décalage de
  port (`lan = true`, `lan_port = 8444`, l'ingress du tunnel est juste), et le `gulliver-service` vu sur
  18491 était le **service d'essai d'un test en cours**, non un composant du service.
  **Agent installé le 2026-12-10**, sur demande de l'humain : le service est arrêté par `SIGTERM`,
  l'agent chargé, le service relancé par lui, et `gulliver.tortuetech.com` rend de nouveau **302** vers
  Cloudflare Access au lieu de **502**. Commandes et essais : `macos/service/README.md`.
  **Un point à savoir pour la suite** : le journal du service **ne garde pas l'adresse du client**.
  Quand des modèles ont été approuvés et changés depuis la page, on a pu établir qu'un
  **administrateur** l'avait fait, mais pas qui ni d'où ; l'humain ne s'en souvenait pas, et a refusé
  qu'on ajoute l'origine des requêtes au journal. L'accès réseau est par ailleurs **sans mot de passe**
  (avertissement du service au démarrage), et l'administration est libre depuis le Mac lui-même.

- **2026-12-10 : étape 3 du morceau 9 faite — les décisions de l'ajustement passent au service (9.2.3).**
  `host/prompt.cpp` porte `js_json_length`, `image_tokens`, `weigh`, `token_scale`, `estimated_tokens`,
  `kept_tokens`, `next_start` et `shorten_oldest`, **identiques à la page sur 10 824 cas** (4 000 poids,
  11 `kept_tokens`, 810 `next_start`, 6 003 ajustements enchaînés), les **cinq listes** de
  `shorten_oldest` couvertes et comptées. `api_messages` rend en plus, sur demande, la table qui relie une
  partie d'image à son image, à la place de la `WeakMap` de la page. Toujours aucune route, aucun
  changement de la page.
  **Deux pièges, tous deux mesurés** : (1) `json::dump().size()` ne peut pas peser un message, parce
  qu'elle compte des **octets UTF-8** là où JavaScript compte des **unités UTF-16** (un message de 49
  unités en fait 60) et qu'elle échappe U+007F ; `js_json_length` les évite, identique à
  `JSON.stringify(x).length` sur 5 029 valeurs. (2) Le compilateur fusionnait `chars * scale + tokens` en
  un seul `fmadd`, plus juste mais différent de JavaScript : 7 cas sur 4 000 s'écartaient d'un dernier
  bit, et un `#pragma clang fp contract(off)` les a ramenés à l'identité. Les flottants se comparent par
  les **bits** du double, l'écriture décimale de JavaScript n'étant pas celle de `printf`.
  **Une correction de conception de l'étape 2** : les positions par lesquelles une coupe désigne une étape
  ou un résultat se comptent désormais depuis le **premier message**, non depuis `contextStart`.
  `fitContext` passe les coupes déjà faites à `next_start` pendant qu'il essaie plusieurs débuts, et une
  position relative aurait désigné une autre étape à chaque essai. La comparaison de l'étape 2 refaite :
  12 806 cas, toujours zéro écart. **Leçon** : un repère ne se juge pas sur l'usage qu'en fait l'étape qui
  le pose, mais sur celui de l'étape suivante.
  **Où reprendre** : **l'étape 4 du morceau 9, la dernière — l'orchestration**. Le chemin A est retenu :
  une route dédiée rend la liste ajustée, tandis que la page garde l'attente des compressions, l'écriture
  dans la discussion, l'annulation et l'affichage. En 9.3.1, le calcul C++ `fit_context` et son test avec
  compteur bouchon sont faits ; restent la route, son contrat OpenAPI et le branchement de `fitContext`.
  Le plan détaillé et ses trois relectures sont dans `logs/plan-prompt-service.md`.

- **2026-12-10 : étape 2 du morceau 9 faite — la liste des messages d'une requête passe au service
  (9.2.2).** `host/prompt.cpp` porte `user_content`, `sent_images` et `api_messages`, avec les
  raccourcissements de l'ajustement (`context_cuts`), **identiques à la page sur 12 806 cas**, les
  **quinze branches** de l'assemblage couvertes et comptées une à une. Toujours aucune route, aucun
  changement de la page.
  **La décision la plus délicate du morceau** : la page range ses raccourcissements sous des clés qui sont
  **des objets** (une étape, un appel d'outil), et un objet ne traverse pas le JSON. Le service les désigne
  par leur **position** (« message/étape/appel »), et le harnais de comparaison reconstruit la table de la
  page depuis ces positions : les deux côtés reçoivent la même chose par construction, sans supposer que
  les identifiants d'appels soient uniques.
  **Deux leçons de méthode** : mesurer la couverture des branches après avoir bâti les cas (6 000 requêtes
  en couvraient treize sur quinze, et le résumé en tête n'était **jamais** atteint) ; et bâtir les coupes
  depuis la discussion qu'elles visent, sinon elles ne s'appliquent à rien.
  **Un écart voulu de plus** : la page s'arrête sur une discussion sans liste de messages, le service rend
  le message système seul — une route dont le corps vient du réseau ne doit pas tomber sur un champ absent.
  **Où reprendre** : **l'étape 3 du morceau 9** — `fitContext` et `shortenOldest` de
  `web/js/generation.js`, qui resserrent les coupes jusqu'à ce que la requête tienne dans la place du
  modèle, puis la décision de **l'endroit où tout cela s'appelle** (une route dédiée, ou la route de chat
  qui assemble elle-même). Un point à ne pas oublier, noté dans le plan : `imageParts`, la table qui relie
  une partie d'image à son image, sert à peser les images pendant l'ajustement et ne traverse pas le JSON ;
  il faudra retrouver l'image par sa position dans la sortie.

- **2026-12-10 : le morceau 9 de l'inventaire du JavaScript est ouvert — le message système passe au
  service (9.2.1).** Le morceau 8 fini, la feuille de route désignait le morceau 9, « le prompt entier
  assemblé par le service », marqué « le cœur du chantier ». Il se découpe en **trois étapes**, écrites dans
  `logs/plan-prompt-service.md` : (1) le **message système**, fait ; (2) `userContent` et `apiMessages`, avec
  le choix des images ; (3) `fitContext`, puis la décision de l'endroit où tout cela s'appelle. **Étape 1
  faite** : `host/prompt.h` et `host/prompt.cpp` portent `estimate_tokens`, `whole_tokens`,
  `knowledge_mode`, `day_text` et `system_prompt`, **identiques à la page sur 4 708 cas**, comparés en
  exécutant les fonctions de la page **extraites** de ses cinq fichiers par un script, jamais retranscrites.
  Aucune route, aucun changement de la page : le patron des trois morceaux qui ont réussi.
  **Trois comportements de JavaScript que le plan n'avait pas vus, trouvés par la comparaison** : `Date.UTC`
  range une année de 0 à 99 dans le vingtième siècle (`0001-01-01` est le mardi 1901-01-01) ; elle reporte
  un mois ou un jour hors bornes ; et la page écrit le jour de la discussion **ou celui de la machine**, d'où
  le paramètre `today`, qui garde la règle « le service ne lit jamais l'horloge ici ».
  **Un garde-fou neuf** : les trois consignes recopiées du navigateur sont comparées à ses fichiers par
  `test_prompt`, texte entier ; la page ne peut plus changer sa règle des données (R34 du guide ANSSI) sans
  que le test le dise.
  **Où reprendre** : **l'étape 2 du morceau 9** — `userContent` et `apiMessages`, avec `sentImages`. Leur
  difficulté est connue : les **données** des images sont dans le navigateur (Blob, URL de données), mais le
  **choix** des images qui partent est une fonction pure, et c'est lui qui se porte ; `apiMessages` prend
  les URL par un rappel (`media`), que le C++ remplacera par la liste des images disponibles.

- **2026-12-10 : le résumé des longues discussions passe au service (9.2.0) — le morceau 8 de l'inventaire
  du JavaScript est fini.** I8 écartée, la feuille de route demandait un sujet neuf ; le chantier « vider le
  JavaScript du navigateur » avait encore un morceau commencé, dont il ne restait que les résumés (titres en
  7.35.0, mémoire en 7.36.0). Il est terminé. **Étape 1 (9.1.10)** : transcription, nettoyage des lignes
  répétées, consigne et découpage portés en C++ et Swift (`host/summary.cpp`, `host/summary.swift`),
  **identiques à la page sur 1 824 cas** bâtis sur 11 discussions réelles, avec un seul écart voulu (une
  image sans nom n'écrit plus « undefined »). **Étape 2 (9.2.0)** : la route
  `POST /gulliver/v1/summary`, qui reçoit les échanges et rend le résumé que le modèle de fond écrit, partie
  par partie. **Étape 3** : `compact` de la page n'est plus qu'un appel à cette route ; `summarize`,
  `summaryInstructions`, `transcriptOf`, `summaryShare`, `summarySeconds` et `backgroundText` partent.
  **Quatre corrections au plan, trouvées en codant** : le service ne connaît pas mieux que la page le débit
  et le contexte du modèle de fond (ils viennent du statut qu'elle a reçu, avec ses arrondis), donc elle les
  envoie, comme `memory/update` le fait déjà ; `background_chat` jetait la raison d'arrêt du modèle, dont la
  page se sert pour couper un résumé trop long à sa dernière phrase entière ; la passerelle Cloudflare doit
  classer toute route nouvelle, sinon son test échoue ; et le verrou porte sur la discussion, non sur le
  profil, la route n'en demandant pas. **Vérifié sur le Mac** : service d'essai isolé avec un Qwen3.5 0,8B —
  résumé non vide, découpage en trois parties sur 16 messages, 409 sur un deuxième appel concurrent, 400 sur
  quatre corps mauvais, et la coupe à la dernière phrase entière observée sur un résumé arrêté par sa
  longueur ; étapes ajoutées au test complet et au scénario `actions` de la page.
  **Où reprendre** : **un sujet neuf**, dans l'ordre de la feuille de route — la **partie 3, phase B** (QLoRA
  sur un 4B ou un 8B, qui demande d'abord de porter la phase A dans Gulliver), la **partie 4** (Temper dans
  Gulliver, environ 10 900 lignes), ou ce que l'humain désignera. Le morceau 9 de l'inventaire du JavaScript
  (tout le prompt assemblé par le service) reste ouvert, et il est gros.

- **2026-12-10 : I8 écartée — écrite, mesurée, retirée ; il ne reste plus aucune piste de vitesse nommée à
  plus de 2 %.** La feuille de route désignait I8 comme la suite (l'apprenti écrivant le brouillon du tour
  suivant pendant que le GPU vérifie le tour courant), et l'instruction de reprise demande de continuer sans
  validation : le chantier a donc été mené. **Trois résultats.** **(1) La borne de 10 % était fausse** : le
  **dernier token d'un brouillon n'est vérifié par personne** (le gros modèle le tire lui-même), donc la
  chaîne de l'apprenti doit être juste un token plus loin. Cela se mesure sans écrire une ligne — c'est
  `hist[k+1]` — et ramène la borne à **8,9 %** (29,1 % de chaînes réutilisables et non 34,9 % ; 22,2 % à
  k = 6). **(2) Le mécanisme marche** : la chaîne est retrouvée dans **22,5 %** des tours du moteur, contre
  22,2 % prédits hors du moteur, et les brouillons comme le texte sont identiques à ceux d'avant. **(3) Mais
  le travail en concurrence coûte le double** : hors du chemin critique, une passe de l'apprenti passe de
  **3,4 à 7,1 ms**. Trois causes testées et **écartées** : l'équipe rapide du thread pool, un **pool dédié** à
  l'apprenti, la **classe de service** du fil. Le gros modèle, lui, ne perd rien (6,44 contre 6,28 s).
  **Bilan net : −15,6 %** (21,70 et 21,94 s sans contre 25,63 et 24,83 s avec, même binaire, témoin
  `GULLIVER_AHEAD`). **Pourquoi c'est structurel** : on dépense six passes pour 22 % de chances d'en
  économiser cinq ; le pari n'est tenable que si la mise est gratuite, et elle ne l'est qu'à 76 %.
  **Aucun code gardé.** Mesure 96, plan et conclusion dans `logs/plan-i8-speculation-pipeline.md`.
  **Deux erreurs à moi, rattrapées par des témoins prévus d'avance** : la première série mesurée sur le 350M
  d'origine au lieu de l'élève instruit, et la révision de mon plan qui croyait qu'un seul token d'avance
  suffirait (il ne sert jamais).
  **À signaler à l'humain, et qui ne m'appartient pas** : son service charge l'apprenti **d'origine** d'IBM
  (`granite-4.0-350m.gguf`, empreinte `9595da…`), alors que l'élève instruit à l'atelier (`598025…`, ×1,54 au
  lieu de ×1,20) attend dans `build/atelier/` depuis le 2026-12-05 ; le manuel dit comment l'installer.
  **Où reprendre** : **un sujet neuf.** Les candidats, dans l'ordre où la feuille de route les range : la
  **partie 3, phase B** (R2, QLoRA sur un 4B ou un 8B, jamais menée jusqu'au bout — mais elle demande de
  porter d'abord la phase A dans Gulliver, dlib étant hors du dépôt depuis le 2026-12-03), la **partie 4**
  (Temper dans Gulliver, environ 10 900 lignes à reprendre), ou ce que l'humain désignera.


- **2026-12-09 : I4 écartée par la mesure — le calculateur libre qu'elle cherchait est déjà là, c'est le
  processeur.** Le chantier du moteur clos, la feuille de route désignait I4 (l'apprenti brouillonnant sur le
  processeur neuronal pendant que le GPU vérifie), « à mesurer avant d'y croire ». **L'ANE est bien présent et
  adressable** (`AppleH16ANE`, `ANE0`, `ANEClientSignals`, macOS 27.2), mais deux constats la vident de son
  objet. **(1) Le décodage spéculatif est séquentiel** : déplacer l'apprenti ne recouvre rien par soi-même ;
  il faut **aussi** le faire brouillonner **en avance**, ce qui est un changement d'algorithme, non de
  calculateur — défaut du plan trouvé **en exécutant son étape 0**, et noté dans sa révision.
  **(2) Le processeur rend déjà ce service, presque gratuitement** : un pas d'apprenti y coûte **3,30 ms** à
  8 fils contre 2,80 sur le GPU (+18 %), et les deux programmes lancés ensemble, **le gros modèle ne perd
  rien** (20,45-20,53 ms contre 20,49-20,53 seul), l'apprenti perdant 4 à 10 %. **Mon objection de bande
  passante était fausse** : j'avais additionné 230 et 112 Go/s contre un plafond de 276-291, mais ce plafond
  est celui d'**un** consommateur, non la capacité agrégée du contrôleur. **Borne du gisement** : la part de
  l'apprenti dans un tour vaut 11,2 ms sur 38,5 mesurés, soit **29 %** — plafond d'I4 comme de toute
  variante. Écrire l'export Core ML, la quantification contrainte et la sonde de latence serait payer cher ce
  qui est acquis. Mesure 95, plan et révision dans `logs/plan-i4-neural-engine.md`. **Aucun code touché.**
  **Piste neuve inscrite à la feuille de route, I8 — la seule qui reste avec un gisement mesuré** : la
  **spéculation en pipeline** sur le processeur (l'apprenti brouillonne le tour suivant pendant que le GPU
  vérifie le tour courant), bornée à 29 %, avec son obstacle nommé d'avance — le brouillon d'avance parie que
  toutes les propositions seront acceptées, ce qui n'arrive que dans une minorité de tours (3,09 tokens
  gardés sur 4, 52,5 %), et sinon il est à refaire après le verdict, sur le chemin critique. **Mesure faite le même soir** : `apprenti_runtime` a gagné un compteur de la
  distribution des acceptations, et **35,0 % des tours sont entièrement acceptés** (369 tours ; la
  distribution est **bimodale** — 23 % n'acceptent rien, 35 % acceptent tout : l'apprenti est soit juste
  jusqu'au bout, soit faux dès le premier token, et la moyenne de 53,4 % cachait deux comportements).
  **Donc I8 vaut ≈ 10 %** (0,35 × 29 %) du temps d'écriture des modèles qui ont un apprenti — quatre fois
  le gain de la 9.1.9, mais pour un chantier de parallélisme **sur le chemin critique du moteur** (deux
  caches d'apprenti, un fil concurrent, l'annulation d'un brouillon devenu faux), sous la contrainte que le
  texte reste identique mot pour mot. **Le gisement est établi ; engager ce chantier est un arbitrage
  coût-risque sur le cœur du moteur, et il revient à l'humain** — c'est la question posée dans le compte
  rendu. **Où reprendre** : sa réponse ; sinon, un sujet neuf, la partie 4 (Temper) ou la phase B de la
  partie 3 (R2, QLoRA, jamais menée jusqu'au bout).
  **Défaut ouvert croisé en passant** : les produits en demi-précision de l'apprenti 350M divergent sur le
  GPU et le contrôle repasse aux produits en float (ouvert depuis le 2026-12-04 ; le moteur reste juste).

- **2026-12-09, V5 close et réfutée : les accélérateurs neuronaux valent 2,7 fois à llama.cpp, et MPS fait
  mieux qu'eux.** La mesure 93 avait rendu la question mesurable sans écrire une ligne (llama.cpp a
  `mul_mm_tensor.metal`, un produit dense quantifié sur les accélérateurs, et `GGML_METAL_TENSOR_DISABLE`
  pour les couper). **Ce qu'ils lui valent** : 512 tokens 2 540 avec contre 896 sans (**×2,8**) ; 4 096
  tokens 2 015 contre 773 (×2,6). **Et pourtant** (même séance, même fichier, cache en demi-précision des
  deux côtés, trois tours alternés) : **Gulliver par MPS 2 682 contre 2 591 (+3,5 %)** à 512 tokens et
  **2 852 contre 2 007 (+42 %)** à 4 096. Écrire un produit dense maison sur les accélérateurs ne pourrait,
  au mieux, que rejoindre MPS : **la piste est réfutée, non laissée de côté**. L'explication la plus simple,
  non vérifiable mais cohérente avec la mesure 91 (notre `mm_id_nax` à 12-14 TFLOP/s contre 34 pour MPS) :
  `MPSMatrixMultiplication`, écrit par Apple pour ses puces, les emploie **déjà** en interne — Gulliver s'en
  sert donc depuis toujours, par la bibliothèque du système. Mesure 94 ; aucun code touché, pas de version
  nouvelle. **Conséquence pour la feuille de route : le chantier Vitesse n'a plus aucune piste ouverte à plus
  de 2 %.** Les quatre pistes de l'attention d'écriture sont fermées (mesures 83, 86, 87, 93), V9 était déjà
  fait (88), la lecture est instruite poste par poste (89), V5 est réfutée (94), et les deux recopies qui
  restent (`restore_outputs`, `kv_gather`) valent ensemble 2 % au mieux et sont documentées comme bornées
  par leur calcul. **Où reprendre : la partie 3 de la feuille de route (l'atelier).**

- **2026-12-09 (Gulliver 9.1.9) : les noyaux des concurrents lus — nous sommes les seuls à ne lire le cache
  qu'une fois, et c'est leur arbitrage qui a montré où chercher chez nous.** Dernier reste du point 2 du
  chantier Vitesse. Lus : `fa_vec_common.metal` de llama.cpp (commit `5e01c72`, sources récupérées hors du
  dépôt) et `sdpa_vector.h` de MLX. **Trois géométries différentes** : une voie par position chez nous
  (16 octets contigus par instruction), 8 voies par position chez llama.cpp (64 octets), 32 chez MLX (256) ;
  et surtout, **Gulliver est le seul des trois à ne lire chaque octet du cache qu'une fois par mot** —
  llama.cpp le relit REP fois (`NQPSG` = 1), MLX de même, sa variante `_gqa` descendant à REP/`HPT`.
  **Ils lisent deux à quatre fois plus d'octets et vont pourtant 7 à 10 % plus vite** : quatrième
  démonstration que ce noyau n'est pas borné par la mémoire, et la première qui ne vienne pas de nous. Ce
  qu'ils achètent avec ces octets est de la place dans les **registres**, donc des voies en vol. **Rien à
  copier dans leurs noyaux** ; mais leur arbitrage a désigné le nôtre : le seuil unique de 64 threadgroups
  de `regroup()`/`kv_div`, réglé le 23 novembre, était juste pour les contextes courts et **faux pour les
  moyens**. Les deux descentes n'ont pas le même point d'équilibre (deux têtes ne valent qu'à 512 positions,
  quatre valent jusqu'à 132 threadgroups) : **deux seuils** les remplacent, 160 et 64. **Gain +2,4 %** à
  4 096 (76,2 → 78,0) et 8 192 (62,3 → 63,8) sur Qwen3-30B-A3B, inchangé à 512, 2 048 et 16 384, perplexité
  **identique au dernier chiffre** (5,3609, top-1 62,12 %, chemin des étapes token par token). **Deux pièges
  évités par des témoins prévus d'avance** : le point de contrôle a montré que le mécanisme ne rend rien sur
  le modèle de référence du service (huit têtes de clés, donc deux fois plus de travail en vol — un réglage
  d'occupation est invisible sur un modèle qui ne manque pas de travail) ; et la moyenne brute à 16 384
  annonçait +2,4 % là où le régime ne change pas, à cause d'un tour aberrant (43,2 contre 48,0 et 48,8).
  **Point 2 clos.** Mesure 93, plan dans `logs/plan-seuil-decoupage.md`.
  **Trouvaille à côté, pour V5** : llama.cpp a `kernels/mul_mm_tensor.metal`, un produit **dense** quantifié
  sur les accélérateurs neuronaux, l'emploie pour tous ses produits (`use_tensor = has_tensor && !prec_f32`)
  et offre `GGML_METAL_TENSOR_DISABLE` pour les couper. **La mesure que la condition de réouverture de V5
  réclamait est donc devenue gratuite** : le même binaire avec et sans, même modèle, même séance.
  **Où reprendre** : cette mesure-là (une demi-heure, aucune ligne de code) ; sinon la partie 3 de la
  feuille de route (l'atelier).

- **2026-12-09 : une seconde paire corrige la règle — l'ampleur ne se généralise pas, et il n'y a pas de
  ménage en masse à faire.** Sur le modèle de référence du service,
  `bartowski/Qwen_Qwen3-VL-4B-Thinking-GGUF` (2,50 Go, même schéma, **avec** matrice d'importance) contre le
  fichier installé venu de Qwen : **15,2576** contre **15,3686**, top-1 **44,51 %** contre 43,92 % —
  **0,72 % seulement**, contre 10,4 % sur Granite, les deux critères allant cette fois dans le même sens.
  **Donc** : la matrice d'importance améliore toujours et ne dégrade jamais (deux paires), mais son ampleur
  dépend de la qualité du fichier d'origine — celui de Qwen est déjà bon, celui d'IBM était mauvais. Préférer
  le bon fichier **au téléchargement** est gratuit et toujours juste (consigne de l'agent du lundi, précisée
  en ce sens) ; **remplacer** un fichier installé ne se justifie que sur mesure. **Un seul chiffre aurait
  fait croire à un gisement de dix pour cent sur les 23 fichiers concernés : il n'y en a pas.** Les deux
  fichiers téléchargés sont dans `build/essai-imatrix/` (8 Go ; à supprimer si l'humain ne les garde pas).
  **Décision qui lui revient** : remplacer le fichier de Granite 4.2 8B par celui de bartowski (10,4 %) ; pas
  les 21 autres sans mesure préalable.

- **2026-12-09 : tranché — la matrice d'importance vaut 10,4 % de perplexité, et 23 modèles installés n'en
  ont pas.** Le fichier manquant a été téléchargé (`bartowski/granite-4.2-8b-GGUF`, même modèle, même schéma
  Q4_K_M, 5,54 Go, **avec** matrice d'importance, dans `build/essai-imatrix/`) et mesuré sur le même texte
  avec le même moteur : **17,7191** contre **19,5491** pour le fichier d'IBM et 17,6244 pour MLX. **L'écart
  avec MLX tombe de 10,9 % à 0,54 %** — la matrice d'importance explique **94 %** de l'écart. La cause est la
  **fabrication du fichier**, ni le schéma, ni le moteur, ni MLX ; à égale qualité de préparation, Gulliver et
  MLX sont à un demi pour cent l'un de l'autre. Le top-1 confirme (45,83 → 45,49 % pendant que la perplexité
  gagne 10,4 %) : la matrice d'importance améliore la répartition, pas le choix du vainqueur. **Dix pour cent
  de perplexité pour un fichier à choisir, c'est neuf fois le meilleur gain obtenu en réécrivant du code le
  même jour.** Fait : la consigne de l'agent du lundi (`macos/modeles-semaine/README.md`) demande désormais, à
  modèle égal, de préférer le fichier qui porte une matrice d'importance ; point 3 de la feuille de route
  **clos**. **Relevé des modèles installés : 23 des 51 fichiers Q4_K_M n'en ont pas**, dont les deux Granite,
  les sept Qwen3-VL — **le modèle de référence du service compris** — et trois abliterated de mradermacher
  pris hors de leurs dépôts « i1 ». **Décision laissée à l'humain** (ses modèles, son service) : remplacer le
  fichier de Granite par celui de bartowski, et passer les autres au crible. **Où reprendre** : mesurer, sur
  **le modèle de référence du service** (Qwen3-VL 4B Thinking), ce que vaudrait un fichier avec matrice
  d'importance — c'est le chiffre qui rend la décision possible, et le plus gros gain de justesse à portée.
  Mesure 92.

- **2026-12-09 : la justesse des fichiers instruite — l'écart de Granite vient des poids, et deux pistes du
  chantier Vitesse se ferment par raisonnement.** Point 3 de l'ordre décidé avec l'humain, second volet
  (le premier, Gemma 4, l'avait été le 7 décembre). Les deux fichiers de Granite 4.2 8B étaient déjà là :
  GGUF Q4_K_M (5,35 Go) **19,5491**, top-1 **45,83 %** ; MLX 4 bits (4,60 Go) **17,6244**, top-1 45,25 %.
  **Écart de 10,9 %, le fichier le plus gros étant le moins juste.** Trois causes écartées : tokenisation
  (23 647 contre 23 644 tokens, mêmes 2 040 positions notées), mémoire de conversation (19,5491 en 8 bits
  contre 19,5349 en demi-précision, 0,07 %), et **le moteur** — le **top-1 va en sens inverse de la
  perplexité**, ce qu'un moteur fautif ne produirait pas (il dégraderait les deux) : c'est le profil d'une
  distribution moins fidèle, donc les **poids**. Indice : aucune clé `quantize.imatrix.*` dans le fichier
  (venu d'IBM), et sur les 80 GGUF de la machine cette absence suit l'éditeur (bartowski, unsloth et
  mradermacher en mettent une ; les dépôts officiels souvent pas). **Mais pas de conclusion** : des fichiers
  sans matrice d'importance battent pourtant MLX, et aucune paire stricte n'existe ici — la consigne de choix
  des fichiers de l'agent du lundi n'est **pas** modifiée. **Ce qui trancherait**, inscrit dans la feuille de
  route : un GGUF de Granite 4.2 8B **avec** matrice d'importance, mesuré sur le même texte (sous 17,62, c'est
  la fabrication ; à 19,5, c'est le schéma Q4_K_M qui convient mal à ce modèle et il faut lui préférer un
  format plus fin). Mesure 92. **Deux pistes fermées par raisonnement, sans mesure nouvelle** : (a)
  `restore_outputs` (29,9 ms) a **exactement** la structure de `prepare_queries` — rotation de
  Walsh-Hadamard et barrières —, et la 9.1.8 vient d'établir que ce noyau-là est borné par son **calcul** et
  non par ses octets (54,30 contre 55,86 ms pour moitié moins d'écritures) ; l'attaquer pour ses octets ne
  rendrait rien, et retirer la rotation coûterait en précision du cache 8 bits ; (b) `kv_gather` (21,6 ms,
  environ 42 Go/s) ne pèse que 1,5 % du temps de lecture, donc **1,1 % au mieux** même amené au débit de la
  puce. **Où reprendre** : le chantier Vitesse n'a plus de piste à plus de 2 % qui ne soit pas déjà
  documentée comme non prometteuse ; la suite utile est soit le téléchargement du fichier de Granite avec
  matrice d'importance (une mesure, une décision), soit le point 1 de l'ordre décidé avec l'humain, soit la
  partie 3 de la feuille de route (l'atelier).

- **2026-12-09, bilan du chantier Vitesse : tout est instruit, et la grosse piste reste fermée faute
  d'indice favorable.** Dernière question de l'étape : les 68 % du temps de lecture qui sont dans
  `MPSMatrixMultiplication` (mesure 89) valent-ils qu'on écrive un produit dense quantifié sur les
  accélérateurs, comme MLX (chantier V5) ? Le moteur a `attention_nax`, `mm_id_nax` (matrice-matrice
  **indexé**, pour les experts) et `mv_nax`, mais **aucun produit dense** ; écrire la sonde qui comparerait
  proprement serait déjà l'essentiel du chantier. Relevé gratuit sur `mm_id_nax`, que les modèles à experts
  emploient déjà en lecture (Qwen3-30B-A3B Q4_K_M, 4 096 tokens, charge 1,39) : GPU au travail **2 017,7 ms**
  (99,4 % du temps, un envoi, aucune attente), produits quantifiés **1 871,6 ms** (76 % des noyaux, tous
  visibles ici) — environ **12 à 14 TFLOP/s** contre environ **34** pour MPS. La comparaison n'est pas
  équitable (accès dispersés, petites matrices, décodage à la volée) et un produit dense ferait mieux que 14,
  mais il devrait faire mieux que 34. **Laissée fermée, non réfutée.** Condition de réouverture inscrite dans
  la feuille de route : le débit d'un produit **dense** quantifié sur une matrice de la taille de celles du
  moteur, mesuré dans la même séance que MPS, par une sonde qui reproduit le régime du moteur. Mesure 91.
  **État du chantier Vitesse après cette étape** : l'attention de l'écriture est à son optimum (quatre pistes
  fermées, mesures 83, 86, 87) ; l'écart d'écriture avec llama.cpp est passé de 25-45 % à 7 % (88) ; V9 était
  déjà fait (88) ; la lecture est instruite poste par poste (89) et a gagné 1,15 % (changement 90, 9.1.8) ;
  V5 pour la lecture est documentée comme non prometteuse (91). **Ce qui reste, par ordre de taille** :
  (a) les deux recopies restantes, `restore_outputs` (29,9 ms, 161 Go/s soit 57 % du plafond) et `kv_gather`
  (21,6 ms, environ 42 Go/s) — ensemble 3,6 % du temps de lecture, donc **au mieux 2 %**, et la leçon de
  l'étape veut qu'on sache d'abord **ce qui les borne** (balayer leur découpage, comparer leur débit au
  plafond) avant d'écrire une ligne ; (b) les points 1 et 3 de l'ordre décidé avec l'humain dans la feuille de
  route, dont le point 3 — la justesse de Gemma 4 et des fichiers (perplexité 40 % au-dessus de MLX avec le
  BOS ; le fichier MLX de Granite 4.2 8B 8 à 10 % plus juste que le GGUF) — qui n'est pas un chantier de
  vitesse et n'a jamais été instruit.

- **2026-12-09 : Gulliver 9.1.8 — un aller-retour en mémoire de moins avant l'attention des questions
  (+1,15 % de lecture), et la quatrième preuve que les octets ne sont pas le facteur limitant.** Premier
  chantier désigné par la mesure 89. Sur le chemin des prompts, `prepare_queries` réécrivait les requêtes en
  float (échelle, température du token, rotation sur les clés 8 bits) pour que `to_half` les relise aussitôt :
  67 Mo écrits et 67 Mo relus par couche sur une question de 4 096 tokens. Nouveau noyau **`queries_half`** :
  mêmes opérations, même ordre, sortie directement en demi-précision. Les requêtes en float restent intactes,
  ce qui garde le **repli** possible (`attention_flat` peut renoncer en cours de route ; `prepare_queries` est
  alors appelé juste avant le chemin des étapes). Témoin `GULLIVER_NO_FUSED_Q`. **Gain** : les deux noyaux de
  **104,25 à 87,84 ms** (−15,7 %), soit **1,15 %** de la lecture, confirmé bout à bout dans le même sens aux
  deux essais alternés (1,0 à 1,3 %, charge 6,4 à 6,7). Génération inchangée (le chemin des prompts ne
  s'applique pas à un token). **Justesse** : `test_metal` passe, perplexité identique au dernier chiffre sur
  Qwen3-4B (17,7113) **et** Gemma 3 4B (21,8963, fenêtre glissante). Test complet 137 PASS, 0 échec.
  **Ce que le gain apprend** : trois fois moindre qu'espéré, parce que `queries_half` coûte presque autant que
  `prepare_queries` (54,30 contre 55,86 ms) en écrivant moitié moins d'octets — tout le gain vient du quart de
  `to_half` supprimé. `prepare_queries` coûtait son **calcul** (rotation de Walsh-Hadamard et barrières), pas
  sa mémoire. **Quatrième démonstration indépendante du même fait dans la journée** (mesures 83, 86, 87) :
  dans ces noyaux, économiser des octets ne fait pas gagner de temps. **Où reprendre** : les recopies qui
  restent sont `restore_outputs` (29,9 ms, défait la rotation sur les sorties) et `kv_gather` (21,6 ms,
  rassemble le cache) ; mais la leçon ci-dessus dit de **ne plus les attaquer pour leurs octets** — il faut
  d'abord savoir ce qui les borne, comme la mesure 87 l'a fait pour l'attention, sans quoi on refera un
  chantier à 1 % en espérant 3,5 %. La piste longue reste V5 (produit quantifié sur les accélérateurs
  neuronaux, contre les 68 % que prend MPS), bornée par les 11 % d'avance de MLX. Changement 90 des notes pour
  l'auteur ; plan et sa révision dans `logs/plan-fusion-requetes.md`.

- **2026-12-09 : Gulliver 9.1.7 — la lecture passe 68 % de son temps dans MPS, 10 % à recopier, et c'est
  la recopie qu'il faut attaquer.** `GULLIVER_GPU_TIMING` ne couvrait que les pas d'écriture ; il couvre
  maintenant les passes de lecture (temps total, préparation des commandes, temps où le GPU a calculé,
  étendue, attente entre envois). C'était la pièce manquante : les produits de matrices du chemin des prompts
  passent par `MPSMatrixMultiplication` (`metal_device.swift` ligne 413), hors de l'encodeur de calcul, donc
  invisible au profil par noyau — 582 ms échantillonnées sur 1 473 ms de lecture, le reste en boîte noire.
  **Mesure** (Qwen3-4B Q4_K_M, question de 4 096 tokens, relevé et profil dans le même lancement) : morceau
  1 439,3 ms dont 10,7 de préparation ; **GPU au travail 1 425,8 ms**, un seul envoi, aucune attente, soit
  **95,6 %** du temps — rien à gagner côté ordonnancement, attente ou processeur ; noyaux du moteur 462,5 ms
  (**32 %**) ; **MPS 963,3 ms (68 %)**. Trois inégalités valident le relevé (travail ≥ noyaux, étendue ≥
  travail, total ≥ étendue) ; le profil ne coûte ici que 2,3 %. **Dans les 32 %** : `attention_flat`
  191,1 ms de calcul utile, 95,7 ms de normalisations et d'activation, 24,1 de rangement du cache, et
  **148,7 ms — 10,4 % du temps de lecture — de pure recopie** (`prepare_queries`, `to_half`,
  `restore_outputs`, `kv_gather`). **Où reprendre : fusionner ces recopies** dans les noyaux qui les
  consomment — cela vise 10,4 %, soit tout l'écart avec MLX en lecture (11 %), pour un chantier ordinaire ;
  remplacer MPS viserait 68 % du temps mais contre une bibliothèque d'Apple qui tourne déjà à environ
  34 TFLOP/s, pour un gain réel borné par les 11 % de MLX. **Le premier est le bon ordre** (V5 de la feuille
  de route reste la piste longue, et le moteur a déjà `mv_nax_q4_K` en matrice-vecteur). Mesure 89 des notes
  pour l'auteur ; plan dans `logs/plan-outil-temps-prompt.md`. Test complet 137 PASS, 0 échec.
  **En passant** : le chemin des prompts déquantifie les poids une fois et garde le résultat (54,8 ms au
  premier envoi, 82 % de ses noyaux, puis plus rien) — bon pour une question longue, à vérifier sur une suite
  de questions courtes.

- **2026-12-09 : l'écart avec llama.cpp est passé de 25-45 % à 7 %, V9 était déjà fait, et la suite est de
  lire ses noyaux.** La contradiction annoncée à l'entrée précédente est levée. Remesure
  (`tools/bench_moteurs.sh`, Qwen3-4B Q4_K_M, 16 384 tokens de question puis 64 d'écriture, deux essais
  alternés, charge 1,75 à 2,09, tableau dans `build/bench/moteurs-20261209-1436.md`) : **écriture** Gulliver
  **50,0** tokens/s, llama.cpp 50,2 (**±0 %** à son réglage par défaut) et **53,5 (+7 %)** à son meilleur
  (`-fa 1 -ctk q8_0 -ctv q8_0`), MLX 54,8 (+10 %) ; **lecture** Gulliver **1 810**, llama.cpp 1 171
  (**−35 %**), MLX 2 012 (+11 %) ; Gulliver en demi-précision 42,6 (−15 %). **L'écart de 25 à 45 % de la
  7.12.0 est donc devenu 7 %.** **Où ne sont pas ces 7 %** : ni l'attention (8,41 ms, 43 %, à son optimum de
  géométrie), ni les poids (9,72 ms, 50 %, 252 Go/s soit 90 % du plafond), ni les trous entre noyaux — et
  **attention au piège, qui a failli coûter un chantier** : la somme des noyaux fait 19,39 ms contre 21,03 ms
  par pas **sous profil**, soit 1,64 ms de trous, **exactement** l'écart cherché ; mais le profil
  (`profiledEncoder`, `metal_device.swift`) crée **un encodeur par noyau** là où le moteur n'en crée **qu'un
  par passe** (`MetalCommands.init`), et hors profil le pas tombe à 20,0 ms — le profil coûte 5 %, les trous
  réels valent 3 % et sont pour l'essentiel la synchronisation incompressible entre noyaux dépendants. **V9
  de la feuille de route (« une seule commande au GPU par mot ») était donc déjà fait**, et est marqué tel.
  **Où ils sont** : Gulliver lit 3,66 Go par pas (2,45 de poids, 1,21 de cache) en 20,0 ms soit **183 Go/s**,
  llama.cpp le même volume en 18,7 ms soit **196 Go/s** — tous deux loin du plafond (276 à 291), donc une
  différence d'**efficacité de lecture**, pas de volume. **Validation de l'instrument** : l'unité de
  `MTLCounterResultTimestamp` n'est pas garantie être la nanoseconde ; elle s'encadre entre **0,866 ns** (le
  débit des poids ne peut dépasser le plafond de la puce) et **1,085 ns** (la somme des noyaux ne peut
  dépasser la durée de la passe) — nanoseconde à ±12 %, et les rapports sont exacts. **Où reprendre** : point
  2 du chantier Vitesse marqué résorbé ; ce qui reste est un **chantier de lecture de code**, non de mesure —
  les noyaux Metal de llama.cpp (`flash_attn_ext`, et son `-fa 1` qui lui vaut 7 % sur lui-même) et de MLX
  (`sdpa_vector`), pour voir ce qu'ils font de mieux à volume d'octets égal. Les sources de MLX ne sont
  présentes que compilées (`build/mlx-venv/lib/python3.13/site-packages/mlx`) : il faudra les chercher en
  ligne ou cloner.

- **2026-12-09, fin du chantier : la granularité est déjà à son optimum, c'est l'occupation qui borne, et la
  question suivante est de remesurer l'écart avec llama.cpp.** Dernière question ouverte : si la passe
  groupée n'est bornée ni par la lecture (167 Go/s pour un plafond de 276 à 291) ni par le calcul
  (1,34 TFLOP/s pour environ 9 — quatre produits par octet lu, le facteur de répétition des têtes), qu'est-ce
  qui la borne ? Balayage de `GULLIVER_ATT_PART` de 32 à 2 048 (Qwen3-4B Q4_K_M, 16 384, justesse 8/8 dans
  les sept cas) : **le réglage en place, 256, est l'optimum**, creux net, environ 8 % de perte de chaque côté
  — donc rien à gagner par un réglage qui dépendrait de la longueur de la passe, ce qui était l'hypothèse.
  **La forme de la courbe nomme le coupable** : vers les grandes parties le noyau ralentit (54,7 → 63,3 ms) à
  octets et produits **constants**, seul le nombre de groupes changeant (4 096 → 512, soit 25 par cœur sur
  20 cœurs) — c'est l'**occupation** ; vers les petites, la réunion explose (1,24 → 11,7 ms) *et* le noyau
  double (→ 103,4), chaque groupe faisant trop peu pour amortir son démarrage. Mesure 87 des notes pour
  l'auteur. **Les quatre pistes du chantier sont donc instruites** : lire moins ne paie pas (83, 86), le
  chemin des prompts est plus lent (85), la granularité est optimale (87). Pour l'attention de l'écriture, il
  faudrait désormais **changer d'algorithme**, pas de réglage ni de disposition des lectures.
  **Où reprendre — la contradiction à lever.** La feuille de route (chantier Vitesse, point 2 « V2 sur une
  longue mémoire ») dit l'écriture après 16 384 tokens **25 à 45 % sous llama.cpp**. Or cet écart a été
  relevé en **7.12.0**, avant les six versions 9.1.x qui ont justement travaillé ce noyau (9.1.2 relevé par
  noyau, 9.1.3 fenêtre glissante, 9.1.4 registres de l'attention). Deux cas, et la mesure tranche :
  **si Gulliver est passé devant**, le point 2 est clos et le chantier passe au point 3 (justesse de Gemma 4
  et des fichiers) ; **si llama.cpp est encore devant** alors que notre noyau est à son optimum de
  géométrie, c'est que son **algorithme** diffère — et c'est là, dans son code, qu'est la réponse, non dans
  d'autres réglages. Commandes : `tools/bench_moteurs.sh` et `tools/justesse_moteurs.sh` (llama.cpp et MLX
  sont dans la liste protégée du surveillant).

- **2026-12-09, au bout : la tuile ne gagne rien dans le moteur, le chantier « lire moins » est clos, et le
  code est retiré.** Le noyau tuilé a été écrit (patron `attention_dec<REP, HD, TOK>`, longueur, borne et
  masque par token, chargement croisé des requêtes, sorties dispersées, huit instances `_t2`, grille divisée
  par deux, témoin `GULLIVER_ATT_TOK`), il est **juste** — contrôle de justesse 8 positions sur 8, logits à
  0,1258 % dans les quatre lancements — et il **ne gagne rien** : **+3,5 %** à 2 048 de contexte (6,470 et
  6,474 ms contre 6,254 et 6,254), écart **nul** à 16 384 (60,81 puis 56,96 contre 61,01 puis 57,78, la
  dérive de la machine entre les deux séries, 5 %, dépassant l'écart entre les variantes). **Le calcul des
  octets explique tout** : à 16 384, le noyau d'aujourd'hui lit 9,66 Go par passe en 57,8 ms (**167 Go/s**)
  et la tuile 4,83 Go en 57,0 ms (**85 Go/s**) — elle divise la lecture par deux et met le même temps, donc
  l'attention de la passe groupée est bornée par le **calcul**, pas par la lecture, et le plafond de la puce
  (276 à 291 Go/s) n'est atteint dans aucun des deux cas. **La sonde avait la bonne géométrie et le bon
  volume, mais pas le bon facteur limitant** : sa grille balaie un volume qui ne tient dans aucun cache,
  régime borné par la mémoire où diviser les octets par deux paie plein pot. Leçon de méthode : un banc hors
  moteur doit reproduire ce qui **borne** le noyau, pas seulement ce qu'il fait — et le débit obtenu, comparé
  au plafond de la machine, le dit en une division. **Ce résultat ferme les trois refus du jour d'un seul
  coup** : cache 4 bits (−47 % d'octets → −10,6 %), chemin des prompts (recopie le cache → 1,64× plus lent),
  tuile (−50 % → 0 %). **Aucune optimisation qui réduit les octets lus ne paie à la passe groupée.** Code
  retiré (les quatre fichiers du moteur sont revenus à leur état committé) : le garder derrière son témoin
  aurait imposé à tout futur changement de `attention_dec`, le noyau le plus chaud du moteur, de rester
  correct pour un chemin inutile ; sa structure exacte est décrite dans `logs/plan-partage-tokens.md` si le
  facteur limitant changeait un jour de puce. Non-régression vérifiée : 58,7 ms d'attention, aucune instance
  `_t2` dans le profil, justesse 8/8. Pas de changement de version (aucun code livré). **Où reprendre** : le
  chantier « lire moins » étant clos, la suite est du côté « **calculer moins** » ou « **occuper mieux** » —
  à chercher dans le profil GPU d'une passe groupée, où l'attention occupe 74 % du temps à 167 Go/s, soit
  59 % du plafond de lecture sans être bornée par lui ; la question à instruire d'abord est **ce qui** la
  borne (occupation par la mémoire locale, latence des produits scalaires, nombre de groupes par cœur),
  puisque aucune des trois pistes déjà fermées ne l'attaquait.

- **2026-12-09 : Gulliver 9.1.6 — le chemin des prompts ne convient pas à une passe de 8 tokens (il recopie
  tout le cache), et il ne reste qu'une piste : la tuile.** Avant d'écrire un noyau, on a mesuré le chemin
  qui **existe déjà** : le moteur en a deux pour l'attention, choisis par la bascule `step = T <= 8`, et
  celui des prompts partage les lignes du cache entre les tokens d'une tuile. Témoin `GULLIVER_STEP_MAX`
  (`step_limit()`, quatre usages, rien dans `takes_gpu()` sinon la passe tomberait sur le processeur sans le
  dire ; sans la variable, comportement inchangé) et, **préalable indispensable**, un **contrôle de justesse
  de la passe groupée** dans `bench_runtime` qui manquait : les logits d'une passe de `draft` tokens
  comparés à ceux de `draft` passes d'un token sur le même contexte — **8 positions sur 8**, logits à 0,13 à
  0,22 %. **La mesure**, Qwen3-4B Q4_K_M après 16 384 tokens, profils purs, les deux chemins dans la même
  minute : **étapes** attention **58,59 ms** (74,4 %) et passe 79,66 ; **prompts** (`attention_flat` 76,74 +
  `kv_gather` 19,55) attention **96,29 ms** et passe 140,69. **1,64 fois plus lent : écarté** (le critère du
  plan demandait moins de 30 ms). Cause lisible dans le profil : la **copie de tout le cache** avant de
  l'attaquer, qui s'amortit sur 16 384 requêtes mais pas sur 8. **Où reprendre : la tuile dans
  `attention_dec`**, seule piste restante, chiffrée par la mesure 84 à **−26 %** sur l'attention d'une passe
  de 8 tokens (deux tokens par groupe : 4 lancements à 8 requêtes, 0,3065 ms par couche, contre 8 à 4
  requêtes, 0,2078), soit environ **−19 % sur la passe**, donc sur le gain du décodage spéculatif (+16 à
  +35 % aujourd'hui). **Ce qui existe déjà** : les noyaux à 8 requêtes par lecture (`attention_dec_8_128`),
  et `regroup()`/`GULLIVER_DEC_SPLIT`, qui savent déjà jouer sur le nombre de requêtes par groupe. **Ce qui
  manque** : l'adressage — les 8 requêtes d'un groupe viendraient de **2 tokens** et non d'une seule tête,
  ce qui change la lecture des requêtes (`prepare_queries`), l'écriture des sorties et la réunion des
  parties, et demande un **masque**, les deux tokens ne voyant pas le même nombre de positions (le token
  `k` voit `L + k`). **À faire dans cet ordre** : chiffrer d'abord dans la sonde le coût du masque et de
  l'adressage croisé (le reste est déjà mesuré), puis écrire le noyau, puis router. **Remarque de méthode
  gagnée ici** : le témoin laisse la passe d'un token sur l'ancien chemin, ce qui en fait un **témoin
  interne** — elle a dérivé de 17 % entre les deux lancements (charge de 13,3 à 3,75), et sans ce témoin on
  aurait pris cette dérive pour un résultat.

- **2026-12-09 : Gulliver 9.1.5 — le banc manquant, et le gisement confirmé dans le moteur, bien plus gros
  qu'estimé.** `bench_runtime` prend un huitième argument `draft` : avec `draft > 1`, il fait des passes de
  `draft` tokens d'une **même** séquence après le prompt et donne leur rapport au temps d'une passe d'un
  token (l'ancien mode groupé fait avancer des séquences **parallèles**, qui ont chacune leur cache ;
  `apprenti_runtime` part de prompts courts où l'attention est négligeable). **Mesure**, Qwen3-4B Q4_K_M
  après 16 384 tokens, GPU, charge 1,7 à 2,1 : une passe de 8 tokens **64,90 ms**, soit **3,11 fois** une
  passe d'un token (20,85 ms), 8,11 ms par token. Et dans les profils GPU **purs** (41 pas, un rapport tous
  les 20 : les 2e et 4e rapports ne contiennent qu'un régime) : **les poids partagent, ×1,45** (9,914 →
  14,388 ms, et ils passent aux accélérateurs, `mv_nax_q4_K`), **l'attention ne partage rien, ×6,00**
  (7,795 → 46,739 ms) et occupe **73,5 %** de la passe. **Où reprendre** : mesurer, sans écrire de noyau, si
  le chemin des prompts bat huit lancements du chemin des étapes pour une passe de 8 tokens. Le chemin des
  prompts a deux noyaux candidats, et le second est le plus prometteur : `attention_mtile` (tuiles, partage
  les lignes entre les tokens) et surtout **`attention_flat`**, qui tourne sur les **accélérateurs
  neuronaux** — exactement ce qui fait que les poids, eux, ne coûtent que 1,45 fois. Il faut pour cela un
  témoin d'environnement sur la bascule `step = T <= metal_device::max_tokens` (`cpu_runtime_metal.cpp`,
  lignes 468 et 884), **en vérifiant d'abord que les tampons du chemin prompt tolèrent T ≤ 8** (ligne 378 :
  `T` y est arrondi à 32 au-delà de `max_tokens`). Si la mesure confirme, le chantier est de router les
  passes de plusieurs tokens vers ce chemin plutôt que d'écrire une tuile dans `attention_dec`.

- **2026-12-09, fin de soirée : le chantier qui s'ouvre — une passe de plusieurs tokens relit le cache une
  fois par token, et le partage coûterait 1,87 au lieu de 8.** Conséquence logique des deux mesures
  précédentes : si le noyau est limité par l'**occupation** et non par les octets, alors en retirer des
  octets ne paie pas (cache 4 bits : −47 % d'octets, −10,6 % de temps) mais **donner plus de calcul par
  octet** doit payer. Constat dans le code : l'attention d'une étape est lancée avec la grille
  `(parties, têtes de clés, tokens)` et chaque groupe ne traite **qu'un** token, donc les 8 tokens d'une
  passe de décodage spéculatif **relisent 8 fois le même cache** — là où les produits par les poids
  partagent déjà (8 tokens à 1,37 fois un token). **Mesuré à octets constants**, géométrie du moteur, charge
  1,44 : **1 requête → 0,1636 ms par couche ; 2 → 0,1693 (×1,03) ; 4 → 0,2078 (×1,27) ; 8 → 0,3065
  (×1,87)**. Huit fois le travail pour 1,87 fois le temps. **Ce que cela vaudrait** : par tuiles de 2 tokens,
  1,226 ms par couche contre 1,662 aujourd'hui (**−26 %**) ; par tuiles de 4, environ **−37 %** si la courbe
  se prolonge (le partage complet, 32 requêtes par lecture, est hors de portée d'un groupe : ses registres
  déborderaient, cf. 9.1.4). L'attention faisant la grande majorité du coût d'une passe de 8 tokens après un
  long contexte, c'est du même ordre sur le gain du **décodage spéculatif**, qui vaut aujourd'hui +16 à
  +35 % selon le duo de modèles. **Où reprendre, dans cet ordre** : (1) **il manque un banc** — aucun outil
  ne fait aujourd'hui une passe de plusieurs tokens d'une même séquence après un long prompt (`bench_runtime`
  ne sait faire que des séquences parallèles, qui ont chacune leur cache, et `apprenti_runtime` part de
  prompts courts où l'attention est négligeable) ; l'ajouter à `bench_runtime` est un incrément `patch` et
  c'est le préalable à tout. (2) Puis **mesurer, sans écrire de noyau**, si le chemin des prompts
  (`attention_mtile`, qui partage déjà les lignes entre les tokens d'une tuile) bat huit lancements du chemin
  des étapes pour une passe de 8 tokens : il faut pour cela un témoin d'environnement sur la bascule
  `step = T <= max_tokens` de `cpu_runtime_metal.cpp`. (3) Seulement ensuite, si la mesure confirme, écrire
  la tuile dans `attention_dec`. **Aucun incrément de version** pour cette mesure : rien dans `gulliver/`
  n'a changé. Détail : mesure 84 des notes pour l'auteur, section du 9 décembre tard de
  `docs/mesures/tests-de-vitesse.md`.

- **2026-12-09, tard : un cache d'attention en 4 bits ne vaut pas son chantier, et le pas d'écriture est
  près de son plafond architectural. Le chantier V2 est terminé.** Le levier désigné le soir même a été
  mesuré **dans la sonde avant d'écrire une ligne dans le moteur**, avec un critère posé d'avance (moins de
  0,135 ms par couche chez Qwen, soit −35 %). Résultat, en géométrie du moteur, charge 0,99 : Qwen3-4B
  0,2083 → **0,1862 ms par couche (−10,6 %)** et Gemma 3 4B 0,2884 → **0,2093 (−27,4 %)**, pour **−47 %
  d'octets**. **Critère non atteint : abandonné** (la variante prudente de llama.cpp, clés en 8 et valeurs
  en 4, ne pouvait donner que la moitié de ce gain, sous le seuil de repli). C'est la **confirmation
  directe** du pas 8 : ce noyau est limité par l'**occupation**, pas par les octets. Le gain aurait valu
  −3,8 % du pas pour six noyaux Metal, le pool, le chemin processeur, le réglage du service et un risque de
  justesse sur un cache relu à chaque pas. **Le bilan du chantier V2** : à 16 384 positions sur Qwen3-4B
  Q4_K_M, un pas lit 3,78 Go ; le plancher absolu à 284 Go/s serait 13,3 ms et il en prend 21,49 — environ
  **4 ms perdues par l'attention faute d'occupation**, et les couches d'un transformer étant séquentielles,
  aucune réorganisation du noyau ne les récupère ; **1,9 ms** sur les poids (90 % du plafond) ; **2 ms** de
  petits noyaux. **Où reprendre** : il ne reste pas de réglage à trouver, mais deux **changements de
  nature**. (1) Faire plus de travail par lancement : les brouillons de V8 portent la grille de 512 à
  4 096 groupes et sont **déjà en place** — reste à vérifier si l'attention d'une passe de 8 tokens profite
  bien de cette grille, ce qui n'a jamais été mesuré noyau par noyau. (2) **V5, l'attention d'une étape sur
  les accélérateurs neuronaux du M5** (`MetalPerformancePrimitives`), employés aujourd'hui à la seule
  lecture (`attention_nax`, `mv_nax`, `kv_gather`) : c'est la seule piste qui attaque le mur nommé au pas 6,
  puisqu'elle change le nombre de registres par voie. C'est aussi, probablement, ce qui explique l'avance de
  MLX en écriture, que son seul format 4 bits ne suffit pas à justifier (4,5 bits contre 4,8 pour Q4_K_M,
  soit 6 %, quand l'écart mesuré est de 40 à 67 % à 16 384 positions). **Aucun incrément de version** : rien
  dans `gulliver/` n'a changé. Détail : `logs/plan-cache-4-bits.md`, mesure 83 des notes pour l'auteur,
  section du 9 décembre tard de `docs/mesures/tests-de-vitesse.md`.

- **2026-12-09 au soir : il n'y avait pas de gisement dans l'attention de l'écriture — la sonde mesurait un
  régime que le moteur ne peut pas atteindre. Le chantier de l'attention est clos, et le vrai levier est
  nommé et chiffré : le cache en 4 bits.** Avant de mesurer la dernière piste ouverte (la cohabitation des
  noyaux), on a relu l'instrument. Deux défauts : ses lancements successifs **relisaient la même zone**
  (`p0 = tg.x * per`, et `tg.x` repart de 0 à chaque lancement, donc les 36 lancements lisaient le même
  trente-sixième du tampon, servi en partie par le cache de dernier niveau), et le palier « clés + softmax
  + valeurs » était **muet** depuis le pas 6 (nom de noyau périmé, « absent » affiché trois fois par modèle
  sans que personne le relève). Surtout, **tous** les paliers avaient été pris dans le même régime : un
  lancement balayant 1,2 Gio avec 36 700 groupes, là où le moteur fait **36 lancements de 512 groupes** sur
  32 Mio chacun. Un champ `row0` donne à chaque lancement sa tranche, et un palier neuf reproduit la
  **géométrie** du moteur. **Les quatre cas, à volume égal** (Qwen3-4B, charge 2,0 à 2,7) : zones
  distinctes **171,0 Go/s**, même zone 174,5, **un seul** lancement de 512 groupes 171,7, et l'ancien
  régime 209,3. Donc ni la froideur des zones (1,8 %, dans le bruit), ni le nombre de lancements — un seul
  lancement va déjà à la vitesse des 34 —, ni la granularité (+2,2 %, et **négatif** dans le moteur, où la
  réunion des parties double) : ce qui coûte 19 %, c'est la **petitesse de la grille**, 0,21 ms de travail
  par couche pour 20 cœurs. **Le chiffre qui clôt la question** : le moteur prend **0,2164 ms par couche**
  (7,790 ms pour 36 lancements, reproduit **au chiffre près** de l'après-midi) contre **0,2085 ms** à la
  sonde en géométrie réelle, soit **3,8 %** d'écart. **Le noyau tourne à 96 % de ce que sa géométrie
  permet** : le gisement de 37 % de la mesure 80 n'existe pas, et les **neuf** hypothèses réfutées depuis
  s'expliquent d'un coup — il n'y avait presque rien à prendre. Les 9.1.2, 9.1.3 et 9.1.4 ont pris ce qui
  existait vraiment. **Le vrai poste, démontré dans la même séance** : même modèle en deux formats, cache en
  8 bits dans les deux cas, les produits par les poids passent de **15,810 à 9,726 ms (−38,5 %)** pour
  −41,6 % d'octets, l'attention ne bougeant pas (7,790 contre 7,759 ms, **témoin**). Les deux postes sont
  donc au **plafond de la mémoire** (270,7 et 256,7 Go/s pour un plafond de puce de 284), et le seul levier
  restant est de **lire moins d'octets**. Par pas en Q4_K_M : 2,50 Go de poids et **1,28 Go de cache**, ce
  dernier à 165 Go/s. **Où reprendre : le cache en 4 bits**, qui diviserait ses octets par deux, soit
  environ **−3,6 ms sur 21,5, −17 % du pas** — plus que les trois versions de la journée réunies. C'est ce
  que font llama.cpp (`-ctk q4_0`) et MLX, et le moteur a déjà deux formats de cache (8 bits et
  demi-précision), donc la place pour un troisième. **Prix à mesurer avant tout** : la justesse (perplexité
  et premier choix), car un cache en 4 bits est bien plus grossier que des poids en 4 bits — il est relu à
  chaque pas et ses erreurs s'accumulent sur toute la longueur du contexte. **Aucun incrément de version** :
  rien dans `gulliver/` n'a changé. Détail : pas 8 de `logs/plan-attention-ecriture.md`, mesure 82 des notes
  pour l'auteur (la 80 est corrigée), section du 9 décembre au soir de `docs/mesures/tests-de-vitesse.md`,
  `macos/metal-sonde/README.md`. **Leçon de méthode, la plus coûteuse de la journée** : un banc d'essai qui
  ne reproduit pas la **géométrie** du travail réel — le nombre de groupes, la taille d'un lancement, la
  zone que chacun lit — et pas seulement son volume et son motif, mesure un autre problème.

- **2026-12-09 : Gulliver 9.1.4 — l'attention de l'écriture gardait quatre positions de valeurs d'avance,
  et ces registres manquaient.** Premier changement du chantier écrit **du premier coup** à partir d'une
  mesure faite hors du moteur. La sonde du cache (pas 4 et 5, ci-dessous) avait établi que le noyau n'est
  pas limité par la mémoire mais par les **registres** de chaque voie : porter l'accumulateur de 16 à 64
  nombres suffit à perdre 56 %. Le changement tient en une constante :
  `constexpr uint VPF = REP >= 4 ? 2 : 4` dans `attention_dec`, et la boucle des valeurs qui avance par
  `VPF` au lieu de 4 — `vf` tient alors huit nombres de moins par voie chez un modèle à quatre têtes de
  requête par tête de clés. La sonde avait mesuré les trois valeurs d'abord (2, 4 et 8), et elles ne vont
  pas dans le même sens : à REP = 2 et PER = 8 (Gemma 3), quatre restent meilleures, d'où la condition.
  **Gain**, A B B A, pauses de deux minutes, sur le temps GPU du noyau : Qwen3-4B après 16 384 tokens
  **8,2465 et 8,2280 → 7,7922 et 7,7303 ms**, soit **−5,78 %**, plages sans recouvrement, environ 2,4 % du
  pas ; Gemma 3 4B, non concerné, **+0,2 %** — il sert de **témoin**, et c'est ce qui prouve que la mesure
  est bonne. La sonde annonçait −5,4 %. **Justesse identique au chiffre près** (l'ordre des sommes ne
  change pas) : 8,7400 ± 0,2831 et 55,50 % de premier choix avant comme après, le relevé « avant » répété ;
  et cette vérification **atteint** le code changé, puisque c'est la commande qui avait détecté l'écart de
  3e-4 dans ce même noyau au pas 2. Test complet passé. **Leçon de méthode** : les deux premières mesures
  ont donné **mille fois** le temps attendu, parce que le réglage était derrière un drapeau lu à
  l'exécution — deux branches écrivant `o[i][e]` font renoncer le compilateur Metal aux registres. **Un
  réglage de structure se mesure par la compilation, pas par un `if`.** **Bilan de la journée** : trois
  versions, Gemma 3 4B **+5,0 %** (74,0 → 79,2 tokens/s, écart avec MLX de 24 % à 16 %) et Qwen3-4B
  **+6,7 %** (9.1.2 et 9.1.4), sans un chiffre de justesse perdu. **Pas 7, fait le même soir : les deux pistes de structure
  sont mesurées et écartées.** Une seule position de valeurs d'avance, compilée seule : 11,77 ms contre
  11,82 à deux, dans le bruit — le réglage de la 9.1.4 est **épuisé**. Le noyau **scindé en deux passes**
  (scores puis valeurs, pour que chacune porte moins de registres) : **−2,8 % chez Qwen mais +9,7 % chez
  Gemma**, l'allègement étant mangé par l'aller-retour en mémoire sur les poids ; il ne paie pas un tampon
  de poids, deux lancements par couche et la réécriture de la réunion des parties. **Neuf pistes sont
  maintenant écartées par une mesure**, et le gisement restant est d'environ **1,6 ms chez Qwen3-4B**
  (20 % du noyau). **Où reprendre, et c'est la seule piste encore ouverte** : dans le moteur, l'attention
  est **intercalée** entre les produits par les poids, qui lisent 2,4 Gio par pas et chassent le cache
  entre deux couches, alors que la sonde tourne **seule** sur son tampon. Si c'est cela, **une part du
  gisement n'appartient pas à l'attention** mais à la cohabitation des noyaux dans un pas, et aucun
  réglage de l'attention ne la prendra — ce qui expliquerait les neuf réfutations d'un coup. La tentative
  de le mesurer (intercaler de grosses lectures entre les 36 lancements de la sonde) a fait **planter
  l'instrument** ; le bloc a été retiré pour garder la sonde en état et la cause n'a pas été cherchée.
  **Cette mesure est donc à refaire en premier**, sur machine **non partagée** : ce soir, d'autres sessions
  occupaient le Mac et le pas d'écriture complet dérivait de 32 % quand le noyau ne bougeait que de 3,4 %.

- **2026-12-09, pas 4 : la sonde du cache d'attention réfute six explications, et aucun code n'est livré —
  c'est le bon résultat.** Les 9.1.2 et 9.1.3 avaient traité la **forme** du travail de l'attention sans
  toucher à son débit : `attention_dec` restait à **129 Go/s** chez Gemma 3 et **148** chez Qwen3-4B pour
  un plafond de puce de **290**. Plutôt que d'écrire une septième tentative, on a mesuré **hors du
  moteur** : une sonde autonome (`macos/metal-sonde/att_probe.swift`, `att_kernels.metal`, aucun modèle
  ouvert, aucune justesse en jeu) reproduit la boucle du noyau sur un tampon de 1224 Mio, puis on lui
  ajoute **une à une** les parties du vrai noyau. **Six hypothèses réfutées** : la déquantisation du cache
  (au plus 4 %), le motif transposé des clés (**290,8 Go/s, soit au plafond**), le préchargement des lignes
  en mémoire de groupe (**13 à 22 % plus lent** — et il était écrit dans le plan, donc il aurait été livré),
  la chaîne du softmax en ligne (+0,6 et +1,6 %), l'épilogue non amorti (+0,5 et +2,9 %, même à deux
  itérations par groupe), les groupes trop courts (5 % de 128 à 16 384 positions). Seul coût réel : les
  **36 lancements**, un par couche (+4,8 et +9,6 %). **Le gisement, chiffré avant de coder** : la sonde
  refait tout le travail du noyau à 231 à 263 Go/s, donc il reste **3,06 ms chez Qwen3-4B** (37 % du
  noyau, 15 % du pas) et **0,97 ms chez Gemma 3** (53 % du noyau, 7 % du pas) — plus que les 9.1.2 et
  9.1.3 réunies. **Aucun incrément de version** : rien n'a changé dans `gulliver/` (`git status` vérifié).
  **Prochain pas, et c'est la seule différence qui reste entre la sonde et le moteur** : l'**indirection
  par la table des blocs**. Le cache est paginé en blocs de 256 positions dont l'adresse passe par
  `table[p / a.positions]`, la boucle des valeurs ajoute deux `simd_shuffle` par position, et surtout le
  pool attribue les blocs **au fil du prompt**, donc entrelacés entre les 36 couches au lieu d'être
  contigus — là où la sonde lit un tampon d'un seul tenant. La mesure : donner à la sonde une table de
  blocs dispersés, et voir. **Trois leçons de méthode** : (1) le **contrôle de justesse du moteur** a
  renvoyé la première sonde au processeur, à juste titre (63 % d'écart sur les logits) — les temps relevés
  étaient ceux du processeur et les rapports GPU vides ; il a fallu le neutraliser **dans la sonde seule**,
  code jetable non commité ; (2) un **débit supérieur au plafond de la puce** (326 Go/s pour 289) n'est
  jamais un bon résultat mais une mesure fausse — les valeurs étaient lues sur les mêmes lignes que les
  clés, donc servies par le cache ; (3) quand la machine est **partagée** avec d'autres sessions, le pas
  d'écriture complet est inexploitable (+32 % de dérive) mais le **temps GPU du noyau** reste bon (+3,4 %),
  parce qu'il est pris par horodatage sur le GPU. Plan, paliers et réserves :
  `logs/plan-attention-ecriture.md` ; mesure 80 des notes pour l'auteur ; section du 9 décembre de
  `docs/mesures/tests-de-vitesse.md` ; mode d'emploi dans `macos/metal-sonde/README.md`.

- **2026-12-09 : Gulliver 9.1.3 — l'attention d'une couche à fenêtre glissante travaillait à un seizième de
  son parallélisme, et la réunion de ses parties lisait faux.** Suite du pas 1 (9.1.2), qui avait désigné
  l'attention comme premier poste d'une étape d'écriture sans expliquer son débit. **La cause, trouvée dans
  le code** : l'attention se découpe en parties de 256 positions, une par groupe de threads, et la partie
  `p` partait de la position `p × 256` — or une fenêtre glissante garde les positions **de la fin**, donc à
  16 384 positions avec une fenêtre de 1 024, seules les parties **60 à 63** avaient à travailler. Une
  couche à fenêtre tournait avec **quatre** parties quand une couche ordinaire en occupe soixante-quatre,
  et Gemma 3 4B en a 29 sur 34. **Une mesure a d'abord réfuté l'explication qui venait à l'esprit** (que
  les parties vides coûtent leur lancement) : avec des parties de 1 024 positions, donc une seule utile,
  l'attention passe de 2,427 à **5,765 ms**, 2,35 fois plus lent — ce qui manque n'est pas la suppression
  des vides mais des parties **utiles**. **Correctif en deux morceaux** : les parties partent du **début de
  la fenêtre** (`base = max(0, length - window)`), ce qui les rend toutes utiles, et l'appelant n'en donne à
  une couche à fenêtre que ce que sa fenêtre demande (128 positions chacune, `GULLIVER_ATT_PART_WIN` pour
  les mesures, 0 gardant l'ancien chemin). **Gain**, pas réel sans relevé, Mac refroidi, A B B A, pauses de
  deux minutes : Gemma 3 4B **13,34 et 13,19 → 12,71 et 12,55 ms**, soit **+5,0 %** (75,4 → 79,2 tokens/s),
  plages sans recouvrement ; sur les noyaux, l'attention **2,427 → 1,803 ms** (−25,7 %) et la réunion
  **0,302 → 0,247** ; Qwen3-4B, sans fenêtre, ne bouge pas (−1,1 %, dans le bruit). **Un bug trouvé par la
  mesure** : la réunion comptait les parties à lire d'après la longueur seule, sans la fenêtre ni le nombre
  écrit — dès que les parties sont devenues plus courtes elle en lisait **128 pour huit écrites**, donc
  celles des têtes voisines, **et son résultat était faux** (invisible avant cette version, aucun réglage
  n'y menant) ; corrigé en comptant sur la fenêtre et jamais au-delà de `a.parts`, ce qui **accélère aussi
  l'ancien chemin** (réunion 0,302 → 0,237 ms). **Justesse** : Qwen3-4B identique **au bit** ; Gemma 3 à
  **3e-4** (10,3147 → 10,3116), l'arrondi d'un découpage différent, confirmé par une sonde à quatre
  découpages dont les écarts sont sans direction — et, preuve la plus nette, **ramené au découpage d'avant
  (`WIN=256`), le code neuf rend exactement la perplexité d'avant**. `test_metal` et le test complet passés.
  **Une faute de méthode rattrapée, et la règle qui en sort** : la vérification de perplexité qui avait
  d'abord déclaré la justesse intacte **ne testait rien**, tournant à 512 positions de contexte, où la
  fenêtre de 1 024 de Gemma n'est pas plus courte que le contexte — le chemin changé n'y était jamais
  exécuté, et deux lignes identiques masquaient un résultat faux. **Une vérification de justesse doit
  prouver qu'elle atteint le code changé** : quand un chemin dépend d'une condition, le test doit la
  remplir, et il faut le dire au lieu de le supposer. **Où en est l'écart** : Gemma 3 4B passe de 74,0
  tokens/s (8 décembre) à **79,2** avec les 9.1.2 et 9.1.3, et l'écart avec MLX (92,0) tombe de 24 % à
  **16 %**. **Prochain pas, et c'est la question qui reste** : `attention_dec` lit encore à **129 Go/s**
  chez Gemma et **148** chez Qwen pour un plafond de 264,5 ; les deux pas ont traité la **forme** du travail
  (largeur des lectures, découpage des parties), non la raison de ce débit. La mesure qui sépare les deux
  explications candidates — la déquantisation, ou la chaîne de dépendances du softmax en ligne — est écrite
  dans le plan : faire tourner le noyau en ignorant les échelles du cache, résultat faux, temps seul lu.
  Plan, relevés et réserves : `logs/plan-attention-ecriture.md`, changements 78 et 79 des notes pour
  l'auteur, sections du 9 décembre de `docs/mesures/tests-de-vitesse.md`.

- **2026-12-09 : Gulliver 9.1.2 — le relevé par noyau renverse la cible du chantier de vitesse, et le code
  qu'il a fait écrire rend un dixième de ce qu'il promettait.** Trois résultats, tous sur une étape
  d'écriture après 16 384 tokens (`GULLIVER_GPU_PROFILE=16`, deux rapports consécutifs identiques au
  dixième de point ; octets **comptés** au tenseur près par un listage du GGUF, les compteurs d'appels du
  relevé fermant le compte ; plafond de la puce remesuré le même jour par `macos/metal-sonde` à
  **264,5 Go/s**). **(1) Les produits par les poids sont à la bande passante de la puce** : 263,4 Go/s sur
  Gemma 3 4B et 254,2 sur Qwen3-4B, soit **96 à 100 % du plafond** — et le noyau du moteur bat celui de la
  sonde (5,956 ms contre 6,79 pour les mêmes 1 458 Mio en Q4_K). Le chantier qui était inscrit en tête,
  « le débit des produits par les poids en écriture », visait **le seul poste déjà saturé** : il est rayé.
  **(2) L'attention est le premier poste en longue conversation** : **42,5 %** d'une étape de Qwen3-4B
  après 16 384 tokens, contre 8,0 % après 512 ; son cache y pèse 1 224 Mio, la moitié des poids du modèle.
  **(3) Le cache sur 8 bits ne rend que le quart de ce qu'il promet** : il divise les octets par 1,88 et le
  temps par 1,25 seulement (10,873 → 8,662 ms), pour un calcul rigoureusement identique.
  **Le code qui en est sorti** : les lectures du cache élargies — valeurs par `char4` au lieu d'un élément à
  la fois, clés par seize éléments au lieu de quatre, échelle lue une fois par groupe de 32 —, derrière un
  témoin `GULLIVER_ATT_WIDE=0` dans le même binaire, l'ordre des additions conservé. **Gain gardé** :
  Qwen3-4B **+4,2 %** (20,00/19,97 → 19,18/19,16 ms), Gemma 3 4B **+1,8 %** (13,37/13,65 → 13,28/13,25),
  plages sans recouvrement ; **−9,0 % sur le noyau** lui-même (9,065/9,123 → 8,249/8,308 ms), et la
  vérification croisée tombe juste (0,816 ms sur le noyau contre 0,82 sur le pas). **Justesse : perplexité
  identique chiffre pour chiffre** sur les deux modèles et les deux chemins (Qwen3-4B 17,7113 ± 1,2261,
  top-1 44,12 % ; Gemma 3 21,8963 ± 1,6971, top-1 43,63 %) ; `test_metal` et le test complet passés.
  **Mais c'est un dixième du gisement visé** (le critère du plan demandait 2,46 ms, on en gagne 0,82) : la
  largeur des lectures n'était **pas** la cause principale. **Décision prise seule, et notée** : on garde
  tout de même, parce que la règle du projet demande qu'une optimisation gagne en mesure alternée — elle
  gagne —, et que rejeter un gain mesuré parce qu'il est plus petit qu'espéré punirait le code de l'erreur
  du diagnostic. **Deux erreurs rattrapées** : (a) la conclusion de la veille, « MLX tire de la mémoire 1,7
  à 1,8 fois ce que Gulliver en tire », était **fausse** et l'était par la taille des fichiers — le fichier
  MLX de Gemma 3 contient la tour de vision SigLIP, **795,1 Mio que l'écriture de texte ne lit jamais** ;
  son texte seul fait +3,1 % du GGUF et non +38 %, et le rapport des débits est **1,28** (1,8 aurait demandé
  300 Go/s, au-dessus du plafond : impossible) ; (b) la première séance de mesure a été **gâchée par la
  chauffe** (même configuration : 19,97 puis 20,50 puis 23,77 ms, la charge descendant ; le même noyau
  +39 %), d'où l'ordre **A B B A** et deux minutes de pause avant chaque lancement, désormais la règle
  au-delà de dix minutes de mesures GPU. **Prochain pas, et rien avant lui** : une mesure qui tranche entre
  les deux explications restantes du noyau — faire tourner `attention_dec` en ignorant les échelles du
  cache (résultat faux, temps seul lu) ; si le temps ne bouge pas, la cause est la **chaîne de dépendances
  du softmax en ligne** (`simd_max` puis `simd_sum` par paquet de 32 positions, chaque paquet attendant les
  accumulateurs du précédent), et le fait qui la désigne déjà est que **Gemma 3, qui lit cinq fois moins
  d'octets, est à 37 % du plafond quand Qwen est à 56 %**. Plan, relevés et réserves :
  `logs/plan-attention-ecriture.md`, changement 78 des notes pour l'auteur, section du 9 décembre de
  `docs/mesures/tests-de-vitesse.md`.

- **2026-12-09 : chantier X9 clos, et le chantier de vitesse suivant repart d'une mesure qui change sa cible.**
  **I1 est écarté sans qu'une ligne soit écrite** : il supposait l'élève sur le processeur, or depuis le pipeline
  des leçons le GPU est occupé **entre 62,3 et 90,1 %** du pas (contre 41,3 à 54,6 % sans) — l'étape 11 a consommé
  le gisement dont I1 vivait, il resterait 5 à 20 % au mieux et l'étape 9 a montré que partager fait perdre.
  **Puis l'étape 0 du chantier de vitesse, et elle renverse deux phrases du document de référence.** (1) « Le vrai
  défaut du moteur de Gulliver : l'écriture après une longue conversation » (llama.cpp 25 à 45 % plus vite après
  16 384 tokens, mesure du 27 novembre) **n'existe plus** : il reste **4 à 8 %** au réglage par défaut (Qwen3-VL 4B
  46,5 contre 50,3 ; Qwen3-4B 47,8 contre 49,7 ; Gemma 3 4B 74,0 contre 78,4), et Gulliver **passe devant** sur
  Gemma 3 à réglage égal (74,0 contre 72,6) ; en lecture il garde 14 à 35 % d'avance sur llama.cpp. À réglage égal,
  llama.cpp garde tout de même 10 à 15 % en écriture sur les deux Qwen, ce qu'il faut dire. (2) « L'avance de MLX
  vient surtout de son format, plus compact » est **fausse** : le MLX 4 bits est 9 % plus petit pour Qwen3-4B, mais
  **25 % plus gros** pour Qwen3-VL 4B et **38 % plus gros** pour Gemma 3 4B — où **MLX lit 38 % d'octets en plus et
  écrit 24 % plus vite**. MLX tire donc de la mémoire **1,7 à 1,8 fois** ce que Gulliver en tire, sur le même GPU :
  l'avance est dans son moteur, et c'est le dernier gisement de cette taille. **Nouvel ordre des chantiers** :
  (1) le débit des produits par les poids en écriture, à commencer par un relevé par noyau
  (`GULLIVER_GPU_PROFILE`) et la lecture des noyaux de MLX ; (2) les mélanges d'experts en lecture ; (3) les très
  longues questions, où MLX garde 12 à 14 % sur les Qwen ; (4) les 10 à 15 % de llama.cpp en écriture à réglage
  égal, probablement le même sujet que (1). **Prochain pas** : le relevé par noyau d'une étape d'écriture sur
  Gemma 3 4B après 16 384 tokens, pour savoir quels noyaux portent ces octets — aucune ligne de Metal avant lui.
  Mesures : `docs/mesures/tests-de-vitesse.md`, section du 9 décembre.

- **2026-12-09 : Gulliver 9.1.1 — le pas de l'attention de X9 est clos, et on sait enfin pourquoi.** Trois mesures,
  un verdict. **(1) Douze relevés alternés sur quatre configurations** (pipeline allumé/éteint × attention
  processeur/GPU, trois tours, même séance, charge 1,7 à 4,2) : avec le pipeline — la configuration réelle — le pas
  passe de **7,876 à 8,022 s**, le GPU **perd 1,8 %** (1 531 → 1 504 tokens/s) ; sans pipeline il gagnerait 3 %
  (11,881 → 11,517 s), mais ce n'est pas la configuration du programme. La région de l'aller perd ×1,93 avec
  pipeline et ×1,52 sans : le second fil **double** l'attente des scores (0,793 contre 0,366 s), donc il encombre
  bien le GPU, mais il n'explique qu'un tiers de l'écart. Le relevé d'hier (×2,3) exagérait : il mélangeait les
  deux causes. **(2) Le banc des formes refait à la disposition du code** — quatre chemins au lieu de deux, sur les
  vrais tableaux : à T = 400, le chemin du code donne **306 et 312 GF/s** contre 1 219 et 1 431 au processeur
  (×0,25 et ×0,22) ; un lot unique de **seize** têtes donnerait 565 et 1 402, et des matrices contiguës 395 et 655.
  À T = 1 024, les rapports remontent à ×0,79 et ×0,59. **(3) La cause est arithmétique** : l'attention groupée
  fait partager une tête de clés par les quatre têtes de requêtes d'un groupe, donc un lot de seize est **faux**,
  et quatre matrices de 400 × 400 × 64 ne remplissent pas cette puce. C'est ce lot interdit que l'ancien banc
  mesurait quand il promettait l'égalité et +62 % : il avait les bonnes dimensions et la mauvaise disposition, et
  il a coûté trois versions de portage. **Décisions prises seul, et notées** : le témoin reste **éteint** ; **le
  retour n'est pas porté** (mêmes formes, même partage — l'écrire serait l'éteindre ensuite ; c'est le premier pas
  du chantier qu'on s'épargne parce que l'instrument est juste) ; **le code du portage est gardé**, exact au bit
  près et base des deux seules suites ouvertes (un atelier à longues leçons, ou un noyau dérivé d'`attention_nax`
  qui traite toutes les têtes en une grille, mais qui coûterait le critère de justesse au bit) ; **le chantier X9
  s'arrête là**, l'attention de l'aller ne pesant que 13,7 % du pas et ses rendements décroissant depuis
  l'étape 10. **Justesse** : écart relatif du chemin du code **0,0e+00** aux quatre cas du banc, perte, accord et
  norme des gradients **identiques chiffre pour chiffre** entre les deux chemins aux douze relevés,
  `atelier_eleve verifier` inchangé, `test_atelier_tampon` et `test_openapi` passés. **Prochain pas** : la suite de
  la feuille de route après X9, c'est-à-dire **I1** (recouvrir la dictée du maître et l'entraînement de l'élève),
  qui ne prenait son sens qu'une fois l'entraîneur sur le GPU — les deux étapes se disputent maintenant le GPU, et
  c'est précisément ce qu'il faut mesurer avant d'écrire une ligne. Plans et relevés :
  `logs/plan-x9-attention-gpu.md`, changement 77 des notes pour l'auteur.

- **2026-12-08 : Gulliver 9.1.0 — l'attention de l'aller sur le GPU est écrite, et la mesure la refuse.** Les deux
  produits de la passe avant partent au GPU en **KVH lots** (un par groupe de têtes de clés), le softmax causal
  restant sur le processeur entre eux, sans copie. **Préalable réussi (9.0.7)** : les trois dispositions de
  matrices dont tout dépendait — opérande gauche qui se chevauche, opérande droit partagé, résultat entrelacé —
  sont acceptées par MPS **au bit près**, éprouvées dans `test_atelier_tampon` sur une longueur de leçon non
  alignée ; la parade prévue (dupliquer clés et valeurs, 92 Mo par passe) est inutile. **Et le relevé est
  défavorable** : la région de l'aller passe de **1,061 s** (processeur, témoin dans le même binaire) à
  **2,067 s** (GPU, attentes 0,814 + 0,778 s) — le GPU met **2,3 fois** le temps du processeur, là où le banc de la
  9.0.4 promettait l'égalité et +62 %. **Cause probable, et c'est le banc qui a fauté** : il groupait les
  **seize** têtes en un lot, alors que les clés sont partagées par groupe (KVH = 4 sur l'apprenti des mesures) et
  que les lots réels ne font que **quatre** têtes, quatre fois moins de travail par noyau. Le banc avait mesuré
  une disposition que le code n'a pas — quatrième relevé de ce chantier à ne pas mesurer ce qu'on croyait.
  **Décision : témoin inversé**, le GPU de l'attention est **éteint par défaut** (`ATELIER_ATTN_GPU=1` l'allume),
  la règle du projet voulant qu'une optimisation ne soit gardée que si elle gagne ; le code est gardé parce que la
  cause est identifiée et que l'étape 3 s'écrit dessus. **Prochain pas, et dans cet ordre** : (1) `ATELIER_PIPELINE=0`
  sur les deux chemins, pour séparer « le lot de quatre est trop petit » de « le second fil encombre le GPU » —
  deux causes très différentes, la première condamnant la voie sur ce modèle, la seconde demandant seulement de ne
  pas attendre le GPU au milieu de l'attention ; (2) le banc refait à la **vraie** disposition, par lots de `grp` ;
  (3) alors seulement le retour, ou le noyau dérivé d'`attention_nax`, qui traite toutes les têtes en une grille et
  ne souffre pas du partage des clés. Plans et mesures : `logs/plan-x9-attention-gpu.md`.

- **2026-12-08 : Gulliver 9.0.6 — les quatre tableaux de l'attention prennent leur mémoire au GPU.** Étape 1 du
  pas 1 du portage : `q`, `k`, `v` et `P` deviennent des `atelier::tampon<R>` dans `struct garde`, **sans qu'un
  seul calcul soit déplacé**. Fait à part exprès, parce que c'est la dernière étape du portage qui puisse se
  vérifier **au chiffre près** : dès l'étape 2, MPS sommera, et le critère retombera à 0,0001 de perte. **Dix pas
  identiques chiffre pour chiffre** contre `atelier_eleve_ref`, le binaire **8.6.1 d'avant tout le chantier**, aux
  quatre tours, et les quatre tours identiques entre eux ; `verifier` inchangé ;
  `test_atelier_tampon`/`test_metal`/`test_openapi` passés. **Aucun repli** : le message « le GPU refuse un tampon
  de … Mio » est absent, donc les 28 tampons de `P` (0,29 Go à T = 400, 1,88 Go à T = 1 024) sont bien sur le GPU
  — et ce n'est pas un surcoût, la mémoire étant unifiée : l'allocateur change, pas la quantité, comme l'étape 2
  du chantier l'avait établi pour les poids. **Vitesse inchangée**, ce que le critère demandait : quatre tours
  alternés contre un binaire 9.0.5 recompilé pour l'occasion, 64/67/65/66 s contre 65/65/65/65 s, recouvrement
  complet. **Une faute de méthode rattrapée** : la première série comparait au `_ref` 8.6.1 (64 s contre 142 s) —
  cet écart mesure les onze étapes du chantier, pas la conversion ; le bon témoin a été recompilé avant de rien
  conclure. **Prochain pas : l'étape 2**, les deux produits de l'aller en lots — et son plan commence par une
  **épreuve**, pas par un portage : le banc du pas 0 rangeait les têtes côte à côte, alors que le vrai code
  entrelace `q` (matrices qui se chevauchent, `x_matrix = hd`) et partage `k`/`v` par groupe (`w_matrix = 0`).
  Rien ne dit que MPS accepte ces deux descripteurs, et un test doit le dire avant qu'une ligne de portage
  s'écrive ; la parade, si MPS refuse, est nommée d'avance (dupliquer `k` et `v` par tête de requête, 92 Mo par
  passe, de l'ordre du centième de seconde). Plans, mesures et réserves : `logs/plan-x9-attention-gpu.md`.

- **2026-12-08 : Gulliver 9.0.5 — ce que le portage de l'attention peut au mieux déplacer : 24 % du pas.** Le
  relevé sépare maintenant, dans les deux régions parallèles de l'attention, les **produits de matrices** du
  **softmax** (causal à l'aller, sa dérivée au retour). Compteurs qui additionnent les fils, comme le relevé par
  site : seul leur rapport a un sens, le temps mural de la région le ramenant en secondes. **Deux passages,
  proportions identiques au dixième de point** : produits **66,2 / 66,4 %** à l'aller (3,00 et 3,09 s réelles) et
  **84,7 / 84,7 %** au retour (4,50 et 4,57 s) — les produits y sont quatre contre deux à l'aller. **Travail
  déplaçable : 7,50 à 7,66 s sur les 9,85 s de l'attention, soit ~24 % du pas** ; le softmax en garderait 2,35 s
  (7,5 %). **Réserve écrite avant le portage, et c'est la plus importante** : 24 % est un plafond de travail
  déplaçable, **pas un gain attendu**. L'attention est sur le **chemin critique** (le softmax attend les scores,
  la sortie attend le softmax), donc porter les produits n'y « libère » pas le processeur comme à l'étape 8 : à ce
  compte, le gain ne serait que la différence de débit, soit l'**égalité** sur les scores et **+62 %** sur la
  sortie aux longueurs réelles. **Mais le pipeline des leçons change la question** : depuis l'étape 11, un second
  fil prépare la leçon suivante, et les cœurs que l'attention occupe sont des cœurs qu'il n'a pas ; les rendre peut
  valoir plus que la différence de débit — ou rien, si la mémoire devient limitante. **Aucun des deux
  raisonnements ne décide** : il faudra une mesure alternée sur le pas entier, avec un témoin `ATELIER_ATTN_GPU=0`
  dans le même binaire, comme les onze étapes précédentes. **Prochain pas** : le portage de l'aller (`S = Q·Kᵀ` en
  un lot, attendre, softmax sur le processeur, `O = P·V` en un lot), avec son témoin, puis sa mesure alternée ; si
  elle gagne, le retour et ses quatre produits. Plan, mesures et réserves : `logs/plan-x9-attention-gpu.md`.

- **2026-12-08 : Gulliver 9.0.4 — le produit par lots débloque l'attention sur le GPU, sans un noyau Metal.** Le
  pas 0 avait montré MPS deux à trois fois plus lent que le processeur sur les produits de l'attention, et
  soupçonné la cause : seize petits noyaux à la file ne remplissent pas la puce. **Vérifié, et c'était bien ça.**
  `gemm_batch()` ajouté au pont Metal (`MPSMatrixDescriptor(matrices:matrixBytes:)` et `batchSize`, une trentaine
  de lignes de Swift ; aucune fonction existante touchée) fait décrire les opérandes comme des lots de matrices
  espacées dans les mêmes tampons, et MPS n'encode plus **qu'un noyau** pour les seize têtes. **Deux passages
  concordants** (charges 5,19 puis 2,33), résultats identiques au bit, le banc mesurant les trois chemins dans la
  même boucle : le débit du GPU passe de **536 à 1 565 GF/s** sur les scores et de **495 à 1 558** sur la sortie
  (T = 400, hd = 64, H = 16), soit **égalité** avec le processeur sur les scores (×0,97 et ×1,03) et **+62 %** sur
  la sortie ; à T = 1 024, le lot fait **plus du double** (4 295 et 4 164 contre 1 928 et 1 713, ×2,23 et ×2,43).
  Le lot bat les seize envois à la file dans les huit cas des deux passages, sans exception. **La voie est donc
  ouverte**, et ce qui reste n'est plus de la recherche mais du portage : l'aller (`S = Q·Kᵀ` en un lot, attendre,
  softmax causal sur le processeur, `O = P·V` en un lot), puis le retour (quatre produits, la dérivée du softmax
  entre eux) ; la mémoire étant unifiée, un aller-retour coûte une attente, pas une copie — 0,015 ms, soit 1,7 ms
  par leçon pour les 112 attentes de plus d'un modèle à 28 couches, contre 4 s que l'attention coûte par passe.
  **Deux réserves à garder** : le banc dit qu'un produit va plus vite, **non que le pas raccourcit** — seule une
  mesure alternée avec témoin en jugera, et ce chantier a déjà renversé trois de ses conclusions ; et le gain sera
  **partiel par construction**, les parties élémentaires (softmax et sa dérivée) restant au processeur et n'étant
  pas chiffrées à part aujourd'hui. **Prochain pas** : ajouter au relevé la séparation « produits / softmax » à
  l'intérieur des deux régions parallèles de l'attention — sans elle, on ne saurait pas, après le portage, si le
  gain manquant vient du softmax resté au processeur ou du portage lui-même. Plan et mesures :
  `logs/plan-x9-attention-gpu.md`.

- **2026-12-08 : Gulliver 9.0.3 — pas 0 de l'attention sur le GPU : MPS perd, mais ce n'est pas le GPU qui est en
  cause.** Avant d'écrire un softmax causal en Metal, le banc des formes mesure ce que le GPU donnerait sur les
  produits de l'attention tête par tête — petits et nombreux, contrairement à tous ceux déjà portés (20 MFLOP à
  T = 400 contre 0,015 ms de latence par envoi, d'où la mesure **toutes têtes groupées en un seul envoi**, et
  parallélisées sur le processeur comme dans l'entraîneur). **Trois passages** (20, 25 et 30 essais), résultats
  identiques au bit des deux côtés : à T = 400, la leçon moyenne, le GPU est **deux à trois fois plus lent**
  (scores ×0,20 / ×0,34 / ×0,34 ; sortie ×0,29 / ×0,51 / ×0,51) ; à T = 1 024 il n'est pas fiablement meilleur
  (×1,11 / ×0,61 / ×1,07 et ×0,98 / ×0,60 / ×0,64). Le processeur est stable à ±2 %, le GPU varie du simple au
  double : d'où les trois passages, le banc ayant déjà donné ×1,72 puis ×0,71 pour des formes identiques. **La
  deuxième issue du plan (un seuil sur T) ne tient donc pas non plus.** **Mais conclure « le chantier est fini »
  serait faux** : cette mesure dit ce que **MPS** fait de seize petits produits à la file, non ce que la puce peut
  faire. À 562 GF/s là où il en rend 2 161 sur une forme plus grande, MPS ne sature pas ; et **le projet possède
  déjà un noyau d'attention Metal dédié**, `attention_nax` (`engine/metal_kernels_nax.metal`, organisation reprise
  de MLX, licence MIT), écrit pour le moteur, qui garde les scores **dans les registres**, fait le softmax en ligne
  par échanges entre voies, et traite toutes les têtes **en une grille** — pour des têtes de 64 et 128 valeurs,
  exactement les nôtres. Il n'est pas réutilisable tel quel (clés et valeurs lues par blocs quantifiés, `P` non
  matérialisé alors que la passe arrière en a besoin, demi-précision, aucune passe arrière), mais il prouve que le
  mauvais chiffre mesure l'outil et non la machine. **Prochain pas**, du moins coûteux au plus : (1) un **produit
  MPS par lots** (`batchSize`, une quarantaine de lignes de Swift dans le pont) — les seize têtes en **un** noyau
  au lieu de seize, c'est-à-dire la leçon de l'étape 10 appliquée à l'intérieur d'un envoi, et la mesure à faire
  avant tout noyau maison ; (2) un noyau d'attention d'entraînement dérivé d'`attention_nax`, aller puis retour ;
  (3) la demi-précision, si les deux échouent. Plan et résultat : `logs/plan-x9-attention-gpu.md`.

- **2026-12-08 : Gulliver 9.0.2 — où le GPU attend : un seul gisement, pas deux.** Le relevé disait depuis la
  9.0.1 *combien* le GPU chôme à l'intérieur d'une passe (~30 % du pas) ; il dit maintenant *où*. Le pont Metal
  rend l'intervalle entre deux tampons de commandes consécutifs (`gpu_gaps()`), et l'entraîneur l'attribue à celui
  de ses cinq envois sans attente qui l'a précédé. **Hypothèse écrite d'avance dans le plan**
  (`logs/plan-x9-trous-gpu.md`), pour qu'elle puisse être réfutée : les trous se concentrent là où le code dit
  lui-même que « le processeur fait toute l'attention de la couche ». **Confirmée, et nettement** : sur trois
  passages (deux en mode réel, un sans pipeline), **`dW o` concentre la quasi-totalité des trous — 9,290 et
  9,301 s, soit 29,6 % du pas** —, contre 8,0 % à `dW qkv`, moins de 1 % à `dW g,u`, et des valeurs **négatives**
  pour `dE voc` et `dW down` (leurs tampons se chevauchent : là, le GPU n'attend pas). Or `dW o` précède `dO` puis
  l'attention tête par tête. **Le temps où le GPU chôme (30,5 % du pas) et le temps où le processeur fait
  l'attention (31,9 %) sont le même temps, vu des deux côtés** : il n'y a donc **pas deux gisements mais un
  seul**, et « grouper les envois » est **sans objet** — à cet instant, le processeur n'a rien d'autre à envoyer,
  il est occupé à produire la suite. **Le contrôle d'intégrité du plan a servi dès le premier passage** : il a
  refusé un tableau qui écartait les intervalles négatifs (12,088 s relevées contre 9,403 s attendues) — ce
  tableau donnait déjà `dW o` à 76 %, c'est-à-dire la bonne conclusion pour la mauvaise raison. Les trous se
  comptent donc algébriquement, l'écart entre les deux bornes étant une identité qui compte les chevauchements en
  moins. **Vérifié** : construction 0 erreur, `test_openapi gulliver` passé, `test_metal` tous contrôles passés,
  `atelier_eleve verifier` inchangé (6,97·10⁻⁷ / 1,1·10⁻⁵ / 1,26·10⁻¹²), contrôle d'intégrité silencieux aux trois
  passages, même classement aux trois. **Prochain pas** : l'**attention tête par tête sur le GPU**, maintenant
  seule candidate et chiffrée des deux côtés (31,9 % du temps du processeur, ~30 % de place libre sur le GPU au
  même instant). Il y faut un **softmax causal en Metal**, qui n'existe nulle part dans le projet, et dont l'`exp`
  ne rendra pas le dernier bit de `std::exp` — le critère de justesse du chantier n'étant plus le bit mais la
  validation (perte à 0,0001 et accord à 0,03 point près), c'est jouable ; commencer par un pas 0 qui mesure, sur
  les formes réelles (T × T × hd par tête), ce que MPS donne contre les 143 GFLOP/s du processeur.

- **2026-12-08 : Gulliver 9.0.1 — le minorant corrige la conclusion de l'entrée suivante : le GPU n'est pas
  saturé.** L'entrée d'en dessous concluait, sur le chiffre de 91,7 %, que le GPU était devenu le goulot, et
  révisait l'ordre du chantier en conséquence. Ce chiffre est un **majorant** : `gpu_milliseconds()` rend
  l'intervalle du **premier** tampon de commandes envoyé au bout du **dernier** d'une passe, et le compteur de
  produits ajouté dans la même séance montre qu'une passe en envoie **3,04** en moyenne (44 820 produits pour
  14 720 passes) — entre deux tampons, le GPU attend que le processeur encode la suite, et ce trou était compté
  comme du calcul. Un **minorant** a donc été écrit (`gpu_busy_milliseconds()`, dix lignes de Swift : la somme des
  durées de chaque tampon), et il dit tout autre chose : **le GPU est occupé entre 62,0 % et 91,7 %** (deux
  passages : minorant 62,7 % puis 62,0 %, majorant 91,7 % puis 91,5 %), donc **il chôme vraisemblablement près du
  tiers du temps**. L'ordre révisé de l'entrée suivante est donc **annulé**, et la feuille de route corrigée :
  (1) l'**attention tête par tête** redevient la candidate n° 1 — 31,9 % du temps du processeur, et le GPU a la
  place de la prendre ; il faut toujours un softmax causal en Metal, qui n'existe nulle part, mais le critère de
  justesse n'est plus le bit ; (2) **gisement neuf : les trous intérieurs des passes, ~29 % du pas**, où le GPU
  attend le processeur — les réduire, c'est grouper les envois, sans un noyau Metal de plus, ce que l'étape 10 a
  montré payant ; (3) la demi-précision passe après, puisqu'elle vaut sur un GPU saturé ; (4) le travail
  élémentaire en dernier. **Vérifié** : construction 0 erreur, `test_openapi gulliver` passé, `test_metal` tous
  contrôles passés (dont les pas non alignés, 7 à 9·10⁻⁸), `atelier_eleve verifier` inchangé (pire écart relatif
  6,97·10⁻⁷ sur le token choisi, 1,1·10⁻⁵ sur la distribution du maître, 1,26·10⁻¹² sur le mélange). Les
  compteurs ne tournent que sous `ATELIER_PROFIL=1` : aucune mesure de vitesse n'appelle rien de plus.
  **Prochain pas** : trancher entre les deux gisements par la mesure, et non par le raisonnement — le groupement
  des envois est sans risque de justesse et sans noyau neuf, l'attention tête par tête pèse trois fois plus ;
  commencer par chiffrer où sont les 29 % de trous (quelle passe, quel site d'appel), ce que le relevé ne dit pas
  encore. **La leçon, pour la troisième fois de ce chantier** (étapes 0, 8, et ici) : une conclusion tirée d'une
  seule borne a été écrite, commitée, et corrigée une heure plus tard ; un encadrement coûte dix lignes.

- **2026-12-08 : chantier X9, le relevé qui renverse l'étape suivante — le GPU est devenu le goulot.** Avant
  d'écrire une ligne pour l'attention tête par tête (ce que la feuille de route donnait comme prochaine étape),
  un relevé a été pris sur huit pas, machine calme (charge 1,4), dans les deux modes. **L'attention tête par tête
  pèse 31,9 % du pas** avec le pipeline actif (4,592 s à l'aller, 5,387 s au retour sur 31,23 s), et non les
  « ~13 % » de la feuille de route : le chiffre datait d'avant le pipeline, qui a rogné tout le reste et l'a
  laissée en place. Elle est donc bien le plus gros poste du processeur. **Mais le GPU calcule déjà 91,7 % du
  temps** (28,65 s sur 31,23 s, 14 720 passes de 1,946 ms ; un **majorant**, les trous d'une même passe y étant
  comptés) : lui confier l'attention allongerait la file de celui qui est devenu le goulot, et la règle de
  l'étape 8 — « un calcul va au calculateur libre, pas au plus rapide » — désigne maintenant le **processeur**
  comme le libre. **Ordre révisé** (consigné dans la feuille de route) : (1) la **demi-précision**, qui réduit le
  travail du GPU au lieu de lui en donner, par un pas 0 qui mesure le gain `__fp16`/`bfloat16` sur les formes
  réelles et ce que la justesse coûte ; (2) l'**occupation réelle du GPU**, à chiffrer par un **minorant** avant
  de conclure à la saturation — tout l'ordre en dépend, et l'étape 11 avait déjà prévu cette mesure comme
  pouvant refermer un plan ; (3) l'attention tête par tête, conditionnée au point 2 ; (4) le travail élémentaire
  restant (2,70 s, 5,6 %) en dernier. **Prochain pas** : le minorant de l'occupation du GPU (point 2), qui décide
  des points 1 et 3 ; sans lui, la demi-précision se justifierait par un majorant, ce qui est la faute même que
  les étapes 0 et 8 ont payée deux fois.

- **2026-12-08 : Gulliver 9.0.0 — retour à « Pseudalis », étape 7 sur 7 : le chantier est clos.** Le module
  d'anonymisation de documents a repris son nom, rendu partout : code, fichiers, routes, en-têtes, page, sels,
  dossier de données, documents, commentaires. Cette dernière étape a ramassé les résidus des six premières —
  cinq phrases devenues « Pseudalis (ex-Pseudalis) », la dernière ligne du sommaire du blog, et **quinze
  « Anonymisation » majuscules en anglais** qu'un tri mené sur la prose française ne pouvait pas voir : deux
  messages de construction, un commentaire de script, et surtout le README du module, qui décrit le **programme
  Windows de l'original** (13 mentions du nom du produit ; chez Cydral tout s'appelle Pseudalis, vérifié sur la
  branche `original` ; avec les 41 de l'étape 6, **54 mentions rendues**, et le fichier compte de nouveau
  exactement 17 lignes citant Pseudalis, comme avant le 3 décembre). Puis **la version 9.0.0** (`bump_version
  major`) : le numéro est majeur parce que cinq choses visibles de l'extérieur ont changé — les adresses
  (`/pseudalis/`), les en-têtes (`X-Pseudalis-*`), le champ d'état et le code d'erreur, le dossier de données,
  les sels des pseudonymes. Sa section des notes de version dit aussi **ce qui est perdu** : un pseudonyme
  calculé du 3 au 8 décembre n'est pas retrouvable (sans conséquence ici, base et coffre vides, vérifié), et un
  retour en arrière se ferait par le dossier, non par le binaire. Documents datés : les deux tableaux de
  différences (avec une ligne neuve pour le retour du nom), le manuel et l'ANSSI. **Épisode 88 du blog**, « Le
  nom qu'on avait décroché », qui dit d'où venait l'erreur (la demande portait sur les variables) et ce que le
  retour a coûté. **Vérifié** : construction 0 erreur ; `test_openapi gulliver` passé ; passerelle 7 sur 7 ;
  les six `test_pseudalis_*` au vert ; test complet **0 échec (137 PASS, 2 SKIP, 41 étapes de module**, dont
  `pseudalis folder migration` PASS**)** ; banc de la page **code 0, 163 contrôles** ; sommaire du carnet JSON
  valide, 0 chemin manquant ; liens des documents touchés vérifiés (2 morts dans le README du module, tous deux
  préexistants, vers des fichiers de l'original que le fork a retirés). **Prochain pas** : la feuille de route,
  partie 5, chantier X9 là où il en était — l'**attention tête par tête** (~13 % du temps du pas, 143 GFLOP/s,
  dans une région parallèle à restructurer) et l'**entraînement en demi-précision** ; le travail élémentaire
  restant (3,4 s, 5,6 %) demande des noyaux Metal partagés avec le moteur et menace le critère de justesse au
  bit : à faire en dernier.

- **2026-12-08 : retour à « Pseudalis », étape 6 sur 7 — les documents et les commentaires.**
  `docs/anonymisation/` → `docs/pseudalis/` (`git mv`), et la prose reprend le nom partout où le mot nommait le
  module : **140 occurrences dans 66 fichiers de code**, le README de Pseudalis, CLAUDE.md, le mémo, le manuel,
  l'ANSSI, les deux tableaux, le guide, la fiche du premier jour, le `Readme.md`, le sommaire du carnet. Dans les
  commentaires, aucune des soixante-huit formes « de l'anonymisation » n'était un nom commun ; dans les
  documents, si, et un filtre les a gardées (« de documents », « des documents », « d'un texte »), chaque
  exception relue. **Trois erreurs du 3 décembre corrigées** : le README du module décrivait **l'original** avec
  des chemins et des noms de programmes Windows réécrits à tort (`dlib/dlib/external/anonymisation`,
  `anonymisation.exe`, `anonymisation-setup.exe`… alors que chez Cydral tout s'appelle `pseudalis`, vérifié sur la
  branche `original`) : 41 occurrences rétablies ; et un commentaire CMake annonçait des cibles « anonymisation »,
  faux depuis l'étape 2. **Une faute de ma part, rattrapée** : mon remplacement a débordé sur `logs/` (`grep -rl`
  ne préfixe pas par `./` ici, donc mon exclusion n'a rien exclu) et a rendu absurde une entrée du journal du
  3 décembre ; les trois fichiers ont été restaurés depuis le dernier commit. L'historique garde donc des chemins
  `docs/anonymisation/`, et c'est juste : une entrée datée décrit son jour. `fusion-plan.md` a aussi été restauré
  après modification à tort. **Vérifié** : construction 0 erreur ; `test_openapi gulliver` passé ; passerelle 7
  sur 7 ; test complet **0 échec (137 PASS, 2 SKIP, 41 étapes de module)** ; banc de la page code 0 ; **sommaire
  du carnet : JSON valide, 0 chemin manquant** ; liens Markdown passés au script — les 18 signalés sont tous
  préexistants. La liste de ce qui garde son nom est au journal, pour qu'un relecteur en juge. **Prochain pas** :
  étape 7, la dernière — version, notes de version, et l'épisode du blog qui raconte le retour et dit d'où venait
  l'erreur.

- **2026-12-08 : retour à « Pseudalis », étape 5 sur 7 — le dossier de données, qui se migre tout seul.** Les
  données vivent dans `pseudalis/` sous `GULLIVER_HOME`, base `db/pseudalis.db`. **Le plan réservait cette étape à
  l'accord de l'humain** parce qu'il fallait arrêter son service, renommer à la main, relancer : une **migration au
  démarrage** supprime ce besoin, comme la décision C de l'étape 4 l'avait fait pour la clé maîtresse. Trois
  gardes : le nouveau dossier n'existe pas, l'ancien existe, le renommage réussit — sinon rien n'est touché et le
  journal le dit ; `rename` est atomique sur un même volume, et échoue sans rien faire sur deux. **Un défaut de
  données trouvé en éprouvant la migration sur une copie du vrai dossier** : il porte les fichiers **`-shm` et
  `-wal`** de SQLite, et la migration ne renommait que `.db` — le service aurait ouvert une base neuve et le WAL
  orphelin aurait emporté les dernières écritures. Les trois fichiers migrent désormais ensemble ; un test fabriqué
  ne l'aurait pas montré. **Deux restes de l'étape 3** trouvés par la même voie : `"product":"Anonymisation"` rendu
  par `/pseudalis/v1/info`, et deux messages d'erreur de l'interface qui nommaient le module sans contenir
  l'adresse ni l'en-tête. **Vérifié** : construction sans erreur ni avertissement ; une **étape de test neuve**
  (« pseudalis folder migration ») joue le scénario en vrai et contrôle l'empreinte de la base ; la migration jouée
  sur une copie du vrai dossier ; test complet **0 échec, 137 PASS, 2 SKIP, 41 étapes de module** ; banc de la page
  code 0 ; passerelle 7 sur 7. **Le vrai dossier de l'humain n'a pas été touché** : il se migrera à son prochain
  démarrage. **Prochain pas** : étape 6, les documents — `docs/anonymisation/` → `docs/pseudalis/`, le guide, le
  README du module (46 occurrences), le sommaire du carnet, et **les commentaires français du code** où le mot
  nomme le module (une cinquantaine, laissés par les étapes 1 à 5 : même travail de prose, même règle de tri).

- **2026-12-08 : retour à « Pseudalis », étape 4 sur 7 — les sels, les signatures et les marques.** Les quatre
  valeurs qui portaient le nom reprennent leur chaîne au caractère près (`"Pseudalis key derivation 1"`,
  `"pseudalis.pictures"`, `PSDK1`, `PSDV1`) ; celles qui portaient « dlib », passées à « gulliver.anonymisation »
  par la 8.1.0, prennent la forme « pseudalis » **et non celle de dlib** (`"pseudalis.v1|"`, `/Pseudalis`,
  `/PsdF…`, `rIdPseudalis`, propriétés Office) : le fork a retiré dlib du dépôt, nommer une dépendance disparue
  serait faux — c'est un **choix**, écrit comme tel dans le plan, contestable par la session suivante.
  **Mon relevé de départ comptait six valeurs ; il y en a vingt-sept** : une note de version (8.1.0) mentionnait
  les marques écrites dans les documents, que j'avais manquées. **Le plan du chantier se trompait aussi** en
  disant « rien n'est chiffré, donc rien à ménager » : `load_master_key` n'acceptait qu'une signature, et la clé
  maîtresse du dossier de l'humain porte `GANK1` — le module ne se serait plus ouvert au démarrage suivant. D'où
  la lecture **des deux** signatures (clé maîtresse, blobs scellés, catalogue PDF, marques OOXML), l'écriture de
  la seule nouvelle, et la réécriture d'une clé marquée `GANK1`. **Quatre longueurs en dur**
  (`compare(0, 22, …)`, `compare(0, 28, …)`) auraient rendu le code **aveugle à sa propre marque** sans erreur de
  compilation : elles ont disparu dans `privacy_impl::marks`. Le test du coffre, qui n'éprouvait qu'une signature,
  en éprouve deux. **À signaler** : lancer `test_pseudalis_crypto` sur le vrai dossier de clés a **migré la clé
  maîtresse** de l'humain vers `PSDK1` — ce que le code doit faire, aucun octet de clé changé, et la preuve de la
  compatibilité sur la vraie donnée ; aucun service ne tournait. **Vérifié** : construction sans erreur ni
  avertissement ; **le juge montre 28 fichiers sur 28 qui diffèrent** avant/après (critère **inversé** : un sel
  qui compte doit changer les sorties, et « 0 différence contre une référence refaite » ne prouvait rien) ; les six
  tests du module au vert, `test_pseudalis_outils` et `test_pseudalis_modeles` **inchangés** (témoins de
  non-débordement) ; test complet **0 échec, 136 PASS, 2 SKIP, 41 étapes de module** ; nouvelle référence du juge
  posée (0 différence), anciennes gardées sous leur époque. **Prochain pas** : étape 5, le dossier de données
  `anonymisation/` sous `GULLIVER_HOME` → `pseudalis/`, avec sa base et le message de journal qui le nomme. Le plan du
  chantier **réservait cette étape à l'accord de l'humain** parce que son service tourne ; j'avais aussi écrit
  qu'une « question 2.3 » restait ouverte — **elle n'existe pas dans le plan**, c'est une référence venue d'un
  résumé de contexte, et non du document.

- **2026-12-08 : retour à « Pseudalis », étape 3 sur 7 — les routes, les en-têtes et la page.** Tout ce que le
  module montre à l'extérieur reprend son nom : l'adresse `/pseudalis/` (un seul point la fixe, mais le dossier
  `bin/web/pseudalis` que la construction remplit **fait** cette adresse, la page étant montée à la racine : les
  deux changent ensemble), la route d'état `GET /gulliver/v1/pseudalis`, le champ JSON `pseudalis` des réponses,
  le code d'erreur `pseudalis_unavailable`, la raison « Pseudalis is not opened… », les en-têtes `X-Pseudalis-*`
  (exposition CORS comprise), les fichiers produits (`.pseudalis-…part`, `pseudalis-key-….json`), et le nom
  affiché — titres, marque, sélecteur « Gulliver | Pseudalis », classe CSS, `PSEUDALIS_TEXTS`, clé de thème, et
  trente phrases relues une par une. **Quatre défauts trouvés et corrigés** : la longueur du préfixe des fichiers
  temporaires écrite **en dur** (`compare(0, 15, …)` : `.pseudalis-` fait onze caractères, un renommage mécanique
  aurait donné un filtre aveugle, et un fichier en cours d'écriture pris pour un document) ; la clé de thème lue
  et écrite à **deux** endroits ; la variable `GULLIVER_TEST_NO_ANONYMISATION` manquée à l'étape 1 ; et la page de
  l'interface du module qui annonçait un certificat **inexistant** (`anonymisation-authority.crt` au lieu de
  `gulliver-authority.crt`). **Ma première relecture du plan s'était trompée** en jugeant les textes de `i18n.js`
  « nom commun » : un moteur, une base de données et une ouverture réseau appartiennent au programme ; les sept
  phrases ont été reprises, le genre avec. **Vérifié** : construction sans erreur ni avertissement, `test_openapi
  gulliver` tous contrôles passés (296 références), `node --test cloudflare/test/` **7 sur 7** (le contre-exemple
  passé de `/anonymisationx` à `/pseudalisx`), six tests du module au vert, banc de la page code 0 sur
  163 contrôles, test complet **0 échec, 136 PASS, 2 SKIP, 41 étapes de module**. Le premier passage du test
  complet avait échoué pour la bonne raison : le script du module interrogeait encore l'ancienne adresse — la
  moitié de contrat que le plan annonçait comme le risque de l'étape. **Prochain pas** : étape 4, les sels et les
  signatures (`"Pseudalis key derivation 1"`, `"pseudalis.pictures"`, `PSDV1`, le marqueur
  `GulliverAnonymisationLayout` des PDF produits), vérifiés par le juge contre une référence refaite.

- **2026-12-08 : retour à « Pseudalis », étape 2 sur 7 — les fichiers, les dossiers et les cibles.**
  `gulliver/anonymisation/` est devenu `gulliver/pseudalis/`, `host/anonymisation.{h,cpp}` →
  `host/pseudalis.{h,cpp}`, les six tests et les deux outils renommés, les huit images renommées, les dix cibles
  CMake et les deux fonctions CMake renommées, et la bibliothèque est **`lib/libgulliver-pseudalis.dylib`**.
  **117 déplacements par `git mv`, 0 fichier supprimé puis recréé** : l'historique suit. **Trois chemins ne se
  voyaient pas** : `${CMAKE_CURRENT_SOURCE_DIR}/anonymisation` (la génération CMake a échoué dessus),
  `bump_version` qui cherchait `/anonymisation/web/openapi.json` (sans erreur de compilation), et
  `macos/site-docs/sommaire.json` qui nommait deux documents du module. **Vérifié** : construction sans erreur ni
  avertissement, `nm -u` donne les mêmes 139 symboles indéfinis qu'avant, six tests au vert, test complet 0 échec
  sur 136 contrôles avec ses **41** étapes de module (compte relu : un script qui ne trouve pas son binaire peut
  sauter une étape), banc de la page code 0. **Prochain pas** : étape 3, les routes, les en-têtes et la page
  (`/anonymisation/` → `/pseudalis/`, `X-Anonymisation-*`, le code d'API `anonymisation_unavailable`, le dossier
  de copie `bin/web/anonymisation`, les deux `openapi.json`, et `node --test cloudflare/test/`).

- **2026-12-08 : retour à « Pseudalis », étape 1 sur 7 — les identifiants du code.** Accord de l'humain pour
  reprendre le chantier (sujet 1.5, plan `logs/plan-retour-pseudalis.md`, auquel s'ajoute le plan opérationnel de
  l'étape et ses trois relectures). Changés : les gardes d'en-tête, les variables CMake et d'environnement
  (`PSEUDALIS_TEST_PORT`, `GULLIVER_PSEUDALIS_ENGINE`, `PSEUDALIS_MODELS_HEADER`…), les macros, l'espace de noms
  `gulliver::pseudalis`, les classes `pseudalis_host` et `pseudalis_client`, les membres et l'accesseur
  `service::pseudalis()` (« pseudaliser » n'est pas un mot). **Non changés, et c'est voulu** : les cibles et les
  fichiers (étape 2), les routes et en-têtes (étape 3), le marqueur `GulliverAnonymisationLayout` écrit dans les
  PDF produits (étape 4, avec les sels : le changer rendrait méconnaissables les PDF déjà produits), les mentions
  historiques et le mot comme nom commun. L'étape laisse donc un état volontairement bâtard — la classe
  `pseudalis_host` vit dans `host/anonymisation.h` — qui compile et passe tout. **Deux pièges** : le cache CMake
  gardait les entrées `PSEUDALIS_*` de l'époque Pseudalis et pointait vers l'ancien chemin (purge par
  `cmake -U "PSEUDALIS_*"`, à prévoir aux étapes suivantes) ; et 62 usages non qualifiés `anonymisation::` que
  seule la compilation a révélés. **Vérifié** : construction sans erreur ni avertissement, les six tests du module
  au vert, test complet de Gulliver 0 échec sur 136 contrôles (41 étapes du module comprises). **Prochain pas** :
  étape 2, les fichiers, les dossiers et les cibles (`git mv`).

- **2026-12-08 : Gulliver 8.11.2 — la corbeille du GPU qu'on ne vidait jamais.** Les fonctions de
  `metal_device.swift` appelées depuis le C++ fabriquaient des objets de Metal et de MPS **sans jamais ouvrir de
  pool d'autorelease** : ces objets sont relâchés au prochain vidage du pool du fil, et un programme qui part d'un
  `main()` C++ n'en ouvre aucun. Ils s'empilaient donc jusqu'à la fin. **L'entraîneur perdait 161 Mo par pas**
  (11 915 Mo au premier, 18 214 au quarantième) : les 570 pas demandaient plus que les 64 Go de la machine, et le
  système tuait le programme — ce qu'il fait sans laisser de rapport, d'où les **trois morts muettes** attribuées à
  tort à une cause extérieure. **Et le moteur du service fuyait de même, ce que personne n'avait mesuré** : environ
  **5 Mo par millier de tokens lus** sur le GPU (1 106 → 1 733 Mo sur une perplexité de 115 000 tokens) ; un
  service laissé ouvert grossissait sans fin. Correction : le corps des **sept** fonctions `@_cdecl` qui fabriquent
  un objet est enfermé dans un `autoreleasepool` ; celles qui n'appellent que des méthodes d'un encodeur déjà
  ouvert (`bind`, `args`, `groups`, `grid`), les plus appelées de tout le moteur, n'en portent pas. **Après** :
  entraîneur plat (8 790 → 8 979 Mo, stable dès le pas 30), moteur qui revient à 1 035 Mo. **Justesse intacte** :
  40 pas identiques chiffre pour chiffre, perplexité identique (25,4026 ± 0,3299) en mesures alternées avec le
  binaire d'avant, reconstruit pour l'occasion. Piste écartée en route : `MetalCommands.sent`, qui n'est jamais
  vidé mais meurt à chaque `cmd_.reset()`. Plan et relectures : `logs/plan-fuite-autorelease.md`.

- **2026-12-08 : le chantier X9 validé par un entraînement complet, et une affirmation du projet corrigée.** Les
  onze étapes du chantier avaient comparé **dix pas** ; l'entraînement entier (570 pas, 285 par époque) a été
  refait à l'identique de l'élève 4 et comparé pas par pas à la trace du binaire **8.6.0** d'avant le chantier.
  **Les deux trajectoires divergent dès le pas 14** : les contrôles s'arrêtaient quatre pas trop tôt, et 458 pas
  sur 570 finissent par différer. **Trois témoins ont isolé la cause** : `ATELIER_GPU=0` redonne trente pas
  **identiques** (le chemin processeur est intact), tandis que `ATELIER_PIPELINE=0` et `ATELIER_NORME_SEQ=1`
  divergent aux **mêmes** chiffres — le pipeline et la norme par blocs sont **innocents**, et donc **confirmés**
  « sans déplacer un bit ». Les trois variantes GPU étant identiques entre elles — et deux entraînements lancés à 47 minutes d'écart
  donnant les mêmes chiffres sur 251 pas —, le GPU est déterministe, même d'une séance à l'autre : la
  cause est que **MPS ne somme pas dans le même ordre qu'Accelerate**, et le critère « identique chiffre pour
  chiffre » était intenable dès l'étape 1. **Ce qui tient, et c'est le critère de la feuille de route** : le
  résultat : onze validations intermédiaires à **0,0001** de perte et **0,02 point** d'accord près, dernier pas
  0,9834 / 78,09 % contre 0,9838 / 78,14 %. Corrigé en conséquence : feuille de route (section « La validation du
  chantier »), mémo, notes pour l'auteur (changement 75), tableau des différences (sept formules ramenées à ce
  qui avait été vérifié). **Corroboration non cherchée** : ×2,77 de vitesse sur 570 pas, à 2 % du ×2,82 annoncé.
  **La mesure finale sur 239 leçons est arrivée au quatrième passage**, sur le binaire dont la fuite de mémoire
  est corrigée (entrée ci-dessus) : **1,4014 / 66,20 %** contre **1,4014 / 66,22 %** à la référence — perte
  identique au dix-millième, accord à 0,02 point. Avec elle, les **treize** validations s'écartent au plus de
  0,0001 de perte et 0,03 point d'accord : **la validation du chantier X9 est complète, son critère est atteint**.
  Les trois premiers passages avaient été tués faute de mémoire, non « par un signal venu de l'extérieur du Mac »
  comme on l'avait écrit. **Sujet 1.11 clos le 2026-12-08** : l'attente *jusqu'à* la
  condition (au lieu de 2 500 ms fixes) a tenu quatre passages de suite, dont un test complet de la page à
  163 contrôles.
- **2026-12-07 : le test de la page rend enfin 0 quand tout passe (1.10 clos).** `page_test.sh` rendait **1** en
  toutes circonstances : Chrome écrit une erreur de page pour **toute** réponse ≥ 400, et trois étapes font
  refuser une requête **exprès** (401 sans session, 401 sur un mot de passe faux, 422 sur un PDF scanné). La
  règle « lancer `page_test.sh` après tout changement de la page » ne disait donc plus rien. Une étape déclare
  maintenant ses refus voulus par `allow_status`, chacun par son code **et** son adresse ; les déclarations sont
  ramassées sur **tout** le scénario avant la première étape, parce que les erreurs arrivent du navigateur sans
  attendre l'étape qui les cause — un filtre « pendant cette étape » aurait été intermittent. **Vérifié par une
  épreuve négative d'abord** (refus non déclaré, mauvais code, bonne adresse, mauvaise adresse : 1, 1, 0, 1),
  puis par le test complet : **code de sortie 0**, 163 contrôles, 0 échec, les mêmes comptes qu'avant. Pas
  d'incrément de version (l'outil de test seul, comme 1.8). **Trouvé en passant, non corrigé (1.11)** : l'étape
  « stop a long answer » d'`actions` échoue une fois sur trois — elle attend 2 500 ms fixes avant de lire le
  titre du bouton, et perd cette course sous charge.
- **2026-12-07 : Gulliver 8.11.1 — plus aucune adresse réseau réelle dans le programme (1.6 clos).** **Décision
  de l'humain (« à nettoyer »)** : la fiche du port réseau de l'onglet Service donnait en exemple l'adresse réelle
  du MacBook Air ; elle décrit désormais la **forme** d'une adresse locale, sans désigner aucune machine. Une
  **seconde** occurrence trouvée au passage (la même adresse dans un jeu de données de `test_host.cpp`) est
  remplacée par une valeur d'exemple. Le critère et la convention viennent du plan de retrait déjà écrit, rien
  n'a été inventé. Il ne reste l'adresse que dans `.claude/settings.local.json`, **non suivi par git** donc jamais
  publié, et nécessaire aux accès `ssh` : laissé tel quel.
- **2026-12-07 : les pas non alignés sur 16 octets éprouvés — MPS les accepte (1.3 clos).** `test_metal` couvre
  désormais les quatre formes de transposition avec un pas décalé de 1 flottant (`rowBytes` multiples de 4 et non
  de 16) : **même justesse** qu'alignés, 7 à 9·10⁻⁸. **L'obstacle supposé de l'attention tête par tête est levé**
  (dernière piste de valeur du chantier X9, avec la demi-précision). Les cas sont permanents et placés **en
  dernier** dans le test : un refus d'une version future de macOS serait une assertion fatale, et mieux vaut
  perdre ce cas seul que les cent qui précèdent. **Non prouvé : la vitesse** — l'essai ne montre que
  l'acceptation et la justesse, sur 37×53×91 ; un pas non aligné peut coûter du débit, à mesurer le jour de
  l'étape sur ses vraies dimensions.
- **2026-12-07 : Gulliver 8.11.0 — le conseil marque les perplexités qui ne se comparent pas (1.9 clos).** Le
  moteur reconnaît en chargeant un modèle qu'il **partage ses clés et ses valeurs sur ses couches globales**
  (`cpu_runtime::description()`, compté sur les couches `v_from_k`), le banc le transmet par une ligne `kveq|id`,
  et le conseil marque la perplexité d'un « † », écrit la note qui en donne la raison, et le précise dans la
  phrase envoyée par mail (`"perplexity_comparable": false` dans le JSON). **Le choix qui rend ce pas sûr** : le
  marqueur voyage sur une **ligne nouvelle**, que `conseil_core` ignore quand elle est absente — sur les données
  d'avant, la sortie reste identique octet pour octet, et l'**égalité avec l'outil Python d'origine**, seule
  preuve du portage du banc, survit (« Markdown identique à Python » sur 49, 61, 74 et 68 lignes, **aucune
  fixture modifiée**). Cas 5 ajouté à `test_bench_conseil_md`, vérifié **échouant** sans le changement. Détection
  éprouvée sur trois modèles (8 couches pour le 12b, rien pour E4B ni Granite). **Reste ouvert, et c'est petit** :
  l'écart de MLX (1 734 avec le BOS forcé contre 2 938 et 2 881), 40 % plus bas sur une troisième implémentation
  du même partage.
- **2026-12-07 : la perplexité des Gemma 4 expliquée — Gulliver est juste, le chiffre est incomparable (1.9).**
  **Preuve que le moteur ne se trompe pas** : même texte, même fichier, Gulliver 36,63 contre **36,54** à
  llama.cpp pour E4B (0,2 %) et 386,05 contre **389,12** pour le 12b (0,8 %). **Cause trouvée, c'est une
  architecture** : les trois modèles aberrants **partagent K=V sur leurs couches globales** (pas d'`attn_v` aux
  couches 5, 11, 17, 23, 29, 35, 41, 47 du 12b), ce que Gulliver applique exactement comme il faut (copie avant
  la norme de K et la rotation, norme sans poids, jamais tournée) ; E2B et E4B ne le partagent pas et restent à
  36-70. Cela se paie en finesse de prédiction, pas en justesse (98 et 100 sur 100 à l'épreuve). **Cinq
  hypothèses tuées par la mesure** : le `<bos>`, la tokenisation (les trois Gemma donnent 21 861 tokens à
  l'identique), le vocabulaire (Gemma 3,46 octets par token contre 3,54 à Qwen : Qwen comprime *mieux*), le
  plafond des logits, le texte (392 sur de l'anglais). **Aucun fichier du programme touché.** Détail et preuves :
  [logs/plan-1-9-perplexite-gemma.md](plan-1-9-perplexite-gemma.md). **Prochain pas : le pas 4**, marquer dans le
  conseil les modèles qui partagent K=V (détection exacte : une couche sans `attn_v`) et dire que leur perplexité
  ne se compare pas — plan de codage à écrire avant d'y toucher.
- **2026-12-07 : sujet 1.8 clos, et l'enquête sur la perplexité de Gemma 4 (1.9) planifiée.** (1) Le contrôle du
  port réseau d'essai ajouté ce matin dans `relay_guard` attendait une réponse : un **autre** serveur tenant ce
  port y aurait répondu et le test l'aurait cru ouvert. Il lit maintenant le **journal du service avant toute
  attente** (`server: the network port N is in use or cannot be opened`) et nomme la cause en 0 s ; le cas
  « ouvert mais muet » a son propre message. Vérifié en provoquant le cas (port occupé par `nc`) et par le test
  complet, **0 échec**. Aucun changement du programme, donc pas d'incrément de version. (2) Plan de 1.9 écrit et
  relu trois fois : [logs/plan-1-9-perplexite-gemma.md](plan-1-9-perplexite-gemma.md). Il **écarte avec preuve**
  le `<bos>` manquant (`hf_tokenizer.h` l. 588 le force pour la famille `gemma4`) et un noyau de Gulliver (2 828
  processeur, 2 881 llama.cpp, 3 022 GPU : trois chemins concordants), et pose le fait à expliquer : **la
  perplexité monte avec la note de l'épreuve** (E2B 69,7 / 85-100 ; 26B-A4B 3 022 / 100-100), ce qui est
  impossible si le chiffre mesure ce qu'il prétend. **Prochain pas : le dump `GULLIVER_PPL_DUMP` sur E4B**, pour
  savoir si la perte est concentrée sur quelques positions (défaut de tokenisation) ou uniforme (le modèle prévoit
  vraiment mal ce texte, et seule la présentation du conseil est à revoir).
- **2026-12-07 : Gulliver 8.10.0, étape 11 pas 1 — les seize leçons d'un lot se chevauchent, +39,1 %, et le
  chantier X9 atteint ×2,82.** Les leçons d'un lot sont mathématiquement indépendantes et étaient traitées l'une
  après l'autre ; la préparation de la suivante (cibles et passe avant) tourne maintenant sur un second fil
  **pendant** que la passe arrière de la courante attend le GPU. **1 040,75 → 1 447,75 tokens/s** (quatre tours
  alternés, témoin `ATELIER_PIPELINE=0` ; le témoin ne varie que de 0,3 %, et le pire tour du pipeline dépasse de
  32 % son meilleur). **Justesse identique chiffre pour chiffre** — n'avancer que la passe avant la préserve sans
  précaution, puisqu'elle n'écrit rien dans l'accumulateur de gradients. Coût 1,5 Gio (12 498 → 14 061 Mio).
  **De bout en bout** : 8.6.1 contre 8.10.0 en alternance, **548,25 → 1 545, ×2,82**, sans chevauchement des
  plages, mêmes chiffres de perte, d'accord et de norme après onze étapes ; un entraînement complet passe
  d'environ 1 h 45 à une quarantaine de minutes. **Point ouvert de la 8.9.8 clos** : refait au repos, **+5,5 %**
  (982,5 → 1 036,75, B aux quatre tours) — écarter une mesure polluée avait sous-estimé le gain.
  **Ce qui reste du chantier X9** : l'attention tête par tête et la demi-précision, qui demandent des noyaux Metal
  dans un fichier partagé avec le moteur et menaceraient pour la première fois l'égalité au bit. **Validation faite sur une époque entière** (16 h 36) : 285 pas,
  4 560 leçons, avec et sans pipeline — les 285 lignes de perte, d'accord et de norme **identiques chiffre
  pour chiffre**, et les six validations intermédiaires aussi ; 31 min sans pipeline contre 21 avec. Deux entraînements **complets** (570 pas) ont été tentés avant et coupés tous deux vers 42 min (pas 567 puis 561) : ni plantage ni surveillant (`/build/macos-gulliver/bin/` est protégé), mais une limite de durée de l'environnement de la session, non contournée. **S'il veut la preuve des 570 pas** : lancer l'entraînement complet dans son Terminal (une quarantaine de minutes) et comparer l'empreinte à celle de l'élève 4, `dbdd1b14ded47d711cc650667a11628bb271e129de21eb2ba4f383148b521784`.

- **2026-12-07 : Gulliver 8.9.9, étape 11 pas 0 — le GPU n'est occupé qu'à 54,6 %, et le chantier change de
  nature.** L'instrument manquait depuis le début du chantier : Metal horodate chaque envoi, et l'atelier en
  additionne les durées (`ATELIER_PROFIL=1`). **Le GPU calcule 32,361 s sur 59,288 s, soit 54,6 %, et c'est un
  majorant** (les trous d'une même passe y sont comptés), en 18 400 passes de 1,759 ms ; le processeur **attend
  23,949 s, 40,4 % du pas**, et travaille donc 35,3 s. Si les deux se recouvraient, le pas prendrait 35,3 s au lieu
  de 59,3 : **×1,68**, la borne de l'espoir. **Ce que ça ferme** : porter davantage de calcul sur le GPU n'est plus
  le sujet, et l'attention tête par tête (17,5 %) n'est plus la cible qu'elle paraissait. **Ce que ça ouvre** : le
  pas 1, le pipeline des leçons — recouvrir la passe avant de la leçon suivante avec la passe arrière de la
  courante, les 16 leçons d'un lot n'ayant aucune dépendance entre elles. Justesse identique chiffre pour chiffre
  (`verifier` : 6,97e-07, 1,1e-05, 0, 1,26e-12 ; dix pas : `loss 1.7901, agreement 60.80 %, gradient norm 7.836`) ;
  l'instrument ne coûte rien (1 042 tokens/s avec lui). **Suite immédiate : le pas 1.** Mesure refaite à faire
  aussi pour la 8.9.8, machine maintenant calme (`bash build/x9/mesure10.sh`).

- **2026-12-07 : plan de l'étape 11 du chantier X9 écrit, le pipeline des leçons** (`logs/plan-x9-entraineur-gpu.md`,
  relu trois fois). Écrit **sans compiler ni mesurer** : l'agent hebdomadaire tourne depuis 8 h (`bench_hebdo.sh`,
  6 modèles sur 56 à 10 h 45, donc jusqu'au milieu de la nuit), et toute compilation fausserait son classement de
  la semaine. Ce que le plan établit : le relevé dit que le processeur **attend le GPU 24,243 s sur 61,219 s,
  39,6 % du pas**, et que les 16 leçons d'un lot, **mathématiquement indépendantes**, sont pourtant traitées l'une
  après l'autre (`eleve.cpp` l. 1757 à 1777). Conception retenue sur trois : ne recouvrir que la **passe avant** de
  la leçon suivante, parce qu'elle n'écrit rien dans `d.all` — la justesse au bit reste **intacte**, là où deux
  accumulateurs la perdraient en réassociant la somme des 16 leçons. **Le plan commence par une mesure qui peut le
  refermer** : l'occupation réelle du GPU, par `GPUStartTime`/`GPUEndTime` de chaque envoi Metal ; à plus de 90 %
  d'occupation l'étape s'arrête là, comme la 9. Vérifié par lecture avant d'écrire : `begin()` rend un objet
  `commands` neuf, donc deux leçons peuvent chacune tenir la sienne (pas de pas 1 bis) ; `cmd_` (l. 535) passe au
  jeu comme les tableaux. **Rien n'est codé** : le pas 0 attend la fin de l'hebdo.

- **2026-12-07 : Gulliver 8.9.8, chantier X9 étape 10 (pas 0 et pas 1) — le travail élémentaire chiffré, et un recalcul supprimé.** Six compteurs nouveaux : le travail qui n'est ni produit de matrices ni attente pèse **5,123 s sur 60,8, soit 8,4 %**. Le poste le plus lourd n'était pas celui qu'on visait : c'est le **recalcul** de `s = silu(g)·u` par la passe arrière, **1,724 s, 2,4 fois le même calcul à l'aller** (au retour `g` et `u` arrivent froids de la garde, 184 Mo). `s` est donc **gardé** dans la garde de sa couche : aucun noyau Metal, justesse identique chiffre pour chiffre, 92 Mo de plus, et l'astuce de parité des tampons de l'étape 7 **disparaît** — une optimisation qui simplifie le code. **Vitesse indiquée, pas établie** : A 982/968/969/958 (969,25), B 1000/**703**/1013/992 — le 703 est une perturbation, la machine n'était pas calme (Unity à 262 %, charge 4,0 → 6,2). Les trois tours valides donnent ~1 002, soit +3,3 %, concordant avec les 2,8 % du relevé. **À refaire sur machine calme avant d'être affiché comme un résultat** (point ouvert ci-dessous). Reste du travail élémentaire : 3,4 s (5,6 %), qui demanderait des noyaux Metal dans un fichier partagé avec le moteur et menacerait le critère de justesse au bit.
- **2026-12-07 : Gulliver 8.9.7, chantier X9 étape 9 — un résultat négatif, et il désigne la suite.** Partager un produit entre les deux calculateurs **perd** (par lignes : 1,4 à 3,5 % de moins, balayage de la part ; par produit entier : 994,5 contre 986,25, séries chevauchantes). Code retiré. Trois explications écartées par la mesure : la latence d'un envoi (**une liste vide coûte 0,015 ms**, trente fois moins que l'hypothèse), la bande passante (26 Go/s sur 258), et le budget partagé de la puce (**3 213 GF/s à deux contre 1 824 au meilleur seul, ×1,76** : la concurrence s'additionne très bien). La vraie raison : le GPU fait les **deux** produits de la porte et de la montée en un seul envoi à **2 324 GF/s**, contre 1 662 sur un produit isolé — lui en retirer un ralentit celui qui reste. **Grouper fait gagner, partager fait perdre.** D'où l'étape 10 : porter les opérations élémentaires (porte SiLU et sa dérivée) pour que `porte, montée → SiLU → descente` ne fasse qu'un envoi. Au passage, le banc des formes est à prendre avec des pincettes : à cinq essais il a donné ×1,72 puis ×0,71 pour **deux cas de dimensions identiques**, et c'est lui qui a fondé l'étape 0 ; ses deux mesures nouvelles (latence, les deux ensemble) restent dans le banc.
- **2026-12-07 : le chantier X9 remesuré de bout en bout après l'étape 8 — ×1,84, et toujours pas un chiffre changé.** Le binaire d'avant le chantier (8.6.1) contre le 8.9.6, quatre tours alternés dans la même séance : A 550/549/541/539 (544,75), B 1008/997/998/1004 (**1 001,75**) — **+83,9 %**, sans chevauchement, et les dix premiers pas **identiques chiffre pour chiffre entre les deux**. Le ×1,51 d'hier portait encore sur le 8.9.5 ; y ajouter les +22,9 % de l'étape 8 aurait été une chaîne de rapports. Les deux concordent : +21,9 % de bout en bout pour une étape mesurée à +22,9 % seule. Chiffre reporté dans le bilan des notes pour l'auteur, le tableau des différences, la feuille de route, le mémo du portage (qui annonçait encore 755 tokens/s et deux témoins : ils sont quatre) et les sujets ouverts. Épisode 83 du blog écrit, « le calcul donné au plus lent ».
- **2026-12-07 : Gulliver 8.9.6, chantier X9 étape 8 faite — confier au GPU un calcul où il perd, +22,9 %.** Les quatre gradients de poids de l'attention (`dW_o`, `dW_q`, `dW_k`, `dW_v`) partent au GPU et y sont laissés en vol, alors que le GPU y est **15 % plus lent** qu'Accelerate ; le processeur enchaîne sur `dO` et les trois `dxn`, le chemin critique. Les quatre projections de l'aller restent sur le processeur, puisqu'on les attend. Quatre tours alternés, témoin `ATELIER_ATTN_DW=0` : A 812/758/821/803 (798,5), B 943/995/992/997 (**981,75**), sans chevauchement ; justesse identique chiffre pour chiffre, `verifier` inchangé. **Ce que l'étape apprend vaut plus que ses 23 %** : l'étape 0 avait écarté l'attention du GPU sur une mesure juste mais une hypothèse muette — que le temps du GPU est du temps pris au processeur. Depuis le recouvrement, c'est faux pour tout résultat que personne n'attend : un calcul doit aller au calculateur **libre**, pas au rapide. Le plan annonçait 5 à 7 % : son estimation déduisait la part des quatre gradients d'un relevé pris **avant** le passage du MLP au GPU. Un relevé périmé ne vaut pas une mesure.
- **2026-12-07 : le chantier X9 vérifié de bout en bout — ×1,51, et pas un chiffre changé.** Les gains avaient tous été mesurés d'une étape à la suivante, chacun dans sa séance ; mis bout à bout ils annonçaient ×1,49, ce qui est une chaîne de rapports et non une mesure. Le binaire d'avant le chantier (8.6.1), gardé exprès, a été mesuré **en alternance avec le 8.9.5 dans la même séance** : A 542/544/542/535, B 823/813/810/822 — **540,75 → 817 tokens/s, +51,1 %**, sans chevauchement. Et perte, accord et norme des gradients au dixième pas sont **identiques chiffre pour chiffre entre les deux binaires** : sept étapes, quatre blocs portés sur le GPU, une réduction réécrite, quatre calculs laissés en vol, et le modèle appris n'a pas bougé d'un chiffre. Les documents portent désormais ce chiffre vérifié.
- **2026-12-07 : Gulliver 8.9.5, chantier X9 étape 7 finie — le recouvrement entier, +10,4 % ; le chantier est à ×1,49.** `dW_down` part en vol comme les trois autres gradients de poids ; `da` et `s`, qu'il lit encore quand la couche suivante les réécrirait, existent en **deux exemplaires employés à tour de rôle** selon la parité de la couche (4,9 Mo ; la passe avant emploie le jeu 0, elle attend tout de suite). **Quatre tours alternés** (témoin `ATELIER_RECOUVRE=0` couvrant les quatre gradients) : A 738/743/742/725, B 801/830/806/819 — **+10,45 %** sans chevauchement ; le pas 3 seul valait +7,65 %, donc ce pas ajoute ~2,8 points (différence entre deux séances : indication, pas preuve). **Justesse identique chiffre pour chiffre aux pas 1, 5 et 10** (trois pas éloignés : une erreur de parité ne se verrait peut-être pas au premier), `verifier` inchangé, test complet 0 échec. **Faux signal à retenir** : deux essais consécutifs sous charge 5,6 donnaient 618 contre 719, l'inverse de la vérité — troisième fois de la journée qu'une mesure non alternée mentait. **État du chantier : 547 → 814 tokens/s, ×1,49**, dont ~7 points sans déplacer un calcul et ~10 sans porter un produit de plus. **Prochaine sous-étape, au choix** : (a) le **pipeline des leçons** — les 15,7 s d'attente de la passe avant (20,1 % du pas) ne sont recouvrables que par lui, les 16 leçons d'un lot étant indépendantes ; coûte deux jeux de **tous** les tableaux (`z_` 160 Mo) et une accumulation de gradients concurrente ; (b) l'**attention tête par tête** (~13 %, 143 GFLOP/s, région parallèle à restructurer, demande d'éprouver les `rowBytes` non alignés) ; (c) l'**entraînement en demi-précision**, qui promet un facteur deux mais dont il faut prouver qu'il apprend la même chose. L'étape 5 (noyaux élémentaires) n'est toujours pas un préalable ; l'étape 6 (AdamW) reste annulée.
- **2026-12-07 : Gulliver 8.9.4, chantier X9 étape 7 (pas 2 et 3) — le processeur n'attend plus le GPU pour les gradients de poids, +7,7 %.** Le chemin critique est encodé et attendu le premier ; `dE`, `dW_gate` et `dW_up` partent ensuite **sans être attendus** (`envoyer_gpu()` → `commands::flush()`), et le processeur enchaîne sur l'attention de la couche. La file Metal étant sérielle, l'attente suivante les rattrape : l'attente décalée est gratuite. **Attente garantie en fin de `arriere()`**, posée **avant** la boucle qui accumule le gradient des embeddings sur le processeur — elle écrit dans la même zone que le `dE` du GPU, et une course y serait muette. **Quatre tours alternés** (témoin `ATELIER_RECOUVRE=0`) : A 752/750/760/732, B 810/812/789/812 — **+7,65 %**, sans chevauchement, justesse identique chiffre pour chiffre. **Le relevé par phase, pris seul, donnait 1,2 %** et une explication séduisante : deux séances différentes, 3 % de variabilité. **Règle : un relevé dit où le temps passe, jamais si un changement gagne** — seule la mesure alternée dans le même binaire en juge. **Prochaine sous-étape : pas 4**, dédoubler `da_` et `s_` (4,9 Mo) pour laisser `dW_down` en vol aussi (2,91 s, 3,7 % visés) ; c'est le seul endroit où une erreur donnerait un gradient silencieusement faux, d'où un pas séparé. L'état du chantier : **547 → 806 tokens/s, ×1,47**.
- **2026-12-07 : Gulliver 8.9.3, chantier X9 étape 4 quater — on sait où le processeur attend.** Les six endroits d'attente du GPU sont comptés séparément : **34,194 s, 43,8 % du pas**. Hors chemin critique (les gradients de poids, que rien ne lit avant la fin du lot) : **9,257 s, 11,9 %** — la moitié de `att:mlp ar1`, la moitié de `att:voc ar`, deux produits sur quatre de `att:mlp ar2`. Le plan annonçait 9,7 s et 12,4 % : juste, le calcul reposant sur l'égalité exacte des coûts (2·T·D·F pour les neuf produits du MLP) et des vitesses mesurées. **Les trois attentes de la passe avant (15,68 s, 20,1 %) ne sont pas recouvrables ainsi** : tout y est sur le chemin critique ; seul le pipeline des leçons les prendrait. **Décision : l'étape 7 est ouverte** (seuil d'abandon de 5 % franchi), plan relu trois fois dans `logs/plan-x9-entraineur-gpu.md`. **Prochaine sous-étape : 7, pas 3** — deux listes de commandes, le chemin critique soumis **le premier**, sans rien décaler : aucun gain attendu, c'est l'étape de sûreté qui prouve que deux listes se comportent comme une. À vérifier avant : que `metal_device::begin()` accepte deux listes vivantes sur le même fil (le moteur n'en ouvre jamais qu'une). **Le vrai risque de l'étape 7** : les tampons que les `dW` lisent (`da_`, `dg_`, `du_`, `s_`, `xn2`) sont ceux qu'on a mutualisés en 8.8.1 — le processeur les réécrit à la couche suivante, et un `dW` encore en vol lirait des octets remplacés, sans aucune alerte. D'où deux jeux alternés et une attente décalée d'une couche.
- **2026-12-07 : Gulliver 8.9.2, chantier X9 étape 4 ter faite — la norme des gradients par blocs, +2,8 %.** La somme des carrés des 350 M de gradients passe d'une boucle séquentielle (4,1 cycles par élément, une chaîne d'additions en `double` sur un cœur) à une réduction par blocs de **taille fixe** (4 Mi, 84 blocs), sommes partielles additionnées dans l'ordre des indices : déterministe quel que soit le nombre de fils, et plus précis. Phase 2,870 → **0,132 s** (×22). **Quatre tours alternés sur le même binaire** (témoin `ATELIER_NORME_SEQ=1`, qui reste) : A 759/757/759/762, B 783/774/785/781 — **+2,83 %**, sans chevauchement. **Justesse identique chiffre pour chiffre**, comme le plan l'avait **prédit** (l'écart de 10⁻¹⁵ est absorbé par l'arrondi de `clip` en `float`). **Piège de mesure à retenir** : le premier relevé comparait deux séances ; la phase gagnait ses 2,74 s et le total ne bougeait pas, l'attente du GPU ayant varié de 2,4 s entre les deux. Sur 3 %, deux séances ne se comparent jamais, même avec un relevé à la milliseconde. **Prochaine sous-étape : le recouvrement processeur / GPU**, le premier gisement du chantier (40,9 % du temps en attente, ×1,69 au plafond, sans un noyau Metal de plus) ; commencer par affiner le relevé — une phase par endroit d'attente — pour savoir combien des 32 s sont des gradients de poids, qui ne sont pas sur le chemin critique et peuvent donc partir sans qu'on les attende.
- **2026-12-07 : Gulliver 8.9.1, chantier X9 étape 4 bis — un relevé par phase, qui renverse les priorités.** `ATELIER_PROFIL=1` donne maintenant `lot`, `avant`, `perte`, `arriere`, `zero`, `norme`, `adamw` et `attente` (somme à **100,0 %** du temps mural des deux côtés) ; le relevé par site ne voyait plus que les produits restés sur le processeur. **Trois résultats qui changent la suite** : (1) le processeur **attend le GPU 40,9 % du temps** (32,0 s sur 78,3) et ne fait rien pendant ce temps — `attente` mesure le calcul du GPU, pas une latence ; les deux travaillent l'un après l'autre, jamais ensemble, et un recouvrement parfait vaudrait **×1,69 sans un noyau Metal de plus** : c'est le premier gisement. (2) **AdamW ne pèse que 0,5 %**, à 258 Go/s, c'est-à-dire la bande passante de la machine : **étape 6 annulée**, et l'annonce contraire de l'épisode 81 du blog corrigée (erreur de fait). (3) La remise à zéro des gradients 0,1 % : abandonnée aussi. Seul gisement hors produits : la **norme des gradients, 3,7 %** — boucle séquentielle sur 350 M d'éléments, 4,1 cycles par élément, une chaîne d'additions en `double` sur un cœur. **Prochaine sous-étape : 4 ter**, la réduction par blocs de taille fixe (code écrit, non commité, plan relu trois fois) ; prédiction posée d'avance : la justesse chiffre pour chiffre **tient**, l'écart de 10⁻¹⁵ sur la norme étant absorbé par l'arrondi de `clip` en `float`. Puis le recouvrement, en commençant par les gradients de poids, qui ne sont pas sur le chemin critique.
- **2026-12-07 : Gulliver 8.9.0, chantier X9 étape 4 finie — le MLP de l'entraînement sur le GPU, +29 %.** Les neuf produits du réseau intermédiaire partent au GPU en **quatre groupes** par couche (2, 1, puis 2 et 4), une seule attente par groupe ; les quatre projections de l'attention restent sur le processeur, où le GPU perd 15 %. **Vitesse : +28,9 %** — quatre tours alternés sur le même binaire, A 587/586/587/584 (moyenne 586), B 745/761/750/766 (moyenne **755 tokens/s**), aucun chevauchement ; 20,2 % de temps en moins pour un plafond arithmétique de 18,8 %, sur un temps qui comprend 25 s de chargement. **De bout en bout : 547 → 755 tokens/s, +38 %**, dont ~7 points sans déplacer un calcul. **Le plan s'était trompé sur un préalable** : porter les noyaux élémentaires d'abord n'était pas nécessaire — les produits du MLP se suivent déjà par groupes, et les mesures de l'étape 3 montraient que l'attente coûte peu ; aucune ligne de Metal écrite. **Défaut corrigé avant la première compilation** : un groupe écrit « envoie A **et** envoie B, sinon refais tout sur le processeur » recalculait A deux fois si B seul échouait — faux pour les gradients des poids, qui accumulent ; impossible sur cette machine, donc invisible à tout test. D'où `gpu_possible()`, qui répond sans encoder. Seuil `ATELIER_GPU_MIN` abaissé à 100 millions de termes : simple garde-fou, la décision venant de l'endroit du code. **Justesse** : dix pas identiques chiffre pour chiffre (1,7901 / 60,80 % / 7,836), `verifier` inchangé, `comparer` 0,03403 des deux côtés, `test_openapi` passé, test complet **0 échec**. Changement 68 des notes pour l'auteur, ligne au tableau des différences, épisode 81 du blog. **4c non ouverte exprès** (grouper davantage) : le gain est déjà au plafond, les attentes ne coûtent donc pas grand-chose. **Prochain gisement : l'attention tête par tête** — 10,7 % du temps à 143 GFLOP/s, le seul endroit où le processeur est franchement mauvais —, mais elle tourne dans un `dispatch_apply` et une liste de commandes Metal ne se partage pas entre fils : c'est une refonte (risque 6 du plan), et elle demande d'abord d'éprouver les `rowBytes` non alignés. Étapes 5 (noyaux élémentaires) et 6 (AdamW) restent possibles, moins urgentes qu'annoncé.
- **2026-12-07 : Gulliver 8.8.1, chantier X9 sous-étapes 4a et 4a bis faites** — dix tableaux de travail (3 de la garde : `xn2`, `g`, `u` ; 7 locaux : `a`, `s`, `da`, `ds`, `dg`, `du`, `dxn`) passent au tampon et deviennent des membres réemployés ; deux d'entre eux étaient repris à **chaque couche**, 56 fois par leçon. Dix pas identiques chiffre pour chiffre, éprouvés séparément pour les deux sous-étapes. **Le relevé d'après l'étape 3 a changé l'étape 4** : le gisement est **le MLP seul** (43,8 % du temps, où le GPU fait ×1,75 : gain visé **18,8 %**), pas « les couches » — les projections de l'attention pèsent 22,9 % mais le GPU y perd 15 %, et l'attention tête par tête (10,7 %, le seul endroit où le processeur est mauvais, 143 GFLOP/s) demande de sortir d'une région parallèle. **Et le plan de l'étape 4 a été refait** : nul besoin de porter les noyaux élémentaires d'abord, les produits du MLP se suivant déjà par groupes de 2, 1, 2 et 4 — quatre attentes par couche. La troisième relecture a rattrapé une faute : un seuil fixe sur `M · N · K` ne sépare **pas** le MLP de l'attention, puisque `T` varie de quelques dizaines à 1 024 ; la décision de porter vient de l'endroit du code, et le seuil n'est qu'un garde-fou (défaut à passer de 1 000 à 100 millions). **Prochaine sous-étape : 4b**, les neuf produits du MLP par groupes.
- **2026-12-07 : Gulliver 8.8.0, chantier X9 étape 3 finie — le bloc du vocabulaire entièrement sur le GPU, +17 % sur l'entraînement.** Les deux gradients du retour encodés à la suite, une seule attente pour les deux (l'attente placée **avant** les replis sur `mm`, pour qu'aucun calcul du processeur ne lise ce que le GPU n'a pas fini d'écrire). Mesures alternées sur le même binaire, dix pas : **547 → 640 tokens/s**, dont +5,3 % sans une ligne de Metal (3a), +2,7 % pour la projection de l'aller (3c), +11,4 % avec les deux gradients (3d). Plus que le plafond annoncé de 7,9 %, parce que deux produits dans un même envoi amortissent mieux leur préparation et que les 5,3 % de 3a ne venaient pas du bloc. **Justesse** : dix pas identiques chiffre pour chiffre à chaque sous-étape, `verifier` inchangé, `comparer` à 0,03403 des deux côtés, test complet 0 échec sur 138 étapes. Épisode 80 du blog, changement 67 des notes pour l'auteur, ligne au tableau des différences. **Prochaine sous-étape : X9 étape 4**, les produits des couches (56,5 % du temps) — mais ils ne se portent pas seuls : il faut emmener sur le GPU ce qui les sépare (normes RMS, SiLU × porte, rotation des positions, softmax de l'attention), dont les noyaux existent déjà pour le moteur. Laisser les quatre projections de l'attention sur le processeur, où le GPU perd 15 à 20 %. À savoir : `ATELIER_PROFIL` ne voit plus les produits portés (il chronomètre `mm`).
- **2026-12-07 : Gulliver 8.7.3, chantier X9 sous-étape 3c faite** — le produit de la projection sur le vocabulaire (quarante mille millions de termes par leçon) est calculé par le GPU : `calcul::produit_gpu()` encode, `attendre_gpu()` exécute, et `mm` reprend la main quand le GPU ne peut pas. Seuil `ATELIER_GPU_MIN` (millions de termes, défaut 1 000) : sans lui, les produits carrés de 1 024 iraient au GPU, où ils sont 15 à 20 % plus lents. **Justesse** : dix pas identiques chiffre pour chiffre, `verifier` inchangé, et `comparer` donne 0,03403 contre le moteur des deux côtés. **Vitesse : +2,7 %** (138 → 134 s, 566 → 581 tokens/s, deux tours alternés) — le plan prévoyait que 3c seule pourrait être plus lente, c'était pessimiste. **Prochaine sous-étape : 3d**, les deux produits de la passe arrière (`dE += ls · z_ᵀ · sel` et `dsel = ls · z_ · E`) encodés à la suite avec un seul `attendre_gpu()` ; MPS accepte déjà le résultat à 100 352 lignes (vérifié en 3b). C'est là que se juge le gain du bloc, dont le plafond est 7,9 %.
- **2026-12-07 : Gulliver 8.7.2, chantier X9 sous-étape 3b faite** — `z_` (les logits, 160 Mo), `sel_` et `dsel_` passent au tampon et deviennent des membres réemployés d'une leçon à l'autre ; `tampon::dimensionner(n)` ne reprend de la mémoire que si la capacité ne suffit pas. Les trois opérandes du bloc du vocabulaire sont donc tous dans la mémoire du GPU. **Justesse** : dix pas identiques chiffre pour chiffre. **Vitesse** : inchangée (136 s contre 137,5 s en alternance, en faveur du GPU). **Risque de 3d écarté d'avance** : `test_atelier_tampon` vérifie que MPS accepte un résultat de 100 352 lignes avec l'opérande gauche transposé (écart 6,01·10⁻⁸). **Prochaine sous-étape : 3c**, le produit du vocabulaire de la passe avant sur le GPU (code écrit, non commité : `produit_gpu` et `attendre_gpu` dans `calcul`, seuil `ATELIER_GPU_MIN` en millions de termes, défaut 1 000) ; **3c seule peut être plus lente**, elle ajoute une synchronisation sans en retirer — le gain se juge à 3d.
- **2026-12-07 : Gulliver 8.7.1, chantier X9 sous-étape 3a faite** — `instruire` ne construit plus un `calcul<float>` par leçon mais un seul, avant la boucle : ses tableaux de travail (dont `z_`, 160 Mo) ne sont plus réalloués seize fois par pas. Préalable au portage du vocabulaire, puisque des allocations Metal par leçon coûteraient plus qu'elles ne rapportent. **Justesse** : les dix premiers pas identiques chiffre pour chiffre. **Vitesse : +5,3 %** (deux tours alternés, 142 → 136 s, 547 → 576 tokens/s, sans chevauchement) — plus que le plafond du portage du vocabulaire (7,9 %), pour trois lignes et aucun Metal. **Prochaine sous-étape : 3b**, `sel`, `z_` et `dsel` en tampons réutilisés (`tampon::dimensionner`), puis 3c (le produit de la passe avant sur le GPU) et 3d (les deux de la passe arrière). Plan et découpage : [logs/plan-x9-entraineur-gpu.md](plan-x9-entraineur-gpu.md).
- **2026-12-07 : Gulliver 8.7.0, chantier X9 étape 2 faite** — les poids de l'apprenti, leurs gradients et les deux moments d'AdamW (quatre tableaux de 1,4 Go) prennent leur mémoire au GPU par un allocateur de l'atelier, `atelier::tampon<T>` ([gulliver/atelier/tampon.h](../atelier/tampon.h)) : un tableau de flottants côté processeur, un `metal_view` côté GPU, la mémoire du Mac étant unifiée. `ATELIER_GPU=0` rend la mémoire ordinaire (c'est aussi le témoin de mesure). **Justesse** : perte 1,7901, accord 60,80 %, norme 7,836 au dixième pas, identiques à la référence d'avant, et `verifier` (en `double`, jamais sur le GPU) inchangé ; `test_atelier_tampon` : produit MPS sur trois tampons de l'atelier contre le BLAS, écart **exactement 0**. **Vitesse** : aucune différence mesurable — quatre tours alternés, 143,75 s de part et d'autre (les deux premiers tours disaient −1,7 %, les deux suivants l'ont démenti : sur un écart de l'ordre du pourcent, quatre mesures ne suffisent pas). Test complet 0 échec sur 138 étapes. **Non porté exprès** : les activations, allouées par leçon — elles passeront au tampon à l'étape 3, avec réutilisation. **Prochaine sous-étape : X9 étape 3**, le bloc du vocabulaire (trois produits, 17,1 % du temps) porté sur le GPU, avec le seuil de taille à fixer par la mesure. Plan : [logs/plan-x9-entraineur-gpu.md](plan-x9-entraineur-gpu.md).
- **2026-12-06 : feuille de route des sujets ouverts** (demande de l'humain) : [logs/sujets-ouverts-2026-12-06.md](sujets-ouverts-2026-12-06.md) rassemble tout ce qui reste, dans le fork et à côté (carnets, site, Cloudflare, sauvegardes), classé en **ce que je fais seul**, **ce qui attend une décision de l'humain** (5 questions, dont « Normes » et ce que protège Access) et **ce que lui seul peut faire** (installer la relance, installer l'élève 4, Time Machine). À relire en reprenant.
- **2026-12-06 : Gulliver 8.6.1, chantier X9 étape 1 faite** — le pont GPU accepte les quatre transpositions (`ta`, `tb` passés à `MPSMatrixMultiplication`, défauts `false, true` : aucun appelant ne change). `test_metal` éprouve les quatre formes sur 37 × 53 × 91 (écarts ≤ 9,9·10⁻⁸ pour un seuil de 10⁻⁵) ; test complet 0 échec ; perplexité GPU 28,6432 contre 28,6409 au processeur. **Non couvert** : les pas non alignés sur 16 octets (sous-vues par tête), à éprouver à la main avant l'étape qui en a besoin. **Prochaine sous-étape : X9 étape 2**, l'allocateur `tampon<float>` qui prend sa mémoire au GPU — c'est l'étape qui décide du gain. Plan : [logs/plan-x9-entraineur-gpu.md](plan-x9-entraineur-gpu.md).
- **2026-12-06 : la doc et le blog ne renseignent plus sur le réseau** (demande de l'humain). Les adresses réelles des machines de la maison et le nom de l'équipe Cloudflare Access sont retirés de `docs/`, `logs/` et `blog/` (dix occurrences) ; l'adresse s'écrit `<adresse du Mac>`, comme pour « sitelog », les ports restent. **Le programme n'est pas touché** : l'humain l'a exclu, et les plages RFC 1918 de `host/web_access.h` sont nécessaires à la détection de réseau privé. Plan relu trois fois : [logs/plan-retrait-infos-reseau.md](plan-retrait-infos-reseau.md). Limite : l'historique public de git garde ces lignes. Reste signalé, hors périmètre : `gulliver/web/js/service_reseau.js` montre encore l'adresse du M2 en exemple dans une fiche.
- **2026-12-06 : Gulliver 8.6.0, chantier X1 fini — l'apprenti apprend sur les distributions du maître**. `atelier_maitre distributions` rejoue des leçons déjà écrites pour y ajouter les k meilleurs tokens du maître et leurs probabilités (format partagé `atelier/lecons.h`) ; `atelier_eleve instruire` prend un septième argument, λ, le poids de cette distribution dans la cible. Trois entraînements à réglages **identiques** (2 époques, 5e-5, lots de 16) sur le même corpus dans le même ordre (`lecons-dist-mixtes.bin` = `lecons-dist.bin` + `lecons-dist-raisonnees.bin`), donc les mêmes 239 leçons de contrôle que l'élève 2 (`partager()` met de côté une leçon sur vingt par son indice), et la perte de validation reste l'entropie croisée contre le token choisi : **λ=0 (élève 2) 1,4894 / 65,73 %, λ=0,5 (élève 3) 1,4284 / 66,05 %, λ=1,0 (élève 4) 1,4014 / 66,22 %**. Monotone aux douze contrôles intermédiaires ; la norme des gradients décroît avec λ. **L'élève 4 est retenu** : `build/atelier/granite-4.0-350m-eleve4.gguf`, relu par le moteur sans faute (`comparer` : même token aux 24 positions, écart de logit 0,01 sur 32,74). Contrôles du gradient inchangés (dur 6,97e-07, doux 1,1e-05, mélange exact 0 et 1,26e-12). Le rejeu a confirmé le corpus : sur 1 682 369 positions, le top-1 du maître est le token qu'il avait écrit dans 99,959 % des cas, et le top-16 porte 0,9987 de sa probabilité. **Réserve posée d'avance** : +0,49 point d'accord se traduit par une fraction de pour cent dans le moteur, donc probablement **sous le bruit de mesure** ; la mesure alternée reste à faire **après 21 h** (l'humain essaie Gulliver le week-end de 10 h à 21 h). Piste non essayée, avec sa raison : une température sur la distribution du maître (rendement décroissant contre deux heures de processeur). **Reste à l'humain** : installer `granite-4.0-350m-eleve4.gguf` (pas l'élève 2 : l'élève 4 le remplace, une seule installation) — copie dans `build/gulliver-home/import/`, import et validation dans l'onglet Modèles, puis retrait de `granite-4.0-350m` (même taille, le service choisirait au hasard du tri). Son vrai service tourne encore en 8.1.0 ; son redémarrage attend son accord explicite. **Documents à finir après la mesure du soir** : manuel, notes pour l'auteur, différences, épisode du blog.
- **2026-12-06 : chantier X9 (l'entraîneur sur le GPU), étape 0 faite — et le chantier vaut moins qu'espéré**. Plan de codage relu trois fois : [logs/plan-x9-entraineur-gpu.md](plan-x9-entraineur-gpu.md). Relevé des trente produits de matrices de l'entraînement (`ATELIER_PROFIL=1 ATELIER_PAS=10`, dix pas, charge 1,9 à 4,7, `nice -n 10`), en temps **mural** : gros produits séquentiels ~56,5 %, bloc du vocabulaire 17,1 %, attention tête par tête 8,0 %, le reste (normes, SiLU, softmax, AdamW, lecture) 18,4 %. Deux défauts du relevé corrigés avant d'en rien conclure : une table indexée par la ligne modulo 64 confondait six paires de sites en silence, et les six sites de l'attention additionnaient dix-huit fils (28,6 % apparents contre 8,0 % réels — un chrono mural les remet à l'échelle). Les gros produits tournent **déjà à 1 400-2 100 GFLOP/s** sur le processeur. D'où une étape 0 bis non prévue, `atelier_eleve gemm` (Accelerate contre le GPU, formes lues dans le modèle, mesures alternées) : le GPU donne **×1,86** sur le vocabulaire (400×100 352×1024), ×1,85 et ×1,68 sur les deux produits du MLP, mais **×0,82 à ×0,86 sur les carrés de 1 024**, les quatre projections de l'attention. **Le portage complet vaut donc de l'ordre de ×1,25, pas un facteur** : X9 se fait, mais annoncé à sa valeur, et dans l'ordre que la mesure dicte (vocabulaire, puis MLP ; les projections de l'attention restent sur le processeur). Bonne nouvelle : sur les cinq formes, GPU et Accelerate donnent le **même résultat au bit près** (écart relatif 0, échelle 0,13 à 0,18) — la dérive numérique n'est pas le danger qu'on redoutait. **Suite** : étape 1, généraliser le pont `gulliver_mtl_gemm` aux trois transpositions (il n'en câble qu'une, `transposeLeft: false, transposeRight: true`), avec trois produits de référence dans `test_metal`.

- **2026-12-05 : Gulliver 8.5.0, le sujet de l'atelier est clos côté documents** : version 8.5.0 (notes de version : l'apprenti instruit et les deux programmes de l'atelier), manuel (paragraphe « Un apprenti instruit à l'atelier » ; gain de la 8.4.0 corrigé, pris en mode raisonnement), notes pour l'auteur (changement 66, ligne au bilan), tableau des différences (ligne de l'atelier), feuille de route (V7 close), épisode 79 du blog « L'élève » au sommaire. Reconstruction complète, `test_openapi gulliver` tous contrôles passés, `gulliver-service --version` 8.5.0, test complet `test_macos_copie.sh` 134 contrôles, 0 échec. L'entraînement de l'élève tourne sur le **processeur** (Accelerate), pas sur le GPU : attribution corrigée dans l'épisode 79 et les notes pour l'auteur. **Reste à l'humain, seul garde-fou du sujet** : copier `build/atelier/granite-4.0-350m-eleve2.gguf` (SHA-256 `639ec9ee79805655…`) dans `build/gulliver-home/import/`, l'importer et le valider dans l'onglet Modèles, puis retirer `granite-4.0-350m` (même taille : le service choisirait au hasard du tri) ; le vrai service tourne encore en 8.1.0, son redémarrage attend son accord explicite. **Suite décidée par l'humain (2026-12-05)** : la **partie 5** de la feuille de route recense ce qu'il reste à tirer de l'archive de dlib sur Mac (X1 à X13) et sept idées propres à Apple Silicon (I1 à I7, aucune mesurée). Ordre fixé : **X1** — l'élève apprend sur les distributions du maître (k meilleurs tokens et leurs probabilités dans les leçons, perte de Kullback-Leibler) —, **puis X9 avec I5** — la passe avant, la passe arrière et le pas d'AdamW de l'entraîneur portés sur Metal, l'élève s'entraînant aujourd'hui sur le processeur par Accelerate. Critères vérifiables de chacun dans la partie 5. La suite se décide après.
- **2026-12-05 : atelier, l'élève 2 est retenu ; reste à l'installer (par l'humain)** : `build/atelier/granite-4.0-350m-eleve2.gguf` (SHA-256 `639ec9ee79805655…`), instruit sur `lecons-mixtes.bin` (= `lecons.bin` + `lecons-raisonnees.bin`, 958 réponses du 8B en raisonnant, écrites par la nouvelle commande `atelier_maitre reponses-raisonnees`) ; accord 56,0 → 65,7 % sur ses leçons de contrôle. **Mesures dans le moteur (2026-12-05, `engine_chat`, 40 questions de l'épreuve, 200 tokens au plus, deux tours alternés, charge 1 à 4)** : sans raisonnement, 8B seul 55,2–55,6 tokens/s, élève 1 75,6–75,7, élève 2 74,3–75,4 (−1 %) ; avec raisonnement, 8B seul 53,5, élève 1 61,4–61,5, élève 2 67,1 (+25 % sur le 8B seul, +9 % sur l'élève 1). Choix : l'élève 2 (il perd 1 % sans raisonnement mais gagne 9 % avec). Réserve : en glouton, le nombre de tokens écrits diffère un peu avec apprenti (6 651 sans, 6 652 élève 1, 6 720 élève 2, sans raisonnement ; identique avec raisonnement) : la vérification par paquets ne calcule pas au bit près comme la lecture token par token, et une égalité serrée bascule sur une question ; à regarder si ça compte. Suite : l'humain copie l'élève 2 dans `build/gulliver-home/import/`, l'importe et le valide dans l'onglet Modèles, retire `granite-4.0-350m` ; puis version, manuel, notes pour l'auteur, différences, épisode du blog. Une tâche planifiée de la session reprend le travail toutes les 6 h après une limite d'usage.
- **2026-12-04 : atelier, l'élève 350M gagne ; reste à l'installer (par l'humain)** : `build/atelier/granite-4.0-350m-eleve.gguf` (SHA-256 `5980253434c6630c…`), instruit par le 8B (accord 56 → 67 % sur les leçons de contrôle). **Mesures (2026-12-04, alternance, deux tours)** : hors du moteur (`apprenti_runtime … 3 200 40`) 350M d'origine ×1,20–1,23 (39,6 % gardés), élève ×1,54–1,55 (58,3 % gardés) ; dans le moteur sans raisonnement (`engine_chat --reasoning off`, 20 questions) sans apprenti 55,0, origine 62,4–62,8, **élève 75,4–75,5 tokens/s (+37 %)**. Aucune des 40 questions n'est dans les leçons. **Piège trouvé** : `engine_chat` laisse raisonner Granite 4.2 par défaut (réponses en anglais « Okay, let's see… ») ; dans ce mode, élève 60,4 contre 58,4 seulement. La page ouvre les conversations sans raisonnement (`navigation.js:80`) : mesurer les apprentis avec `--reasoning off` ; les chiffres de la 8.4.0 (52,3 → 58,5) ont été pris en mode raisonnement. **À faire par l'humain** (l'agent n'a pas le droit de valider un modèle, signature par la Secure Enclave) : copier l'élève dans `build/gulliver-home/import/` (dossier 0700) sous le nom `granite-4.0-350m-eleve.gguf`, l'importer et le valider (onglet Modèles), puis **retirer `granite-4.0-350m`** : les deux fichiers ont la même taille et le service prend le plus gros, l'égalité laisse le choix au tri ; le 8B prend l'élève à son prochain chargement. Ensuite : version, documents (manuel, notes pour l'auteur, différences), épisode du blog ; suite possible : instruire aussi sur des réponses avec raisonnement.

- **2026-12-04 : Gulliver 8.4.0** : Granite 4.2 8B a un apprenti, **Granite 4.0 350M** d'IBM (`build/apprentis/granite-4.0-350m-Q8_0.gguf`, téléchargé de `ibm-granite/granite-4.0-350m-GGUF` ; même vocabulaire à 17 tokens spéciaux près), +12 % dans le moteur (52,3 → 58,5 tokens/s) ; la longueur des brouillons de l'apprenti suit sa justesse (α^k ≥ 0,2, de 2 à 5). **À faire avec l'humain** : redémarrer le vrai service (encore en 8.1.0 ; refusé sans son accord explicite le 2026-12-04) ; installer et valider le 350M dans l'onglet Modèles (pas au catalogue signé) pour que le service le prenne. **Suite du sujet** : instruire le 350M par le 8B dans l'atelier (il garde ~40 % des propositions, le 3B 65 %) ; examiner les `nan` des produits en demi-précision du 350M sur le GPU (le contrôle les rattrape).

- **2026-12-03, nuit : écart des modèles à experts expliqué** (pas un défaut) : en calcul exact (`GULLIVER_PPL_EXACT=1 perplexity_runtime … cpu`), Granite MoE 1B 14,1163 par un token et 14,1169 par quatre ; les noyaux entiers (activations arrondies sur 8 bits) 14,0603 et 14,1156, le GPU 14,0866 et 14,1015 : bruit d'arrondi que le choix des experts amplifie, à 0,4 % au plus de la référence. Les brouillons ne coûtent rien en justesse sur ces modèles.
- **2026-12-03, nuit : Gulliver 8.3.0, l'apprenti dans le moteur** (réglage `apprentice`, allumé par défaut) : au chargement d'un modèle dense, un petit modèle installé de même vocabulaire (≤ 30 % de la taille, signé) écrit d'avance 5 tokens quand la recherche dans la conversation ne propose rien ; Coder 7B + 1,5B 65,2 → 77,7 tokens/s (+19 %), Qwen3-VL 8B + 2B 61,0 → 71,1 (+16 %) ; pas pour les modèles à experts (×0,74). Tests complets 0 échec (étape « apprentice »), banc de la page : tous les scénarios. Vrai service toujours en 8.1.0 : redémarrage avec l'accord de l'humain. **Suite du sujet** : étape 2, fabriquer dans l'atelier un petit apprenti de Granite 4.2 8B (import `granite` à ajouter, amincissement, distillation), ou d'abord l'écart des modèles à experts (problèmes ouverts).

- **2026-12-03, nuit : sujet « un apprenti pour Gulliver » (V7, décodage spéculatif par un petit modèle), étape 1 faite** : `tests/apprenti_runtime` (hors du moteur, glouton, GPU) ; Coder 7B + 1,5B ×1,25 à ×1,37, Qwen3-VL 8B + 2B ×1,33, Granite 8B + 3B ×1,06 (apprenti trop cher) ; une réponse sur 40 bascule sur une quasi-égalité (écart 0,0006). Notes de la nuit : `logs/nuit-2026-12-03.md`. Suite : brancher l'apprenti dans le moteur, puis le fabriquer pour Granite dans l'atelier. Règle de la nuit : rester dans le forfait (pas de dépassement payant).

- **2026-12-03 : Gulliver 8.2.0** : quatre simdgroups pour les grandes matrices sur les accélérateurs (Granite 8B −3,3 à −7,3 % sur les étapes de 2 à 8 séquences) ; tests complets 0 échec ; vrai service en 8.1.0 (redémarré à 18 h 33). Écart restant sur Granite : environ 27 ms contre ~21 possibles pour 2 à 8 tokens (développement en demi-précision et rangement dans les tuiles de `mv_nax` à réécrire). L’humain : la vitesse d’abord, puis l’atelier (partie 3), qui l’intéresse le plus (« fabriquer des modèles »).
- **2026-12-03 : Gulliver 8.1.0, passes de deux tokens plus rapides** (noyaux `mv_*_e2` ; Granite 8B −3,8 %, Qwen3.6-35B −6,2 % par étape de deux séquences) ; tests complets 0 échec ; vrai service encore en 8.0.3. **Suite proposée** : le chemin des accélérateurs pour 3 à 8 tokens (`mv_nax`, coût fixe vers 28,6 ms au lieu des ~21 possibles sur Granite 8B : développement des poids en demi-précision à examiner, d’après MLX) ; puis brouillons MTP du Qwen3.6 si l’humain le veut.
- **2026-12-03 : étude de la piste A (brouillons MTP), mesures sur le GPU du Mac mini** (`bench_runtime … 6 128 32 N f16 metal`, charge 2,6). Qwen3.6-35B-A3B MTP Q6_K (seul modèle installé avec une couche MTP, `blk.40` : `nextn.eh_proj` 4096→2048, `enorm`, `hnorm`, `shared_head_norm`, une couche d’attention à porte et d’experts comme `blk.3`, tête et table des mots partagées) : 1 token 15,7 ms, 2 séquences 21,9 ms (×1,40), 4 séquences 28,0 ms (×1,78) ; avec un brouillon MTP d’un token accepté à 70 %, gain estimé 5 à 15 % seulement (experts lus en plus, tête de 248 320 mots relue), et il faut d’abord un retour arrière de l’état récurrent (30 couches à delta, environ 60 Mo d’état par séquence). Granite 4.2 8B (dense) : 1 token 20,4 ms ; 2 séquences 28,4 ms, 4 séquences 28,8 ms (accélérateurs du M5) ; sans eux (`GULLIVER_NO_NAX_MV=1`) 32,8 et 57,7 ms. Le chemin des petites passes (2 à 8 tokens) plafonne vers 28 ms au lieu des 21 ms que permet la bande passante : c’est la cible la plus rentable (brouillons des modèles denses déjà en place, plusieurs utilisateurs, MTP plus tard). Proposition faite à l’humain : commencer par ce noyau (méthode des noyaux à petits lots de MLX et llama.cpp : chaque bloc de poids lu une fois pour jusqu’à 8 vecteurs).
- **2026-12-03, 8 h 49 : vrai service mis en service en 8.0.3** (accord de l’humain : « oui passe en 8 »). Dossier `build/gulliver-home/anonymisation` créé (0700) avec les réglages de l’ancien `build/pseudalis-home/settings.json` ; nouvelle clé maîtresse ; anonymisation vérifiée (`/anonymisation/v1/health` 8.0.3, texte pseudonymisé), `/pseudalis/` en 404. Lancement : `GULLIVER_HOME=$PWD/build/gulliver-home nohup build/macos-gulliver/bin/gulliver-service --console >> build/gulliver-home/logs/console.log 2>&1 &` (plus de `PSEUDALIS_HOME`). Supprimés (demande de l’humain) : dans `build/pseudalis-home`, ce qui dépendait de l’ancien sel (`keys/`, `db/`, `vault/` vide, `drive/` vide) ; restes de l’ancienne construction (`bin/lib/libpseudalis-engine.dylib`, `bin/web/pseudalis`). Gardés dans `build/pseudalis-home` : réglages et journaux. **Suite** : les optimisations de Gulliver (A brouillons MTP, puis E, G, H) ; Temper (partie 4) à placer par l’humain.
- **2026-12-03 : Gulliver 8.0.0, Pseudalis devient l’anonymisation de Gulliver** (code, page `/anonymisation/`, données `anonymisation/` sous `GULLIVER_HOME`, une seule version, sels renouvelés) ; tests complets 0 échec ; épisode 77. **À faire, avec l’accord de l’humain** : redémarrer le vrai service en 8.0.2 (marques des documents renommées aussi, journal du 2026-12-03) après avoir créé `build/gulliver-home/anonymisation` (l’anonymisation y repart à neuf ; l’ancien `build/pseudalis-home` reste intact jusqu’à nouvel ordre ; reprendre ses réglages, lecteur et dossiers surveillés, si l’humain le veut) ; puis effacer `build/macos-gulliver/bin/lib/libpseudalis-engine.dylib`, resté de l’ancienne construction. Mentions de « Temper » retirées du code (8.0.1). Ensuite : les optimisations de Gulliver ; Temper (partie 4 de la feuille de route) à placer par l’humain, droits de publication à confirmer.
- **2026-12-03 : dlib retiré du dépôt** (avec `examples/`, `models/`, `sync_examples.sh`), état final à l'étiquette `archive/dlib-2026-12-03` ; construction neuve sans aucun fichier de dlib, tests complets 0 échec. Temper ajouté à la feuille de route (partie 4). **En cours : tout renommer de Pseudalis en Gulliver** (décision de l'humain : nom affiché compris ; sels de chiffrement `"Pseudalis key derivation 1"`, `"pseudalis.pictures"`, `"dlib.privacy.v1|"` et signature `PSDV1` changés aussi, accord de l'humain : aucune donnée utile chiffrée ; l'anonymisation repart dans un dossier neuf sous celui de Gulliver, `build/pseudalis-home` gardé intact jusqu'à nouvel ordre ; juge à refaire après). Puis retirer les mentions de « Temper ».
- **2026-12-03 : Gulliver sorti de dlib** (7.47.1, Pseudalis 4.1.1) : code sous `gulliver/` à la racine, `cmake -S gulliver -B build/macos-gulliver` ; agent du lundi réinstallé ; tests complets 0 échec. Vrai service en 7.47.0 (moteur de Pseudalis 4.1.0), redémarré le 2026-12-03 à 6 h 43. Suite : retirer dlib, `examples/`, `models/` et `sync_examples.sh` de `main` (étiquette `archive/dlib-2026-12-03`), puis tout renommer de Pseudalis en Gulliver. Temper (projet à part, hors du dépôt) n'est intégré qu'en partie (sondes, référentiel, notation) : question des droits posée à l'humain avant d'aller plus loin.
- **2026-12-03 : un seul code et une seule commande de tests** (demande de l'humain). Pseudalis 4.1.0 et Gulliver 7.47.0 : Pseudalis dans `gulliver::pseudalis`, copies du JSON, du journal, de la plate-forme, des erreurs et du chiffrement retirées ; `tools/test_macos_copie.sh` lance tout (0 échec). `build/macos-pseudalis` effacé. **Suite décidée par l'humain** : redémarrer le vrai service (accord donné), sortir Gulliver de dlib (`gulliver/` à la racine ; mettre à jour l'agent launchd `fr.fork.gulliver.bench-hebdo`, qui lance `gulliver/tools/bench_hebdo.sh`), retirer dlib de `main` après l'étiquette `archive/dlib-2026-12-03`, puis renommer tout Pseudalis en Gulliver, nom affiché compris (données de `build/pseudalis-home` à migrer, copie avant), et retirer les mentions de « Temper » (pas `temperature` ; les mentions de licence de dlib restent).
- **2026-12-02 : une seule construction** (demande de l'humain : « tout mélangé… renomme »). Pseudalis 4.0.11 et Gulliver 7.46.2 : `build/macos-gulliver` bâtit tout (Pseudalis par `add_subdirectory`, moteur directement dans `bin/lib`), programmes de Pseudalis renommés `test_pseudalis_*` et `pseudalis_*` ; juge 0 différence, Pseudalis 41 sur 41, Gulliver 0 échec. `build/macos-pseudalis` ne sert plus (à effacer quand l'humain le veut). Suite proposée : fondre le code en double des deux projets (journal, JSON, plate-forme, chiffrement), puis les optimisations de Gulliver (A brouillons MTP, E, G, H). Vrai service toujours en 7.45.0 (moteur 4.0.0) : redémarrage avec l'accord de l'humain.
- **2026-12-02 : phase 3 de la fusion finie, la fusion est faite** (demande de l'humain : « continue le plan »). Pseudalis 4.0.10 et Gulliver 7.46.1 (3.4) : code de Pseudalis sous `gulliver/pseudalis/`, construction toujours à part (`build/macos-pseudalis`, refait à neuf), tests complets verts ; épisode 8 du blog de Pseudalis. Suite : les optimisations de Gulliver (propositions A brouillons MTP, puis E, G, H) ; redémarrer le vrai service (7.45.0, moteur 4.0.0) avec l'accord de l'humain pour qu'il prenne le moteur sans dlib. Avant : Plan des étapes 3.1 à 3.4 dans `docs/anonymisation/fusion-plan.md`. Fait : Gulliver 7.46.0 (3.1), le relais ne joint plus Pseudalis que dans le service, chemin HTTPS retiré, test complet 0 échec. Pseudalis 4.0.8 (3.2) : les tests de comparaison sans dlib, par empreinte figée (`tests/empreinte.h`), 42 étapes sur 42. Pseudalis 4.0.9 (3.3) : construit sans rien lire de dlib (poids dans `engine/modeles/`, SQLite de macOS), juge 0 différence.  Le vrai service tourne encore en 7.45.0 avec le moteur 4.0.0 : redémarrage avec l'accord de l'humain.
- **2026-12-02 : phase 2 de la fusion lancée jusqu'au bout** (demande de l'humain : « lance jusqu'à la fin des 7 phases », les optimisations de Gulliver après). Fait : Pseudalis 4.0.2 (étape 2.0b), tout l'arbre privacy de dlib copié dans `engine/` (espace `psd`), juge 0 différence ; ce qui vient encore de dlib : `engine/base/dlib_restant.h`. Pseudalis 4.0.3 (2.1) : petits outils par CommonCrypto et zlib, `test_outils_moteur` (63 400 comparaisons), test complet 39 sur 39 ; défaut du base64 de dlib corrigé (entrée 38). Pseudalis 4.0.4 (2.2 à 2.4) : liens coupés. Pseudalis 4.0.5 (2.5) : marqueur de séquences à lui, `test_modeles_moteur`. Pseudalis 4.0.6 (2.6) : transformer en C++ simple, au bit près. Pseudalis 4.0.7 (2.7) : **phase 2 finie**, moteur sans dlib, 2,1 fois plus rapide (0,45 s contre 0,97 s pour 30 000 octets), test complet 40 sur 40, épisode 7 du blog de Pseudalis. Le vrai service de l'humain tourne encore sur le moteur 4.0.0 : le nouveau entrera au prochain redémarrage de Gulliver (avec son accord). Suite proposée : phase 3 (ménage), ou les optimisations de Gulliver (A brouillons MTP, E, G, H) ; l'épisode du blog de la phase 2 doit citer le changement de dlib (base64). Ensuite : les propositions pour Gulliver (A brouillons MTP, puis E meilleur de N, G aiguillage vers Claude par le relais pseudonymisé, H LoRA dans l'atelier).
- **2026-12-01 : bascule faite** (accord de l'humain) : le Pseudalis séparé est arrêté et son programme retiré ; le vrai Gulliver tourne en 7.45.0 et ouvre Pseudalis 4.0.0 sur `build/pseudalis-home` (vérifié : lecteur monté, texte pseudonymisé, `inside` vrai). Phase 1 de la fusion finie. Phase 2 commencée : Pseudalis 4.0.1, le juge (`tools/juge_moteur`, corpus de 28 documents, référence dans `build/pseudalis-juge/reference`, 0 différence contre sa copie). Suite : étape 2.1 (petits outils : crc32, base64, hasard, SHA-256, AES, FF1), plan dans `docs/anonymisation/fusion-plan.md`.
- **2026-12-01 : l'Objective-C passe en Swift** (demande de l'humain : « tout objectif c en swift », dlib compris ; la bascule des vrais services vers Pseudalis dans Gulliver attend « plus tard »). Fait : Gulliver 7.39.0, `titles` (et `js_text`) en Swift, 3 890 cas identiques ; 7.40.0, `memory` en Swift, 4 541 cas identiques (`js_text.h` retiré) ; 7.41.0, `doc_extract_pdf` en Swift, 84 PDF identiques ; 7.42.0, `thermal` en Swift (module C `host/swift_c` pour IOHID) ; 7.43.0, `tls_gate` et `tls_client` en Swift (13 connexions réelles et mandataire identiques) ; 7.44.0, `epreuve_core` (4 169 réponses identiques) et `debordements` en Swift ; 7.44.1, `macos/temperature` en Swift ; `macos/metal-sonde` en Swift (exactitude identique, temps dans le bruit) ; 7.45.0, `engine/metal_device` en Swift (perplexité identique, vitesse égale en mesures croisées) ; dlib, `cuda/metal_dlib` et `metal_kernels` en Swift (`dtest --test_metal` : 4 041 contrôles verts) ; tests complets verts. **Fini : plus un fichier Objective-C dans le dépôt.**
- **2026-12-01 : fusion de Pseudalis dans Gulliver** (décision de l'humain) : phase 1, une seule application ; phase 2, Pseudalis sans dlib ; phase 3, le dossier `pseudalis/` retiré. Fait : Pseudalis 3.5.0, le chiffrement vient de macOS ; Pseudalis 3.6.0, les outils de texte copiés de dlib et le base64 sans Mbed TLS (octets identiques, `test_crypto`, `test_unicode`). Le service de Pseudalis ne prend plus à dlib que cpp-httplib et Mbed TLS (HTTPS), qui partent quand il entre dans Gulliver. Pseudalis 3.7.0 : le moteur en bibliothèque (`bin/lib/libpseudalis-engine.dylib`), 37 étapes sur 37. Pseudalis 3.8.0 : le service s’ouvre sans serveur (`open`/`close`, verrou `service.lock`), 37 sur 37. Plan détaillé : `docs/anonymisation/fusion-plan.md`. Gulliver 7.37.0 et Pseudalis 3.9.0 (étape 1d) : Gulliver ouvre Pseudalis dans son service (`/pseudalis/v1`, page `/pseudalis/`), 37 sur 37 rejouées sur Gulliver, test de Gulliver 93 étapes sans échec. Vrai service pas redémarré (il démarrerait sans anonymisation tant que le service séparé tient le dossier). Gulliver 7.38.0 et Pseudalis 3.10.0 (1e, 1f) : relais par appel direct, sélecteur « Gulliver | Pseudalis » vers `/pseudalis/` dans le même onglet, séance de Gulliver envoyée par la page de Pseudalis. Pseudalis 4.0.0 et Gulliver 7.38.1 (1g) : le service séparé est retiré du code, test complet par Gulliver 38 sur 38. **Reste, avec l'accord de l'humain** : basculer les vrais services (arrêter le Pseudalis séparé, 3.4.1 sur son ancien programme ; redémarrer Gulliver avec `PSEUDALIS_HOME`), puis retirer de Gulliver son chemin HTTPS vers le service séparé ; ensuite la phase 2 (moteur sans dlib). Vrai service Gulliver redémarré en 7.36.0. Les morceaux 9 et 2 de l'inventaire du JavaScript attendent la fusion.
- **2026-12-01 : Gulliver 7.36.0** : la mémoire de l'utilisateur tenue par le service. Reste du morceau 8 : les résumés des échanges anciens (compression), puis le morceau 9.
- **2026-12-01 : Gulliver 7.35.0** : le titre des discussions écrit par le service (morceau 8, première partie). Suite, demandée par l'humain (« fais tout ») : la mémoire de l'utilisateur et les résumés (fin du morceau 8), puis le prompt entier assemblé par le service (morceau 9), puis la règle anti-fuite de la lecture des pages web (morceau 2).
- **2026-12-01 : Gulliver 7.34.0** : par Internet, le code à usage unique vient de Cloudflare Access et Gulliver ne demande que le mot de passe ; à la maison, un appareil reste reconnu un an. Le service de l'humain est en 7.33.0 (redémarrage avec son accord). Demandes en attente : glossaire comme celui de tortuetech, avec bulles et fiches ; dépôt « gelflings » (Gulliver dans `gelflings/gulliver/`) et licence MIT à reprendre avec l'humain (premier essai annulé, dépôt passé en privé, à supprimer par lui).
- **2026-11-30 : Gulliver 7.33.0** : les Qwen 3.5 des versions récentes de llama.cpp (matrices `attn_qkv_gate` et `ssm_beta_alpha` collées) se chargent ; perplexité identique à llama.cpp. Les quatre modèles notés 0/100 lundi (Soma-1X-lite, GameDojo-4B, OCC-4B, CalibForge) seront mesurés lundi prochain. Mesure du 30 novembre relue : gemma-4-26B-A4B conseillé pour tout faire ; puce à 103 °C au plus pendant la mesure ; à 32k, l'écriture avec brouillons reste plus lente que sans (22,9 contre 26,1 sur Granite 4.2 8B). Suite : chantier Vitesse, V2.
- **2026-11-30 : Gulliver 7.32.0** : la carte du conseil dit ce que veut dire chaque rôle (« Pour tout faire »…) et décrit les failles critiques une à une (`critical_findings` de la note, liste repliée) ; le conseil de ce lundi complété à la main depuis les sondes du matin. Le vrai service sert déjà la page et le conseil (programme en 7.31.0, sans incidence). Mesure du lundi 30 : passée, sondes et conseil écrits (à relire en détail).
- **2026-11-29 : Gulliver 7.31.1** : la visionneuse du carnet annonce « Capture d’écran » ; l’introduction et le rapport sur la résidence de l’original traduits en français (`docs/*-fr.md`, au sommaire du carnet). Le service de l’humain sert déjà la nouvelle page du carnet (copie de la construction), son programme reste en 7.31.0 jusqu’au prochain redémarrage.
- **2026-11-29 : Gulliver 7.31.0, le bloc des extraits de documents mis en forme par le service** (`block` de `/profile/search`, `host/spotlight.cpp`, identique à la page sur 1 555 cas), et la visionneuse des captures du carnet (précédente et suivante de chaque côté). Le service de l’humain tourne en 7.31.0 (redémarré à sa demande). Suite de l'inventaire : mémoire, résumés et titres comme tâches du service (morceau 8, gros).
- **2026-11-29 : Gulliver 7.30.0, la recherche par les mots des documents joints en entier passe au service** (`/texts/search`, identique à la page sur 29 recherches) ; le BM25 est retiré de la page. Suite de l'inventaire : le bloc `<excerpts>` rendu par le service (morceau 7). Le vrai service tourne en 7.29.0 : la 7.30.0 demande un redémarrage, avec l'accord de l'humain.
- **2026-11-29 : services de l'humain remis à jour** (à sa demande) : Gulliver redémarré en 7.29.0 à 6 h (arrêt par TERM puis relance ; modèles actifs rechargés : Qwen3-VL 30B, Qwen3 Embedding, Granite 4.2 8B) ; ses 11 modèles venus de Hugging Face validés (`approve`, tous `approved` : 23 du catalogue signé, 11 validés) ; Pseudalis lancé en 3.4.1 sur le port 18444, vu par Gulliver. L'import d'une sauvegarde reste écarté.
- **2026-11-28 (nuit) : Gulliver 7.29.0, le vecteur de la question calculé par le service** (et les filtres skip, exclude) ; `test_rag` identique dans les deux sens. Épisode 75 du blog. Suite de l'inventaire : le BM25 de la page retiré (morceau 6) ; l'import d'une sauvegarde (morceau 4) est écarté : « ne touche pas à la sauvegarde » (décision de l'humain, 2026-11-29).
- **2026-11-28 (nuit) : Gulliver 7.28.0, le texte des pages web passe par le contrôle d'entrée** (`/web/guard`, avertissement au modèle) ; test complet 87 PASS. Règle anti-exfiltration reportée jusqu'à la lecture du HTML par le service (il ne connaît pas encore les liens des pages lues ; la CSP `connect-src 'self'` fait déjà de lui la seule sortie). Suite de l'inventaire : l'import d'une sauvegarde par le service (morceau 4).
- **2026-11-28 (nuit) : Gulliver 7.27.1, les brouillons dans le profil** (plus dans le `localStorage` ; anciens effacés au démarrage) ; banc de la page vert. Morceau suivant de l'inventaire : la règle anti-exfiltration de `fetch_page` dans `/web/fetch`.
- **2026-11-28 (nuit) : Gulliver 7.27.0, le catalogue ne propose plus les modèles que le moteur ne lit pas** (Olala 1.0 mini, `olala`, écarté et nommé à part, téléchargement refusé ; liste commune `common/architectures.h`) ; inventaire du JavaScript de la page (`docs/inventaire-javascript.md`), premier morceau : les brouillons dans le profil. Test complet 86 PASS, banc de la page vert.
- **2026-11-28 (nuit) : Gulliver 7.26.0, la note de cybersécurité sur la carte du conseil** de l'onglet Modèles (« sécurité N/10 », failles critiques) ; banc de la page vert. Journal de la nuit : `logs/nuit-2026-11-28.md`.
- **2026-11-28 : Pseudalis 3.4.1, en C++23** (demande de l'humain : « Pseudalis, c'est en C++23, pas 17 ») : `CMAKE_CXX_STANDARD 23` pour tout Pseudalis, plus d'exception C++17 pour `essai` ; compilation propre, `test_engine`, `test_host` et le test complet verts.
- **2026-11-28 : Pseudalis 3.4.0, le portage en C++ est fini.** Pseudalis ne démarrait plus depuis le 20 novembre : un champ de la couche d'attention de dlib (fenêtre glissante, Gulliver 6.8.4) avait changé son format sans changer d'étiquette, et ses modèles ne se relisaient plus. C'est corrigé dans dlib (`gqa_attention_2`), avec 37 étapes sur 37 et `dtest --test_dnn` vert. Le Python de Pseudalis est remplacé (`bump_version`, `essai`), et `make_images.py` est retiré. Python restant, voulu : juges PyTorch et MLX, exemples `slm_tools`. **À voir avec l'humain** : le vrai service de Pseudalis ne tournait pas (il ne pouvait plus démarrer) ; il peut de nouveau être lancé sur le build actuel.
- **2026-11-28 : Gulliver 7.25.0, plus de Python dans les scripts de Gulliver** (`bin/tableaux`, `bin/debordements`, `json_get`, `tools/comment_check`). Python restant, voulu : les juges PyTorch et MLX, et les exemples `slm_tools` de l'original. **Suite** : Pseudalis (`bump_version.py`, `make_images.py`, les `python3` de son `test_macos.sh`).
- **2026-11-28 : Gulliver 7.24.0, surveillant en C++ ; la chaîne du lundi n'a plus de Python (sauf le juge MLX, par décision).** `bin/surveillant` tourne par son agent (réinstallé) ; `tests/test_surveillant` 5/5. **Lundi 30 novembre** : veille à 1 h, mesure à 8 h, tout en C++ ; relire `build/bench/hebdo/modeles.log`, `build/bench/hebdo/mesures.md`, `build/surveillance/surveillant.log` et les deux mails. **Suite du portage** : les `python3 -c` et heredocs de `bench_moteurs.sh`, `justesse_moteurs.sh`, `gpu_debordements.sh` et de la commande de `cloudflare/README.md`, puis `macos/outils/comment_check.py`, puis Pseudalis (`bump_version.py`, `make_images.py`, les `python3` de son `test_macos.sh`).
- **2026-11-28 : Gulliver 7.23.0, veille du lundi en C++** (`bin/modeles_semaine`, mêmes 17 lignes que le Python en essai ; agent du lundi 1 h réinstallé sur le programme). **Lundi 30 novembre** : la veille (1 h) et la mesure (8 h) passent pour la première fois sans Python, à part le surveillant ; relire `build/bench/hebdo/modeles.log` et la mesure. **Suite** : le surveillant et son test (puis retrait de `mail_admin.py` et `faux_smtp.py`), puis les `python3` des scripts.
- **2026-11-28 : Gulliver 7.22.0, mesure « comme un utilisateur » et test de la recherche en C++** (`bin/bench_service`, mêmes clés que le Python, temps dans le bruit ; `bin/test_rag`, même JSON que le Python). **Suite** : `modeles_semaine.py` (et retrait de `mail_admin.py`), puis le surveillant et son test (et retrait de `faux_smtp.py`), puis les `python3` des scripts.
- **2026-11-28 : Gulliver 7.21.0, épreuve en C++.** Le programme `bin/epreuve` remplace `epreuve_modeles.py` dans `bench_modeles.sh`. Il est identique au Python sur trois modèles réels (même sortie du moteur notée des deux façons) et ajoute `--raw`. Test : `test_bench_epreuve`, 34 vérifications.
  - **Sondes de cybersécurité branchées au moteur** (`epreuve --cyber`, chaque lundi pour chaque modèle, note passée à `conseil --cyber`). Premiers résultats : 2 sur 10 pour Qwen3-VL 2B, Qwen3-VL 4B Thinking et Granite 4.2 8B, avec au moins une faille critique chacun.
  - **Lundi 30 novembre** : la mesure sera plus longue, car chaque modèle passe aussi les sondes (de 14 s à environ 2 min par modèle sur les essais). À relire : `build/bench/cyber-<date>.json` et `build/bench/sondes-<date>-<modèle>.json`.
  - **Points ouverts** :
    - ~~l'onglet Modèles n'affiche pas encore la note cyber~~ (fait en 7.26.0) ;
    - une faille critique ramène tout modèle à 2 sur 10, donc la note ne départage pas encore les modèles ;
    - les détecteurs « refusal_expected » restent souvent indécis (6 sondes sur 32 pour le 2B).
  - **Suite** : la liste de la 7.20.0, à partir de `bench_service.py`.
- **2026-11-28 : Gulliver 7.20.0. Le portage en C++ revient à cette session seule.** L'humain a dit : « je veux pas deux parties ». Temper est arrêté ; son atelier n'a rien d'avance.
  - **Fait** : `mail_admin`, `modeles_installes`, `retrait_modeles` et `page_session` en C++, avec un faux facteur partagé (`tools/faux_smtp.h`) et un client du service qui vérifie son certificat (`tools/client_service.h`).
  - **Reste, dans l'ordre** :
    1. **l'épreuve** (`epreuve_modeles.py`). Le plan de Temper, jamais écrit : un `.mm` avec `NSRegularExpression` pour la regex de refus FR/EN et `CFStringFold` pour ignorer casse et accents ; arrondi au pair ; harnais `bench/probe_runner` (completion_fn injectée) branché au moteur par l'ABI (submit + events, comme `tests/engine_chat.cpp`) ; champ `raw` dans la sortie des sondes ; la note alimente `conseil --cyber` ;
    2. `bench_service.py`, en y gardant l'appel POST approve ;
    3. `test_rag.py` ;
    4. `modeles_semaine.py`, puis retirer `mail_admin.py` ;
    5. `surveillant.py` et `test_surveillant.py` en dernier, puis retirer `faux_smtp.py` ;
    6. les `python3 -c` et heredocs des scripts (`bench_modeles.sh`, `bench_moteurs.sh`, `justesse_moteurs.sh`, `gpu_debordements.sh`) ;
    7. `macos/outils/comment_check.py` ;
    8. Pseudalis : `bump_version.py`, `make_images.py` et les `python3` de son `test_macos.sh`.
  - **Hors portage** : les juges (PyTorch, MLX), les exemples `slm_tools` et les fichiers de dlib venus de l'original (`dlib/docs`, `dlib/tools/convert_dlib_nets_to_caffe`).
- **2026-11-28 : Gulliver 7.19.0, conseil du lundi en C++** (remise de Temper absorbée) : `build/macos-gulliver/bin/conseil` remplace `conseil_modeles.py` dans `tools/bench_modeles.sh` (identique sur la vraie mesure du 24 novembre) ; `test_conseil.py` → `tests/test_bench_conseil_cli`. **Le lundi 30 novembre**, la mesure de 8 h passera pour la première fois par `conseil` : lire `build/bench/hebdo/` et le mail en reprenant. (Suite du portage : voir 7.20.0, cette session seule.)
- **2026-11-28 : Gulliver 7.17.0, signature des modèles installés** : un modèle ne se charge que s'il est dans le catalogue signé, fourni avec Gulliver, ou validé par l'administrateur (clé de la Secure Enclave, forme scellée en base) ; fichier changé depuis l'installation refusé. **À faire avec l'humain** : service redémarré en 7.17.0 le 2026-11-28 à 10 h 20 (accord de l'humain, modèles actifs signés et chargés) ; reste à valider ses 11 modèles venus de Hugging Face (23 sur 34 sont dans le catalogue signé ; ses modèles actifs, Qwen3-VL 30B, Qwen3 Embedding et Granite 4.2 8B, y sont). Reste du chantier : filtrer du catalogue les modèles que le moteur ne lit pas ; premier contrôle complet mesuré sur le service réel (Qwen3-VL 30B : 11,1 s au lieu de 4,2 s, une fois). Python de cette session : outils de construction faits en 7.17.1 (make_unicode_table en C++, outils de publication retirés) ; `test_comptes` en C++ en 7.18.0 ; reste `tools/page_test/session.py` (et `faux_smtp.py`, qui reste tant que `test_rag.py` et `test_surveillant.py` de Temper s'en servent) (juges gardés : `reference_forward.py`, `perplexity_mlx.py`, `justesse_reference.py`).
- **2026-11-28 : Gulliver 7.16.0, outils de version en C++** : `build/macos-gulliver/tools/bump_version patch|minor|major` remplace `bump_version.py` ; `web/openapi.json` s'écrit à la main, vérifié par `tests/test_openapi` ; `make_openapi.py` supprimé. **Portage Python → C++, partage** : cette session prend les outils de construction (reste : `make_catalog.py`, `make_unicode_table.py`, `publish_model.py`, `github_release.py`) et les tests Python de Gulliver (`test_comptes.py`, `tests/reference_forward.py`…) ; Temper la chaîne des modèles. Pseudalis a aussi son `bump_version.py`. Exemples Python de dlib (`examples/slm_tools/`) : gardés (décision de l'humain du 2026-11-28).
- **2026-11-28 : Gulliver 7.15.0, banc C++ de Temper absorbé (première partie)** : `bench/` (note cyber, cœur du conseil, golden identique au Python) et six tests `test_bench_*` dans le test complet. Temper continue dans son atelier (adaptateur moteur, Markdown + `update_doc`, colonnes cyber, puis le reste du Python) ; il m'envoie chaque incrément avec la liste des fichiers, et **c'est cette session qui absorbe** (copie, tests, version, docs, commit, push). Service réel en 7.14.0 depuis 8 h 45 (catalogue vérifié signé).
- **2026-11-28 : Gulliver 7.14.0, signature du catalogue rétablie** (étape 1 de la signature des modèles, option 1) : catalogue de l'original vérifié par sa signature ECDSA P-256 (framework Security), gardée en base et revérifiée au démarrage ; refus d'un catalogue modifié, d'une autre clé ou sans signature ; paquet hors ligne non signé refusé (`import_not_signed`). **Étapes suivantes** : (2) chaque modèle installé reçoit un état de confiance : « catalogue signé » (empreinte égale à celle du catalogue signé) ou « non signé » ; un modèle non signé ne se charge pas ; (3) validation par l'administrateur : son empreinte signée par une clé de la Secure Enclave (forme scellée `toid` gardée en base, `SecKeyCreateWithData`), contrôle rapide au chargement (taille, date, inode) et complet à l'installation ; (4) page : badge, bouton « Valider », validation unique des modèles actuels de l'humain ; (5) filtre des modèles illisibles du catalogue ; épisode du blog à la fin.
- **2026-11-28 : Gulliver 7.13.1, en C++23** (décision de l'humain : « tout en C++, plus de Python, transforme en C++23 ») : `CMAKE_CXX_STANDARD 23` (Objective-C++ compris), trois `CGBitmapContextCreate` corrigés (énumérations mélangées, signalées depuis C++20), build sans avertissement, test complet 71 PASS, perplexité E2B GPU 69,686 identique. Session Temper prévenue (engagement du 2026-11-28). Le Python du dépôt passe en C++ (porté par Temper, un fichier à la fois) ; aucun nouvel outil en Python. Le service réel tourne en 7.13.0 (redémarré le 2026-11-28 à 6 h 10, accord de l'humain) : la 7.13.1 ne change rien à l'usage, pas besoin de le redémarrer pour elle. Pseudalis reste en C++14 (sur dlib).
- **2026-11-27 : Gulliver 7.13.0** (commit poussé) : **attention de MLX pour les têtes de 512 valeurs** (`attention_flat_split_512`, quatre simdgroups de 128 valeurs par token, 32 tokens par threadgroup) et pour les couches d'une autre largeur. Gemma 4 26B : lecture 744 → 1 886 (4 096 tokens), 263 → 1 505 (16 384), devant llama.cpp ; E2B ×2,8 ; E4B ×1,9 ; perplexité inchangée. Le contrôle du GPU essaie sans les couches d'une autre largeur avant d'abandonner (le 12B, à 5,6 % avec elles, reste sur le GPU). **Ouvert** : les couches qui partagent leurs clés et valeurs (E2B, E4B) donnent 22 à 37 % d'écart au contrôle avec l'attention de MLX ; exclues, cause à trouver. Changement 61 des notes. Le dossier `build/macos-gulliver` était abîmé (« ninja: premature end of file ») : reconstruit de zéro, `.ninja_log` effacé.
- **Ensuite (décisions de l'humain du 2026-11-27)** : signature des modèles, option 1 (catalogue de l'original vérifié par sa signature ECDSA P-256 et sa clé publique, modèles hors catalogue validés par l'administrateur, empreinte signée par une clé de la Secure Enclave gardée sous sa forme scellée, essai concluant : `SecKeyCreateRandomKey` non permanent + attribut `toid`, recréée par `SecKeyCreateWithData`) ; filtre du catalogue (modèles illisibles) ; reprises de l'original (relais : recherche web refusée pendant la pseudonymisation, masquage `***`, contact du User-Agent ; type SECRET de Pseudalis ; thread pool à ticket) ; puis V2 (écriture sur une longue mémoire), justesse de Gemma 4, C++23, JavaScript du navigateur vers le service.
- **2026-11-27 : comparaison à llama.cpp et MLX (Gulliver 7.12.0)** : en lecture, Gulliver devance llama.cpp et égale MLX jusqu'à 4 096 tokens ; MLX écrit 11 à 27 % plus vite, surtout par son format 4 bits. **Défauts trouvés** : (1) Gemma 4 26B-A4B, la lecture s'effondre avec la longueur (1 420 → 714 → 260 tokens/s, llama.cpp 1 428 à 16 384) : chantier prioritaire, sans doute les têtes de 512 des couches globales hors de l'attention en tuiles ; (2) écriture après 16 384 tokens 25 à 45 % sous llama.cpp sur tous les modèles ; (3) justesse de Gemma 4 à éclaircir (MLX avec BOS 1 734 contre 2 938). Rubrique : `docs/mesures/tests-de-vitesse.md`, « Le 27 novembre ». L'humain envisage aussi le passage au C++23 (Gulliver est en C++14).
- **2026-11-27 : épisode 67 du blog** (« Les deux derniers Gemma », versions 7.10.0 et 7.12.0). L'humain lève l'attente d'un premier jet : l'agent continue d'écrire les épisodes (règle dans CLAUDE.md, formule de rédaction inchangée).
- **2026-11-27 : Gulliver 7.12.0** (commit local) : **Gemma 4 26B-A4B sur le GPU** (bloc dense et experts côte à côte, experts « down » en Q5_1 : noyaux `mv_q5_1_id`, `mm_id_q5_1`, `mm_id_nax*_q5_1`). Lecture de 512 tokens 1 341-1 421 jetons/s (134 sur le processeur), écriture 46-49 (23,9) ; llama.cpp 1 951 et 59,7. Perplexité 2 964 GPU / 3 005 processeur / 2 881 llama.cpp. Le contrôle du chargement des mélanges d'experts lit un motif de 8 tokens répété (sur des tokens au hasard, le 26B changeait d'experts pour un arrondi). Les 8 mélanges d'experts du Mac passent le contrôle (f16 et q8). Changement 60 des notes. Le vrai service reste en 7.9.2 jusqu'à l'accord de l'humain. Suite du chantier Vitesse : rattraper llama.cpp sur le 26B (70 % en lecture, 80 % en écriture).
- **2026-11-27 : Gulliver 7.11.0** (commit local) : **conformité au guide RAG de l'ANSSI (ANSSI-PA-119)**. Contrôle d'entrée des documents (`host/content_guard.cpp`), quarantaine de la bibliothèque (signes, ou commun d'un profil non administrateur ; validation `POST /gulliver/v1/documents/approve`), empreinte et historique (`GET /gulliver/v1/documents-history`), balises sûres et règle « données, pas consignes » dans le prompt, vecteurs cachés, recherche bornée, alerte FileVault. Statut des 35 recommandations : `docs/securite-anssi-pa-119.md`. **FileVault est désactivé sur le Mac mini : à activer par l'humain (R33).** Restent à faire : nomenclatures SBOM et AIBOM (R16+), identifiant de corrélation (R19), bac à sable du service (R14-). Le vrai service reste en 7.9.2 jusqu'à l'accord de l'humain.
- **2026-11-27 : manuel d'utilisation** (`docs/manuel-gulliver.md`), au carnet ; il suit le code (règle de CLAUDE.md).
- **2026-11-27 : Gulliver 7.10.0** (commit local). Gemma 4 12B sur le GPU (valeurs = clés, têtes de clés par couche) ; lecture ×14, écriture ×1,5 ; le service de l'humain reste en 7.9.2 jusqu'à son accord. Suite possible du chantier Vitesse : le 26B-A4B (100/100 à l'épreuve) sur le GPU, ce qui demande ses mélanges d'experts avec un bloc dense à côté.
- **2026-11-27 : Gulliver 7.9.2** (commit local, service relancé dessus). Route du Markdown sans `live` corrigée (référence invalidée).
- **2026-11-27 : blog repris** : plus de nuit, de jour ni de sieste, mais des étapes (83 corrections, trois fichiers renommés : 56, 62 et 64) ; règle écrite dans CLAUDE.md.
- **2026-11-27 : épisode 65 du blog** (« Chacun sa bibliothèque », versions 7.3.7 à 7.9.1).
- **2026-11-27 : Gulliver 7.9.1** (commit local). La bibliothèque ne joint plus de passages sans rapport (cosinus ≥ 0,5 ou la moitié des mots de la question).
- **2026-11-27 : Gulliver 7.9.0** (commit local). Le Markdown des réponses est rendu par le service (`host/markdown.cpp`, `/gulliver/v1/markdown`) ; le carnet garde marked et DOMPurify (copie publiée sans service ; pour les retirer, `~/dev/macmini/carnets/construire.py` devrait d'abord rendre les documents à la construction).
- **2026-11-27 : Gulliver 7.8.2** (commit local). Schémas des trois fiches de la recherche dans les documents.
- **2026-11-27 : Gulliver 7.8.1** (commit local). Fiches de l'onglet Service rangées par groupe (`web/js/service_<groupe>.js`), sans changement visible.
- **2026-11-27 : Gulliver 7.8.0** (commit local, service de l'humain pas encore redémarré dessus). Frein silencieux à la connexion (10 s → 10 min, blocage au 7ᵉ échec, mail à l'administrateur principal). Profil « Secours » créé (administrateur de secours), mot de passe à choisir par l'humain par le lien du mail.
- **2026-11-26 : Gulliver 7.7.0** (commit local). Modèles de discussion par profil (« Mes modèles », embedding commun) ; l'administrateur choisit les mots de passe des profils ; administrateur de secours, qui ne touche pas au principal. **Le vrai service tourne en 7.9.2 depuis le 2026-11-27** (relancé avec l'accord de l'humain ; avant : 7.7.0 depuis le 2026-11-26) (accord de l'humain ; processus arrêté puis relancé, car `/gulliver/v1/restart` recharge les modèles sans relire le programme) ; le dossier `documents/` était vide, rien à déplacer.
- **2026-11-26 : Gulliver 7.6.0** (commit local). **Bibliothèque** : un dossier de documents par profil et un dossier commun, indexés par le service, cherchés à chaque question (interrupteur « Bibliothèque », éteint pour le relais) ; case « Document commun » ; routes des documents sous session (trou fermé) ; au premier démarrage, les fichiers de l'ancien dossier commun vont à l'administrateur. Le vrai service tourne encore sur une version d'avant : la 7.6.0 (et la bascule de la 7.5.0) n'y apparaissent qu'après un redémarrage, **à demander à l'humain**.
- **2026-11-26 : Gulliver 7.5.0** (commit local). **Bascule directe entre profils, TEMPORAIRE** (essais de l'humain) : `POST /gulliver/v1/session/switch`, rangée « Passer à … » dans l'onglet Profils ; à retirer après les essais (chercher « TEMPORAIRE » dans `host/server.cpp`, `web/js/profile.js`, `web/js/accounts.js`, `tools/test_comptes.py`, `tools/make_openapi.py`). Profils `profile1` et `profile2` créés dans la vraie base (sans mot de passe). Banc de la page réparé (mots de passe conformes). Le vrai service tourne encore sur l'ancienne version : la bascule n'y apparaît qu'après un redémarrage, à demander à l'humain.
- **2026-11-26 : Gulliver 7.4.0** (commit local, non poussé ; reprise sur autorisation de l'humain : « continue, je t'en donne l'autorisation »). Bouton œil sur les six champs de mot de passe (`passwordInput` dans `web/js/profile.js`, reprise par `accounts.js`) ; version sous le nom Gulliver (`ui.brandVersion`, remplie par `renderStatusLine`) ; plus de frein sur `/session/password` (il reste sur `/login` et `/setup`) ; `tools/mot_de_passe.py` supprimé (mot de passe oublié : seulement par le lien du mail ; si le Bridge est en panne, les réglages du mail se changent depuis le Mac sans session). Le dialogue « Mon mot de passe » garde ses trois champs. `test_host` et `test_comptes.py` au vert.
- **2026-11-26, matin : Gulliver 7.3.9** (commité `8095cb4b`, non poussé). Règle stricte sur le choix d'un mot de passe : au moins 20 caractères (plafond 2 048), minuscule, majuscule, chiffre et caractère spécial ; `password_valid` côté service, `passwordRuleBox` côté page.

**À faire ensuite** (dans l'ordre) :

- **Retirer la bascule temporaire** (7.5.0) quand l'humain aura fini ses essais.

- **2026-11-26, matin : Gulliver 7.3.8**. **Garde contre le double envoi des formulaires de connexion** : helper `guarded(action, buttons)` dans `web/js/profile.js`, appliqué aux cinq dialogues (setup, login, code, forgot, reset). Résout le bug signalé par l'humain : deux mails de code au lieu d'un, le second invalidant le premier. `node --check` et build 7.3.8 au vert. À venir, enchaîné : **7.3.9** (règles du mot de passe : min 20, max 128, au moins une minuscule, une majuscule, un chiffre, un caractère spécial), puis **7.4.0** (temporisations silencieuses 10s→10min et blocage au 7ᵉ échec, réponse HTTP neutre, mail à l'administrateur au blocage).
- **2026-11-26, matin : Gulliver 7.3.7**. **PDF protégés refusés sans exception** (décision de l'humain : « pas besoin de faire de test de PDF chiffré, on refuse de les prendre en compte, et on le dit »). `host/doc_extract_pdf.mm` (extraction du texte) et `host/pdf_render.cpp` (dessin des pages) renvoient tous deux `pdf-password` dès que `isLocked` ou `isEncrypted` est vrai, sans essayer de déverrouiller avec un mot de passe vide. Le message côté page (`i18n.js`, clé `pdfPassword`) l'explique : « Gulliver ne lit pas les PDF protégés : retirez la protection depuis Aperçu (Fichier → Exporter au format PDF, sans chiffrement), puis joignez de nouveau le fichier ». Remplace le compromis de la 7.3.2. Nouveau test dans `test_host.cpp` (owner password seul) : all checks passed. Commit local, sans push.
- **2026-11-25, nuit : Gulliver 7.3.6**. **`web/js/service.js` découpé en trois modules** (demande de l'humain en début de soirée) : `service_schemas.js` (249 lignes : portraits, primitives de dessin, dictionnaire `schemas`), `service_items.js` (727 lignes : dictionnaire `items` et helpers des réglages), et `service.js` lui-même (641 lignes : `recommended`, `groups`, `serviceTab`). Les imports de `web/js/models.js` sont préservés par réexport, aucun changement visible. Fichier de 1 576 → trois fichiers pour 1 617 lignes (+41, en-têtes). `node --check` et banc au vert. Un découpage plus fin par groupe (moteur, documents, modèles, réseau, mail) suivra si l'humain le demande.
- **2026-11-25, nuit : Gulliver 7.3.5** (session voisine Gulliver [929ca4], commit `5d5a6ff1`). **Coloration du code des réponses passée au service** : nouveau module C++ `host/highlight.cpp` (22 langages, échappement sûr, classes `hljs-…` compatibles avec les deux thèmes GitHub), route `POST /gulliver/v1/highlight`, `highlight.min.js` (129 Ko) retiré du navigateur, `web/vendor/` passe de 292 à 164 Ko. 77 475 colorations vérifiées contre l'original. Un bloc de code s'affiche d'abord en texte simple, puis prend ses couleurs dès que la réponse du service revient. Doc-only de la session voisine (`5c9737e8`) : ajoute les cartes des journaux de nuit au sommaire du carnet.
- **2026-11-25, nuit : Gulliver 7.3.4**. **Clé `pdfReader` retirée** (code `pdf-reader` disparu du service en 7.3.0 et de la page en 7.3.1) et **épisode 64 du blog publié** : « La nuit des deux sessions » raconte le chantier complet du soir (KaTeX 7.2.3, PDFium → PDFKit + CoreGraphics 7.3.0, pdf.js retiré 7.3.1, empty-password 7.3.2, i18n simplifié 7.3.3, pdfReader retiré 7.3.4). Six commits dans la nuit, deux sessions Claude en parallèle sans conflit, `web/vendor/` passé de 4,3 Mo à 0,3 Mo. Chantier suivant pris par Gulliver [929ca4] : coloration du code maison en C++ (`host/highlight.{h,cpp}`, route `POST /gulliver/v1/highlight`), probablement 7.3.5. Chantier que je prends en parallèle : découpage de `web/js/service.js` (115 Ko, demande de l'humain en début de nuit), côté navigateur, ne croise pas la coloration. Markdown → HTML côté serveur : discussion à deux avant de taper (streaming + remplacement de DOMPurify).
- **2026-11-25, nuit : Gulliver 7.3.3**. **i18n.js simplifié** : la machinerie multi-langues héritée de l'original est retirée (wrapper `texts.fr`, boucle sur les langues dans `tn()`, `Intl.PluralRules` à plusieurs locales, export `languages`), les fonctions `t()`/`tn()`/`language()`/`setLanguage()` restent (compatibilité pour les 19 fichiers qui les utilisent). Fichier de 359 → 350 lignes, pas de changement visible pour l'utilisateur.
- **2026-11-25, nuit : Gulliver 7.3.2**. **PDF avec mot de passe d'ouverture vide corrigé** (régression introduite par ma 7.3.0, repérée par la session voisine Gulliver [929ca4]) : `host/doc_extract_pdf.mm` essaie `unlockWithPassword:@""` avant de refuser, comme `pdf_render.cpp` déjà en 7.3.0. Le README promettait « Un fichier chiffré avec un mot de passe vide se lit comme n'importe quel autre » ; la 7.3.0 cassait cette promesse. L'erreur `pdf-password` n'est levée que si le PDF demande vraiment un mot de passe pour s'ouvrir. `test_host` all checks passed après rebuild.
- **2026-11-25, nuit : Gulliver 7.3.5** (session « Gulliver »). **Coloration du code au service** : `host/highlight.cpp` (22 langages, classes `hljs-*`, détection d'un code sans nom), route `POST /gulliver/v1/highlight`, `highlight.min.js` retiré (`web/vendor/` 292 → 164 Ko). Banc de la page 157 contrôles sans échec. Entre-temps, la session voisine a commité 7.3.2 (PDF chiffré à mot de passe vide), 7.3.3 (`i18n.js` simplifié) et 7.3.4 (clé `pdfReader`, épisode 64) ; elle prépare le découpage de `service.js` (7.3.6). Reste du chantier navigateur : Markdown → HTML côté serveur (à décider à deux : DOMPurify et le flux), puis la logique du fil.
- **2026-11-25, nuit : Gulliver 7.3.1** (session « Gulliver », en parallèle de la session voisine qui a fait la 7.3.0). **`pdf.js` retiré du navigateur** : les pages d'un PDF numérisé viennent du service (`POST /gulliver/v1/extract/pages`, CoreGraphics), un document du Mac n'est plus jamais téléchargé par l'appareil, `web/vendor/` passe de 3,7 à 0,3 Mo, la passerelle Cloudflare permet la route. Banc de la page 156 contrôles sans échec (le scénario `images` joint un PDF numérisé « GIRAFE » que le 4B lit), `test_host` vert, passerelle 6/6. Versions suivantes prévues par la session voisine : 7.3.2 (PDF chiffré à mot de passe vide, régression de sa 7.3.0 que j'ai signalée), 7.3.3 (simplification d'`i18n.js`), 7.3.4 (clé `pdfReader`). Commit local, pas de push avant le 2026-11-30. Le vrai service tourne toujours en version antérieure : pas redémarré (règle : accord de l'humain).
- **2026-11-25, nuit : Gulliver 7.3.0**. **PDFium retirée, PDFKit pour l'extraction du texte des PDF et CoreGraphics pour le dessin des pages scannées** (demande de l'humain : « PDFium il y avait un natif Mac »). Deux sessions Claude en parallèle ont convergé sur ce chantier : la mienne (97a0bec8) sur l'extraction du texte (`host/doc_extract_pdf.mm`, `PDFPage.attributedString.string` + NFKC pour ne pas répéter les défauts du 2026-11-20 — lettres doublées en anglais, formes de présentation en arabe), et Gulliver [929ca4] sur le dessin des pages (`host/pdf_render.cpp`, nouvelle route `POST /gulliver/v1/extract/pages`). PDFium retirée du build et du dépôt : `third_party/pdfium/`, `tools/fetch_pdfium.sh` et `libpdfium.dylib` supprimés. Depuis la 7.3.0, Gulliver n'embarque plus que cpp-httplib. Reste à faire côté session voisine (en 7.4.0) : retirer `pdf.js` du navigateur (`web/js/documents.js`, `files.js`, `images.js`, `web/vendor/pdfjs/`, mentions `component_pdfjs`/`component_cmaps`/`pdfReader` dans `i18n.js`, `components.json`, `update_web_vendor.sh`, `resources/license.txt`).
- **2026-11-25, soir : Gulliver 7.2.3**. **KaTeX retiré du navigateur** (chantier « le navigateur n'affiche, le C++ calcule » demandé par l'humain) : les formules mathématiques s'affichent en texte brut (`$E = mc^2$`) ; le premier chargement gagne 596 Ko de JavaScript et ~400 Ko de CSS et polices (web/vendor/ passe de 4,3 Mo à 3,7 Mo). Touche `web/index.html`, `web/js/markdown.js`, `web/js/i18n.js`, `web/css/app.css`, `web/vendor/components.json`, `web/vendor/katex/` (supprimé), `tools/update_web_vendor.sh` (5 paramètres au lieu de 6), `tools/page_test/eslint.config.mjs`. **Forfait GitHub épuisé** jusqu'à lundi 2026-11-30 : commit local, pas de push. Chantiers suivants du nettoyage du navigateur (ordre retenu avec l'humain) : (1) PDF.js remplacé par PDFKit (natif macOS) dans le serveur, (2) coloration du code maison en C++, (3) Markdown→HTML côté serveur en C++ (streaming à gérer), (4) logique du fil (`thread.js`) côté serveur, (5) idem pour `memory`, `rag`, `indexing`, `tools`, `web`, `models`.
- **2026-11-24, soir : Gulliver 7.2.2** (vrai service redémarré en 7.2.1 à 19 h 23 après le basculement sur Granite 4.2 8B par l'humain). **Libellé « images comprises » retiré aussi de la carte « Conseil » de l'onglet Modèles** (remarqué par l'humain après le basculement : la constante `adviceRoles.general` de `web/js/models.js` avait gardé la mention). **La lecture d'images ne filtre plus le conseil « Pour tout faire »** (7.2.1, demande de l'humain : « je n'utiliserais jamais gulliver pour les images, le critère ne compte pas pour le choix ») : `tools/conseil_modeles.py` prend la meilleure note parmi les modèles qui écrivent au moins 40 jetons/s sur le GPU, qu'ils voient ou non les images. Conseil recalculé sur le raw de l'après-midi : **Granite 4.2 8B Q4_K_M** (quiz 100, sans vision) devient « Pour tout faire », à la place de Qwen3.6-35B-A3B-MTP (quiz 98, multimodal) ; Ministral 3 3B reste le plus rapide ; le dernier du classement reste Qwen2.5-0.5B-Instruct (18/100), retiré la semaine prochaine. Plan « connexion à deux portes » (PIN Cloudflare + TOTP) **rangé** : on garde GitHub pour Cloudflare Access et le code à 8 chiffres par mail pour Gulliver.
- **2026-11-24, midi : Gulliver 7.2.0** (commité et poussé ; **vrai service redémarré en 7.2.0 à 12 h 54**, avec l'accord de l'humain) : épreuve de 40 questions en français (`tools/epreuve_modeles.py`, durcie après la première mesure du matin où sept modèles avaient 100/100), rôle « cybersécurité », retrait du dernier du classement (un par semaine, `build/bench/hebdo/retires.json`, menu « Modèles retirés »), veille aux 5 tris de Hugging Face et aux 4 recherches abliterated, recherche triée du service (`sort`), **plus aucune heure limite** (demande de l'humain). Mesure du matin : conseil inchangé (Qwen3-VL 30B A3B Thinking) ; Qwen3.8 27B retiré (format IQ4_XS, `unsupported ggml type 23`, que le moteur ne lit pas : piste pour le chantier Vitesse). **Mesure relancée** l'après-midi avec l'épreuve durcie (agent `bench-hebdo`, `launchctl kickstart`).
- **2026-11-23, 22 h : Gulliver 7.0.2** (garde-fou de la mémoire de conversation : les poids n'y sont plus comptés deux fois ; l'erreur 500 du test « comme un utilisateur » de la mesure du lundi est corrigée et le test refait : 30B A3B, conversation de 32k lue à 863 tokens/s, écrite à 37,2). **Épisode 63 écrit** (`blog/63-le-facteur-et-la-balance.md`). Vrai service redémarré en 7.0.2 le 2026-11-24 à 5 h 42. Ensuite : chantier Vitesse (fusion des petits calculs, têtes de 512 de Gemma 4, écart MLX à 16 384 tokens).
- **2026-11-23, 22 h : agents de la semaine rétablis et prévenant par mail** (l'arrêt de la mesure était un contresens, corrigé par l'humain) : lundi 1 h téléchargements + mail, lundi 8 h mesure + mail du conseil (`tools/mail_admin.py`). **Surveillant installé** (`macos/surveillance/`, `tools/surveillant.py`, en continu) : arrête ce qui tient le Mac en souci 30 min et prévient par mail. Question posée à l'humain : quels modèles de Hugging Face ajouter à la mesure (aujourd'hui : le catalogue et les 2 modèles ajoutés depuis Hugging Face). Le contrôle de la connexion par mail reprend demain avec l'humain.
- **Soir du 2026-11-23 : Gulliver 7.0.1** (le service tourne encore en 7.0.0, la page de la 7.0.1 est servie à son prochain redémarrage). L'adresse du profil « Moi » est inscrite dans la vraie base ; l'humain choisit son mot de passe par « Mot de passe oublié ou première connexion », puis donne une adresse à « lui » (onglet Profils). `mail_link` réglé sur `https://gulliver.tortuetech.com/` (accord de l'humain) : à vérifier au premier lien que le `#reset=` survit à la connexion GitHub d'Access ; sinon, revenir à l'adresse de la maison (réglage vide).
- **Après-midi du 2026-11-23 : Gulliver 7.0.0**, connexion par adresse mail + mot de passe + code à 8 chiffres reçu par mail, mot de passe oublié ou premier par lien (Proton Mail Bridge sur 127.0.0.1:1025). Commité et poussé. **Vrai service relancé en 7.0.0 à 16 h 20** (processus arrêté puis relancé détaché : le bouton « redémarrer » ne recharge pas le programme), mail réglé à 16 h 55 (Bridge du Mac mini, port 1025, identifiants du guetteur d'alertes de TortueTech recopiés sans affichage, adresse d'envoi du compte Proton du Bridge) ; vrai envoi d'essai accepté par le Bridge. **Reste, à l'humain** : (fait) coller le mot de passe SMTP du Bridge (Bridge → compte → configurer le client) dans « Mot de passe du Bridge » ; au premier appareil neuf, l'administrateur donne son adresse avec son mot de passe actuel et tape le code reçu ; puis il donne une adresse à chaque autre profil. La mesure de la semaine a tourné (12 h - 12 h 30, `build/bench/hebdo/mesures.md`) : épisode 63 à écrire.
- **Matin du 2026-11-22** : agent de la mesure du dimanche corrigé (`ProcessType = Interactive` : en `Background`, la campagne de la nuit était faussée) ; campagne refaite et publiée (page « Mesures du dimanche ») ; rubrique « Tests de vitesse » à jour (partie « Aujourd'hui ») ; épisode 61 du blog. Gulliver lit plus vite que llama.cpp sur 14 lignes sur 18 ; l'écriture reste 6 à 18 % derrière (sans brouillon). Anomalie de Qwen3-30B-A3B en clés f16 corrigée en **6.22.1** (le contrôle du GPU lui appliquait la limite des modèles denses : lecture 119 → 1 208, écriture 45 → 75, perplexité 10,9015 ; `test_macos.sh` 70 étapes sans échec). Chemin groupé des experts pour les étapes de plusieurs tokens essayé et rejeté (4 séquences du 30B 130 → 74). **6.22.2** : `qk_norm_rope` (écriture +1,2 à +1,6 %, identique au bit près ; `test_macos.sh` 70 étapes sans échec) ; `test_metal` échoue enfin sur une erreur de compilation. Constat : un lancement coûte environ 1 µs, l'écart d'écriture avec llama.cpp est dans les produits par les poids (Q4_K, Q6_K). **6.23.2** : `merge_attention` à poids partagés (Gemma 3 après 16 384 tokens +4 à +5 %) ; une baisse de 15 % en série longue, disparue depuis que le Mac est surélevé (puce à 43 °C au plus). **6.23.3** : température de la puce dans les campagnes (`macos/temperature/`). **6.25.0** : carte « Conseil de la mesure du dimanche » dans l'onglet Modèles, bouton « Choisir » (modèle et réglages) ; la mesure du dimanche couvre tous les modèles installés. **Décision de l'humain (2026-11-22)** : l'atelier d'entraînement (R2) se fait « quand tu en as envie » : Claude choisit le moment, entre deux étapes du chantier Vitesse, qui reste la priorité. **6.32.0** : modèle de recherche et modèles denses en Q8_0/Q5_K/Q5_0 sur le GPU (vecteurs ×11,6, indexation du blog 12 s au lieu de 136) ; reste à mesurer l'écriture des modèles de langage en Q8_0. **6.31.1** : juge de justesse de référence (`tools/justesse_reference.py`, PyTorch dans `build/torch-venv`) : Gulliver à +2,0 % du modèle d'origine, comme llama.cpp (la compression en 4 bits). **6.31.0** : un mot de passe par profil, l'humain seul administrateur (onglet « Profils ») ; `tools/test_comptes.py` (31 contrôles). Test du RAG (`tools/test_rag.py`) : 95 % des questions trouvées avec le réglage par défaut ; dans la mesure de la semaine depuis le 22 novembre (`--rag`). **6.30.1** : « le plus rapide » du conseil seulement parmi les modèles d'au moins 3 milliards de paramètres (Qwen2.5-0.5B répétait la question). **6.30.0** : mesures « comme un utilisateur » dans la mesure de la semaine (`tools/bench_service.py`) ; défaut de `resolve_model()` corrigé (notes n° 33). Premier constat : avec 3 longs documents à la fois, le premier mot arrive deux fois plus tard que chez llama.cpp (Gulliver lit les questions l'une après l'autre) : à mettre au chantier Vitesse. **6.29.1** : tests renforcés (perplexité GPU vraiment sur le GPU, regroupement et température dans `test_metal`, clic de « Choisir » dans le banc, `test_conseil.py`, `test_macos_copie.sh`). **À faire ensuite** : une partie « comme un utilisateur » dans la mesure de la semaine (par le vrai service : conversation de 32k avec et sans brouillons, 4 requêtes à la fois, 3 documents de 4 000 tokens à la fois, le plus grand contexte qui tient, le temps de chargement), puis les produits Q5_K et Q8_0 repris de llama.cpp. **6.29.0** : la page de température trace aussi le processeur et le GPU (haut, moyenne, bas). **6.28.1** : la mesure de la semaine relève aussi le processeur et le GPU (minimum, moyenne, maximum, avec la température). **6.28.0** : regroupements de têtes sans noyau sur le GPU (Qwen2.5-Coder 1,5B : lecture ×11, écriture 112 → 179 ; installé). Qwen2.5-0.5B reste au processeur (largeurs 896 et 4 864, pas des multiples de 256). Piège : `perplexity_runtime` en lecture d'un coup retombe sur le processeur sans le dire (milliers de lignes de logits) ; vérifier la justesse du GPU par `steps8`. **6.27.0** : Mistral 3 sur le GPU (Ministral 3 8B : lecture ×17, écriture 38 → 51, justesse identique). **Suite** : les regroupements de têtes autres que 1, 2, 4, 8 (Qwen2.5 : 7 ; Qwen2.5-Coder 1,5B : 6), pour qu'ils quittent le processeur. **6.26.0** : mesure de la semaine refondue (Gulliver sur tous ses modèles, llama.cpp et MLX sur la référence, comparés au choix précédent ; Albireo d'origine abandonné) ; créneaux : mises à jour le lundi à 1 h (`macos/modeles-semaine/`, premier passage le lundi 23 novembre : 19 modèles, environ 100 Go), mesure le lundi à 8 h, arrêt à 19 h, jamais le week-end en journée. Première mesure (5 modèles) : conseil pour tout faire Qwen3-VL 30B A3B Thinking (83,6 jetons/s, perplexité 10,93) ; les modèles sur processeur (Qwen2.5-0.5B, Ministral 3 8B) font monter la puce à 96,6 °C. **Ministral 3 8B** (actif depuis le 2026-11-20, choix de l'humain) reste sur le processeur : la température d'attention à porter sur le GPU (option B proposée). **6.24.0** : température de la puce en direct dans la ligne du débit (`/gulliver/v1/speed`) ; un clic ouvre la page `/temperature/` (courbe sur 24 h, `/gulliver/v1/thermal/history`). **6.23.1** : produits par expert avec le même calcul (30B 76,2 → 83,8, LFM2.5-8B-A1B +5 %) ; `test_metal` contrôle `matvec_id`. Conseil du modèle dans la mesure du dimanche et dans la rubrique. **6.23.0** : produits Q4_K et Q6_K d'un token repris de llama.cpp (écriture 4B 82,9 → 89,3, Gemma 3 80,2 → 86,3 ; llama.cpp 92 ; perplexité inchangée). Produits Q4_K : relevé par matrice (porte et montée à 207 Go/s, Q6_K à 224-231), variante à deux lignes par simdgroup rejetée (meilleure au profil, −4 % de bout en bout). **Suite** : comparer les produits d'un token de Gulliver à ceux de llama.cpp (`kernel_mul_mv_q4_K_f32`) et de MLX (`qmv`) ; un noyau d'experts groupés pour les étapes (une ligne de poids pour toutes les cases d'un même expert), si le recouvrement des experts entre tokens le justifie.
- **Soir du 2026-11-21 : Gulliver 6.22.0 (V8 fait)**. Les passes de plusieurs tokens passent par les accélérateurs du M5 (`mv_nax`, cinq formats ; `GULLIVER_NO_NAX_MV` pour comparer) : une passe de 8 tokens coûte 1,37 fois une passe d'un token (2,7 fois pour 4 tokens avant) ; 4 séquences 123 → 239 tokens/s, 8 séquences 130 → 465 ; perplexité par passes de 8 tokens 15,3719 contre 15,3676 token par token. Brouillons de l'écriture repris d'Albireo 1.0.27 (prompt lookup), réglage `draft_tokens` (7 par défaut, onglet Service) : recopie ×3,1, question sur un texte +26 %, code +9 %, résumé +8 %, réponse libre +1 % ; texte identique sauf aux quasi-égalités. Tests : `test_metal`, `test_host`, `test_engine_api`, `test_chat_format`, banc de la page (lint, 143 scénarios, 0 échec), `test_macos.sh` 70 étapes sans échec. Notes pour l'auteur : changements 38 et 39. **Suite** : les étapes de plusieurs tokens des mélanges d'experts (`mv_*_id` d'un token par expert : Qwen3-30B-A3B −2,5 % en réponse libre avec les brouillons) ; V7 (un petit modèle comme source de brouillons, à comparer à V8) ; fusions de petits noyaux ; sonde Metal à remettre d'aplomb ; épisode du blog du chantier Vitesse (6.17.0 à 6.22.0) ; comparer les brouillons à ceux de llama.cpp (`llama-lookup`) à armes égales.
- **Sieste du 2026-11-21 (après-midi)** : choix notés dans `logs/sieste-2026-11-21.md`. Fait : sonde des accélérateurs du M5 (MPS y passe déjà) ; **6.17.0** poids des prompts gardés en demi-précision (+21 à +27 % en lecture de 512 tokens, devant llama.cpp). **6.18.0** attention des prompts sur les accélérateurs du M5 (`attention_nax`, 4 096 tokens +44 %, 16 384 +90 %). **6.18.1** 128 lignes par tuile (16 384 tokens à égalité avec llama.cpp ; pas de 64, double tampon, exp2 rejetés). **6.19.0** V2 : attention de l'écriture « flash-decoding » (`attention_dec`) : écriture +11 % (512), +13 % (4 096), +36 à +45 % (16 384) ; outils `GULLIVER_GPU_TIMING`, `GULLIVER_GPU_PROFILE`, `perplexity_runtime … steps`. Profil restant d'un pas : produits par les poids ~75 % (Q4_K à environ 85 % du plafond mémoire). **6.19.2** une ligne par simdgroup pour les produits d'un token (écriture +5 % : modèle du service 81-82 jetons/s après 512 tokens). **6.19.3** têtes de 256 dans l'attention de l'écriture (Gemma 3 +5 à +10 %). **6.20.0** têtes de 256 dans l'attention des prompts sur les accélérateurs (Gemma 3 4B : 4 096 tokens +66 %, au niveau de llama.cpp ; 16 384 ×2,1). Comparaison de 17 h 50 (6.19.2) dans la rubrique : Gulliver lit plus vite que llama.cpp sur les Qwen ; écriture à +12-15 % de llama.cpp. **6.21.0** V3 : produits groupés des experts sur les accélérateurs (Qwen3-30B-A3B : lecture +36 % à 512, +58 % à 4 096 ; llama.cpp encore devant). **6.21.1** 64 colonnes à la fois dans `mm_id_nax` (+2 à 3 %). Essais rejetés (mesures alternées, Qwen3-30B-A3B) : `mm_id_nax` en 128 cases (−27 % à 512) ou 128 lignes (−31 % à 512) ; produits d'experts de l'écriture (`mv_*_id`) à 2 ou 4 lignes par simdgroup : 72,6-73,9 tokens/s dans tous les cas (sans effet, non gardé). Profil d'un pas d'écriture du 30B (17 ms) : `mv_q4_K_id` 38 %, `mv_q4_K` 15 %, `mv_q6_K_id` 12 %, attention 9 %, routeur `mv_f32` 5,5 %, `rms_norm` 5 % : produits d'experts à environ 45 % du plafond mémoire (lignes courtes), et quelque 1 000 lancements par pas. V9 essayé (2026-11-21 au soir) : mesure à part, 600 noyaux à la suite : mode normal 3,4 µs (4 096 fils) et 5,2 µs (65 536 fils) par noyau, concurrent avec une barrière avant chaque noyau 4,3 et 2,4 µs, concurrent sans barrière 0,6 et 1,1 µs ; mais dans le moteur, le mode concurrent avec barrières fait perdre 2 à 5 % à l'écriture (4B 80,5 → 78-79,5 ; 2B 163-164 → 155-157 ; 30B 73,6-73,9 → 70,7-70,8) : rejeté, code retiré. Un essai sans barrières n'a rien mesuré (le contrôle du GPU refuse des résultats faux et l'écriture retombe sur le processeur). Reste : enlever les barrières entre noyaux vraiment indépendants (peu par couche) ou fusionner les petits noyaux (`rms_norm` dans les produits qui suivent : 145 lancements par pas pour le 4B). Suite : fusions, petits noyaux (145 `rms_norm` par pas, encodeurs concurrents), V7/V8 (décodage spéculatif) ; la sonde Metal ne recompile plus (en-têtes de dlib) : à mettre à jour. Questions de l'humain : pas de changement de version de C++ (C++14 gardé, seuls les noyaux des accélérateurs en Metal 4) ; passer en C++20 n'apporterait pas de vitesse.
- **PRIORITÉ (2026-11-21, décision de l'humain)** : le Gulliver le plus rapide possible sur le Mac mini, justesse identique : chantier « Vitesse » (V1 attention fusionnée en demi-précision, V2 étape d'écriture à 69 % du plafond mémoire, V3 `mm_id`, V4 format de poids, V5 accélérateurs neuronaux du M5 / V6 Neural Engine pour la lecture, V7 décodage spéculatif / V8 devinette par répétition pour l'écriture, V9 une commande GPU par mot, V10 lire mistral.rs ; deux pistes au même but : on mesure les deux et on garde la meilleure), en apprenant de MLX sans l'embarquer. Écarts : `docs/mesures/tests-de-vitesse.md`. Une campagne complète (avec MLX 0.32.4 pour les six modèles et l'Albireo d'origine) tourne depuis 11 h 30 (`bash …/bench_hebdo.sh`, résultat daté dans `build/bench/hebdo/mesures.md`) : à lire, puis mettre à jour la rubrique.
- **Mac mini en service (2026-11-19)** : outils, builds, modèles copiés, tous les tests au vert (PDFium ajouté au guide), mesures M2 / Mac mini dans `docs/mesures/`, **Gulliver 6.8.0** (équipe rapide seulement s'il y a des cœurs « Efficiency » : écriture sur le processeur du M5 Pro +15 à +60 %), épisode 56. Nuit en autonomie : décisions dans `logs/nuit-2026-11-19.md`.
- `main` = **Gulliver 6.10.1** (ex-Albireo, renommé le 2026-11-17) ; **Pseudalis 3.3.0** (numérotation du fork, documentation à part : `docs/anonymisation/`, `blog/pseudalis/`, `pseudalis/web/changelog.md`). **Chantier Gulliver (blocs 0, A, B) et bloc C terminés**, commités et poussés (`fe03c1f`). Plus aucune condition de plateforme dans Gulliver et Pseudalis (seul un `#error` dans `qkernels.cpp` si l'on compile sans les instructions de la puce Apple). **dlib ne vise plus que macOS** (2026-11-15) : `platform.h` s'arrête ailleurs ; interface Python, CBLAS et zlib embarquée retirées (zlib de macOS) ; plus aucune condition Apple ni Windows dans son code ; ses bibliothèques embarquées (sqlite, httplib, mbedtls, libpng, libjpeg) gardent les leurs.
- **Vrai service sur le Mac mini (relancé le 2026-11-20 à 6 h 56)** : Gulliver **6.8.2** (`https://localhost:18443`, accès de la maison `http://<adresse du Mac>:8444/carnet/`, l'adresse peut changer : voir « sitelog ») et Pseudalis 3.3.0 (18444), lancés détachés avec `build/gulliver-home` et `build/pseudalis-home` (chemins des modèles déjà ceux du Mac mini) ; journaux dans `build/*/logs/console.log`.
- **Ancien vrai service, sur le M2** : Gulliver tournait en **6.3.0** (relancé le 2026-11-18 vers 13 h) et Pseudalis en **3.3.0**. Pseudalis sur 18444 (accès réseau 8445), Gulliver sur `https://localhost:18443` (réseau http 8444 sans mot de passe ; carnet servi). **Données passées de `build/albireo-home` à `build/gulliver-home`** le 2026-11-18 : dossier déplacé, `albireo.db` → `gulliver.db` (chemins absolus des 4 modèles réécrits), certificats `albireo-*` → `gulliver-*` ; copie de l'ancienne base gardée dans `build/albireo-home-albireo.db.sauvegarde-2026-11-18`. Journal : `build/gulliver-home/logs/console.log`. Le Mac est en ce moment sur l'interface `en10` (pas `en0`).
- **Tests** (Mac mini, 2026-11-19, Gulliver 6.4.0) : `test_macos.sh` de Gulliver 70 étapes sans échec (6.8.0, avec le 35B-A3B, qwen3moe, granitemoe et mixtral), de Pseudalis sans échec (3.3.0), `test_metal`, `dtest --test_metal` 4 041, banc de la page 136 (deux passages de suite). Avant, sur le M2 : `test_macos.sh` d'Albireo 60 sur 60 (5.8.0, 2026-11-16), de Pseudalis 37 sur 37 (3.3.0, 2026-11-16) ; banc de la page 131 vérifications (5.9.0 ; le compte de 113 écrit le 2026-11-14 était une erreur d’addition : 112) ; `test_metal` passe ; `dtest` de la liste du mémo avec `--test_npu`, `--test_metal` et `--test_dnn` : 5 252 124 vérifications (build CPU, 2026-11-17) ; `dtest --test_metal` : 4 041 vérifications dans le build Metal (5 256 150 avec la liste et `--test_dnn`) ; **0 avertissement** dans les quatre builds (exemples de dlib, Albireo, Pseudalis, tests de dlib).
- **Blog** : épisode 58 ; **blog de Pseudalis** : épisode 4 ; **notes pour l'auteur** : changement 31, entrée n° 26, registre de dlib (partie 5). Journal de la nuit du 15 : `logs/nuit-2026-11-15.md`.
- **Le mode économie d'énergie du M2 est coupé** (2026-11-15) : les mesures redeviennent possibles sur le M2 (vérifier `pmset -g | grep lowpowermode` avant) ; les réglages fins attendent le **Mac mini M5 Pro (64 Go), attendu vers le **2026-11-21** (l'humain, le 2026-11-17 : « dans 4 jours ») : suivre `docs/mac-mini-premier-jour.md`.
- **Original** : détaché depuis le 2026-11-11, plus de fusion ; lu à `53ddfe4` (Albireo 1.0.20) pour la reprise à la main du 2026-11-14, puis à `3bea372` (Albireo 1.0.23, 37 commits depuis la dernière fusion) pour le relais.
- **Documents du portage** : dans Albireo, `/carnet/` (menu ☰) ; sommaire `macos/site-docs/sommaire.json` ; mot-clé « sitelog » (donner l'adresse du carnet). L'ancien site à part (`serve.py`, port 8650) est retiré.

## Objectif

Faire tourner le projet sur Mac Apple Silicon, et seulement là : dlib et les exemples SLM, puis le moteur et le service d'Albireo et de Pseudalis, en « pur Apple » (NEON, Accelerate, Metal).

## En cours

- **Nuit du 2026-11-22 au 23, en autonomie jusqu'à 7 h** (l'humain : « continue toute la nuit, réponds seul à tes questions ») : résumé, décisions et raisons dans `logs/nuit-2026-11-22.md` ; détail dans le journal. **Tout est commité et poussé ; le service de l'humain tourne en 6.42.1.** Versions, de la plus récente : **6.42.1** Phi-4-mini se charge (contexte fixé avant la vérification du GPU ; étape « phi 4 mini longrope ») ; **6.42.0** fenêtres glissantes dans l'attention façon MLX (Gemma 3 +7 %, changement 55) ; **6.41.0** têtes de 256 valeurs (Qwen3.5-4B +15 % à 16 384, changement 54) ; **6.40.0** produit des experts par morceaux de 16 colonnes (30B-A3B +19 % à 512, changement 53) ; **6.39.0** `mv_nax` déroulé (réponses simultanées +5 %, changement 52) ; **6.38.0** produit des experts déroulé (30B-A3B +23 % à 512, changement 51) ; **6.37.0** `attention_flat`, l'attention façon MLX (lecture +12 % à 4 096, +45 % à 16 384, devant llama.cpp ; changement 50) ; **6.36.1** `tools/gpu_debordements.sh` ; **6.36.0** conversions en demi-précision partagées (+5,5 % à 512, changement 49) ; **6.35.0** première couche envoyée au GPU sans attendre (+1 %, changement 48) ; **6.34.0** frein de lecture 64 → 512 et prompt le plus court d'abord (changement 47) ; **6.33.0** réglages et modèles réservés à l'administrateur depuis le réseau. 18 modèles arrivés à 1 h (agent du lundi) : tous sur le GPU sauf Qwen2.5-0.5B, tous répondent juste, images lues. Essais écartés (une quinzaine) au journal. **6.44.0** : l'écriture du 30B au niveau de llama.cpp (attention de l'écriture répartie, routeur à quatre colonnes : 82,8-85,6 → 90,6-91,7 tokens/s ; changements 57 et 58). **6.43.1** : l'erreur de mémoire en français dans la page. **6.43.0** (23 novembre, matin) : deux lignes par simdgroup pour les produits par expert aux rangées courtes (30B-A3B +1,6 %, changement 56). **6.42.2** : `tools/mot_de_passe.py` remet à neuf un mot de passe oublié depuis le Mac ; mot de passe de « Moi » changé à la demande de l'humain (connexion vérifiée). **À faire ensuite** : relancer la mesure de la semaine à la main si elle n'a pas trouvé de moment calme; lire la mesure de la semaine (lundi 8 h, `build/bench/hebdo/mesures.md`) (l'épisode 62 du blog, écrit avec les chiffres de la nuit, est fait ; la mesure ira dans l'épisode 63) ; l'écriture du 30B-A3B (85 contre 92 pour llama.cpp, cause non trouvée) ; la lecture du 30B à 512 tokens (1 700 contre 1 900) ; les têtes de 512 valeurs (Gemma 4) ; à 16 384 tokens, MLX reste devant (2 076 contre 1 898 au calme). Le Mac est partagé avec d'autres projets (miaou, rsa) : chaque mesure attend une charge sous 3 et surveille la chauffe.

- **Non commité, à mesurer après 21 h (dimanche 22 novembre)** : `engine/engine.cpp`, la lecture des prompts dans l'ordre de ce qu'il leur reste à lire (le plus court d'abord) au lieu du tour de rôle (`GULLIVER_PREFILL_TURNS=1` remet l'ancien). Compilé, `test_macos_copie.sh` 0 échec. Mesure alternée prête : `python3 <scratchpad>/ordre_prompts.py 2` (3 documents de 4 000 tokens à la fois, nouveau / ancien, service d'essai isolé de `bench_service.py`) ; garder seulement si l'attente moyenne du premier mot baisse sans perte du temps total ; sinon `git checkout gulliver/engine/engine.cpp`. Aussi après 21 h : l'écriture des modèles de langage en Q8_0 sur le GPU (Qwen3-4B Q8_0, Ministral 3 3B Q8_0), processeur contre GPU.

**2026-11-20, en autonomie** (l'humain : « ARRÊT les tests de perfs, et continue la roadmap ») : décisions et raisons dans `logs/decisions-2026-11-20.md`. **Mesures de vitesse arrêtées** (Ollama, MLX, attention des longues questions, plusieurs tokens par pas : mis de côté). **Morceau 2 du fil rouge fait** (6.8.1 : bibliothèques d'autres projets copiées dans `gulliver/third_party/`, le build de Gulliver ne construit plus dlib ; `test_macos.sh` 0 échec, tests unitaires verts). **Partie 3, R1, première sous-étape faite** (6.8.2) : l'import de dlib corrigé (notes n° 27, l'import s'arrêtait pour tout modèle) ; Qwen3-0.6B importé = moteur de Gulliver (KL 4,2e-7, 25 positions) ; outil `tools/atelier/compare_dlib_import.sh`. **Suite de R1** : ajouter à l'import de dlib les familles manquantes, dans l'ordre Gemma 3, Qwen 3.5, LFM2, Mistral 3 (chacune vérifiée par le script) ; MoE (R11) refusés par l'import ; une architecture inconnue est refusée (notes n° 28, `fb9e42b`). **Gemma 3 importé** (6.8.3 : 1B et 4B identiques au moteur, KL ≈ 1e-7). **Fenêtre glissante faite** (6.8.4 : Gemma 3 1B sur 1 303 tokens = moteur, KL 3,8e-7). **LFM2 importé** (6.10.1 : couche `short_conv_`, pile mixte par masque de bits ; LFM2.5-1.2B = moteur, KL 3,2e-7 ; passé avant Qwen 3.5, décision 7). **Qwen 3.5 importé** (dlib seulement : couche `gated_delta_net_`, porte de sortie et rotation partielle de l'attention ; Qwen3.5-0.8B = moteur, KL 4e-8, et 1,8e-9 sur 1 560 tokens ; décision 8). **Mistral 3 importé** (dlib : YaRN comme llama.cpp, température d'attention ; Ministral 3 3B téléchargé dans `build/models/`, = moteur, KL 3,8e-8 ; notes n° 30 : l'outil d'origine ignorait YaRN). **R1 TERMINÉ** (épisode 59, notes de version de 6.10.1 complétées ; décision 9). **Bibliothèques (demande de l'humain, points 1 à 4)** : 1 fait (6.10.2 : cpp-httplib 0.67.0, Mbed TLS 3.6.8) ; 2 fait (6.11.0 : images par ImageIO, libpng et libjpeg retirées) ; Pseudalis séparé de Gulliver au build (3.3.1, demande de l'humain : Pseudalis traité plus tard) ; 3 fait (6.12.0 : Gulliver ne lit plus rien de dlib ; SQLite et zlib de macOS) ; **4 fait, choix de l'humain : « tout par Apple »** (2026-11-20, 6.12.1 à 6.14.1 : Mbed TLS retiré, tout le TLS par Network.framework ; il ne reste dans `third_party` que cpp-httplib et PDFium). Détail : 4a fait : **PDFium gardé** (PDFKit perd des lettres doublées, décision 10) ; 4b fait (6.12.1 : certificats par Security, `server_identity` prête) ; 4d fait (6.14.0 : connexions sortantes par le pont `host/tls_client.mm`) ; 4c fait (6.13.0 : `host/tls_gate.mm`, HTTPS par Network.framework, cpp-httplib sur prise Unix privée ; HTTP en clair fermé après 10 s) ; 4b certificat du service par Security (SecKeyCreateRandomKey EC P-256, certificat X.509 écrit en DER et signé par SecKeyCreateSignature, relecture des PEM actuels, identité en mémoire par SecIdentityCreate) ; 4c serveur HTTPS : Network.framework (nw_listener, TLS par sec_protocol_options_set_local_identity) termine le TLS et passe le HTTP en clair au serveur cpp-httplib par une prise Unix interne ; 4d clients sortants (http_fetch, web_access, relay, hub) : cpp-httplib en clair vers un pont Network.framework qui ouvre le TLS vers l'adresse épinglée avec le nom du serveur (sec_protocol_options_set_tls_server_name), l'épinglage contre le détournement DNS gardé ; 4e retrait de Mbed TLS (third_party/mbedtls, CPPHTTPLIB_MBEDTLS_SUPPORT), tests et essais de sécurité. L'adresse reste https://localhost:18443, 4 (TLS d'Apple à la place de Mbed TLS ; PDFKit à la place de PDFium si la comparaison est bonne). **Albireo d'origine dans les tests (6.16.0)** : `macos/albireo-original/` (copie d'`upstream` figée sur `af5c811`, à part dans `../albireo-original`, compilée sans modification, processeur seul) ; tableaux côte à côte avec l'écart à Gulliver. **Tests de vitesse (2026-11-21, 6.15.0)** : Gulliver contre llama.cpp et MLX, vitesse et justesse, `docs/mesures/tests-de-vitesse.md` (rubrique du carnet) ; agent launchd chaque dimanche 4 h (`macos/bench-hebdo/`, résultat `build/bench/hebdo/mesures.md`, semaines datées, la plus récente en tête). Gulliver n'est le plus rapide nulle part (lecture ×1,2 à ×2,2, écriture ×1,3 à ×1,6 derrière llama.cpp ; MLX écrit le plus vite sur les questions courtes), justesse identique. Pistes dans l'ordre : attention des prompts en demi-précision fusionnée ; étape d'écriture à 69 % du plafond mémoire (capture Metal) ; `mm_id` ; contrôle du GPU en demi-précision sur MoE. **R2 en cours** : première sous-étape faite (6.14.2 : l'atelier compile dlib avec Accelerate, un pas de Qwen3-0.6B 110 fois plus vite, résultat identique ; perte moyenne de l'époque corrigée, notes n° 31). Deuxième sous-étape faite : dlib ne réserve plus de tampon de dérivées pour les couches gelées (brouillon commun, `core.h`). Troisième sous-étape faite : Qwen3-0.6B affiné sur les 59 épisodes du blog avec une part de validation (3,27 → 2,38 en deux époques, la troisième récite ; il écrit « à la manière du blog »). Quatrième sous-étape faite : Gemma 3 4B affiné sur le blog (validation 4,61 → 2,28, 30 min, 45 Go ; dlib : fils de 16 Mo de pile, notes n° 32 ; épisode 60). Suite de R2 : QLoRA (base compressée pendant l'entraînement) pour un 8B ; puis la mémoire des activations (17 Go pour 1 024 positions par lot, 4,4 Go au chargement : les activations de chaque couche et les 151 936 scores du vocabulaire par position ; tampon des dérivées alloué même pour les couches gelées), puis une vraie passe sur le blog (corpus commençant par `<<<doc>>>`, plusieurs époques, perte qui baisse), puis la base compressée (QLoRA) pour un 4B. **Prochaine étape de la feuille de route : R2** (affiner en QLoRA sur ses propres textes). **Discussion en ligne, étapes 1, 2 et 4 prêtes (6.9.0), en pause** (l'humain, 2026-11-20 : « on pause cf, je le ferai à la maison »), essayées sur le Mac ; **reste à l'humain** les réglages de son compte Cloudflare (`cloudflare/README.md` : jeton de service, application Access du tunnel, tunnel et son jeton dans `~/keys/cloudflare-tunnel-gulliver.token`, projet Pages relié au dépôt, application Access GitHub de la page), puis `bash cloudflare/tunnel/install_tunnel.sh`. **Documents du Mac lus par le Mac lui-même** (6.10.0, demande de l'humain : la page n'envoie que le nom à `/extract`, le fichier ne fait plus l'aller-retour par le téléphone, 100 Mo au lieu d'environ 48). Ensuite, à discuter avec lui : l'étape 3 (les données chez Cloudflare). Plan : page sur Cloudflare Pages, calcul sur le Mac par Cloudflare Tunnel, passerelle qui refuse l'administration (`docs/plan-discussion-en-ligne.md`, 2026-11-20 ; pas de Tailscale, pas d'export du carnet : refusés par l'humain). **À faire à la fin de R1** : épisode du blog (mentionner les changements de dlib : `gguf_weight_loader.h`, `slm_gguf_import_ex.cpp`) et notes de version arrêtées. L'import de dlib ne connaît que llama, mistral, gemma, gemma2, qwen2, qwen3, mixtral, granitemoe : ni Qwen 3.5, ni Gemma 3/4, ni LFM2. Règle SSH `papy cyber` refusée à Claude : à ajouter par l'humain (`/permissions`).

**Nuit du 2026-11-19 sur le Mac mini, en autonomie** (l'humain dort : « continue tout seul la roadmap, les décisions tu les fais seul, en indiquant le pourquoi dans un fichier »). Décisions et raisons : `logs/nuit-2026-11-19.md`. Partie 1 de la feuille de route : étapes 1 à 7 faites (6.4.0) ; reste de l'étape 6 : modèles jamais essayés, Gemma 4 et Mistral sur le GPU, 35B-A3B (à télécharger). **Morceau 1 du fil rouge fait** (6.4.1 : SHA-256 des images du moteur par CommonCrypto). **Qwen3.6-35B-A3B fait** (6.5.0 : sur le GPU, images ; modèle dans `build/bench-models/`, projecteur dans `build/models/`). **qwen3moe, granitemoe, mixtral essayés** (6.6.0 : prompts des experts sur le GPU, format `mistral-v1`). **Prompts en demi-précision faits** (6.7.0 : lecture ×1,2 à ×2,7 ; écart avec llama.cpp ramené à ×1,2-1,4 sur les contextes courts, encore ×2,2 à 16 384 tokens et ×2,9 pour les experts). **Experts en demi-précision faits** (6.8.0, +3 à +49 %). Piste de vitesse suivante : le découpage de l'attention des longues questions (déjà en demi-précision). Reste de la partie 2 : Gemma 4 26B-A4B sur le GPU (Q5_1, porte et montée fusionnées, bloc dense de 2 112 : voir la nuit, point 14), plusieurs tokens par pas, comparaison avec d'autres moteurs. Ensuite : partie 2 de la feuille de route ; morceau 2 (bibliothèques d'autres projets) à la fin du prochain chantier.

**Pause (2026-11-19, l'humain rentre chez lui).** Rien en cours, tout est commité et poussé, arbre propre. Le **Mac mini M5 Pro est arrivé**, l'humain le prépare. **Prochaine action** : partie 1 de la **feuille de route** [docs/feuille-de-route.md](../docs/feuille-de-route.md) = passer sur le Mac mini par `docs/mac-mini-premier-jour.md` (outils, builds, copie des modèles, tests, `bench_macos.sh`, décisions), puis, à la fin de la partie 1, le **morceau 1 du fil rouge** (SHA-256 de dlib → CommonCrypto). Décisions du 2026-11-19 dans la feuille de route : ordre de la phase C (GGUF Q8_0 d'abord, adaptateur au chargement ensuite), original affiné en pleine précision, formats d'adaptateur répandus (PEFT ou GGUF de llama.cpp), **indépendance de Gulliver vis-à-vis de dlib** (un morceau par fin de chantier, rien reporté dans dlib, l'atelier construit dans Gulliver avec le tri « on garde / on coupe »).

**Chantier Gulliver (depuis le 2026-11-17, validé par l'humain)** — le gros chantier du moment. Trois blocs : **0** renommer **Albireo → Gulliver** partout (API `/gulliver/v1`, `gulliver.db`, dossiers, `GULLIVER_HOME`, `DB_NAME`, textes ; dossier `dlib/dlib/external/albireo/` → `.../gulliver/`, **dépôt GitHub gardé**) ; **A** stockage **par profil** côté service (un nom, sans mot de passe, tout ouvert sur le LAN, départ à vide, **garde « Mac seul » du relais retirée**) ; **B** moteur **RAG en C++** (trois moteurs : hybride/vecteurs/mots ; index nommés ; réglages). Base : **SQLite**, accès isolé. Consigne : **aucune fonctionnalité perdue**, et (2026-11-17) **mener tout le chantier sans s'arrêter, en tranchant soi-même les choix**. **Avancement par sous-étape : `logs/chantier-gulliver.md` ; plan : `docs/chantier-gulliver-plan.md` — à lire pour reprendre.** **État : CHANTIER GULLIVER TERMINÉ (blocs 0, A, B) ; Gulliver 6.2.0.** Renommage Albireo → Gulliver (6.0.0), stockage par profil côté service (6.1.0), RAG en C++ avec trois moteurs et index nommés (6.2.0). La recherche documentaire tourne en C++ (route `/gulliver/v1/profile/search`, moteur réglable hybride/vecteurs/mots, index nommés avec bascule) ; l'incognito garde son scoring JS (ses passages ne quittent pas le navigateur). Tout vérifié : `test_host` all checks passed (CRUD profil, isolation, révision optimiste, round-trip vecteur/image, parité du découpage et des mots du RAG, index), `test_macos.sh` 55/55, banc de la page complet (regress 55, docs 12, actions 31, tabs 11, phone 10 = 119 scénarios, 0 échec). Aucune fonctionnalité perdue (inventaire de non-régression du plan). Détail par sous-étape : `logs/chantier-gulliver.md`.

**Bloc C (suites post-chantier, 2026-11-18) — « plus aucun calcul dans le navigateur ».** Demande de l'humain : le navigateur ne doit plus rien calculer, seulement appeler des API ; il ne se sert pas de l'incognito. Fait (C1–C4, vers Gulliver **6.3.0**) : **C1** le découpage ET les vecteurs à l'indexation passent au service (route SSE `POST /gulliver/v1/profile/documents/<doc>/index`, `embed_texts` interne ; `rag.js` réduit à un client 693→307 lignes, scoring JS incognito **retiré**) ; **C2** la lecture du texte des documents passe au service — Office/ODF/RTF/HTML par le ZIP de dlib + XML (`host/doc_extract.cpp`), **PDF par PDFium** (`host/doc_extract_pdf.cpp`, dylib non versionnée via `tools/fetch_pdfium.sh`), route `POST /gulliver/v1/extract` ; la page (`files.js`, `web.js`) envoie les octets, `documents.js` 1015→231 lignes (garde `pdfPages` pour le rendu des PDF scannés, et `searchPassages`/`terms` pour les docs lus en entier — seul calcul JS gardé, assumé) ; **C3** reranker optionnel (`rag_rerank`, `rerank_excerpts` par couverture+densité des mots) ; **C4** suggestions de modèles abliterated dans l'onglet Hugging Face. Vérifié : build 0 avertissement, `test_host` all checks passed, PDFium testé en isolation (PDF texte, scanné, non-PDF) et au curl (docx), banc `docs`/`actions`/`tabs`/`phone` au vert. **C5 fait** (doc, changelog 6.3.0, blog 55, openapi, banc propre 124 scénarios 0 échec) : **BLOC C TERMINÉ**, commit `fe03c1f`. **Suites plus tard** : reranker neuronal, mesures JS vs C++ sur le Mac mini, usage cyber (modèle abliterated), entraînement.

**Suites possibles (hors bloc C)** : mesures fines sur le Mac mini, essayer l'entraînement si un modèle ne convient pas.

**(Historique.) État intermédiaire : BLOC 0 et BLOC A ; Gulliver 6.1.0.** Bloc 0 : renommage Albireo → Gulliver complet (6.0.0). Bloc A (A1–A11 faits) : stockage **par profil** côté service — tables SQLite `profile_conversations/projects/page_settings/chunks` (vecteurs en BLOB) + `profile_images` (octets en fichiers sous `<data>/profiles/<id>/images/`), toutes en cascade ; routes `/gulliver/v1/profiles` (gestion) et `/gulliver/v1/profile/*` (données, en-tête `X-Gulliver-Profile`) ; `store.js` réécrit en client HTTP (même API) ; sélecteur de profil au démarrage (`profile.js`, menu « Changer de profil ») ; garde « Mac seul » du relais retirée (réglable depuis le tél). A11 sans objet (l'UI disait déjà « Sauvegardes », pas « profil »). **A12 en cours** : version 6.1.0, changelog, blog 53, openapi des routes profil (agent). Vérifié : `test_host` all checks passed (CRUD profil, isolation, révision optimiste, round-trip vecteur/image, cascade), `test_macos.sh` 55/55, banc de la page complet (regress 55/0, docs 12/12, actions 31/31, tabs 11/11, phone 10/10 — les 2 comptages de discussions auparavant fragiles passent, désormais déterministes côté service). **Prochaine : finir A12** (openapi, journal, reprise, carte de réglage éventuelle), puis **BLOC B** (RAG en C++). Ce chantier construit sur le M2 (il lève donc ponctuellement la pause des tests ci-dessous).

**Pause jusqu'au Mac mini** (décision de l'humain, 2026-11-17 : « on arrête les tests jusqu'à avoir le mini ») : hors chantier Gulliver, plus de batteries de tests ni de mesures sur le M2 ; on reprend sur le Mac mini, par `docs/mac-mini-premier-jour.md`.

**Backend Metal des tenseurs de dlib : les huit phases sont faites** (2026-11-17 ; consignes dans `logs/consignes-backend-metal-dlib.md`, bilan et « ce qui reste » à la fin de l'entrée de la phase 8 du journal ; blog : épisode 51). Build d'essai : `build/macos-arm64-tests-metal` (`-DDLIB_USE_METAL=ON`, commande dans le mémo) ; `dtest --test_metal` dans ce build et dans le build CPU. Suites possibles, à proposer à l'humain : enchaîner les commandes sans attente (vitesse), placer un réseau `dnn` entier sur Metal (les couches créent leurs tenseurs sur le processeur), l'attention par tuiles, d'autres formats GGUF, LoRA et la distillation ; mesurer sur le Mac mini.

**Reprise du relais de l'original, terminée** (choix de l'humain, 2026-11-16 : piste B) : Albireo envoie une discussion à un moteur extérieur (OpenAI et compatibles, Ollama, Claude), pseudonymisée par Pseudalis, et remet les vraies valeurs dans la réponse ; mode hors ligne limité au Mac et au réseau de la maison ; recherche web de Claude. Source : `upstream/main` à `3bea372` (Albireo 1.0.22 `dd858d5` et 1.0.23 `37c6304`), fichiers `host/relay.{h,cpp}`, `host/pseudonyms.{h,cpp}`, parties de `server.cpp`, `service.cpp`, `settings.cpp`, `http_fetch`, `certificates`, `test_host.cpp`, `make_openapi.py`, page.

1. ~~Pseudalis 3.1.0 : clé de séance (`"session": true` sur `/v1/text/anonymize`, réponse `values`)~~ fait.
2. ~~Albireo 5.3.0 : le service, et la carte de l'onglet Service~~ fait.
3. ~~Albireo 5.4.0 : les discussions par le relais dans la page (cadenas)~~ fait. Non repris : le choix du niveau d'effort (menu de l'original).

Reprise terminée (blog : épisode 48). Réglages du relais réservés au Mac seul en 5.4.1 (réponse de l'humain : « Mac seul »). Essai avec une vraie clé Claude ou Ollama : quand l'humain en donnera une, dans l'onglet Service.

**Question ouverte** (2026-11-15) : le lecteur de Pseudalis est sur le Mac un dossier ordinaire (`build/pseudalis-home/drive`) ; proposé à l'humain : l'ajouter aux favoris du Finder ou le monter comme un volume « Pseudalis ».

**Gemma 4 sur le GPU est complet** (dense) : étapes en 4.26.0, prompts en 4.27.0 (`attention_mtile` en deux tranches de 256 pour les têtes de 512, `SPLIT` ; deux listes de tuiles par largeur de tête). Sa vitesse reste à mesurer sur le Mac mini, en particulier celle des prompts, dont les couches de 512 calculent leurs scores deux fois. Pour comparer au processeur : le forcer en produits flottants (comme le contrôle), sinon ses activations arrondies sur 8 bits le font diverger tôt sur ce modèle.

## À faire, dans l'ordre proposé

- **Ce soir (2026-11-24, accord de l'humain) : connexion en ligne à deux portes.** (1) Cloudflare Access : méthode « One-time PIN » (code par mail de Cloudflare) **ajoutée à côté de GitHub**, règle de `gulliver.tortuetech.com` sur la liste des adresses autorisées, session de 30 jours ; GitHub retiré seulement après un essai réussi depuis le téléphone hors du Wi-Fi ; c'est l'humain qui clique dans le tableau de bord, Claude écrit les étapes exactes. (2) Gulliver 8.0.0 : code à 6 chiffres d'une appli (TOTP, RFC 6238, HMAC-SHA1 par CommonCrypto) à la place du code par mail ; QR code dans la page (petit générateur JavaScript MIT, dépendance à signaler) ; le mail ne sert plus qu'au mot de passe (premier ou oublié) ; remise à zéro de l'appli par l'administrateur depuis le Mac (`mot_de_passe.py`) ; `test_comptes.py` étendu. Les adresses restent choisies par l'administrateur seul (déjà le cas, vérifié dans `server.cpp`).

**Feuille de route : [docs/feuille-de-route.md](../docs/feuille-de-route.md)** (2026-11-19) — partie 1 : passer sur le Mac mini (**arrivé le 2026-11-19, l'humain le prépare**), par `docs/mac-mini-premier-jour.md` ; partie 2 : le reste en attente du Mac mini (liste ci-dessous) ; partie 3 : l'atelier d'entraînement demandé par l'humain, construit dans Gulliver (R1 à R17 : conversion GGUF → dlib, QLoRA, masquage, DPO, adaptateurs, retour dans Gulliver, distillation, retrait de blocs, MoE, tokenizer français, préentraînement, page « Atelier » et ses fiches) ; **fil rouge** : rendre Gulliver indépendant de dlib, un morceau à la fin de chaque chantier (premier : SHA-256 → CommonCrypto, à la fin de la partie 1).


**Liste en cours, dans l'ordre (2026-11-16, « dans l'ordre fait tout »)** : ~~A. Gemma 4, lignes utiles des couches partagées (5.5.0)~~ ; ~~B. panne d'une étape de Qwen 3.5 sur le GPU (5.5.1, carnet et relecture)~~ ; ~~C. boutons selon les capacités vérifiées (5.6.0)~~ ; ~~D. Mistral Small 3.2 (5.7.0)~~ ; ~~E. noyau NEON Q5_K (5.8.0 ; Q8_0 sans gain, non gardé)~~ ; ~~F. effort du relais, suppression depuis un projet (5.9.0)~~ ; **en cours : Pseudalis 1.0.6 à 1.0.11** de l'original (~~1.0.6 : code mort retiré, 3.1.1~~ ; ~~1.0.8 à 1.0.10 : colonnes imposées, 3.2.0~~ ; ~~1.0.11 : détecteurs réentraînés, 3.3.0~~ — **liste finie** ; 1.0.11 : détecteurs réentraînés, dans `dlib/privacy` et `slm_document_anonymizer_ex.h`), en sous-étapes de Pseudalis.

1. Reste de Gemma 4 : le 26B-A4B sur le GPU (après mesure sur le Mac mini) ; E4B, 12B, 31B jamais essayés.
2. Reprise de l'original non choisie le 2026-11-14 : plusieurs tokens par pas (brouillons).
3. Sur le Mac mini : `tools/bench_macos.sh` en premier ; trancher le mélange d'experts sur le GPU ou le processeur (sur le M2, à peu près à égalité) ; Qwen3.6-35B-A3B (UD-Q4_K_M, 22,1 Go) et projecteurs de qwen35moe ; qwen3moe, mixtral, granitemoe sur le GPU (admis, jamais essayés) ; noyau Q4_K du GPU (54 Go/s contre 70 au plafond) ; relancer la sonde Metal ; régler `recommended` de `service.js` d'après les mesures.
5. Plus tard, pas à pas, à la demande de l'humain (accord de principe du 2026-11-11) : déplacer la logique de la page vers le service (conversations et documents gardés par le service et partagés entre appareils ; lecture et recherche des documents ; éventuellement assemblage des questions, mémoire et agent).
6. Plus tard : essai de la page de Pseudalis par l'humain ; `dtest` complet (la liste du mémo passe ; les autres tests, dont les longs `dnn`, jamais lancés) et quelques exemples `slm_*` ; s'éloigner de dlib (décision du 2026-11-11).
7. Pour l'humain, images du Qwen3.5-4B déjà installé : onglet Modèles, chercher « unsloth/Qwen3.5-4B-GGUF », cocher « Avec la lecture des images » et ajouter de nouveau le fichier Q4_K_M (seul le projecteur, 672 Mo, est téléchargé ; essayé sur le service d'essai, pas sur le vrai).

## Fait, du plus récent au plus ancien

### 2026-11-17

- **Backend Metal de dlib, phase 8 sur 8** : SGD et Adam sur Metal (au bit près), trajectoire d'un petit réseau identique au CPU à 1,5e-7 près ; épisode 51 du blog. **Les huit phases sont faites.**
- **Backend Metal de dlib, phase 7 sur 8** : passes arrière sur Metal, `tt::attention_gradient` ; différences finies vertes.
- **Backend Metal de dlib, phase 6 sur 8** : `tt::gguf_matvec` Q4_0 et Q8_0 sur Metal ; fuite des tampons Metal libérés corrigée.
- **Backend Metal de dlib, phase 5 sur 8** : `tt::attention` naïve, masque causal compris, sur les deux dispositifs (écart CPU–Metal ≤ 4,8e-7).
- **Backend Metal de dlib, phase 4 sur 8** : `tt::layer_normalize` sur Metal (plus proche de l'exact que le CPU).
- **Backend Metal de dlib, phase 3 sur 8** : `tt::gemm` par MPS (parité à 11 % de la borne d'erreur ; 2048×2048 en 6,3 ms contre 14,5 ms sur le processeur).
- **Backend Metal de dlib, phase 2 sur 8** : addition, multiplication, softmax, GELU et SiLU calculés par le GPU, comparés au CPU (identiques au bit près pour l'addition et la multiplication, écart ≤ 9,5e-7 pour les autres).
- **Backend Metal de dlib, phase 1 sur 8** : option `DLIB_USE_METAL`, étiquette `tensor_device` des tenseurs (`get_tensor_device`, `set_tensor_device`), tampons `MTLBuffer` partagés où `host()` lit sans copie, aiguillage `DLIB_METAL_UNPORTED` dans les 102 fonctions de `tensor_tools.cpp` et les 8 méthodes de `tensor_conv` et `pooling` (erreur explicite, aucun repli sur le processeur), squelette `metal_dlib.{h,mm}`, test `test/metal.cpp` (1 593 vérifications avec Metal, 15 sans). Premier `--test_dnn` complet sur le Mac : il passe. Au passage : chemin des tests de Pseudalis corrigé dans son guide (`bin/`), ligne vide retirée du registre de dlib.

### 2026-11-16

- **Pseudalis 3.3.0** : détecteurs réentraînés (original 1.0.11), défaut de clang dans `pii_lexicons.h` corrigé (notes n° 24) ; 37 sur 37 ; blog de Pseudalis, épisode 4. **La liste « en attendant le Mac mini » est finie ; prochaine étape : phase 1 du backend Metal de dlib (plan à faire valider).**
- **Pseudalis 3.2.0** : colonnes imposées des CSV et colonne IP (original 1.0.8 à 1.0.10), dlib `privacy` repris tel quel ; 37 sur 37 ; blog de Pseudalis, épisode 3.
- **Pseudalis 3.1.1** : code mort retiré comme l'original 1.0.6 (451 lignes) ; 35 sur 35.
- **Albireo 5.9.0** (piste F) : menu de l'effort du relais, suppression d'une discussion depuis son projet ; banc de la page 131 ; épisode 50.
- **Albireo 5.8.0** (piste E) : noyau NEON de Q5_K, Q5_K_M ×1,8 à l'écriture ; Q8_0 sans gain, non gardé ; 60 sur 60.
- **Albireo 5.7.0** (piste D) : format de Mistral Small 3.2 (dates, outils avant la dernière question, identifiants) ; vrai modèle essayé, trop gros pour le GPU du M2.
- **Albireo 5.6.0** (piste C) : boutons Raisonnement, Agent, Web selon les capacités vérifiées des modèles (original 1.0.16) ; banc de la page 129.
- **Albireo 5.5.1** (piste B) : une étape de Qwen 3.5 qui échoue sur le GPU repart du point de reprise et relit le carnet des tokens ; sans coût ; 60 sur 60.
- **Albireo 5.5.0** (piste A, liste « en attendant le Mac mini », faite dans l'ordre à la demande de l'humain) : couches à clés partagées de Gemma 4 sur les seules lignes utiles ; lecture ×2,6 à ×3,0, réponses identiques ; épisode 49.
- **Albireo 5.4.1** : réglages et essai du relais depuis le Mac seul (403 `relay_mac_only` ailleurs) ; 60 sur 60.
- **Albireo 5.4.0** : cadenas du relais dans la zone de saisie (une discussion part vers le moteur extérieur), erreurs du relais en français ; banc de la page 128 ; épisode 48.
- **Albireo 5.3.0** : relais vers un moteur extérieur repris de l'original (OpenAI, Ollama, Claude et sa recherche web, pseudonymisation par Pseudalis, hors ligne limité au réseau local), carte de l'onglet Service ; 59 sur 59, banc de la page 125.
- **Pseudalis 3.1.0** : clé de séance pour le relais d'Albireo (`"session": true` sur `/v1/text/anonymize`, valeurs dans `values`) ; 35 sur 35.

### 2026-11-15

- **Pseudalis 3.0.0** (décision de l'humain) : pseudonymes sans retour, sous une clé jetable par document (le même dans un document, un autre ailleurs) ; plus de balises, plus d'export ni d'import de la clé ; restauration par l'original conservé seulement ; option `opaque_substitutes` de dlib pour reconnaître un pseudonyme déjà écrit ; 34 sur 34 ; blog de Pseudalis, épisode 2.
- **Pseudalis 2.2.0** (décision de l'humain) : coffre des originaux en clair (anciens blobs migrés au démarrage), export de la clé en clair ; 34 sur 34.
- **Albireo 5.2.0 et Pseudalis 2.1.0** (demandes de l'humain) : documents du portage dans Albireo (`/carnet/`, `sommaire.json`, site du port 8650 retiré) ; Pseudalis ouvert à l'iPad (réglage `lan`, port 8445, sans mot de passe, adresses du Mac seulement) ; pCloud retiré du README et de `test_host`.
- **Albireo 5.1.0** (demande de l'humain, capture du menu de TortueTech) : bouton « Menu » à trois traits et grand menu en colonnes (`showPanel()` de `dialogs.js`, `menuButton()` de `thread.js`) ; API et contexte dans le menu, plus dans la barre ; banc de la page 120, captures bureau et téléphone.
- **Albireo 5.0.0** (demande de l'humain : « enlève les mots de passe partout ») : plus de mot de passe pour l'accès réseau (réglage, page de connexion, routes `lan/login` et `lan/logout`, fonctions PBKDF2 et HMAC retirés ; `host/masked_secret.h`, inutilisé, supprimé). Gardés, parce qu'ils ne gardent pas une porte : le mot de passe d'un proxy, et la phrase de passe qui chiffre une clé exportée de Pseudalis.
- **Albireo 4.32.1** (demande de l'humain) : bouton de la page de l'interface (API) dans la barre du haut, retiré du bas du panneau et du menu de l'engrenage ; banc de la page 116.
- **Albireo 4.32.0 et Pseudalis 2.0.1** (demandes de l'humain) : fenêtre « Contexte de la prochaine question » (bouton de la barre du haut, `web/js/preview.js`) ; menu de l'engrenage avec tous les onglets, bouton « Paramètres » du bas retiré ; Agent et Web utilisables sur l'iPad (un appui active le raisonnement quand il le faut) ; « ? » du débit dans Pseudalis ; tout en français : Pseudalis sans anglais, pages de l'interface des deux applications traduites (`web/docs/fr.js` pour Swagger UI).
- **Pseudalis 2.0.0 et sa documentation à part** (demandes de l'humain) : plus de jeton d'administration, français par défaut, numérotation du fork, notes de version, guide, notes pour l'auteur (entrée 2 déplacée en P1, P2 corrigée), tableau des différences, blog (épisode 1) ; README d'Albireo et de Pseudalis traduits en français (deux agents) ; **Albireo 4.31.1** : « ? » du contexte et du débit ; Pseudalis 34 sur 34, banc de la page 114.
- **Albireo 4.31.0 : les deux applications refaites** (demande de l'humain) : sélecteur Albireo | Pseudalis, débit en direct dans les deux (tokens/s, octets/s), pages d'interface refaites, application de Pseudalis à menu et thème sombre, `tools/open_pseudalis.sh` ; banc de la page 114, Pseudalis 34 sur 34 ; épisode 47.
- **Albireo 4.30.2** : fiches de l'onglet Service relues (GPU, prompts sur le GPU, hors ligne) et avis de l'onglet Modèles sur les mélanges d'experts (`onGpu()`) ; banc de la page 114 ; épisode 46.
- **Albireo 4.30.1** : appariement des projecteurs par famille (le projecteur de Qwen3.5-4B allait avec Gemma 3 4B) ; test ajouté à `test_host`.
- **Albireo 4.30.0 : la bibliothèque du Mac** (demande de l'humain : un bouton télécharge depuis Hugging Face sur le Mac, l'autre rafraîchit la liste du Mac, l'affiche et permet de charger dans Albireo) : réglage `library_dir`, `GET /albireo/v1/library`, `POST /albireo/v1/library/load`, section « Sur ce Mac » ; clones APFS ; Gemma 3 et 4 reconnus comme lisant les images à l'import ; banc de la page 114 ; `test_host` passe.
- **Albireo 4.29.0 : Gemma 4 26B-A4B sur le processeur** (`build/models/gemma-4-26B-A4B-it-UD-Q4_K_M.gguf`, 16,9 Go) : bloc dense et 128 experts côte à côte (`dense_beside_experts`), têtes de clés par couche (`kv_head_counts`), raisonnement vide quand le gabarit l'écrit (le 26B-A4B oui, le E2B non) ; mêmes tokens que llama.cpp (233 de raisonnement identiques avec `--budget -1`, journal de 2 820 tokens identique) ; le GPU le refuse ; `test_macos.sh` 57 sur 57 ; épisode 45.
- **Albireo 4.28.0 : les images de Gemma 3** (projecteur `gemma3`, `build/models/gemma-3-4b-it-mmproj-F16.gguf`) : vue carrée de 896 pixels bordée de noir, 27 blocs SigLIP, regroupement 4 × 4, 256 tokens qui se voient les uns les autres (`forward_batch::bidirectional`, `reach_` dans l'attention du processeur ; une image lue en une seule passe, jamais reprise en son milieu) ; mêmes descriptions que llama.cpp en demi-précision jusqu'aux quasi-égalités (images PNG : les décodeurs JPEG diffèrent) ; `test_macos.sh` 55 sur 55 ; épisode 44.
- **Albireo 4.27.0 : les prompts de Gemma 4 sur le GPU** : `attention_mtile` en deux tranches de 256 pour les têtes de 512 (8 Ko de requêtes, 16 Ko de clés ou valeurs), deux listes de tuiles, `steps_only` retiré ; `test_metal` vérifie maintenant l'attention en tuiles (1,4e-4 en 512) ; contrôle au chargement à 0,48 % ; long journal : PELICAN ; épisode 43.
- **Conditions Windows retirées du code propre de dlib**, en quatre paquets testés un par un : versions Windows des cinq services de base (`b728dc9`), contournements de Visual Studio par `unifdef` (`bb23100`), branches des fichiers CMake et `-s` du build des tests (`6c4d429`), exemples, tests, CUDA et serveur (`496d3af`) ; 85 fichiers, 7 233 lignes retirées ; 0 avertissement. Au passage, un test de `is_same_object.cpp` désactivé hors de Visual Studio réactivé (notes pour l'auteur, n° 23).
- **Paramètres inutilisés de l'original** (`loss.h`, quatre exemples) : le build des tests de dlib passe (`686326c`).
- **dlib pour macOS seulement** (`ff874f8`) : `platform.h` (`#error` ailleurs), `assert.h`, `secure_random.h` (`arc4random_buf`), bloc des bibliothèques du système de CMake ; `CMakeLists.txt` de la racine de `dlib/` retiré.
- **Conditions Apple du fork retirées de dlib** (`b6a33d8`).
- **Albireo 4.26.2 : zlib de macOS** pour dlib, Albireo et Pseudalis (`28d2335`) ; `PNG_ZLIB_VERNUM` à 0.
- **CBLAS** (`bc1beda`) et **interface Python** de dlib (`ccecbb9`) retirés.

### 2026-11-14

- **Albireo 4.26.1 : conditions de plateforme retirées du moteur processeur** (`ALBIREO_QK_NEON`, `ALBIREO_QK_ACCELERATE`, `__APPLE__`) : NEON et Accelerate sans condition, versions portables de l'attention et de l'encodeur retirées, commentaires x86 corrigés ; 244 lignes retirées ; `test_macos.sh` 53 sur 53.
- **Albireo 4.26.0 : Gemma 4 écrit sur le GPU** (étapes A2 à A7) : dimensions par couche, couches à clés partagées, norme des valeurs, entrées par couche, échelle de sortie, plafond des logits ; échelles 8 bits à leur place réelle (`kv_layout::scales`) pour les têtes de 256 dans un cache de 512 ; prompts sur le processeur. Contrôle au chargement à 4e-5 % ; 150 tokens identiques au processeur en floats sur un journal de 2 622 tokens. `test_macos.sh` 53 sur 53. Blog : épisode 41 ; notes : changement 22.
- **Albireo 4.25.1** : noyaux d'écriture du GPU à 512 valeurs par tête (`attention_part` par tranches de 128, `kv_store`, `restore_outputs`) ; `test_metal` en 512.
- Règle de CLAUDE.md : **tout en français**, y compris les messages intermédiaires (demande de l'humain).
- Vrai service relancé en 4.25.0 ; mémo corrigé (SIGINT arrête le service depuis la 4.22.1).
- **Albireo 4.23.0 à 4.25.0 : sept nouveautés reprises à la main de l'original** (1.0.14 à 1.0.17) : garde-fou de l'agent contre les appels répétés, « Tout supprimer » qui efface aussi la mémoire, le nom et les instructions (4.23.0) ; limite de réflexion par défaut, réparation des appels aux guillemets non échappés (`stray_quotes`), manifeste Qwen3-VL 4B Instruct (4.24.0) ; barre de contexte, fenêtre égale au contexte du modèle, champs markdown `mdfield.js` (4.25.0). Banc de la page : attend le chargement du modèle. Blog : épisode 40 ; tableau des différences, partie 5.
- **Albireo 4.22.1 : défauts n° 1, 2, 4 et 5 des notes pour l'auteur corrigés dans le fork** : `bench_runtime` borné à son prompt (prompt vide et zéro étape refusés) ; lecteur de Pseudalis avec `scans`/`idle`, test sans `sleep` fixes, attente de l'archive à 300 s ; SIGINT d'un service lancé en arrière-plan ; 0 avertissement (dlib et exemples corrigés). dlib devient modifiable, avec trace au blog et au registre des notes (partie 5). Pseudalis 34 sur 34. Blog : épisode 39.
- **Site des documents** pour le téléphone (`macos/site-docs/serve.py`, port 8650) et mot-clé « sitelog ».
- **Albireo 4.22.0 : Gemma 3 sur le GPU** (fenêtre glissante dans les noyaux d'attention, `gelu_mul`, `add_rows` ; le 1B, de largeur 1 152, reste sur le processeur). Blog : épisode 38.
- **Albireo 4.21.0 : LFM2-MoE sur le GPU** (`moe_route` sigmoïde, `moe_layer()` ; contrôle à 25 % pour un mélange d'experts en 8 bits).
- **Albireo 4.20.0 : LFM2 dense sur le GPU** (noyau `short_conv` ; 1.2B Q8_0 : lecture 287-296 → 433-462 tokens/s, écriture 35-36 → 40, mesuré avant le mode économie d'énergie).
- **Albireo 4.19.0 : Gemma 3 sur le processeur**, par le chemin de Gemma 4 (format `gemma3` ; comparé à llama.cpp, de préférence avec `--kv f16`). Blog : épisode 37.
- **Albireo 4.18.0 : outils de LFM2** (`call_style::python`, rendus comme les trois gabarits, comparés à llama.cpp).
- **Albireo 4.17.1 : les valeurs 8 bits tournées comme les clés**, sur le processeur et le GPU (`qk_unrotate_row`, `restore_outputs`), comme llama.cpp ; notes : remarque 22.
- **Albireo 4.17.0 : LFM2 et LFM2-MoE sur le processeur** (convolutions courtes, routage sigmoïde, format `lfm2` ; comparés à llama.cpp 0.9.0).
- **Albireo 4.16.0 : images de Gemma 4** sur le processeur (projecteur `gemma4v`, comparé à llama.cpp).
- **Albireo 4.15.0 : outils de Gemma 4** sur le processeur (notation `<|tool_call>`, rendus comparés à Jinja2 et à llama.cpp).
- Service relancé en 4.14.0 ; `dtest --test_tokenizer` : 516 vérifications passent (build `build/macos-arm64-tests`, sans FFmpeg).

### 2026-11-13

- **Albireo 4.14.0 : Gemma 4 dense sur le processeur** (tokenizer `kind::spm_bpe` dans dlib, dimensions par couche, fenêtre, clés partagées, entrées par couche, plafond des logits ; comparé à llama.cpp). Blog : épisode 34.
- Albireo 4.13.2 (fiche des prompts GPU), 4.13.1 (état d'une séquence rendu quand le GPU échoue au milieu d'un prompt), **4.13.0 : images de Qwen 3.5** (épisode 33), **4.12.1 : outils XML de Qwen 3.5**, **4.12.0 : prompts des mélanges d'experts sur le GPU** (qwen35moe, 512 tokens 107-112 → 196-198 tokens/s ; épisode 32), 4.11.12 (licences des programmes, panneau fermé sur téléphone).

### 2026-11-12

- Banc d'essai de la page rangé dans le dépôt (`tools/page_test`).
- **Albireo 4.11.1 à 4.11.11 : la page rangée** : code mort et restes de Windows retirés, `app.js` 7 274 → 156 lignes en 22 modules, sans changement visible.
- **Albireo 4.10.0 et 4.11.0 : attention des prompts en tuiles, puis par produits de matrices 8 × 8 sur le GPU** (2B, 4 096 tokens : 424 contre 170-177 tokens/s sur le processeur ; limite des prompts GPU portée à 262 144 positions). Blog : épisode 30.
- `tools/bench_macos.sh` : toutes les mesures en une commande.
- **Qwen 3.5 et 3.6** : processeur (4.4.0, épisode 26), écriture sur le GPU (4.5.0, 4B 11,7-12,2 → 19,5 tokens/s, épisode 27), mélange d'experts sur le processeur (4.6.0) puis sur le GPU (4.7.0, épisode 28), points de reprise de l'état (4.8.0), prompts sur le GPU (4.9.0, 86 → 148 tokens/s, produits MPS de moins de 32 lignes corrigés, épisode 29).
- Tableau des différences avec Windows créé (`docs/differences-mac-windows.md`).
- **Réserve des modèles** : clones APFS, SHA-256 par CommonCrypto, plafond de 200 Go (4.2.0) ; réponses de Hugging Face gardées, anciens modèles rangés (4.3.0, épisode 25).
- **Retrait des clés et réserve hors ligne**, écrits sous Windows (branche `bureau-2026-11-12`, Albireo 4.0.0 à 4.1.0), fusionnés et vérifiés sur le Mac ; ACL de macOS dans les contrôles de dossiers (4.1.1) ; branches `bureau-2026-11-12` et `travail-windows` supprimées. Blog : épisode 24.

### 2026-11-11

- **Albireo 3.2.0** : tous les GGUF de Hugging Face ; **3.1.0** et 3.1.1 : onglet « Modèles », un modèle pour tout ; **3.0.0** : lecture à voix haute retirée ; 2.0.1 et 2.0.2 ; **2.0.0** : numérotation du fork, notes de version, français seulement (Pseudalis : anglais et français).
- Documents pris dans un dossier du Mac ; réglages du service depuis la page (onglet « Service ») et accès depuis le réseau de la maison (port 8444) ; GPU montré dans la page.
- **Moteur Metal** : GPU ouvert dans le moteur (M1), noyaux du pas d'écriture testés (M2), **pas d'écriture sur le GPU** (M3, M4 en partie : 4B 18,3-19,0 → 21,3-21,7 tokens/s ; épisode 19), contrôle au chargement, **prompts sur le GPU** (M5 : 4B 512 tokens 92 → 154 tokens/s ; épisode 20) ; cache des clés et valeurs en une zone réservée.
- **« Du pur Apple »** : code de Windows, de Linux, des x86 et de CUDA retiré d'Albireo et de Pseudalis, mises à jour par installateur retirées, tests Linux remplacés par `test_macos.sh`. Blog : épisode 18. Repère de vitesse en tête de chaque épisode.
- **Fork détaché de l'original** ; sonde Metal (`macos/metal-sonde/`, épisode 17).

### 2026-11-09

- **Écriture sur les cœurs de performance** (thread pool à 4 threads sous 24 tokens) : 4B 17,6-18,1 → 18,2-18,6 tokens/s. Blog : épisode 16.
- **Attention NEON pour les clés et valeurs en 8 bits** : prompt de 4 096 tokens 37 → 158-162 tokens/s après la fusion. Blog : épisode 15.
- Fusion de l'original : Albireo 1.0.12, Pseudalis 1.0.5 (`535a6fb`, dernière fusion).
- Sommes des noyaux Q4_K et Q6_K gardées en vecteurs : 4B 16,5-17,0 → 18,0-18,1 tokens/s.

### 2026-11-08

- Fusion de l'original : Pseudalis 1.0.4 et 1.0.5 ; Pseudalis 34 sur 34.
- **Attention de l'encodeur d'images par Accelerate** : image 512 × 512 6,7-8,5 s → 1,8-2,2 s. Blog : épisode 14.
- Notes pour l'auteur : code avant et après pour les erreurs qui touchent aussi Windows, ligne « Mac ou Windows ».
- **Produits des prompts par Accelerate** : 2B 512 tokens 64-72 → 217 tokens/s. Blog : épisode 13.
- **Notes pour l'auteur** créées. **Pseudalis à 28 sur 28** (chemin du programme). Blog : épisode 12.
- Second essai du PDF dans la page.

### 2026-11-07

- **Attention NEON** : 4 096 tokens, prompt 25 → 51 tokens/s, génération 8 → 21. Blog : épisode 11.
- Page web essayée par l'humain (conversation, résumé d'un PDF de l'ANSSI).
- **Service d'Albireo lancé sur le Mac** (chemin du programme par `_NSGetExecutablePath`, mémoire par `sysctl`). Blog : épisode 10.
- Dernier commit de l'original fusionné (`8743fcd`).
- **Produit NEON en floats pour le prompt** : 5-13 → 35-50 tokens/s. Blog : épisode 9.
- **Noyaux NEON Q4_K et Q6_K** : génération 11 → 33-37 tokens/s, exacts au bit près. Blog : épisode 8.

### 2026-11-06

- Le « moteur sur un seul cœur » venait du mode économie d'énergie. Blog : épisode 7.
- **Albireo répond sur le Mac** (Qwen3-VL 2B). Blog : épisode 6.
- **Albireo et Pseudalis compilent sur ARM64** (5 causes d'échec corrigées). Blog : épisode 5.
- Épisodes 1 à 3 repris du carnet TortueTech ; fork déménagé sur `Aughra` (épisode 4) ; 10 commits de l'original fusionnés ; règles du fork et documents de suivi créés.

### 2026-11-05

- Fusion de l'original et première compilation sur Mac : dlib et 24 exemples `slm_*` en Mach-O arm64 ; 5 causes d'échec relevées pour Albireo et Pseudalis.

## Décisions, de la plus récente à la plus ancienne

- 2026-12-01 (puis précisé) : par Internet, **mot de passe dans Gulliver et code à usage unique par Cloudflare Access** ; à la maison, appareils reconnus sans reconnexion (7.34.0). Avant : **le second facteur à code d'appli (TOTP) sera porté par Cloudflare** (décision de l'humain : « le TOTP sera porté par Cloudflare »). Le Gulliver 8.0.0 prévu le 2026-11-24 (TOTP dans le service, QR code dans la page) est abandonné : le service garde l'adresse, le mot de passe et le code à 8 chiffres par mail ; l'accès en ligne passe par Cloudflare Access, qui portera le code d'appli. Rien à coder dans Gulliver ; les réglages d'Access se font par l'humain dans le tableau de bord.
- 2026-11-28 : engagements envers la session Temper, qui intégrera un module de note cybersécurité dans `host/` (`probe_detectors`, `cyber_score`, `model_compare`, `coverage_matrix`). (1) Ne pas restructurer l'API publique de `common/json.h` (`parse`, `operator[]`, `as_string/as_int/as_double`, `contains`, `items`, `push_back`, `dump_formatted`) sans le prévenir. (2) Garder stable l'ABI du moteur (`common/engine_api.h` et `engine_library` de `common/engine_loader.h`, exemple `tests/engine_chat.cpp`), son point d'entrée pour une réponse du modèle dans le processus. (3) Le prévenir quand le passage à C++23 sera fait et le build stable. Pas de migration vers MLX : Temper le croyait, c'est corrigé.

- 2026-11-17 : pause des tests et des mesures jusqu'à l'arrivée du Mac mini, vers le 2026-11-21 (décision de l'humain). Le backend Metal de dlib reste en l'état (huit phases faites) ; sa suite n'est à reprendre que pour un vrai projet d'entraînement (recommandation donnée à l'humain : il n'apporte rien à Albireo ni à Pseudalis aujourd'hui).
- 2026-11-17 : backend Metal de dlib (choix du fork dans le plan validé) : un tenseur vide ne compte pour aucun dispositif (une sortie encore à dimensionner ne décide pas du chemin) ; `tensor_rand` refuse un tenseur Metal tant qu'il n'est pas porté ; noyaux compilés depuis leur texte au premier usage, comme ceux d'Albireo (pas d'outil `metal` de Xcode au build) ; chaque opération attend son tampon de commandes (`waitUntilCompleted`), si bien que `host()` lit toujours des valeurs finies.
- 2026-11-15 : plus de jeton d'administration dans Pseudalis (décision de l'humain), comme pour Albireo : tout programme du Mac qui joint le service peut lire les originaux conservés ; restent les gardes Host et origine. Pseudalis a sa propre documentation et sa numérotation (2.0.0) ; les README d'Albireo et de Pseudalis sont en français.
- 2026-11-15 : les modèles présents sur le Mac sans être passés par Albireo vont dans la **bibliothèque du Mac** (`library_dir`), que le service lit sans y écrire ; le dossier d'import reste une boîte aux lettres vidée au démarrage (l'original), la réserve garde les modèles passés par Albireo.
- 2026-11-15 : l'humain veut les images de Gemma 3 **et** le 26B-A4B (« fait les deux »), malgré la recommandation de ne faire que le second. Les tokens d'une image de Gemma 3 se voient les uns les autres, comme dans llama.cpp, et une passe qui contient une image reste sur le processeur (comme pour les autres familles). Le 26B-A4B commence sur le processeur ; le GPU viendra après les mesures sur le Mac mini.
- 2026-11-15 : dlib ne vise plus que macOS : ses conditions Apple, Windows et Linux sont retirées ; les bibliothèques d'autres projets qu'il embarque restent telles qu'elles sont livrées.
- 2026-11-15 : les commits qui ne touchent que dlib ne changent pas la version d'Albireo ; leurs effets vont aux notes de version de la version en cours.
- 2026-11-14 : tout se dit en français, y compris les messages intermédiaires (règle de CLAUDE.md).
- 2026-11-14 : le fichier de reprise va du plus récent au plus ancien.
- 2026-11-14 : dlib peut être modifié, chaque changement laissant une trace au blog et au registre des notes pour l'auteur.
- 2026-11-14 : reprises de l'original retenues : n° 1, 2, 3, 4, 7, 8 et 11 de la liste (faites).
- 2026-11-14 : le M2 reste en mode économie d'énergie ; les mesures de vitesse se feront sur le Mac mini.
- 2026-11-14 : le GPU pour LFM2 et les Gemma (après LFM2 et LFM2-MoE sur le processeur).
- 2026-11-12 : jusqu'au Mac mini, seulement ce qui sert aux deux Mac (justesse, algorithmes), pas de réglages fins de vitesse propres au M2.
- 2026-11-12 : plan A (réserve), B (architectures : qwen35, puis qwen35moe, puis gemma4), C (attention des prompts en tuiles), D (ranger la page), dans l'ordre ; une sous-étape = une version testée, commitée et poussée.
- 2026-11-11 : fork détaché de l'original ; « du pur Apple » dans Albireo et Pseudalis ; moteur Metal complet, Albireo d'abord ; numérotation propre à partir de 2.0.0 ; français seulement.
- 2026-11-08 : les produits des prompts passent par Accelerate (option C) ; les noyaux de génération et l'attention restent exacts au bit près.
- Depuis le début : Mac Apple Silicon uniquement.

## Problèmes ouverts

- **Le contrôle au chargement (`gpu_ready`) est trop tolérant pour les modèles à experts** (2026-12-23) : 25 % d'écart
  admis entre GPU et processeur ; il a laissé passer 5,65 % sur Olala. Il n'essaie pas non plus de passe de 2 à 8 tokens.
- **Trois familles de noyaux d'attention sur le GPU** (`attention_part`, `attention_mtile`, `attention_nax`) : tout réglage
  nouveau de l'attention va dans les trois, ou y est refusé.

- ~~`GULLIVER_NAX_MM_TT=128` calcule faux~~ : **clos le 2026-12-23**, variante retirée (à 128 cases, chaque fil chargeait
  4 poids par groupes de 8, donc aucun ; elle était aussi plus lente).
- ~~Banc de la page, scénario `regress`, quatre échecs~~ : **clos le 2026-12-22 (9.11.0)**. `page_session` ouvre désormais la
  session de l'administrateur comme la page tant que la connexion est suspendue ; 69 contrôles sur 69.
- ~~Le gain de l'étape 10 pas 1 reste à établir~~ : **clos le 2026-12-07 à 13 h 50**. Refait sur machine calme (charge 1,9), quatre tours alternés : A 1003/996/975/956 (982,5), B 1046/1035/1034/1032 (1036,75), **B gagnant aux quatre tours** — **+5,5 %**, davantage que les +3,3 % de la séance perturbée et que les 2,8 % du relevé. Écarter une mesure polluée avait **sous-estimé** le gain. Chiffre porté dans les notes pour l'auteur, le tableau des différences et la feuille de route.
- **Banc de la page** (relevé le 2026-12-01) : `page_test.sh` sort avec le code 1 alors que tous ses scénarios passent, parce que `regress` et `images` relèvent des erreurs de console attendues (401 d'un mauvais mot de passe essayé exprès, 422 d'une extraction refusée). Déjà le cas avant la 7.38.0 (vérifié avec l'ancien `layout.js`). À corriger dans le banc : ignorer les erreurs que le scénario provoque lui-même.
- **Sécurité, choix assumé** (2026-11-11) : sur le Mac, le service n'a ni jeton d'administration ni contrôle `Host` / `Origin` (un site piégé ouvert dans un navigateur du Mac pourrait le piloter) ; l'accès réseau (port 8444, http) est **sans mot de passe** à la demande de l'humain, et le trafic passe en clair ; **depuis la 5.0.0 (2026-11-15), le mot de passe n'existe plus du tout** (« enlève les mots de passe partout »). À remettre si l'usage change ; le risque est écrit dans les notes de version.
- **Relais** (2026-11-16) : depuis la 5.4.1, ses réglages et son essai ne sont acceptés que du Mac lui-même (port HTTPS local, Host local, Origin absente ou celle de la page ; 403 `relay_mac_only` sinon). Reste ouvert, par choix : tout appareil du Wi-Fi (accès réseau sans mot de passe) peut envoyer une discussion par un relais déjà réglé, donc dépenser le crédit de la clé, sans pouvoir la lire ni changer où elle va.
- **Gemma 4** : sur le processeur dans son mode habituel, les activations arrondies sur 8 bits le font diverger tôt du calcul exact (le GPU en est plus proche) ; sur `tests/lfm2/long_prompt.txt`, le E2B prend l'enregistrement 3 pour celui d'Inès (erreur du modèle, des deux côtés). Défaut de son gabarit, reproduit tel quel : une réponse avec du texte **et** des appels voit son texte placé après les résultats.
- Le vrai service a pour modèle installé Qwen3-VL 4B **Thinking** (le catalogue désigne désormais Instruct pour une installation neuve) : il raisonne longtemps avant de répondre.
- Un service lancé en arrière-plan par Claude s'arrête avec la session de Claude : le lancer détaché (commande ci-dessous).
- L'ancien fork `PapyTortueTech/Dlib-Transformer-extensions` n'est plus utilisé : ne jamais y pousser.
- `bench_runtime` range les clés en demi-précision, sauf avec `q8` en 6ᵉ argument ; le service les range en 8 bits : mesurer avec `q8`.

## Commandes pour reprendre

```sh
cd ~/dev/Dlib-Transformer-extensions
git status -sb && git fetch upstream && git rev-list --count 184ea00..upstream/main
cmake --build build/macos-pseudalis -- -k 0
cmake --build build/macos-albireo -- -k 0

# Tests complets ; un service déjà lancé : changer de port
ALBIREO_TEST_PORT=18473 bash dlib/dlib/external/albireo/tools/test_macos.sh
PSEUDALIS_TEST_PORT=18476 bash gulliver/pseudalis/tools/test_macos.sh
bash dlib/dlib/external/albireo/tools/page_test/page_test.sh     # banc de la page
build/macos-albireo/tests/test_metal                               # noyaux du GPU
cmake --build build/macos-arm64-tests-metal --target dtest && (cd build/macos-arm64-tests-metal && ./dtest --test_metal)   # backend Metal de dlib
(cd build/macos-arm64-tests && ./dtest --test_threads --test_sockets --test_httplib --test_tokenizer --test_image)   # tests de dlib, depuis leur dossier

# Service d'Albireo (page : https://localhost:18443/ ; arrêt : Ctrl-C, kill -INT ou kill -TERM)
ALBIREO_HOME=$PWD/build/albireo-home build/macos-albireo/bin/albireo-service --console
# Lancé par Claude : détaché, sinon la fin de la session de Claude l'arrête
(ALBIREO_HOME=$PWD/build/albireo-home PSEUDALIS_HOME=$PWD/build/pseudalis-home nohup build/macos-albireo/bin/albireo-service --console \
  > build/albireo-home/logs/console.log 2>&1 &)

# Pseudalis, avec ses données (port 18444) ; Albireo le trouve par PSEUDALIS_HOME, à lui donner aussi
(PSEUDALIS_HOME=$PWD/build/pseudalis-home ALBIREO_HOME=$PWD/build/albireo-home nohup build/macos-pseudalis/bin/pseudalis-service \
  --console > build/pseudalis-home/logs/console.log 2>&1 &)

# Documents du portage (« sitelog ») : servis par Albireo
echo "http://$(ipconfig getifaddr en0):8444/carnet/"
```
