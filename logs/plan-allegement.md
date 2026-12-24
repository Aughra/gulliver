# Plan : alléger un modèle (étape 13, R8 à R13)

Écrit le 2026-12-23. Avancement dans `logs/reprise.md`.

**L'idée.** Un modèle est une pile d'étages que chaque mot traverse. Certains étages changent peu ce qui passe. On mesure ce que
coûte l'absence de chacun, on retire les moins utiles, puis on répare le reste avec les leçons du maître, comme on
fait travailler une équipe réduite jusqu'à ce qu'elle retrouve ses habitudes.

## Ce qui est déjà là, et ce qui attend

| N° | État |
|---|---|
| R8 | Fait pour un maître et un élève qui ont le même vocabulaire (Granite 1B vers 350M). Entre vocabulaires différents, il faut de nouvelles leçons, réécrites dans les mots de l'élève : après R9. |
| R9 | **Cette étape** (13a à 13c). |
| R13 | Sans objet pour les modèles que l'atelier accepte : il refuse ceux dont les deux matrices sont séparées. À reprendre avec un modèle qui en a deux. |
| R12, R11 | L'atelier ne calcule pas la passe arrière d'une couche à experts. Gros chantier, après R9, avec l'avis de l'humain (mémoire « Experts MoE »). |
| R10 | Vérifié à chaque modèle allégé : il se charge dans le moteur, vitesse et mémoire mesurées. |

## 13a — Écrire un GGUF sans certains blocs

| Fichier | Changement | Vérification |
|---|---|---|
| `atelier/reecrire.h` | `retirer_blocs(file, blocs, sortie)` : tenseurs des blocs retirés absents, les suivants renumérotés, `<arch>.block_count` et le nombre de tenseurs corrigés | — |
| `tests/test_atelier_reecrire.cpp` | Modèle minuscule sans un bloc : relu, un bloc de moins, chaque tenseur gardé identique au bit près sous son nouveau numéro | « all checks passed » |

Refus : bloc absent, tous les blocs retirés, métadonnée rangée par bloc et inconnue de l'atelier, modèle en plusieurs fichiers.
Depuis la 9.34.1, les tableaux connus (`attention.head_count`, `attention.head_count_kv`, `feed_forward_length`,
`expert_feed_forward_length`) perdent les mêmes blocs : sans cela, le vrai 350M était refusé au moment d'écrire.

## 13b — Choisir les blocs par la mesure

Commande `blocs <modèle> <leçons> <combien> [sortie]` dans `atelier/eleve.cpp`. À chaque tour, chaque bloc encore présent est sauté,
la perte est mesurée, et le bloc dont l'absence coûte le moins est retiré ; puis on recommence avec ceux qui restent (deux blocs
inutiles séparément peuvent être indispensables ensemble).

- **Leçons du choix** : 60 leçons d'**entraînement**, réparties dans le fichier. Les leçons de validation ne servent qu'à juger.
- Sauter un bloc ne copie rien : la liste des couches perd une entrée, les poids ne bougent pas.
- Vérification : la perte de validation annoncée avant l'écriture est celle que `mesurer` relit dans le fichier écrit.

**Mesuré sur le vrai 350M (2026-12-24)** : blocs retirés, dans l'ordre, 13, 14, 15 puis 12 (quatre blocs voisins, au milieu).

| Modèle | Perte (239 leçons) | Accord avec le maître | Perplexité, texte ordinaire | Fichier |
|---|---|---|---|---|
| 350M d'origine, 28 blocs | 2,2987 | 55,99 % | 24,89 ± 1,05 | 378 Mo |
| Sans les 4 blocs, avant réparation | 2,6812 | 48,68 % | 32,15 ± 1,36 | 340 Mo |

La perte annoncée par `blocs` est celle que `mesurer` relit dans le fichier écrit. Le choix a duré 48 min 33 s, pauses comprises ;
`atelier_eleve retirer` refait le fichier sans le refaire. Fichier : `build/atelier/granite-4.0-350m-24blocs.gguf`.

## 13c — Réparer et comparer

**Pas encore fait** : attend que le maître ait fini les leçons à thèmes (un seul travail lourd à la fois).

Entraînement ordinaire (`instruire`, deux époques, mêmes réglages que l'élève 7) du 350M allégé de 4 blocs sur 28.
Comparaison sur les 239 leçons de validation avec l'élève 7 (1,4014 et 66,20 %) et le 350M d'origine ; perplexité
sur un texte ordinaire (ce que les leçons n'enseignent pas a pu se perdre) ; vitesse et mémoire en mesures alternées.

**Critère** : à 4 blocs de moins (environ 14 % de calcul en moins), l'élève réparé est gardé s'il fait mieux que le 350M d'origine sur les
leçons et si sa vitesse d'écriture gagne au moins 10 %. Sinon, le résultat est écrit tel quel.

## Ce qui pourrait casser ailleurs

`reecrire_gguf` sert à l'écriture après LoRA : son test (mêmes octets sans changement) reste. Le moteur n'est pas touché, ce qui compte
avant la mesure de lundi.

## Les trois relectures

1. **Retiré** : une fusion de deux blocs voisins en un seul (moyenne des poids). Rien ne dit qu'elle marche, et elle doublait la mesure.
2. **Ajouté** : le choix sur des leçons d'entraînement. Le premier jet choisissait sur la validation, donc se notait lui-même.
3. **Changé** : le retrait se fait un bloc à la fois avec nouvelle mesure, au lieu de prendre d'un coup les quatre moins utiles du premier tour.
