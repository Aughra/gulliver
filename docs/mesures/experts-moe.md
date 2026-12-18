# Le temps que prennent les experts (MoE)

Mesure du 2026-12-18, branche `macmoe` (code de `17345912`, Gulliver 9.5.2), Mac mini M5 Pro, 64 Go.

Un modèle « à experts » est une équipe de spécialistes : pour chaque mot, un aiguilleur en appelle quelques-uns, au lieu de faire travailler tout le monde. La question ici : quelle part du temps passe chez eux ?

## Conditions

- `bench_runtime`, GPU (Metal), cache clés et valeurs en 8 bits, `BENCH_GPU_CONTEXT=8192`.
- Vitesse : deux passes de 64 tokens écrits. Part des experts : une passe à part avec `GULLIVER_GPU_PROFILE` (4 tokens).
- Un service Gulliver tournait pendant la mesure (non arrêté).

## Résultats

Lecture et écriture : les deux passes, en tokens par seconde.

| Modèle | Question (tokens) | Lecture | Écriture | Experts en lecture | Experts en écriture | Charge au départ |
|---|---|---|---|---|---|---|
| Qwen3-30B-A3B abliterated Q4_K_M | 512 | 1 577 / 1 652 | 88,7 / 85,0 | 88 % | 56 % | 2,36 |
| Qwen3-30B-A3B abliterated Q4_K_M | 4 096 | 1 757 / 1 845 | 74,0 / 75,9 | 80 % | 49 % | 2,62 |
| Qwen3-VL 30B-A3B Thinking | 512 | 1 668 / 1 662 | 87,6 / 91,2 | 89 % | 56 % | 2,54 |
| Qwen3-VL 30B-A3B Thinking | 4 096 | 1 743 / 1 855 | 75,1 / 76,7 | 80 % | 48 % | 2,12 |
| Qwen3-Coder-30B-A3B Q4_K_M | 512 | 97 / 96 | 37,7 / 37,0 | pas de profil | pas de profil | 2,74 |
| Qwen3-Coder-30B-A3B Q4_K_M | 4 096 | 97 / 99 | 26,2 / 24,9 | pas de profil | pas de profil | 4,12 |
| Qwen3.6-35B-A3B MTP Q4_K_M | 512 | 848 / 853 | 57,4 / 57,4 | 59 % | 53 % | 10,66 |
| Qwen3.6-35B-A3B MTP Q4_K_M | 4 096 | 853 / 855 | 54,4 / 55,2 | 60 % | 33 % | 7,91 |
| Gemma 4 26B-A4B Q4_K_M | 512 | 1 680 / 1 685 | 52,3 / 52,4 | 73 % | 34 % | 5,41 |
| Gemma 4 26B-A4B Q4_K_M | 4 096 | 1 778 / 1 770 | 44,7 / 44,6 | 64 % | 29 % | 4,95 |
| LFM2.5-24B-A2B Q8_0 | 512 | 1 575 / 1 557 | 89,3 / 90,3 | 94 % | 88 % | 4,08 |
| LFM2.5-24B-A2B Q8_0 | 4 096 | 1 588 / 1 582 | 88,3 / 88,2 | 94 % | 63 % | 3,63 |

## Ce qu'on en retient

- **En lecture, les experts dominent** : 59 à 94 % du temps chronométré. Sur Qwen3 30B (4 096 tokens), le noyau `mm_id_nax64` en Q4_K pèse à lui seul 68 % (premier essai).
- **En écriture**, leur part va de 29 à 88 % ; l'attention et les autres couches pèsent davantage.
- **Qwen3-Coder-30B ne montre aucun travail de la puce graphique** et lit environ 17 fois moins vite que les autres Qwen3 30B. Il semble tourner sur le processeur (la mesure de la semaine le note aussi). Cause inconnue.

## Correction de Qwen3-Coder (9.5.3, le même jour)

Cause : le contrôle du GPU exigeait un bloc dense de largeur multiple de 256, y compris sur les couches à experts qui n'en ont pas (le fichier annonce 5 472). Après correction, à 512 tokens : lecture 1 598 tokens/s (contre 96-97), écriture 91,5 (contre 37-38). Perplexité : GPU 12,356, processeur 12,331, llama.cpp 12,369.

## Comparaison avec llama.cpp et MLX (9.5.3, le même jour)

`BENCH_ONLY=MoE BENCH_SIZES="512 4096" bash tools/bench_moteurs.sh 2` : service arrêté, moteurs en alternance, 2 essais, puce graphique, 64 tokens écrits. llama.cpp build 12359, MLX 0.32.4 (mlx-lm 0.32.2). Charge 3,90 au début, 2,99 à la fin ; puce à 83 °C. En tokens par seconde ; l'écart est donné par rapport à Gulliver.

