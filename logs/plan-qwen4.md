# Plan de l'étape 10 : Qwen4 35B A3B dans Gulliver

> Ouvert le 2026-12-22, demande de l'humain : « oui continue tout seul avec Qwen4 35B A3B ». Mené en autonomie :
> les choix faits seul sont en bas, avec leur raison.

## Le but, et comment on saura qu'il est atteint

Gulliver charge `Qwen4-35B-A3B-UD-Q4_K_M` (deux fichiers, 35,2 Go), répond juste, et vite, sur le GPU du Mac.

| Critère | Comment on le vérifie |
|---|---|
| Le modèle répond comme l'original | perplexité à moins de 0,5 % de celle de llama.cpp sur le même texte, et mêmes premiers tokens en réponse gloutonne |
| L'attention clairsemée est juste | même comparaison sur un texte de plus de 2 050 tokens |
| Le GPU donne la même chose que le processeur | `perplexity_runtime … metal`, paquets de 8 |
| Les autres modèles ne bougent pas | tests existants, perplexité identique sur deux modèles déjà installés |
| Une conversation peut être reprise, coupée, copiée | test sur un petit modèle fabriqué, puis sur le vrai |
| L'humain peut s'en servir | page, service d'essai isolé, puis test complet |

## Ce qui est neuf dans ce modèle

| Pièce | Image de la vie courante | État dans Gulliver |
|---|---|---|
| Fichier en deux morceaux | un roman en deux tomes | à faire |
| Poids au format IQ4_XS | une autre façon de plier les vêtements dans la valise | à faire (processeur et GPU) |
| Couches à mémoire (3 sur 4) | un carnet de notes qu'on corrige au fil de la lecture | là, depuis Qwen 3.5 |
| Quatre copies du flux | quatre brouillons, relus et mélangés à chaque étape | à faire |
| Attention à index (1 couche sur 4) | on lit la table des matières avant d'ouvrir les pages | à faire |
| Table des suites de 2 et 3 mots (11,5 Go) | un répertoire téléphonique qu'on ouvre à la bonne ligne | à faire ; reste sur le disque |
| 256 experts, 8 consultés | un standard qui passe l'appel à 8 spécialistes | là |

## Les sous-étapes, dans l'ordre

1. **10a : modèles en plusieurs fichiers.** `engine/model_file.{h,cpp}` : les tomes sont posés côte à côte dans une
   seule plage d'adresses, si bien que le GPU voit toujours un seul bloc. Contrôles : numéro et nombre de tomes,
   nombre total de tableaux, nom en double, tome absent. Test : `tests/test_model_file.cpp` (un petit modèle coupé
   en deux donne les mêmes nombres ; chaque défaut est refusé avec une phrase claire).
2. **10b : format IQ4_XS.** `common/gguf_reader.h`, `engine/qkernels*` (référence, puis NEON), test des noyaux
   contre la référence.
