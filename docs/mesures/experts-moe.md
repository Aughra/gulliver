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

## Limites

- Les parts viennent d'une somme de chronomètres par noyau : ils se chevauchent, et les produits denses d'Apple (MPS) n'y sont pas comptés. Ce sont des ordres de grandeur.
- Profil d'écriture sur 4 ou 5 tokens seulement : le plus fragile (LFM2.5 à 512 et Qwen3.6 à 512 ont des durées par token très hautes).
- La charge était élevée pour les trois derniers modèles : ne pas comparer leurs vitesses à une autre séance sans les remesurer en alternance.
- Rien n'est comparé à llama.cpp ici.