| Modèle | Question | Lecture Gulliver | Lecture llama.cpp | Lecture MLX | Écriture Gulliver | Écriture llama.cpp | Écriture MLX |
|---|---|---|---|---|---|---|---|
| Qwen3-30B-A3B | 512 | 1 670 | 1 952 (+17 %) | 2 109 (+26 %) | 93 | 97 (+4 %) | 104 (+11 %) |
| Qwen3-30B-A3B | 4 096 | 1 861 | 1 361 (−27 %) | 2 514 (+35 %) | 76 | 78 (+1 %) | 87 (+14 %) |
| Qwen3-Coder-30B-A3B | 512 | 1 624 | 1 898 (+17 %) | — | 92 | 97 (+5 %) | — |
| Qwen3-Coder-30B-A3B | 4 096 | 1 835 | 1 313 (−28 %) | — | 76 | 78 (+2 %) | — |
| Gemma 4 26B-A4B | 512 | 1 672 | 1 867 (+12 %) | 2 089 (+25 %) | 52 | 63 (+21 %) | 85 (+65 %) |
| Gemma 4 26B-A4B | 4 096 | 1 675 | 1 506 (−10 %) | 2 314 (+38 %) | 44 | 59 (+34 %) | 61 (+40 %) |

- **MLX est devant partout** : lecture de 25 à 38 %, écriture de 11 à 65 %.
- **llama.cpp** lit plus vite à 512 tokens, moins vite à 4 096.
- MLX lit ses propres fichiers en 4 bits, pas les mêmes GGUF Q4_K_M, et sa justesse n'est pas mesurée ici. Pas de version MLX de Qwen3-Coder sur le Mac.
- Une première passe donnait « — » pour MLX : son script de lancement gardait le chemin de l'ancien dossier du projet. `bench_moteurs.sh` l'appelle maintenant par son Python.

## Limites

- Les parts viennent d'une somme de chronomètres par noyau : ils se chevauchent, et les produits denses d'Apple (MPS) n'y sont pas comptés. Ce sont des ordres de grandeur.
- Profil d'écriture sur 4 ou 5 tokens seulement : le plus fragile (LFM2.5 à 512 et Qwen3.6 à 512 ont des durées par token très hautes).
- La charge était élevée pour les trois derniers modèles : ne pas comparer leurs vitesses à une autre séance sans les remesurer en alternance.
- Le premier tableau (parts des experts) ne compare pas à d'autres moteurs.

## La sonde : notre noyau des experts contre celui d'Apple (9.5.3, le même jour)