3. **10c : lecture des réglages.** `common/architectures.h`, `engine/model_config.{h,cpp}` (`read_qwen4_config`,
   repris de l'original). La couche 41 (prédiction de plusieurs tokens) est écartée.
4. **10d : calcul sur le processeur.** Fichier neuf `engine/cpu_qwen4.cpp` : quatre copies, table des suites de mots,
   attention à index ; les couches à mémoire et les experts servent tels quels. Le GPU est refusé pour l'instant.
   États à reprendre, couper et copier : historique de la table, queue de l'index, clés de groupe.
5. **10e : juge.** Perplexité et réponses gloutonnes face à llama.cpp, texte court puis de plus de 2 050 tokens.
6. **10f : découpage du texte et format de discussion** (`qwen4` pour les mots, gabarit du modèle, raisonnement,
   appels d'outils), comparés à `llama-tokenize` et au gabarit du fichier.
7. **10g : GPU.** Noyaux des formats IQ4_XS, puis des trois pièces neuves ; la table reste au processeur, qui
   prépare ses lignes avant chaque passe. Mesures alternées contre llama.cpp.
8. **10h : service.** Import, vérification de l'empreinte et suppression d'un modèle en plusieurs fichiers, page,
   essai sur un service isolé, manuel, blog.
9. **Images** : à part, après le texte (projecteur de 0,9 Go à télécharger).

## Ce qui pourrait casser ailleurs

- `model_file` sert à tous les modèles : `data()` et `size()` gardent leur sens pour un fichier seul.
- `warm_up` lit d'avance tout le fichier : il doit sauter la table de 11,5 Go, sinon la mémoire se remplit.
- L'estimation de mémoire (`engine.cpp`) compte la taille du fichier : la table n'y compte pas comme mémoire du GPU.
- Les points de reprise d'une conversation ont une taille calculée depuis le nombre de couches : elle change ici.
- L'atelier (`atelier/`) réécrit un modèle depuis son fichier : il doit refuser un modèle en plusieurs tomes.

## Les trois relectures

- **Première, retirer** : partie du plan la prédiction de plusieurs tokens d'avance (couche 41) et le calcul d'images
  dans la même étape ; partie aussi l'idée de recoller les deux fichiers en un (35 Go d'écritures sur le SSD pour rien).
- **Deuxième, ajouter** : le format IQ4_XS, découvert en ouvrant le fichier (les experts l'emploient, Gulliver ne le
  lit pas) ; le refus par l'atelier ; la table à écarter de la lecture d'avance et du compte de mémoire.
- **Troisième, changer** : le juge (10e) passe avant le format de discussion et avant le GPU, pour ne pas bâtir
  sur un calcul faux ; les tomes sont posés dans une seule plage d'adresses au lieu de plusieurs blocs donnés au GPU,
  ce qui laisse `cpu_runtime_metal.cpp` presque intact.

## Plan détaillé de 10g : Qwen 4 sur le GPU

But : le modèle entier sur le GPU, conversation longue comprise, avec les mêmes réponses que le processeur.
Critères : `test_metal` passe ; le petit modèle fabriqué donne sur le GPU les logits du processeur (moins de 1 %, même
premier choix), au-delà du budget de l'index aussi ; perplexité du vrai modèle à moins de 0,05 de celle du processeur ;
écriture et lecture mesurées en alternance contre llama.cpp.

| Étape | Fichiers | Ce qui se vérifie |
|---|---|---|
| **g1** IQ4_XS sur le GPU, pour tous les modèles : bloc développé (`dq8_iq4_xs`), produits d'une étape (`mv_iq4_xs`, `_id`), produits des prompts (`dequant`, `dequant_h`, `mm_id`), accélérateurs du M5 | `metal_formats.metal`, `metal_kernels.metal`, `metal_kernels_nax.metal`, `metal_device.cpp`, `cpu_runtime_metal.cpp` (formats admis), `test_metal.cpp` | chaque noyau contre `gguf_dq_iq4_xs` sur des matrices au hasard |
| **g2** Flux élargi et n-grammes : lire les quatre copies (`hyper_norm`, `hyper_mix`), y écrire (`hyper_write`), portes et convolution dilatée des n-grammes (`ngram_gate`, `ngram_conv`) | mêmes fichiers de noyaux, `metal_device.{h,cpp}` | chaque noyau contre la même formule en C++ dans `test_metal` |
| **g3** Index de l'attention : clés des groupes (`index_groups`), notes (`index_scores`), choix des 512 meilleurs (`index_select`), attention sur les groupes choisis (`attention_groups`) | idem | choix identique à celui du processeur, égalités comprises ; attention contre la référence |
| **g4** Branchement : tampons, passe, points de reprise, contrôle au chargement | `cpu_runtime_metal.cpp`, `cpu_runtime.h`, `cpu_qwen4.cpp` | `test_runtime synthetic` avec le GPU : lecture d'un coup, par morceaux, copie, coupure, reprise, plusieurs séquences |
| **g5** Vrai modèle : perplexité, vitesse, mémoire ; documents, version | `docs/`, `web/changelog.md` | mesures alternées |

Choix de conception :

- **La table de 11,5 Go reste au processeur** : ses lignes ne dépendent que des tokens. Il les prépare avant la passe
  (128 × 16 valeurs par token) et les dépose dans un tampon du GPU. Le GPU ne reçoit que la première partie du fichier.
- **Les matrices BF16** (index, clés et valeurs des n-grammes) et la convolution F16 sont développées une fois en floats
  dans un tampon à part (environ 85 Mo) : pas de noyau de plus pour un format rare.
- **Un bloc lit le flux mélangé et rend sa sortie dans un tampon à part** (`g.out`), que `hyper_write` ajoute aux quatre
  copies : les couches linéaires, l'attention et les experts gardent leur code, seules leur entrée et leur sortie changent.
- **Les clés des groupes** vivent chez le processeur (elles suivent les coupures et les copies) et en double sur le GPU, qui
  ne reçoit que les groupes qui lui manquent ; après la passe, les nouveaux reviennent au processeur.
- **Choix des groupes** : les notes sont positives, donc leurs bits se comparent comme des entiers. On cherche la note du
  512ᵉ par dichotomie sur les 31 bits, puis on range les gagnants dans l'ordre ; à égalité le plus ancien l'emporte.
- **Attention sur les groupes** : un seul noyau pour l'écriture et la lecture. Au-delà de 2 050 positions chaque token a
  sa propre liste, un produit commun à tout le prompt ne s'y prête pas.

Ce qui peut casser : l'ordre de la liste des noyaux et celui de l'énumération (les deux se suivent) ; les décalages dans le
fichier quand il y a deux parties ; les points de reprise, plus grands ; les autres modèles, dont la passe ne doit pas
bouger (perplexité identique sur Qwen3 4B et le modèle à experts du service, vitesse sans perte).

Relectures :

1. **Retirer** : le noyau BF16 (développé une fois à la place) ; le noyau de la table des n-grammes (au processeur) ; les
   têtes de vision et la prédiction de plusieurs tokens.
2. **Ajouter** : l'attention clairsemée dans cette étape, écartée d'abord : sans elle, toute conversation de plus de
   2 050 tokens retomberait sur le processeur, soit presque toutes ; la copie en retour des queues d'index, pour qu'une
   séquence passe du GPU au processeur et inversement.
3. **Changer** : g1 sort seul, dans sa propre version, puisqu'il sert à d'autres modèles ; le petit modèle fabriqué juge
   le branchement avant le vrai, qui prend 24 Go et se partage la mémoire avec le service.

## Plan détaillé de 10h : un modèle en plusieurs fichiers dans le service

**But** : Qwen 4, publié en deux tomes (23,7 et 11,5 Go), s'importe, se télécharge, s'approuve, se vérifie, se charge
et se supprime comme un modèle ordinaire : une seule ligne partout, avec la taille des deux tomes.

**Choix**

- Les tomes restent séparés sur le disque, sous le nom `<identifiant>-0000i-of-0000N.gguf` que le moteur attend
  (`model_parts`, `engine/model_file.cpp`). Les recoller réécrirait 35 Go et perdrait les empreintes de Hugging Face.
- Dans la base, `file`, `sha256` : le premier tome ; `parts` (colonne neuve, JSON) : les tomes suivants, avec nom, taille
  et empreinte ; `size` : tous les tomes, pour que les calculs de mémoire et la page restent justes sans changement.
- Dans le catalogue, `splits` : les tomes suivants. `files` garde son sens (des morceaux à recoller en un fichier).
- L'accord signé (approbation) ne change de texte que pour un modèle en plusieurs tomes : les accords déjà donnés tiennent.

| Étape | Fichiers | Ce qui se vérifie |
|---|---|---|
| 1. La base retient les tomes | `host/store.{h,cpp}` | base ancienne ouverte sans perte, aller-retour des tomes |
| 2. Accord, contrôle, suppression | `host/models.cpp` (`approval_message`, `trust`, `files_unchanged`, `approve`, `verify`, `remove`), `host/model_check.cpp` | un tome changé ou absent bloque le modèle ; supprimer enlève tous les tomes ; un accord ancien tient |
| 3. Import | `host/models.cpp` (`inspect`, `import_decoder`), bibliothèque de `host/service.cpp` | deux tomes : une ligne ; tome manquant : refus clair ; un échec en route ne laisse rien |
| 4. Téléchargement et réserve | `host/models.cpp` (`start_download`, `run_job`, `install_file`, `reserve_status`…), `host/hub.cpp` | reprise après coupure, empreinte de chaque tome, nouvelle version qui efface les anciens tomes |
| 5. Page et outils | `web/js/models.js`, `campaigns.js`, `host/campaign_report.cpp`, `bench/retrait_core.cpp` | nombre de tomes et taille totale affichés ; banc de la page |
| 6. Le vrai modèle | service, puis manuel, ANSSI, différences, OpenAPI, notes, journal | import de Qwen 4, réponse à une question, type et nombre de paramètres lus sur les deux tomes |

**Ce qui pourrait casser** : les modèles à un fichier avec projecteur d'images (`files[1]` voulait dire « projecteur ») ;
les contrôles qui comparent `size` à la taille du fichier (`model_check`, bibliothèque) ; les accords déjà signés ; le
ménage du dossier des modèles, qui effacerait un tome qu'il ne connaît pas.

**Les trois relectures**

- *Retirer* : les lots signés (`import_bundle`) ne prennent pas les tomes en charge ; ils les refusent clairement.
- *Ajouter* : un tome suivant présenté seul est refusé en nommant le premier ; à l'import par déplacement, un doublon
  déjà installé traite aussi ses tomes.
- *Changer* : l'accord et la suppression passent avant l'import, pour qu'aucun modèle en tomes n'entre dans le service
  sans être contrôlé en entier.

## Avancement

- 10a faite (9.17.0) : fichiers en plusieurs parties ; le vrai modèle s'ouvre (912 tenseurs, 35,18 Go, 23,66 Go
  à garder en mémoire).
