# Plan : lire Mistral 5 Nano (`nemochonk`)

Écrit le 2026-12-23. Demande de l'humain : « Change gulli pour pouvoir lire du mistral, et ca fera l objet d un test lundi ». Échéance : la mesure du lundi 28 décembre 2026 à 8 h.

## Le but, et comment on saura qu'il est atteint

| Critère | Vérification |
|---|---|
| Les formats de poids du fichier sont lus juste | `test_qkernels` : produit entier contre produit sur les valeurs dépliées, pour IQ3_XXS, IQ3_S, IQ2_S, MXFP4 |
| Le découpage en mots est celui de l'origine | mêmes numéros que `llama-tokenize` (b13642) sur des textes de code, de français, de nombres et d'emoji |
| Le calcul est juste sur le processeur | petit modèle inventé, puis perplexité du vrai fichier au même niveau que `llama-perplexity` (b13642) |
| Le calcul est juste sur le GPU | `test_metal`, petit modèle inventé, puis perplexité du vrai fichier égale à celle du processeur, à l'arrondi près |
| La lecture d'un coup, par morceaux et la reprise donnent la même réponse | `test_runtime synthetic` |
| Aucun autre modèle ne change | perplexité identique de Qwen3-4B (16.4835) et Qwen3.5-4B (12.3682), test complet sans échec |
| Le service s'en sert | import, approbation, une réponse avec raisonnement et un appel d'outil |
| La mesure du lundi le prend | il figure dans la liste que lit `tools/bench_modeles.sh`, et il tient en mémoire |

Fichier choisi : `NemoChonk-Nano-95B-A7B-Preview-UD-IQ3_XXS.gguf` (41 400 149 536 octets). Q3_K_XL (49,9 Go) ne laisse pas assez de place ; Q2_K_XL (38,3 Go) demande un autre format sans rien gagner.

## Ce qui est neuf dans ce modèle

| Pièce | Image | État dans Gulliver |
|---|---|---|
| Trois flux par mot | trois carnets tenus en parallèle, relus et mélangés à chaque étage | fait pour Qwen 4 (nombre de flux et mélange à adapter) |
| 32 étages à mémoire (« gdp », trois mises à jour par mot) | un résumé qu'on corrige trois fois par mot lu | proche de l'attention linéaire de Qwen 3.5 ; la triple mise à jour est neuve |
| 8 étages d'attention avec index (2048 mots au plus) | l'index d'un livre : on n'ouvre que les pages utiles | proche de Qwen 4 ; ici on choisit des mots, pas des groupes |
| 512 experts, 10 par mot, dans un espace réduit (768) | un standard qui résume la question avant d'appeler les spécialistes | experts faits ; résumé, retour et raccourci neufs |
| Activation relu² bornée, sans porte | un ressort avec une butée | neuve |
| Poids sur 2 et 3 bits (IQ3_XXS, IQ3_S, IQ2_S, MXFP4) | un nuancier : on note le numéro de la teinte, pas la teinte | neufs partout ; Q2_K et Q3_K neufs sur le GPU |
| Découpage `tekken-num3` | les nombres coupés par trois depuis la droite, comme sur un chèque | variante de `tekken` |
| Consigne `[MODEL_SETTINGS]` | le réglage « réfléchis plus ou moins » écrit en tête | variante du format Mistral |

## Les sous-étapes

Chacune compile, se teste, se commite et se pousse avant la suivante.

1. **m1, formats sur le processeur** : `common/gguf_reader.h`, `common/gguf_dequantize.h`, `engine/qkernels.cpp`, noms dans `engine/engine.cpp`, `host/models.cpp`, `host/hub.cpp` ; tables de llama.cpp (MIT), citées. Test : `test_qkernels`.
2. **m2, mots et format de discussion** : `engine/hf_tokenizer.h`, `engine/chat_format.cpp`. Test : comparaison avec `llama-tokenize` sur l'en-tête du fichier, `test_tokenizer`, rendu comparé au gabarit d'origine.
3. **m3, calcul sur le processeur** : `common/architectures.h`, `engine/model_config.cpp`, fichier neuf `engine/cpu_mistral5.cpp`, `engine/cpu_runtime.h`. Test : petit modèle inventé (`tests/tiny_gguf.h`).
4. **m4, le vrai fichier** : téléchargement (une seule écriture, empreinte vérifiée), perplexité et texte contre b13642, moteurs l'un après l'autre.
5. **m5, formats sur le GPU** : Q2_K, Q3_K, IQ3_XXS, IQ3_S, IQ2_S, MXFP4 dans `engine/metal_formats.metal`, `metal_kernels.metal`, `metal_kernels_nax.metal`, `metal_device.*`. Test : `test_metal`.
6. **m6, calcul sur le GPU** : `engine/cpu_runtime_metal.cpp` et les noyaux de l'étage à mémoire. Test : petit modèle inventé, perplexité du vrai fichier.
7. **m7, service et lundi** : import, approbation, place en mémoire, liste de la mesure, manuel, différences, épisode du blog.
8. **m8, longues conversations sur le GPU** : la sélection au-delà de 2 048 positions, que seul le processeur calcule (48 tokens/s en lecture, 3 en écriture).

