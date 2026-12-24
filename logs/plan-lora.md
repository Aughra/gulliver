# Plan : LoRA puis QLoRA dans l'atelier (étape 12, R2 à R7)

Écrit le 2026-12-23. Avancement dans `logs/reprise.md`.

**Avancement (2026-12-23)** : 12a, 12b et l'écriture de 12c livrés en 9.31.0. Qwen3 4B : trois pas, pic de 8,7 Go, 41 à 43 tokens/s,
perte de départ 8,42 parce que les leçons sont dans le vocabulaire de Granite. **Reste** : des leçons dans le vocabulaire de Qwen (`atelier_maitre`) avant tout entraînement utile du 4B ; R7 après lundi.

**L'idée.** Au lieu de récrire tout le livre, on colle des post-it dans les marges. Chaque matrice W du modèle reste gelée ; on
apprend une petite correction s·B·A, deux matrices très étroites (rang r). Le but final est d'affiner un modèle de 4 milliards de
paramètres sur ce Mac, ce que l'entraînement complet (poids, gradients et deux mémoires d'AdamW en 32 bits) ne permet pas.

**Mesure sur le 350M (2026-12-24)**, 239 leçons de validation et perplexité sur un texte ordinaire (512 tokens, 20 morceaux) :

| Modèle | Perte des leçons | Accord avec le maître | Perplexité du texte ordinaire |
|---|---|---|---|
| Granite 4.0 350M de départ | 2,2987 | 55,99 % | 24,89 ± 1,05 |
| LoRA rang 16, **une** époque | 1,4690 | 65,19 % | 28,75 ± 1,22 |
| Fine-tuning complet, **deux** époques (élève 7) | 1,4014 | 66,20 % | 40,35 ± 1,93 |

LoRA apprend presque autant et oublie bien moins. Réserve : une époque contre deux, donc pas à durée égale ; une partie de l'écart
d'oubli peut venir de là. La deuxième époque a été arrêtée au pas 374 sur 570 par la garde de mémoire ; la validation y
progressait encore. `comparer` : atelier et moteur d'accord 24 fois sur 24 sur le modèle écrit.

## Ce qui existe déjà

- R3 (seules les positions de la réponse comptent dans la perte) : fait, `cibles` dans `atelier/eleve.cpp`.
- Passe avant, passe arrière et produits du GPU pour les modèles denses de la famille llama, mistral, granite, sans normes q/k.
- Écriture d'un GGUF Q8_0, F16 ou F32 à partir de poids pleins (`ecrire_gguf`).

## 12a — LoRA par projection : la version juge

Poids effectifs `w = w0 + s·B·A`, refaits après chaque pas ; la passe arrière actuelle donne le gradient complet G de chaque matrice,
puis `dB = s·G·Aᵀ` et `dA = s·Bᵀ·G`. C'est exactement LoRA (sans abandon aléatoire), sans toucher au calcul vérifié. Le défaut est
franc : la mémoire reste celle d'un gradient complet. Cette version ne sert donc pas au 4B, mais elle juge la suivante.

| Ordre | Fichier | Changement | Vérification |
|---|---|---|---|
| 1 | `atelier/lora.h` (neuf) | Liste des matrices (q, k, v, o, porte, montée, descente de chaque couche), A au hasard, B à zéro, `appliquer`, `projeter` | Compile sans avertissement |
| 2 | `atelier/eleve.cpp`, `verifier` | Différences finies sur chaque élément de A et de B, avec B non nul | Écart relatif < 5e-5 ; un défaut volontaire (facteur s oublié) doit échouer |
| 3 | `atelier/eleve.cpp`, `instruire` | La boucle AdamW travaille sur les nombres entraînés : tous les poids, ou A et B (`ATELIER_LORA=rang`) | Sans le réglage, les premiers pas restent identiques chiffre pour chiffre à l'élève 7 |
| 4 | — | Essai court, puis deux époques si l'essai est bon | Perte de validation sous celle d'avant l'entraînement (2,2987) |

Réglages de départ : rang 16, alpha 32 (s = 2), taux 2e-4. Embeddings et normes gelés. Pas de moyenne des poids avec LoRA : le
programme refuse les deux ensemble.

## 12b — QLoRA par fenêtre : une seule couche dépliée à la fois

La première idée était de réécrire les produits pour ne jamais former le gradient de W. En relisant le calcul, un chemin plus court
est apparu : garder le calcul vérifié, mais ne déplier **qu'une couche à la fois**, dans une fenêtre commune. En quittant une couche à
l'arrière, son gradient complet est ramené sur A et B, puis la fenêtre est effacée. Le résultat doit être celui de 12a **au bit près** pour une
leçon (sur un lot, à l'arrondi près : 12b projette chaque leçon puis additionne, 12a additionne puis projette), et la mémoire tombe à une couche (environ 0,45 Go pour un 4B) plus le vocabulaire. Le prix : déplier chaque couche deux fois par leçon.

1. `poids` gagne une disposition en fenêtre ; `calcul` gagne deux crochets (couche présentée, couche rendue) et le vocabulaire gelé.
   Sans crochet, rien ne change. Contrôle : mêmes gradients de A et de B que 12a, au bit près, sur le petit modèle.
2. Base lue compressée dans le GGUF, couche par couche. Contrôle : mêmes premiers pas que 12a sur le modèle de 350 millions.
3. Normes q/k (architecture `qwen3`), vérifiées par différences finies et par `comparer` contre le moteur.
4. Essai sur un 4B : l'erreur baisse sur un petit jeu et le pic de mémoire est mesuré, loin de 64 Go.

La formule directe (`dB = s·dyᵀ·(x·Aᵀ)`, `dA = s·(dy·B)ᵀ·x`) reste en réserve : ce serait un gain de vitesse, pas de mémoire. Le
pipeline à deux leçons est refusé avec la fenêtre : les deux se disputeraient la même page.

## 12c — Écrire et servir

- R5, R6 : GGUF fusionné. Depuis l'original en pleine précision s'il est là ; la copie servie est toujours compressée à partir de lui.
- Une base en Q4_K_M ne se refait pas en Q4 : ses matrices sont écrites en Q8_0, dans un fichier refait autour d'elles
  (`atelier/reecrire.h`, test `test_atelier_reecrire`) ; vocabulaire, normes et métadonnées sont recopiés tels quels.
- R7 : adaptateur chargé à côté du modèle, processeur puis GPU, vitesse mesurée à chaque étage. Format repris de l'existant (PEFT ou
  llama.cpp), jamais inventé. Le cache de contexte est lié à l'adaptateur : un cache fait sans lui ne sert pas avec lui.

## Ce qui pourrait casser

- L'entraînement complet, si la boucle AdamW est mal généralisée : d'où la comparaison chiffre pour chiffre.
- Le Mac : une seule charge lourde à la fois, jamais un entraînement avec le test complet.
- La mesure du lundi : le moteur reste compilé et testé ; R7, qui le touche, ne commence pas avant qu'elle soit passée.

## Les trois relectures

1. **Retiré** : la moyenne des poids avec LoRA, l'abandon aléatoire, l'apprentissage des normes. Rien n'en montre le besoin.
2. **Ajouté** : le défaut volontaire dans le contrôle des gradients, et le refus explicite des réglages incompatibles.
3. **Changé** : l'ordre. 12a passe avant 12b, pour que la version économe ait un juge exact ; R7 passe après lundi.

Reprise après le code de 12a : 12b passe de la formule directe à la fenêtre, plus courte et comparable au bit près.
