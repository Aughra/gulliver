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

Si m6 n'est pas fini dimanche, le modèle passe lundi sur le processeur, plus lent, et la mesure le dit.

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

## Avancement

- 2026-12-23 : **m3 fait (9.22.0)** : calcul sur le processeur, jugé contre une référence indépendante en double précision, sur un petit modèle inventé. m4 en cours : fichier téléchargé dans `build/essais-mistral5/`.
- 2026-12-23 : **m1 et m2 faits (9.21.0)** : formats IQ3_XXS, IQ3_S, IQ2_S et MXFP4 sur le processeur, tokenizer `tekken-num3`, format de discussion. m3 (calcul sur le processeur) en cours : `engine/cpu_mistral5.cpp`.
- 2026-12-23 : plan écrit et relu trois fois ; référence relue à la version b13642 (calcul inchangé depuis la proposition d'origine).

## Pour reprendre

Lire ce fichier, puis `logs/reprise.md`. Juge : `build/llama-b13642/llama-b13642/`.