Si m6 n'est pas fini dimanche, le modèle passe lundi sur le processeur, plus lent, et la mesure le dit.

## m6 en détail : le calcul sur le GPU

**Idée** : aucune passe à part. Mistral 5 reçoit une branche dans la boucle des couches de `run_gpu` (`engine/cpu_runtime_metal.cpp`), pour garder les produits, les tampons et l'attention qui servent déjà aux autres modèles.

**Repris tel quel** : `gdn_conv` (convolution et SiLU), `moe_route` (choix sur sigmoïde et biais), `moe_group`, `matvec_id`, `matmul_id`, `moe_combine` avec `assign` (somme pesée dans l'espace réduit), `rms_norm`, `kv_store`, `attention`, `attention_flat`, `restore_outputs`.

**Noyaux neufs** (`engine/metal_kernels.metal`, commandes dans `metal_device.*`) :

| Noyau | Travail |
|---|---|
| `streams_read` | somme pesée des copies, puis norme RMS |
| `streams_mix` | mélange des copies et ajout de la sortie du bloc |
| `delta_product` | mémoire d'une tête : oubli, trois corrections, lecture. Les produits entre clés donnent les trois corrections d'avance : la mémoire se lit une fois et s'écrit une fois par token, au lieu de quatre |
| `delta_gate` | porte SiLU, puis norme RMS de chaque tête |
| `clamped_square` | activation bornée |
| `layer_norm` | norme centrée avec poids et biais (clés de l'index) |

`moe_route` gagne le choix sur les logits (`router_bias_on_logits`).

**Ordre et vérifications** :

1. noyaux et commandes, comparés à un calcul en double précision dans `tests/test_metal.cpp` ;
2. `set_gpu`, `grow_gpu` : matrices, vecteurs, tampons ; formats des experts acceptés à part ;
3. `takes_gpu` : une séquence qui dépasse 2 048 positions passe au processeur ;
4. la branche dans `run_gpu` ; les clés de l'index reviennent au processeur après la passe ;
5. `test_runtime synthetic` : petit modèle, GPU contre processeur, étapes, prompt, passage de 2 048 ;
6. vrai fichier : `bash build/m4.sh 512 3 metal` contre 10,0320 au processeur ; mémoire surveillée ;
7. `host/model_assess.cpp` et son test : le modèle est annoncé sur le GPU ;
8. perplexité d'un modèle ordinaire et d'un mélange d'experts, inchangée ; test complet ; version.

**Ce qui pourrait casser** : `moe_route` et `grow_gpu` servent à d'autres modèles (perplexités refaites) ; 41,4 Go sur le GPU, pour une limite de 55,7 Go et un tampon de 41,7 Go au plus.

**Relectures de cette partie** :

1. **Retiré** : l'attention choisie par l'index sur le GPU au-delà de 2 048 positions ; le processeur la fait déjà, les clés étant communes.
2. **Ajouté** : le retour des clés de l'index au processeur, sans lequel la première passe après 2 048 positions s'arrêterait sur une erreur ; la perplexité des autres modèles.
3. **Changé** : la mémoire des têtes se calcule en une lecture et une écriture ; les noyaux se testent seuls avant tout branchement.

## Ce qui pourrait casser ailleurs

- `tekken` sert aux Mistral déjà installés : la variante reçoit sa propre famille, l'ancienne ne bouge pas.
- Le format de discussion : `[MODEL_SETTINGS]` ne s'écrit que si le gabarit du modèle le contient.
- Les flux et l'index de Qwen 4 : code partagé seulement s'il est identique ; sinon une fonction à part.
- La mémoire : 41,4 Go demandent que le modèle du service soit au repos, et la limite du GPU est à vérifier avant tout chargement.
- L'agent du lundi à 1 h peut proposer ou retirer des modèles : relire ce qu'il fait d'un fichier importé à la main.
- La mesure du lundi emploie llama.cpp 1.0.0, qui ne connaît pas ce modèle : sans effet, il ne sert que sur le modèle de référence.

## Les trois relectures

1. **Retiré** : les images (mmproj) et l'apprenti intégré (MTP), dans des fichiers à part et sans effet sur les réponses ; IQ2_XS, absent du fichier choisi.
2. **Ajouté** : la comparaison du découpage avec l'en-tête seul, avant de télécharger 41 Go ; le contrôle de la limite mémoire du GPU ; le repli sur le processeur pour lundi.
3. **Changé** : le vrai fichier est essayé sur le processeur (m4) avant le GPU (m5, m6), pour qu'un écart ait une seule cause possible ; les mots et le format passent avant le calcul, parce qu'ils se vérifient sans le modèle.

## Choix faits seul

- Juge : llama.cpp b13642, gardé dans `build/`, à côté du llama.cpp de la mesure, qui n'est pas mis à jour.
- Fichier IQ3_XXS plutôt que IQ2_XXS (26,8 Go) : moins de perte, et il tient quand le modèle du service est au repos.

## m7 en détail : le service et la mesure du lundi

**Constat** : le modèle du service (25 Go) et Mistral 5 (41,4 Go) dépassent ensemble la limite du GPU (55,7 Go). Côte à côte, le Mac écrit 8,7 Go sur le disque en 14 secondes. Rien ne l'empêche aujourd'hui, ni dans le service ni le lundi.

| Ordre | Fichier | Changement | Vérification |
|---|---|---|---|
| 1 | `host/service.cpp`, `load_model` | refuser un modèle qui, ajouté à ceux déjà chargés, dépasse 81 % de la mémoire ; dire lesquels mettre au repos | test d'une fonction à part ; essai réel : Mistral refusé pendant que l'autre est chargé, l'autre continue de répondre |
| 2 | page | le message en français pour ce refus | bench de la page |
| 3 | import | le fichier de Mistral entre dans Gulliver, est approuvé, reçoit une fonction | une réponse avec raisonnement et un appel d'outil par le service |
| 4 | `tools/bench_modeles.sh` | les modèles qui ne tiennent pas à côté du service passent en dernier, ensemble, service arrêté proprement puis relancé (aussi en cas d'erreur) ; coupure si la mémoire déborde sur le disque | essai sur Mistral et un petit modèle, sans écrire dans le conseil de la semaine |
| 5 | documents, épisode du blog, test complet, version | | |

**Ce qui pourrait casser** : deux modèles moyens chargés ensemble aujourd'hui doivent le rester (limite à 81 %, celle du GPU, pas à 75 %) ; un arrêt du script au milieu ne doit pas laisser le service éteint ; les choix de modèle des profils ne doivent pas se perdre.

**Relectures** :

1. **Retiré** : mettre au repos les modèles par les routes du service ; cela effacerait les choix des profils. L'arrêt propre garde tous les réglages. Retiré aussi : décharger d'office l'autre modèle ; un clic ne doit pas priver un profil du sien.
2. **Ajouté** : la surveillance de la mémoire pendant les gros modèles ; la relance du service par un `trap`.
3. **Changé** : les gros modèles passent tous à la fin, pour un seul arrêt du service au lieu de quatre par modèle.

## m8 en détail : la sélection au-delà de 2 048 positions, sur le GPU

**Constat** : à 4 096 tokens, Mistral 5 lit à 48 tokens/s et écrit à 3, contre 362 et 30 sous 2 048 positions : le GPU refuse la séquence et le processeur reprend tout. Une conversation avec un document dépasse vite cette longueur.

**Le calcul** (`engine/cpu_mistral5.cpp`, `single_key_attention`) : chaque position a une petite clé (une fiche de bibliothèque) ; le token pose sa question par plusieurs têtes, chacune avec un poids **signé** ; score = somme des max(0, question·clé) × poids ; on garde les 2 048 meilleures positions, la plus ancienne gagne en cas d'égalité. Qwen 4 fait la même chose par groupes de positions, sans poids : ses noyaux servent de base.

| Ordre | Fichier | Changement | Vérification |
|---|---|---|---|
| 1 | `engine/metal_kernels.metal`, `metal_device.{h,cpp}` | noyau neuf `index_scores_weighted` (poids par tête, score signé rangé dans un entier qui garde l'ordre) ; `index_select` part du bit 31 dans ce cas, du bit 30 sinon ; `layer_norm` écrit dans un tampon à part | `test_metal` : ordre comparé à une référence en C++, poids négatifs, égalités, groupes de 1 ; cas de Qwen 4 inchangés |
| 2 | `engine/cpu_runtime_metal.cpp` | poids `index_q`, `index_proj` et leur norme sur le GPU, tampons, calcul de la question et des poids, clés du passage copiées, puis la branche commune ; refus au-delà de 2 048 retiré | `test_runtime synthetic` : lecture et écriture qui traversent la limite, écart au processeur borné et non nul |
| 3 | vrai fichier | service arrêté, puis relancé | perplexité à 4 096 contre le processeur et b13642 ; vitesse à 4 096 ; mémoire |
| 4 | non-régression | Qwen3-4B 16,4835 et Qwen3.5-4B 12,3682 | perplexité identique |
| 5 | test complet, version, documents | | |

**Ce qui pourrait casser** : Qwen 4 (noyaux partagés) ; la vitesse de Mistral sous 2 048 positions ; la reprise d'une conversation du GPU vers le processeur, dont les clés de sélection doivent rester justes des deux côtés.

**Relectures** :

1. **Retiré** : le facteur d'échelle des scores, positif, qui ne change pas l'ordre ; un second noyau de sélection, un champ suffit.
2. **Ajouté** : le refus du GPU si la largeur des clés n'est pas un multiple de 4 (le noyau lit par quatre) ; le zéro négatif ramené à zéro, sinon deux scores égaux seraient classés ; des passages d'écriture (8 tokens au plus) au-delà de la limite dans le test.
3. **Changé** : les clés ne montent sur le GPU qu'au premier passage au-delà de la limite, et non à chaque passage : la lecture courte garde sa vitesse.

## Avancement

- 2026-12-23 : **m8 fait (9.26.0)** : à 4 096 tokens sur le GPU, perplexité 5,6777 (processeur : 5,6839 ; llama.cpp : 5,7021), lecture 369,8 tokens/s, écriture 33,1. Le plan est fini ; reste à lire la mesure du lundi 28.
- 2026-12-23 : **m7 fait (9.25.0)** : refus d'un modèle qui ne tient pas, page, import et essais par le service, mesure de la semaine essayée sur Mistral et un petit modèle. Répétition de la mesure de la semaine (512 tokens, un tour, Mac chargé à 15-19) : code 0, service relancé, réglages identiques, conseil intact. Mistral : écriture 31,8 tokens/s, perplexité 7,76 (8 morceaux), épreuve 100/100, cybersécurité 4/10 (3 échecs sur 32). Qwen3.5 4B : 54,7 tokens/s, 11,50, 92/100, 6/10. La lecture de Mistral y était donnée à 58 tokens/s : `bench_runtime` chronométrait la première lecture, poids encore à charger. Il en fait maintenant une à part (« first read ») : 48 et 103 tokens/s la première fois, 362 ensuite, deux fois sur deux ; Qwen3.5 4B : 1 011 à 1 154, puis 1 184 à 1 200. À 4 096 tokens, Mistral passe sur le processeur : lecture 48 tokens/s, écriture 3,1 (un essai, Mac chargé, swap presque plein) ; la mesure du lundi donnera ce chiffre-là aussi.
- 2026-12-23 : **m6 fait (9.24.0)** : calcul sur le GPU, perplexité 10,0566 (llama.cpp : 10,0571), écriture 35 à 36 tokens/s ; les autres modèles ne changent pas. m7 en cours.
- 2026-12-23 : **m4 et m5 faits (9.23.0)** : vrai fichier au processeur (10,0320), formats des experts sur le GPU.
- 2026-12-23 : **m3 fait (9.22.0)** : calcul sur le processeur, jugé contre une référence indépendante en double précision, sur un petit modèle inventé. m4 en cours : fichier téléchargé dans `build/essais-mistral5/`.
- 2026-12-23 : **m1 et m2 faits (9.21.0)** : formats IQ3_XXS, IQ3_S, IQ2_S et MXFP4 sur le processeur, tokenizer `tekken-num3`, format de discussion. m3 (calcul sur le processeur) en cours : `engine/cpu_mistral5.cpp`.
- 2026-12-23 : plan écrit et relu trois fois ; référence relue à la version b13642 (calcul inchangé depuis la proposition d'origine).

## Pour reprendre

Lire ce fichier, puis `logs/reprise.md`. Juge : `build/llama-b13642/llama-b13642/`.