- 10b faite (9.17.0) : IQ4_XS sur le processeur, référence et NEON identiques au bit près. À juger contre
  llama.cpp en 10e.
- 10c et 10d faites (9.18.0) : `read_qwen4_config` et `engine/cpu_qwen4.cpp`. Le modèle se charge par le moteur et
  répond de façon cohérente ; le GPU refuse avec sa raison.
- 10e presque finie : perplexité 7,9223 contre 7,8450 (llama.cpp, 4 × 512), 5,3164 contre 5,3061 (1 × 4 096).
- 10f faite (9.18.1) : découpage du texte, 30 textes sur 31 identiques à llama.cpp (le dernier : accents décomposés,
  que Gulliver recompose, llama.cpp non) ; format de discussion `qwen4`, 14 prompts sur 14 identiques ; réglages
  d'écriture ; un petit `qwen4exp` fabriqué pour les tests de coupure, de copie et de reprise.
- 10g, étape g1 faite (9.19.0) : IQ4_XS sur le GPU, table en mémoire de groupe, devant llama.cpp sur un modèle 2B.
- 10g, étapes g2 et g3 faites (9.19.1) : noyaux justes contre leur référence, pas encore branchés.
- 10g, étape g4 faite (9.20.0) : petit modèle fabriqué, écarts sous 1 % en floats (0,04 en valeur au plus) ; en
  demi-précision, limite à part de 10 %, l'arrondi seul en cause (mêmes écarts token par token).