`build/experts-sonde engine 10` (`macos/metal-sonde/experts_probe.swift`) : le vrai `mm_id_nax64`, compilé depuis les sources du moteur, sur des poids au hasard aux tailles de Qwen3-30B (128 experts, 8 par token). Chemins alternés sur trois tours. Charge 1,05 au début, 1,13 à la fin. Écart à un calcul en double : 1e-6 au plus, pour nous comme pour MPS. Débit en Tflop/s (milliers de milliards d'opérations par seconde), Q4_K.

| Tokens, taille | Notre noyau, 128 experts | MPS, 128 experts | Notre noyau, 1 expert | MPS, un seul bloc | Nous, tuiles de 32 |
|---|---|---|---|---|---|
| 512, 768 × 2048 | 10,1 | 4,1 | 20,4 | 30,5 | 7,5 |
| 512, 2048 × 768 | 10,2 | 5,9 | 21,4 | 30,8 | 8,6 |
| 4 096, 768 × 2048 | 16,2 | 23,6 | 21,8 | 29,5 | 10,6 |
| 4 096, 2048 × 768 | 17,7 | 24,0 | 22,6 | 24,6 | 12,4 |

- **À 512 tokens, notre noyau va 1,7 à 2,5 fois plus vite que MPS** expert par expert.
- **À 4 096 tokens, MPS est 35 à 45 % plus rapide**, et il travaille là avec des poids déjà développés et des activations déjà rassemblées, deux travaux non chronométrés.
- La décompression des poids n'explique pas l'écart : en Q8_0, plus simple à lire, le noyau groupé ne va pas plus vite (15,7 contre 16,2).
- Des tuiles de 32 cases, pour remplir les tuiles à 512 tokens, **perdent** partout en Q4_K.
- **Estimation** : à 4 096 tokens, les trois produits des 48 couches font environ 0,9 s sur les 2,2 s de la lecture, soit **41 %**, loin des 80 % du profil par noyau (qui ne compte pas MPS et dont les chronomètres se chevauchent). Égaler MPS ferait gagner environ 13 % en lecture, moins que l'avance de MLX (35 %). Cette part de 41 % reste à vérifier dans le moteur.

## Dans le moteur : où passe une lecture de 4 096 tokens (9.5.3, le même jour)

Qwen3-30B-A3B Q4_K_M, `bench_runtime … 6 4096 1 0 q8 metal`, `BENCH_GPU_CONTEXT=8192`, sur une copie de travail à part avec une instrumentation jetable (non commitée) : passe normale (temps occupé du GPU) et passe découpée (un tampon de commandes par suite d'un même noyau ou produit MPS, attendu et chronométré par le GPU), en alternance, trois fois. Charge 1,9 à 2,3.

- **Contrôle** : la somme découpée (1 986 à 1 993 ms) égale le temps occupé normal (1 987 à 2 003 ms).
- Lecture normale : 2 063 à 2 118 ms (1 934 à 1 986 tokens/s). **Le processeur ne compte que pour 4 à 6 %** (temps total moins temps du GPU).

| Poste (GPU) | ms | Part |
|---|---|---|
| Experts (`mm_id_nax64`, Q4_K : 36 couches) | 916 à 922 | 46 % |
| Experts (`mm_id_nax64`, Q6_K : 12 couches) | 255 à 257 | 13 % |
| Attention (`attention_flat_128`) | 253 à 254 | 13 % |
| Produits denses de l'attention (MPS : q, o, k, v) | ≈ 256 | 13 % |
| Routeur (MPS) | ≈ 17 | 1 % |
| Tout le reste (normes, activations, copies, cache) | ≈ 280 | 14 % |

- **Les experts font 59 % du temps du GPU**, et non 41 % : l'estimation tirée de la sonde était trop basse (36 couches Q4_K à 25,6 ms mesurées, contre 18,6 ms d'après la sonde).
- **Estimation du gain** : si les experts allaient à la vitesse de MPS (temps × 0,69 à 0,74, rapport de la sonde en Q4_K à 4 096), la lecture gagnerait **17 à 21 %**, soit environ 2 300 tokens/s, encore sous MLX (2 514). Non vérifié : rien n'est réécrit, et la sonde donne à MPS des données déjà préparées.
- Limite : le prompt du banc est fait de tokens artificiels ; l'aiguillage vers les experts d'un vrai texte peut différer.

## L'ordre de la grille du produit groupé (9.5.4, le même jour)

La sonde a essayé des variantes de `mm_id_nax`, une différence à la fois. Ce qui coûtait : les activations d'un même bloc de 64 lignes étaient relues depuis la mémoire par des groupes éloignés les uns des autres (le produit lui-même ne pèse qu'environ 12 %). La grille passe de (lignes / 64, tuiles) à (tuiles, lignes / 64) : des groupes voisins prennent les tuiles voisines d'un même bloc de lignes. Aucun calcul ne change.

| Sonde, 128 experts, 4 096 tokens | Gain de temps |
|---|---|
| Q4_K | 4 à 12 % |
| Q6_K | 5 à 11 % |
| Q8_0 | 21 % |
| 512 tokens (tous formats) | à peu près nul |

Écartés : activations en demi-précision (peu de gain en plus, +5 % de temps en Q4_K à 512), morceaux de 32 colonnes, 128 lignes par groupe, opérandes en mémoire de threadgroup, activations rassemblées d'avance.

Dans le moteur, `bench_runtime … 6 4096 1 0 q8 metal`, `BENCH_GPU_CONTEXT=8192`, avant et après en alternance, trois tours, charge 2,0 à 2,3 :

| Lecture (tokens/s) | Avant | Après |
|---|---|---|
| Qwen3-30B-A3B Q4_K_M, 4 096 tokens | 1 911, 1 919, 1 911 | 2 306, 2 311, 2 293 (+20 %) |
| Qwen3-30B-A3B Q4_K_M, 512 tokens | 1 680, 1 666, 1 680 | 1 721, 1 693, 1 732 (+2 %) |
| Gemma 4 26B-A4B, 4 096 tokens (une passe) | 1 838 | 2 197 (+19,5 %) |

L'écriture ne change pas (environ 73 à 74 tokens/s après 4 096 tokens, 93 après 512).

Justesse : `perplexity_runtime … metal` identique avant et après sur les deux modèles (Qwen3-30B 4 × 4 096 : 6,0829 ; 8 × 512 : 10,9629). `tools/justesse_moteurs.sh` (`BENCH_ONLY=MoE`) : Qwen3-30B GPU 10,963, processeur 10,902, llama.cpp 10,926, MLX 11,549. Le juge PyTorch n'a pas été lancé (modèle d'origine à experts absent). MLX n'a pas été remesuré en vitesse : son chiffre de 2 514 tokens/s vient d'une autre séance.

Le gain dépasse l'estimation de l'épisode 95 (17 à 21 %) sans que les experts aient rejoint MPS dans la sonde (5,72 ms contre 4,50 en Q4_K à 4 096).

## Les trois moteurs, même séance (9.5.4, le même jour)

