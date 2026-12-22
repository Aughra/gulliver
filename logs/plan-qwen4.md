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

## Avancement

- 10a faite (9.17.0) : fichiers en plusieurs parties ; le vrai modèle s'ouvre (912 tenseurs, 35,18 Go, 23,66 Go
  à garder en mémoire).
- 10b faite (9.17.0) : IQ4_XS sur le processeur, référence et NEON identiques au bit près. À juger contre
  llama.cpp en 10e.
- 10c et 10d faites (9.18.0) : `read_qwen4_config` et `engine/cpu_qwen4.cpp`. Le modèle se charge par le moteur et
  répond de façon cohérente ; le GPU refuse avec sa raison.
- 10e presque finie : perplexité 7,9223 contre 7,8450 (llama.cpp, 4 × 512), 5,3164 contre 5,3061 (1 × 4 096).
- 10f commencée : découpage du texte, 30 textes sur 31 identiques à llama.cpp (le dernier : accents décomposés, que
  Gulliver recompose, llama.cpp non).

## Mémo de reprise (pause demandée par l'humain, 2026-12-22)

À faire dans cet ordre :

1. **Finir 10e.** Perplexité avec la mémoire sur 8 bits (mesure interrompue, à relancer) :
   `build/macos-gulliver/tests/perplexity_runtime build/essais-qwen4/Qwen4-35B-A3B-UD-Q4_K_M-00001-of-00002.gguf build/bench-moteurs/texte.txt 512 4 q8`,
   à comparer à 7,9223. Puis une réponse gloutonne face à `llama-completion`.
2. **Finir 10f.**
   - Réglages d'écriture conseillés : `advised_sampling` (`engine/engine.cpp`) n'a pas de cas `qwen4exp` ; le fichier
     demande température 1.0, top_p 0.95, top_k 20.
   - Affichage : `quantization` dit « IQ4_NL » et `parameters` 56,4 milliards, à cause de la grande table ; ne pas la
     compter.
   - Gabarit de discussion : comparer au gabarit du fichier.
   - Tests : `test_runtime` sur le vrai modèle (étapes, coupure, lots) ; copie et points de reprise d'un état
     récurrent, qu'aucun test ne couvre ; un petit `qwen4exp` fabriqué serait le mieux (`tests/tiny_gguf.h` n'écrit que
     `qwen3`) ; un cas `qwen4exp` dans `tests/test_model_assess.cpp`.
3. **10g, le GPU.** `gpu_format` et `step_format` (`engine/cpu_runtime_metal.cpp`) ne lisent ni IQ4_XS, ni IQ4_NL, ni
   BF16. Ne donner au GPU que la première partie du fichier, sans la table de 11,5 Go.
4. **10h, le service**, puis l'épisode de blog (première réponse de Qwen 4 dans Gulliver) ; images ensuite.

À savoir :

- llama.cpp de Homebrew ne connaît pas le découpage `qwen4` : ajouter
  `--override-kv tokenizer.ggml.pre=str:qwen35 -fit off`. `llama-tokenize` n'a pas cette option : lui donner un GGUF du
  vocabulaire seul, au nom corrigé.
- Les deux parties du modèle (35 Go) sont dans `build/essais-qwen4/` : ne pas les effacer, ne pas les retélécharger.

## Décidé seul

- Garder le fichier d'Unsloth et apprendre le format IQ4_XS, plutôt que de télécharger une autre version : pas
  d'écriture de 25 Go de plus, et d'autres modèles publiés l'emploient.
