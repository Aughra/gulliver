# Sonde Metal : le GPU du Mac lit-il les poids plus vite que le processeur ?

Petit programme propre au fork, hors du moteur. En Swift depuis le 1er décembre 2026 (avant : `probe.mm` et `nax_probe.mm`, en Objective-C++) : Swift pilote Metal, et ce qui vient du moteur de Gulliver (le modèle, l'exactitude, le processeur) ou des générateurs du C++ reste en C++ (`probe_engine.cpp`, `nax_data.cpp`), pour garder les mêmes nombres. La version Swift donne la même exactitude et les mêmes temps que l'ancienne, en mesures alternées ; l'ancienne ne se construisait plus depuis que Gulliver a quitté dlib (elle nommait `dlib::ggml_type`). Il enveloppe en place, sans copie (`newBufferWithBytesNoCopy`), les matrices Q4_K et Q6_K d'un modèle GGUF projeté en mémoire. Il les fait lire au GPU par des noyaux Metal (compilés par macOS au lancement, sans outil de plus), puis il mesure :

- l'exactitude, contre un produit en double précision des lignes décompressées (64 lignes par matrice) ;
- le temps pour lire tous les poids une fois (un token) : en une commande, en une commande attendue par couche, en une commande attendue par produit ;
- le plafond du GPU, avec une lecture pure sans calcul ;
- le coût d'un aller-retour (une commande minuscule, attendue) ;
- le processeur sur les mêmes produits (`qk_matmul`, noyaux NEON du moteur).

## Construire et lancer

Depuis la racine du dépôt :

```sh
E=gulliver
mkdir -p build/metal-sonde.o
for f in macos/metal-sonde/probe_engine.cpp $E/engine/qkernels.cpp $E/engine/model_file.cpp $E/common/system_info.cpp; do
  clang++ -std=c++23 -O2 -I. -c "$f" -o "build/metal-sonde.o/$(basename "$f" .cpp).o"
done
swiftc -O -import-objc-header macos/metal-sonde/probe_engine.h -o build/metal-sonde macos/metal-sonde/probe.swift \
  build/metal-sonde.o/*.o -lc++ -framework Accelerate
Q4=mv3_q4_K ROWS=4 SGS=4 build/metal-sonde macos/metal-sonde/kernels.metal <modèle.gguf> 8
```

Variables : `Q4` et `Q6` choisissent les noyaux (`mv_q4_K`, `mv2_q4_K`, `mv3_q4_K` ; `mv_q6_K`, `mv2_q6_K`), `ROWS` le nombre de lignes par simdgroup, `SGS` le nombre de simdgroups par groupe, `QUICK=1` s'arrête après l'exactitude, le plafond et les mesures par format. Le dernier argument est le nombre de threads du processeur.

## Résultats sur le Mac mini M5 Pro (2026-11-19)

GPU du M5 Pro, charge 1,4 à 5. Mêmes noyaux (`mv3_q4_K`, `mv_q6_K`, `ROWS=4`, `SGS=4`), modèle 4B (2 375 Mo), 18 threads pour le processeur.

| Un token, tous les poids Q4_K et Q6_K | 4B (2 375 Mo) |
|---|---|
| Processeur, 18 threads | 15,4 ms (161,9 Go/s) |
| GPU, une commande | 11,0 à 11,3 ms (220 Go/s) |
| GPU, soutenu (10 passes en une commande) | 11,4 à 11,8 ms (211 à 220 Go/s) |
| GPU, plafond (lecture pure) | 9,6 à 9,8 ms (254 à 260 Go/s) |
| GPU, une commande attendue par couche | 16,3 ms |
| GPU, une commande attendue par produit | 41,3 ms |

- Aller-retour avec le GPU : 108 µs (médiane), contre 187 sur le M2.
- Q4_K seul : 218 à 219 Go/s avec `mv3_q4_K` (84 à 86 % du plafond, contre 76 % sur le M2), 195 avec `mv_q4_K`. Q6_K seul : 234 Go/s. Le noyau Q4_K du moteur suit la conception de `mv3_q4_K` (8 threads par bloc, 16 octets alignés) : la marge restante est d'environ 15 %.
- Exactitude inchangée (2,8e-8 pour le GPU).

## Résultats sur le MacBook Air M2 (2026-11-11)

GPU de 10 cœurs, `lowpowermode 0`, charge 3 à 4. Meilleurs noyaux : `mv3_q4_K` et `mv_q6_K`, `ROWS=4`, `SGS=4`.

| Un token, tous les poids Q4_K et Q6_K | 4B (2 375 Mo) | 2B (1 050 Mo) |
|---|---|---|
| Processeur, 8 threads | 55,2 ms (45,1 Go/s) | 26,2 ms |
| Processeur, 4 threads | 50,9 ms (48,9 Go/s) | |
| GPU, une commande | 45,1 à 47,8 ms (52 à 55 Go/s) | 19,7 ms |
| GPU, plafond (lecture pure) | 35,3 à 35,7 ms (70 Go/s) | 17,0 ms |
| GPU, une commande attendue par couche | 56,7 à 59,7 ms | |
| GPU, une commande attendue par produit | 120,4 à 121,5 ms | |

- Aller-retour avec le GPU : 186 à 188 µs (médiane).
- Exactitude du GPU : écart de 2,8e-8 au plus, rapporté à la somme des |w x|. Le processeur, qui arrondit les activations en 8 bits, est à 8,8e-4.
- Q4_K seul : 38,6 Go/s avec `mv_q4_K`, 26,9 avec `mv2_q4_K` (lectures de 4 octets), 52,9 avec `mv3_q4_K` (16 octets alignés par thread, 8 threads par bloc). Q6_K seul : 57 à 60 Go/s avec `mv_q6_K`.

## Les accélérateurs neuronaux du M5 (2026-11-21)

`nax_probe.mm` et `nax_kernels.metal` comparent un même produit de matrices en demi-précision, C = A · Bᵀ (A : M × K, B : N × K comme des poids), par MPS (`MPSMatrixMultiplication`, ce que Gulliver utilise pour les prompts), par un noyau `simdgroup_matrix` et par un noyau sur les accélérateurs du M5 (`MetalPerformancePrimitives`, `matmul2d` en fragments 16 × 16, disposition reprise de MLX). Les deux noyaux sont naïfs (lectures directes dans la mémoire du GPU, sans mémoire de threadgroup).

```sh
clang++ -std=c++23 -O2 -c -o build/nax_data.o macos/metal-sonde/nax_data.cpp
swiftc -O -import-objc-header macos/metal-sonde/nax_data.h -o build/nax-sonde macos/metal-sonde/nax_probe.swift \
  build/nax_data.o -lc++
build/nax-sonde macos/metal-sonde/nax_kernels.metal 512 9728 2560 20
```

| Mac mini M5 Pro, 512 × 2 560 × 9 728 (charge 1,3) | Temps | Débit | Écart au calcul en double |
|---|---|---|---|
| MPS | 0,806 à 0,815 ms | 31,6 Tflop/s | 2,69e-6 |
| Noyau naïf sur les accélérateurs | 1,79 à 1,82 ms | 14,2 Tflop/s | 2,69e-6 |
| Noyau naïf `simdgroup_matrix` | 66 à 68 ms | 0,4 Tflop/s | 5,24e-6 |

MPS et le noyau des accélérateurs donnent exactement le même écart : **MPS passe déjà par les accélérateurs du M5**. Les produits des prompts de Gulliver y sont donc déjà ; l'écart avec MLX en lecture est ailleurs (voir `docs/mesures/tests-de-vitesse.md`).

---

## `att_probe.swift` et `att_kernels.metal` : le motif de lecture du cache d'attention

Programme autonome, ajouté le 9 décembre 2026 pour le chantier Vitesse. Il n'ouvre **aucun modèle** et ne
dépend pas du moteur : il alloue un tampon de la taille d'un cache d'écriture réel, et y fait tourner des
copies de la boucle de `attention_dec()` auxquelles on ajoute une à une les parties du vrai noyau. Le but
est de savoir à quel débit cette lecture-là **peut** aller, et donc ce qu'il reste à prendre dans le
moteur, sans rien y changer ni risquer sa justesse.

```sh
swiftc -O -o build/att-sonde macos/metal-sonde/att_probe.swift
build/att-sonde macos/metal-sonde/att_kernels.metal 1224 3     # 1224 Mio, 3 essais
```

Le premier argument est la taille du tampon en Mio (1224 = le cache de Qwen3-4B à 16 384 tokens), le
second le nombre d'essais, dont on garde le meilleur. Un **tour de chauffe** précède toujours la mesure :
sur un tampon neuf, le premier lancement paie la migration des pages et donne un débit deux fois trop bas.

Les noyaux, du plus nu au plus complet :

| Noyau | Ce qu'il fait |
|---|---|
| `read_ref` | lecture coalescée pure, la référence du tampon |
| `read_keys` | le motif du moteur : une voie prend une position et lit sa ligne de clé entière |
| `read_keys_tg` | le même, les 32 lignes passant d'abord en mémoire de groupe par une lecture coalescée |
| `read_keys_sm` | `read_keys` plus le softmax en ligne (maximum et somme courants) |
| `read_keys_full` | tout le noyau : clés, softmax, valeurs ; bit 31 de `per_group` = valeurs dans un slab à part, bit 30 = épilogue (réunion des simdgroups et écriture des parties), bit 29 = adresses par la table des blocs. Le dernier paramètre du patron est le nombre de positions de valeurs préchargées (1, 2, 4, 8) : **il doit être un paramètre de compilation**, car derrière un drapeau lu à l'exécution le compilateur place l'accumulateur en mémoire et le temps est mille fois trop grand |
| `read_vals` | les valeurs seules, à granularité choisie (4, 8 ou 16 octets par voie) |
| `scores_pass` / `values_pass` | le noyau scindé en deux passes, pour mesurer l'allègement des registres |

Chaque noyau porte un garde-fou (une comparaison jamais vraie sur son résultat) : sans lui, le compilateur
a le droit d'effacer la lecture comme inutile, et l'on mesurerait un noyau vide.

Relevé du 9 décembre 2026 sur le Mac mini M5 Pro (20 cœurs GPU), tampon de 1224 Mio, charge 1,5 :

| | HD 256, REP 2 (Gemma 3 4B) | HD 128, REP 4 (Qwen3-4B) |
|---|---|---|
| `read_ref`, coalescé pur | 290,9 Go/s | 289,5 Go/s |
| `read_keys`, le motif du moteur | 235,1 | **290,8** |
| `read_keys_tg`, par la mémoire de groupe | 183,2 | 252,9 |
| tout, valeurs à part, épilogue, 36 lancements | 263,3 | 231,3 |
| **`attention_dec` dans le moteur** | **129** | **148** |

Ce que la sonde a établi : le motif transposé des clés ne coûte rien, le préchargement en mémoire de
groupe est **plus lent**, le softmax en ligne et l'épilogue sont gratuits.

> **Attention, le relevé ci-dessus mesure un régime que le moteur ne peut pas atteindre.** Il conclut que
> le noyau du moteur tourne à la moitié de ce que sa structure permet : **c'est faux**, et la faute était
> dans la sonde. Voir ci-dessous.

### La géométrie du dispatch (correction du 9 décembre au soir)

Deux défauts trouvés en relisant l'instrument avant de s'en servir de nouveau :

1. **Les lancements relisaient la même zone.** Le pilote dispatchait `slices` fois la même grille avec les
   mêmes arguments, et la ligne de départ d'un groupe était `tg.x * per` : `tg.x` repartant de 0, les
   36 lancements lisaient tous le même trente-sixième du tampon, assez petit pour être servi en partie par
   le cache de dernier niveau. Le champ **`row0`** d'`att_probe_args` donne désormais à chaque lancement sa
   propre tranche (`distinct: true` dans `run`). À `row0 = 0`, les noyaux sont ceux d'avant.
2. **Le palier « clés + softmax + valeurs » était muet** depuis l'ajout des positions d'avance : il
   appelait `read_keys_full_<rep>_<hd>_4`, un nom qui n'existe plus, et la sonde affichait « absent ».

Et surtout, **tous** les paliers avaient été pris dans le même régime : un lancement balayant 1,2 Gio avec
36 700 groupes. Le moteur fait l'inverse — **36 lancements de 512 groupes** (parts × têtes de clés) sur
32 Mio chacun, soit 0,21 ms de travail par couche pour 20 cœurs. Le palier « la géométrie du moteur » le
reproduit, en quatre cas qui séparent les causes :

| Cas (Qwen3-4B, HD 128, REP 4) | Temps | Débit |
|---|---|---|
| 34 lancements de 512 groupes, zones **distinctes** (le moteur) | 7,09 ms | **171,0 Go/s** |
| 34 lancements, la même zone (l'ancien palier) | 6,95 ms | 174,5 Go/s |
| **1** lancement de 512 groupes (une couche seule) | 0,21 ms | 171,7 Go/s |
| 1 lancement, tout le tampon (l'ancien régime) | 12,27 ms | 209,3 Go/s |

Ni la froideur d'une zone neuve ni le nombre de lancements n'expliquent l'écart : un seul lancement va déjà
à la vitesse des 34. Ce qui coûte 19 %, c'est la **petitesse de la grille**. Et le moteur, mesuré le même
soir, prend 0,2164 ms par couche contre 0,2085 à la sonde en géométrie réelle : **3,8 %**. Le noyau tourne
donc à **96 %** de ce que sa géométrie permet, et le gisement annoncé plus haut n'existe pas.

**La leçon pour qui se sert de cet instrument** : reproduire le volume et le motif du travail réel ne
suffit pas, il faut reproduire sa **géométrie** — le nombre de groupes, la taille d'un lancement et la
zone que chacun lit. Sinon la sonde mesure un autre problème. Détail des onze hypothèses réfutées et des
mesures :
[logs/plan-attention-ecriture.md](../../logs/plan-attention-ecriture.md), mesures 80 et 82 des
[notes pour l'auteur](../../docs/notes-pour-l-auteur.md).

## Sonde des experts MoE (`experts_probe.swift`)

Le produit groupé des experts du moteur (`mm_id_nax64`, compilé depuis `engine/`) contre `MPSMatrixMultiplication`
aux mêmes tailles. Résultats : `docs/mesures/experts-moe.md`.

```sh
swiftc -O -o build/experts-sonde macos/metal-sonde/experts_probe.swift
build/experts-sonde engine 10
```

Depuis la 9.5.4, le moteur et la sonde lancent ce noyau sur une grille (tuiles, lignes / 64) : des groupes
voisins prennent les tuiles voisines du même bloc de lignes (4 à 21 % de gagné à 4 096 tokens dans la sonde).