`BENCH_ONLY=MoE BENCH_SIZES="512 4096" bash tools/bench_moteurs.sh 2`, service arrêté, charge 1,48 au début, 5,81 à la fin, puce à 88 °C. llama.cpp build 12359, MLX 0.32.4 (mlx-lm 0.32.2). Tokens par seconde, écart par rapport à Gulliver.

### Lecture de la question

| Modèle | Question | Gulliver | llama.cpp | MLX |
|---|---|---|---|---|
| Qwen3-30B-A3B Q4_K_M (MoE) | 512 | 1 769 | 1 949 (+10 %) | 2 126 (+20 %) |
| Qwen3-30B-A3B Q4_K_M (MoE) | 4096 | 2 249 | 1 464 (−35 %) | 2 553 (+13 %) |
| Qwen3-Coder-30B-A3B Q4_K_M (MoE) | 512 | 1 704 | 1 893 (+11 %) | — |
| Qwen3-Coder-30B-A3B Q4_K_M (MoE) | 4096 | 2 105 | 1 368 (−35 %) | — |
| Gemma 4 26B-A4B Q4_K_M (MoE) | 512 | 1 755 | 1 919 (+9 %) | 2 181 (+24 %) |
| Gemma 4 26B-A4B Q4_K_M (MoE) | 4096 | 1 787 | 1 536 (−14 %) | 2 245 (+26 %) |

### Écriture de la réponse

| Modèle | Question | Gulliver | llama.cpp | MLX |
|---|---|---|---|---|
| Qwen3-30B-A3B Q4_K_M (MoE) | 512 | 93,1 | 100 (+7 %) | 105 (+13 %) |
| Qwen3-30B-A3B Q4_K_M (MoE) | 4096 | 78,3 | 80,2 (+2 %) | 89,3 (+14 %) |
| Qwen3-Coder-30B-A3B Q4_K_M (MoE) | 512 | 93,1 | 99,8 (+7 %) | — |
| Qwen3-Coder-30B-A3B Q4_K_M (MoE) | 4096 | 77,7 | 79,8 (+3 %) | — |
| Gemma 4 26B-A4B Q4_K_M (MoE) | 512 | 52,8 | 64,3 (+22 %) | 89,9 (+70 %) |
| Gemma 4 26B-A4B Q4_K_M (MoE) | 4096 | 44,9 | 59,7 (+33 %) | 61,4 (+37 %) |

- En longue lecture, Gulliver passe devant llama.cpp de 14 à 35 % ; MLX garde 13 % d'avance sur Qwen3-30B (il était à 35 % avant la 9.5.4, mesure d'une autre séance) et 26 % sur Gemma 4.
- À 512 tokens, llama.cpp (+9 à +11 %) et MLX (+20 à +24 %) lisent plus vite.
- **Le plus grand écart : l'écriture de Gemma 4** (MLX +70 % après 512 tokens, llama.cpp +22 à +33 %). Chantier suivant.
- Gemma 4 à 4 096 tokens lit ici à 1 787 tokens/s avec le grand contexte du banc (262 144), contre 2 197 avec un contexte de 8 192 : écart à comprendre.

## Où passe l'écriture de Gemma 4 (9.5.4, le même jour)

- **MLX n'est pas comparable ici** : son modèle (`mlx-community/gemma-4-26b-a4b-it-4bit`) a presque tous ses poids en 4 bits, alors que le GGUF mesuré garde en 8 bits les mots, l'attention et le bloc dense. L'écart à même fichier est celui de llama.cpp : +22 % (64,3 contre 52,8 tokens/s après 512 tokens).
- Un pas d'écriture dure 19,0 ms, dont 18,1 ms de GPU (`GULLIVER_GPU_TIMING`) ; le processeur n'est pas en cause.
- Profil par noyau (`GULLIVER_GPU_PROFILE`, qui grossit les petits noyaux) : produits en 8 bits (dont environ 10 % du total pour la seule projection de sortie, 262 144 mots), puis experts (Q4_K et Q5_1), puis normalisations.
- 270 lancements vides de plus par pas coûtent 0,3 ms : le nombre de lancements n'est pas le frein.
- Lire les poids 8 bits quatre par quatre au lieu d'un par un : 19,00 ms contre 19,00 (trois passes alternées, charge 2,6 à 3,0). Rien gagné, changement retiré. Hypothèse (non vérifiée) : ces produits sont limités par le débit de la mémoire.
- L'écart avec llama.cpp (environ 3,4 ms par pas) reste inexpliqué. Aucun changement du moteur.
- La taille du contexte ne change pas la lecture de 4 096 tokens de Gemma 4 (8 192 : 2 127 et 2 138 tokens/s ; 262 144 : 2 121 et 2 078, alternés, charge 1,4 à 1,7). Le 1 787 du banc des trois moteurs reste inexpliqué.