- 10g, étape g5 commencée : le vrai modèle est accepté par le GPU, perplexité 7,8450 (llama.cpp : 7,8450 processeur,
  7,8832 GPU ; processeur de Gulliver : 7,8629). Vitesse indicative, Mac chargé (charge 37 à 47), sans alternance :
  écriture 27,8 à 34,1 ms par token (llama.cpp : 34,1), lecture environ 620 tokens/s une fois le modèle en mémoire
  (llama.cpp : 727). Les premiers 256 tokens prennent 7,5 à 9,5 s, le temps d'amener les poids du SSD.

- 10h, étapes 1 à 6 faites (9.27.0) : un modèle en plusieurs fichiers s'importe, se télécharge, se valide et s'affiche
  comme un seul. Vrai Qwen 4 dans un service d'essai : import des deux fichiers en 31 s (clones), validation 26 s,
  chargement 7 s, réponse juste en français (195 tokens à 36,1 tokens/s, une seule question), 26 Go de mémoire.
  Affichage : 56,4 milliards de paramètres est exact (35,9 de poids calculés et une table de 20,5) ; le format
  affiché venait de cette table (IQ4_NL), il vient maintenant des poids calculés (Q5_K).

## Mémo de reprise

À faire dans cet ordre :

1. **Finir 10e** : une réponse gloutonne face à `llama-completion`, un moteur à la fois. (Mémoire sur 8 bits :
   7,8629, fait.)
2. Fait (9.27.0) : le type et le nombre de paramètres affichés pour le vrai modèle.
3. **Finir g5** : vitesse alternée contre llama.cpp, Mac au calme (`llama-bench` refuse le fichier ; employer
   `llama-completion --override-kv tokenizer.ggml.pre=str:qwen35`). Mistral 5 Nano passe avant (lundi 28 décembre).
4. 10h, le service, et l'épisode de blog 96 : faits (9.27.0) ; images ensuite.

À savoir :

- llama.cpp de Homebrew ne connaît pas le découpage `qwen4` : ajouter
  `--override-kv tokenizer.ggml.pre=str:qwen35 -fit off`. `llama-tokenize` n'a pas cette option : lui donner un GGUF du
  vocabulaire seul, au nom corrigé.
- Les deux parties du modèle (35 Go) sont dans `build/essais-qwen4/` : ne pas les effacer, ne pas les retélécharger.

## Décidé seul

- Garder le fichier d'Unsloth et apprendre le format IQ4_XS, plutôt que de télécharger une autre version : pas
  d'écriture de 25 Go de plus, et d'autres modèles publiés l'emploient.
