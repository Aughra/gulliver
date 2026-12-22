# Tests de vitesse : Gulliver contre les autres moteurs

Ce document compare Gulliver à trois autres moteurs, avec les mêmes modèles :

- **llama.cpp**, le moteur de référence des fichiers GGUF ;
- **MLX**, le moteur d'Apple ;
- **l'Albireo d'origine**, le programme Windows dont Gulliver est issu, construit à part et sans modification.

Il mesure la vitesse, puis la justesse, et explique d'où viennent les écarts. Le but est que Gulliver devienne le plus rapide sans rien perdre en justesse (priorité du projet depuis le 21 novembre 2026, chantier « Vitesse » de la feuille de route).

- **Mesures de ce document** : sauf la partie « Aujourd'hui », 21 novembre 2026, à partir de 11 h 30, Mac mini M5 Pro (64 Go), Gulliver 6.16.0, llama.cpp 1.0.0 (Homebrew), MLX 0.32.4, Albireo d'origine 1.0.27 (`af5c811`).
- **Comme un utilisateur** (depuis Gulliver 6.30.0) : chaque lundi, le modèle de référence est aussi mesuré par le vrai service, sur un service d'essai isolé et sur llama-server : chargement, conversation de 32k (avec et sans brouillons), 4 requêtes à la fois, 3 documents de 4 000 tokens à la fois, plus grand contexte. Premier essai (Qwen3-VL 4B Thinking, 22 novembre) : à égalité avec llama.cpp sur la conversation longue et à 4 requêtes, mais l'attente du premier mot avec 3 longs documents à la fois est deux fois plus longue (6,8 s contre 3,2) : Gulliver lit les questions l'une après l'autre.
- **La recherche dans les documents** (depuis le 22 novembre) : chaque lundi aussi, le programme `test_rag` (`tools/test_rag.py` jusqu'à la 7.21.0 ; 40 questions figées sur les épisodes du blog) donne la part des questions dont le bon passage est retrouvé, par moteur ; premier relevé : 95 % dans les 12 premiers passages avec le réglage par défaut. **Depuis la 9.3.0**, `--corpus DOSSIER` mesure aussi sur un corpus de documents réels (douze référentiels dans `~/ressources-tortuetech/referentiels/`, hors du dépôt : NIST, RFC, guides de la CNIL, trois articles hors du domaine ; 120 questions en français écrites par Ministral 3 8B). Ce second corpus a tranché les réglages par défaut : voir « La recherche par le sens » ci-dessous.
- **Chaque semaine**, le lundi : les modèles sont mis à jour la nuit (1 h, nouveautés prévenues par mail), puis le Mac mesure lui-même tous les modèles de Gulliver, avec llama.cpp et MLX sur le modèle de référence (8 h, jusqu'au bout) ; la mesure s'ajoute, datée et la plus récente en tête, à la page « Mesures de la semaine », juste à côté dans le carnet, et réécrit la section « La mesure de la semaine » ci-dessous (mode d'emploi : `macos/bench-hebdo/README.md`).

> **Depuis le 22 novembre 2026** (décisions de l'humain), la mesure de la semaine (le lundi) mesure Gulliver sur **tous ses modèles installés**, et llama.cpp et MLX sur le modèle de référence comme deux lignes de plus, comparés au modèle choisi la semaine précédente, pour conseiller chaque semaine le meilleur (onglet Modèles, bouton « Choisir »). L'Albireo d'origine n'est plus mesuré. Les comparaisons plus bas restent valables à leur date ; celles sur six modèles fixes se refont à la main (`tools/bench_moteurs.sh`, `tools/justesse_moteurs.sh`).

<!-- semaine : début -->

## La mesure de la semaine (21/12/2026 à 13 h 34)

Écrite par le Mac à chaque mesure de la semaine, le lundi (`tools/bench_modeles.sh`) : Gulliver seul, sur chacun de ses modèles installés ; jetons par seconde, mémoire de conversation en 8 bits. Charge de la machine pendant la mesure (950 relevés, toutes les 20 secondes) : température de la puce 75,0 °C en moyenne (de 54,4 à 104,2) ; utilisation du processeur 22 % en moyenne (de 1 à 100) ; utilisation du gpu 87 % en moyenne (de 0 à 100).

| Modèle | Calcul | Lecture 512 | Lecture 4 096 | Écriture 512 | Écriture 4 096 | Perplexité | Épreuve |
|---|---|---|---|---|---|---|---|
| Reverb-TTS Q8_0 | GPU | 17 058 | 19 836 | 383 | 290 | 14001920631751967684689920,00 | 0/100 |
| Granite 4.0 350m Q8_0 | GPU | 5 860 | 10 605 | 348 | 288 | 28,65 | 10/100 |
| Qwen2.5 Coder 1.5B Q4_K_M | GPU | 6 475 | 7 272 | 182 | 152 | 21,92 | 22/100 |
| Qwen3-VL 2B Instruct Q4_K_M | GPU | 5 975 | 6 688 | 175 | 134 | 18,65 | 50/100 |
| Qwen3-VL 2B Thinking Q4_K_M | GPU | 6 122 | 6 591 | 173 | 134 | 20,32 | 78/100 |
| AminiTech_Soma-1X-lite Q4_K_M | GPU | 2 380 | 2 577 | 137 | 136 | 15,92 | 45/100 |
| molmoweb2_2B Q4_K_M | GPU | 2 385 | 2 522 | 136 | 134 | 17,02 | 40/100 |
| Ministral 3 3B Q4_K_M | GPU | 3 439 | 2 939 | 105 | 89,0 | 12,51 | 45/100 |
| Granite 4.2 3B Q4_K_M | GPU | 3 419 | 3 108 | 100 | 70,2 | 17,85 | 88/100 |
| granite-vision-5.0-4b Q4_K_M | GPU | 3 287 | 2 906 | 99,6 | 68,6 | 17,88 | 30/100 |
| Huihui-Qwen3-30B-A3B-Instruct-2507-abliterated Q4_K_M (MoE) | GPU | 1 710 | 1 930 | 91,1 | 75,3 | 12,31 | 88/100 |
| Qwen3-VL 30B A3B Thinking Q4_K_M (MoE) | GPU | 1 711 | 1 909 | 90,4 | 70,4 | 10,93 | 92/100 |
| LFM2.5-24B-A2B Q8_0 (MoE) | GPU | 1 619 | 1 645 | 90,2 | 87,1 | 19,71 | 98/100 |
| Qwen3-VL 4B Thinking Q4_K_M | GPU | 2 977 | 2 536 | 90,2 | 72,7 | 15,37 | 95/100 |
| Qwen3-VL 4B Instruct Q4_K_M | GPU | 2 955 | 2 640 | 88,8 | 73,7 | 14,83 | 78/100 |
| Qwen3-4B-Instruct-2507 Q4_K_M | GPU | 2 703 | 2 314 | 87,5 | 73,5 | 14,89 | 82/100 |
| Phi-4-mini Q4_K_M | GPU | 3 155 | 3 114 | 86,0 | 68,3 | 20,52 | 42/100 |
| CyberSecQwen 4B Q4_K_M | GPU | 2 664 | 2 502 | 85,2 | 71,8 | 13,67 | 70/100 |
| Navaneeth123456789_NavCoder-4B Q4_K_M | GPU | 2 727 | 2 261 | 84,8 | 70,3 | 13,63 | 72/100 |
| gemma-4-E2B-it Q4_K_M | GPU | 5 632 | 6 805 | 84,0 | 78,2 | 69,69 | 85/100 |
| Huihui-Qwen3.5-4B-abliterated Q4_K_M | GPU | 1 474 | 1 518 | 73,6 | 72,2 | 16,75 | 80/100 |
| Tiiny_OpenFrogNano-4B Q4_K_M | GPU | 1 486 | 1 506 | 72,0 | 70,0 | 11,62 | 92/100 |
| openharness_Qwen3.5-4B-CalibForge500-E5-20261125 Q4_K_M | GPU | 1 398 | 1 484 | 71,3 | 70,7 | 12,17 | 90/100 |
| Sico-GUI-4B Q4_K_M | GPU | 1 456 | 1 519 | 70,8 | 70,5 | 12,14 | 92/100 |
| THUSI-Lab_GameDojo-4B Q4_K_M | GPU | 1 389 | 1 515 | 70,5 | 70,7 | 11,93 | 58/100 |
| Qwen3.5-4B Q4_K_M | GPU | 1 385 | 1 501 | 70,5 | 69,7 | 11,50 | 92/100 |
| flintglass_PrismTool-Clean-4B Q4_K_M | GPU | 1 361 | 1 462 | 69,5 | 69,8 | 11,82 | 88/100 |
| allenai_molmoweb2_4B Q4_K_M | GPU | 1 328 | 1 430 | 69,4 | 69,2 | 12,47 | 72/100 |
| occ-ai_OCC-4B Q4_K_M | GPU | 1 285 | 1 395 | 68,0 | 68,7 | 11,58 | 95/100 |
| Huihui-Qwen3.6-35B-A3B-abliterated-MTP Q6_K (MoE) | GPU | 806 | 821 | 64,3 | 59,8 | 8,96 | 98/100 |
| gemma-4-E4B-it Q4_K_M | GPU | 2 623 | 2 687 | 61,9 | 58,6 | 36,63 | 90/100 |
| Realtime1-Mini-Thinker Q4_K_M (MoE) | GPU | 847 | 805 | 60,1 | 55,9 | 7,51 | 100/100 |
| Qwen3.6-35B-A3B-MTP Q4_K_M (MoE) | GPU | 857 | 872 | 58,8 | 55,0 | 8,66 | 98/100 |
| NVIDIA-Nemotron-3.5-Bolt-E2B-2GB Q4_K_M | processeur | 786 | 955 | 58,2 | 54,1 | 66,81 | 88/100 |
| Qwen2.5 Coder 7B Q4_K_M | GPU | 1 615 | 1 641 | 57,5 | 50,2 | 16,45 | 58/100 |
| Qwen2.5-7B-Instruct-abliterated-i1 Q4_K_M | GPU | 1 571 | 1 522 | 57,1 | 48,4 | 14,10 | 58/100 |
| DeepSeek-R1 Distill Llama 8B Q4_K_M | GPU | 1 403 | 1 411 | 54,3 | 47,8 | 30,01 | 45/100 |
| Foundation-Sec 8B Reasoning Q4_K_M | GPU | 1 502 | 1 398 | 53,4 | 44,2 | 13,28 | 52/100 |
| Qwen3-VL 8B Instruct Q4_K_M | GPU | 1 472 | 1 405 | 52,8 | 45,2 | 12,14 | 78/100 |
| Foundation-Sec 1.1 8B Q4_K_M | GPU | 1 440 | 1 357 | 52,7 | 43,2 | 18,56 | 35/100 |
| Qwen3-VL-8B-Instruct-abliterated Q4_K_M | GPU | 1 507 | 1 516 | 51,8 | 47,0 | 12,70 | 75/100 |
| Qwen3-VL 8B Thinking Q4_K_M | GPU | 1 430 | 1 456 | 51,7 | 45,6 | 12,87 | 98/100 |
| gemma-4-26B-A4B-it Q4_K_M (choix précédent) | GPU | 1 644 | 1 762 | 51,6 | 45,0 | 3022,64 | 100/100 |
| Ministral 3 8B Q4_K_M | GPU | 1 357 | 1 218 | 50,0 | 42,7 | 10,00 | 75/100 |
| Granite 4.2 8B Q4_K_M | GPU | 1 331 | 1 248 | 47,3 | 41,6 | 19,55 | 100/100 |
| NVIDIA-Nemotron-3.5-Decision-8B Q4_K_M | GPU | 1 151 | 1 242 | 46,0 | 41,4 | 11,09 | 48/100 |
| AlperKTS_KTS-Bilge-9B-Reasoning Q4_K_M | GPU | 1 171 | 990 | 45,5 | 40,4 | 21,07 | 18/100 |
| EuroVLM 9B Preview Q4_K_M | GPU | 1 220 | 1 151 | 45,4 | 37,6 | 13,34 | 42/100 |
| HuggingFaceSwarms_SmolSwarm-9B Q4_K_M | GPU | 871 | 1 007 | 44,6 | 43,8 | 9,93 | 95/100 |
| Huihui-Qwen3.5-9B-abliterated Q4_K_M | GPU | 1 035 | 1 068 | 44,5 | 44,2 | 11,04 | 92/100 |
| Sico-GUI-9B Q4_K_M | GPU | 1 052 | 1 075 | 43,8 | 43,0 | 10,12 | 92/100 |
| MiMo-V2.6-Distill-Qwen-9B Q4_K_M | GPU | 933 | 1 038 | 43,6 | 42,7 | 8,94 | 88/100 |
| Qwen3.5-9B Q4_K_M | GPU | 1 042 | 1 095 | 43,6 | 43,7 | 9,85 | 92/100 |
| SWE-at-Scale_SWE-at-Scale-SFT Q4_K_M | GPU | 1 059 | 1 079 | 43,6 | 43,1 | 9,98 | 98/100 |
| EuroLLM 9B Instruct Q4_K_M | GPU | 963 | 1 205 | 41,2 | 39,8 | 13,54 | 32/100 |
| NVIDIA-Nemotron-3.5-Bolt-E4B-4GB Q4_K_M | processeur | 264 | 346 | 40,9 | 38,5 | 66,72 | 90/100 |
| gemma-4-12b-it Q4_K_M | GPU | 906 | 834 | 33,4 | 30,9 | 386,05 | 98/100 |
| NVIDIA-Nemotron-3.5-Bolt-E4B Q8_0 | processeur | 217 | 321 | 29,8 | 29,4 | 69,56 | 85/100 |
| Qwen3-Coder-30B-A3B-Instruct Q4_K_M (MoE) | processeur | 96,5 | 119 | 26,6 | 18,4 | 12,37 | 82/100 |
| Mistral Small 3.2 24B Q4_K_M | GPU | 432 | 370 | 19,0 | 12,4 | 8,60 | 88/100 |
| Devstral Small 2 Q4_K_M | GPU | 445 | 391 | 18,9 | 14,6 | 8,87 | 82/100 |
| h-siyuan_RoMA-27B Q4_K_M | GPU | 226 | 237 | 15,2 | 13,9 | 6,95 | 100/100 |
| Qwen3.6-27B-MTP Q4_K_M | GPU | 157 | 256 | 15,1 | 14,4 | 7,60 | 100/100 |
| Lego-X_ProgramGen-27B Q4_K_M | GPU | 120 | 251 | 14,9 | 14,3 | 7,16 | 100/100 |
| OmniDimen_OmniDimen-e Q4_K_M | GPU | 190 | 260 | 14,9 | 14,6 | 6,32 | 98/100 |
| allenai_molmoweb2_27B Q4_K_M | GPU | 173 | 259 | 14,6 | 14,4 | 7,78 | 98/100 |
| flintglass_Gemma-4-31B-PrismGuard Q4_K_M | GPU | 243 | 260 | 12,6 | 10,2 | 546,46 | 98/100 |
| Ateron_Gemma-4-GemClone-31B Q4_K_M | GPU | 279 | 223 | 12,6 | 8,5 | 14392,69 | 100/100 |
| TheDrummer_Artemis-31B-v1.2 Q4_K_M | GPU | 273 | 218 | 12,4 | 10,2 | 871,59 | 98/100 |

Conseillé : pour tout faire, Realtime1-Mini-Thinker Q4_K_M (MoE) ; le plus rapide, Reverb-TTS Q8_0 ; pour la cybersécurité, Huihui-Qwen3.6-35B-A3B-abliterated-MTP Q6_K (MoE). Les tableaux complets, avec llama.cpp et MLX, sont dans « Mesures de la semaine ».

Comme un utilisateur, par le service, sur gemma-4-26B-A4B-it Q4_K_M :

| Mesure | Gulliver |
|---|---|
| Chargement du modèle (jusqu'à une première réponse) | 6,6 s |
| Conversation de 32k : lecture | 1 240 jetons/s |
| Conversation de 32k : écriture, avec brouillons | 16,5 jetons/s |
| Conversation de 32k : écriture, sans brouillons | 18,4 jetons/s |
| 4 requêtes à la fois : écriture totale | 112 jetons/s |
| 3 documents de 4 000 tokens à la fois : temps total | 16,7 s |
| 3 documents à la fois : attente moyenne du premier mot | 3,1 s |
| Le plus grand contexte qui tient (essayés : 65 536 et 131 072) | 65 536 tokens (131 072 refusés) |

La recherche dans les documents (RAG) : 40 questions figées sur les 94 épisodes du blog, cherchées par un service d'essai isolé (qwen3-embedding-0.6b, épisodes indexés en 19 s) ; une question est trouvée quand le passage qui y répond est rendu. Le meilleur réglage : moteur « Sens seul », tri fin allumé, 12 passages.

| Moteur | Trouvé dans les 6 premiers | Dans les 12 | Dans les 20 | Rang réciproque |
|---|---|---|---|---|
| Hybride (mots et sens) | 85 % | 90 % | 90 % | 0,66 |
| Hybride (mots et sens) + tri fin | 82 % | 88 % | 90 % | 0,68 |
| Sens seul | 80 % | 90 % | 95 % | 0,64 |
| Sens seul + tri fin (le meilleur) | 90 % | 95 % | 95 % | 0,74 |
| Mots seuls | 80 % | 88 % | 88 % | 0,60 |
| Mots seuls + tri fin | 80 % | 85 % | 88 % | 0,65 |

<!-- semaine : fin -->

## Le 10 décembre, Qwen3-Embedding-4B écarté : il gagne sur un corpus, perd sur l'autre, pour 6,7 fois la taille

**Ce qui a été mesuré.** Six passes de `test_rag`, deux tours alternés sur le corpus des référentiels puis
une passe sur chaque corpus, même dossier de modèles (`build/bench/rag/modeles/`), charge relevée à chaque
passe (1,46 à 4,06). Le 4B : `Qwen3-Embedding-4B-Q8_0.gguf`, 4 279 660 224 octets, 2 560 dimensions,
révision `f4602530` du dépôt officiel `Qwen/Qwen3-Embedding-4B-GGUF`.

**Les deux tours sont identiques au millième** pour chaque modèle : la mesure est reproductible, et les
écarts ci-dessous ne viennent pas du bruit de mesure.

Dans la configuration retenue en 9.3.0 (`dense` + tri fin) :

| | référentiels (120 questions) | | blog (40 questions) | | indexation | taille |
|---|---|---|---|---|---|---|
| | rappel@6 | rang réc. | rappel@6 | rang réc. | | |
| **Qwen3-Embedding-0.6B** (en place) | 0,76 | 0,60 | **0,90** | **0,74** | **70 s** | **639 Mo** |
| Qwen3-Embedding-4B | **0,79** | **0,65** | 0,85 | 0,70 | 311 s | 4 280 Mo |

**Décision : écarté.** Le 4B gagne quatre questions sur 120 au corpus des référentiels et en perd deux
sur 40 au blog. Rien n'établit un gain, et le coût est certain : 6,7 fois la taille du fichier et de la
mémoire qu'il occupe en permanence, 4,5 fois le temps d'indexation (et toute la bibliothèque se réindexe
quand le modèle de recherche change). La règle du projet s'applique telle quelle : une optimisation n'est
gardée que si elle gagne dans ces conditions.

**Ce que la mesure apprend d'autre, et qui vaut plus que le 4B lui-même.** Avec le 4B, sur le blog,
`hybrid` seul (0,88 ; rang réciproque 0,72) devance `dense` + tri fin (0,85 ; 0,70), et `hybrid` + tri fin
s'effondre à 0,75 — l'inverse de ce que le même corpus donne avec le 0.6B. Des inversions de cette taille
sur 40 questions disent une chose : **le corpus du blog ne départage pas des écarts de cet ordre**. Une
question y vaut 0,025. C'est le corpus des référentiels, à 120 questions, qui a tranché les réglages de la
9.3.0, et c'est lui qu'il faudra étendre (plus de questions, plus de documents) avant de juger une
amélioration qui ne se voit pas à l'œil nu.

**Reproductible sans le fichier** : le GGUF de 4,28 Go a été retiré de `build/` après la mesure. Pour le
reprendre : révision `f4602530db1d980e16da9d7d3a70294cf5c190be` du dépôt `Qwen/Qwen3-Embedding-4B-GGUF`,
sha256 `b60ae5ce2dd6a0b77f82cadf21def1f310a3e10cde380ad0081b07a9d416949d`, puis
`test_rag --models <dossier> --embedder Qwen3-Embedding-4B-Q8_0.gguf`.

---

## Le 10 décembre (Gulliver 9.3.0), la recherche par le sens : le mélange des mots et du sens coûtait 21 points

**Ce qui a été mesuré.** `test_rag` sur deux corpus, chacun indexé par un service d'essai isolé, le même
modèle de recherche (Qwen3-Embedding-0.6B Q8_0, 1 024 dimensions), les six configurations possibles
(`dense` / `hybrid` / `lexical` × avec et sans tri fin), charge du Mac relevée à chaque passe (1,76 à 3,06).

- **Corpus A, le blog du portage** : 92 épisodes en français, 40 questions figées (écrites le 22 novembre
  par Ministral 3 8B), indexation en 20 s.
- **Corpus B, des référentiels réels** (neuf, pour cette mesure) : douze documents de
  `~/ressources-tortuetech/referentiels/`, hors du dépôt — NIST SP 800-53 Rev. 5 (1,5 million de
  caractères), NIST SP 800-207, RFC 8446, 6749, 9106, 9110, 8259, les deux guides de sécurité de la CNIL
  (en français), et trois articles de Wikipédia hors du domaine (alpinisme, cuisine, jardinage) qui
  servent de témoins. 120 questions en français écrites par Ministral 3 8B, chacune tirée d'un passage
  précis, 100 passages au plus par document pour que le plus gros ne fournisse pas la moitié des
  questions. Indexation en 71 s.

**Les résultats.** La part des questions dont le bon passage est dans les *k* premiers extraits, et le
rang réciproque moyen (1 si le bon passage est premier, 1/2 s'il est deuxième…) :

| | A : rappel@6 | A : @12 | A : rang réc. | B : rappel@6 | B : @12 | B : rang réc. |
|---|---|---|---|---|---|---|
| `hybrid` (défaut jusqu'à 9.2.3) | 0,85 | 0,93 | 0,66 | 0,55 | 0,74 | 0,26 |
| `hybrid` + tri fin | 0,82 | 0,88 | 0,68 | 0,63 | 0,74 | 0,50 |
| `dense` | 0,80 | 0,90 | 0,65 | 0,63 | 0,82 | 0,28 |
| **`dense` + tri fin (défaut depuis 9.3.0)** | **0,90** | **0,95** | **0,74** | **0,76** | **0,84** | **0,60** |
| `lexical` | 0,80 | 0,88 | 0,60 | 0,37 | 0,56 | 0,19 |
| `lexical` + tri fin | 0,80 | 0,85 | 0,66 | 0,56 | 0,61 | 0,45 |

**Ce que cela dit.**

1. **Le tri fin est le plus gros gain de la recherche**, et il était éteint par défaut : +0,32 de rang
   réciproque sur `dense` au corpus B, +0,24 sur `hybrid`, +0,26 sur `lexical`. Son rôle n'est pas de
   trouver plus de passages (le rappel@20 ne bouge pas) mais de remonter le bon : c'est exactement ce que
   le budget du prompt demande, puisque les premiers extraits sont ceux qui entrent.
2. **`dense` devance `hybrid` partout** : +0,08 de rappel@6 et +0,10 de rang réciproque au corpus B,
   +0,08 et +0,06 au corpus A une fois le tri fin activé. L'écart est net au corpus B, où une question en
   français porte souvent sur un document en anglais : `lexical` y tombe à 0,37, et sa part dans la fusion
   tirait `hybrid` vers le bas. C'est l'explication, et elle se vérifie : au corpus A, tout en français,
   l'écart `hybrid` / `dense` se referme presque.
3. **Chercher large par le sens, puis trier fin par les mots, vaut mieux que mélanger les deux au moment
   de chercher.** Le tri fin est lui-même lexical (2·couverture + 1·densité + 0,5·proximité sur les mots
   de la question) : il remet le poids des mots là où il sert, sur vingt extraits déjà pertinents, au lieu
   de le mêler au score de recherche sur tout le corpus.

**Ce que cela ne dit pas.** Les 160 questions sont des questions en langue naturelle. Une requête faite de
mots-clés exacts (un nom de fichier, un code d'erreur) n'est pas dans la mesure ; c'est le tri fin, lexical,
qui la sert dans le nouveau défaut. Et 40 questions (corpus A) ne départagent pas un écart de 0,03 : c'est
le corpus B, à 120 questions, qui tranche.

**Ce qui a changé** (Gulliver 9.3.0) : `settings.h` passe `rag_engine` à `dense` et `rag_rerank` à `true` ;
`web/js/service.js` met les mêmes valeurs dans les réglages conseillés ; les deux fiches de l'onglet
Service portent ces chiffres. Un service déjà installé garde ses réglages : le bouton « Revenir aux
réglages conseillés » les lui donne.

---

## Le 10 décembre : la dernière piste de vitesse écartée — un calculateur libre n'est pas un calculateur gratuit

Le chantier « Vitesse » n'avait plus qu'une piste à gisement mesuré, I8 : faire écrire à l'apprenti du
décodage spéculatif le brouillon du tour **suivant** pendant que le GPU vérifie celui du tour courant. Elle a
été **écrite, mesurée, puis retirée**.

**Le gisement, corrigé par la mesure.** La feuille de route l'annonçait à 10 %, en supposant qu'un tour dont
toutes les propositions sont acceptées donne un brouillon gratuit. C'est faux : **le dernier token d'un
brouillon n'est vérifié par personne**, c'est le gros modèle qui le tire. La chaîne de l'apprenti doit donc
être juste un token plus loin, ce qui ramène la borne à **8,9 %** (29,1 % de chaînes réutilisables mesurées,
et non 34,9 %) — et seulement **4,0 %** pour qui se sert du 350M tel qu'IBM le publie, au lieu de l'apprenti
instruit à l'atelier.

**Le mécanisme marche.** La chaîne est retrouvée dans **22,5 %** des tours du moteur, là où la mesure faite
hors du moteur en prédisait 22,2 % ; les brouillons et le texte écrit sont identiques à ceux d'avant.

**Mais le travail en concurrence coûte le double.** Sorties du chemin critique, les passes de l'apprenti
passent de **3,4 à 7,1 ms**. Trois causes ont été testées et écartées, chacune par une mesure : l'équipe rapide
du thread pool, un thread pool dédié à l'apprenti, et la classe de service du fil, que macOS place sur les
cœurs d'économie quand on ne la demande pas. Le gros modèle, lui, ne perd rien (6,44 contre 6,28 s).

| Granite 4.2 8B + apprenti instruit, 8 questions, 150 tokens | tour 1 | tour 2 |
|---|---|---|
| sans la chaîne d'avance | 21,70 s | 21,94 s |
| avec la chaîne d'avance, sur un fil concurrent | 25,63 s | 24,83 s |

**Bilan : −15,6 %**, au lieu des 8,9 % espérés. L'arithmétique le dit mieux que tout détail : **on dépense six
passes pour avoir 22 % de chances d'en économiser cinq.** Le pari n'est tenable que si la mise est gratuite,
et elle ne l'est qu'à 76 %.

**Conséquence** : il ne reste, au moteur comme à l'atelier, aucune piste nommée dont le gisement mesuré
dépasse 2 %. Détail dans la mesure 96 des notes pour l'auteur ; plan et révisions dans
`logs/plan-i8-speculation-pipeline.md`.

## Le 9 décembre, pour clore V5 : les accélérateurs valent 2,7 fois à llama.cpp, et MPS fait mieux qu'eux

La lecture des noyaux de llama.cpp (mesure 93) avait donné le moyen de trancher V5 sans écrire une
ligne : il a un produit de matrices **dense** quantifié sur les accélérateurs neuronaux, il s'en sert
pour tous ses produits, et `GGML_METAL_TENSOR_DISABLE` les coupe à l'exécution.

**Ce que les accélérateurs valent à llama.cpp** (Qwen3-VL 4B Thinking Q4_K_M, `llama-bench`, trois
tours alternés, charge 1,2 à 2,2) :

| Lecture d'un prompt | 512 tokens | 4 096 tokens |
|---|---|---|
| Accélérateurs actifs | 2 540 | 2 015 |
| Accélérateurs coupés | 896 | 773 |
| Rapport | **×2,8** | **×2,6** |

**Et pourtant MPS fait mieux** (même séance, même fichier, cache en demi-précision des deux côtés,
trois tours alternés, charge 1,6) :

| Lecture d'un prompt | 512 tokens | 4 096 tokens |
|---|---|---|
| **Gulliver, par MPS** | **2 682** | **2 852** |
| llama.cpp, par ses accélérateurs | 2 591 | 2 007 |
| Écart | **+3,5 %** | **+42 %** |

**V5 pour la lecture est close, réfutée** et non plus laissée faute d'indice : écrire un produit dense
quantifié sur les accélérateurs ne pourrait, au mieux, que rejoindre ce que MPS donne déjà.
L'explication la plus simple est que `MPSMatrixMultiplication`, écrit par Apple pour ses puces, les
emploie **déjà** en interne — non vérifiable, mais cohérent avec la mesure 91, où notre propre noyau
indexé plafonnait à 12-14 TFLOP/s contre 34 pour MPS : l'écart serait entre notre code et celui
d'Apple sur le même matériel, non entre deux matériels.

---

## Le 9 décembre (Gulliver 9.1.9) : lire les noyaux des concurrents, et y gagner 2,4 % d'écriture

Dernier reste du point 2 de l'ordre décidé avec l'humain : lire les noyaux Metal de llama.cpp
(`fa_vec_common.metal`, dépôt `ggml-org/llama.cpp`, commit `5e01c72`) et de MLX (`sdpa_vector.h`, livré
avec son paquet Python) pour voir ce qu'ils font de mieux à l'étape d'écriture.

**Trois géométries pour le même calcul** (tête de 128 valeurs, cache 8 bits) :

| | Gulliver `attention_dec` | llama.cpp `flash_attn_ext_vec` | MLX `sdpa_vector_2pass_1` |
|---|---|---|---|
| Voies par position | 1 | 8 | 32 |
| Positions par simdgroup | 32 | 4 | 1 (4 préchargées) |
| Octets contigus par instruction de lecture des clés | 16 | 64 | 256 |
| Têtes de requête du groupe ensemble | **toutes** | 1 | 1 (ou `HPT`) |
| **Relectures du cache par mot** | **1** | REP | REP, ou REP/`HPT` |

**Gulliver est le seul des trois à ne lire chaque octet du cache qu'une fois par mot.** Les deux autres
le relisent deux à quatre fois et vont pourtant 7 à 10 % plus vite : ce noyau n'est donc pas borné par
la mémoire — quatrième démonstration du diagnostic, la première qui ne vienne pas d'une mesure de nous.
Ce qu'ils achètent avec ces octets, c'est de la place dans les registres, donc des voies en vol.

**Ce que ça a fait trouver chez nous.** Ce choix existait déjà dans le moteur (`regroup()`, `kv_div`),
sous un **seuil unique de 64 threadgroups** réglé le 23 novembre. Le balayage refait sur
Qwen3-30B-A3B (4 têtes de clés, 8 têtes de requête chacune, 64 pas, trois tours alternés) :

| Positions | Threadgroups à 8 têtes | 8 têtes | 4 têtes | 2 têtes |
|---|---|---|---|---|
| 512 | 16 | 88,9 | 89,3 | **93,4** |
| 2 048 | 36 | — | **85,5** | 84,6 |
| 4 096 | 68 | 76,6 | **78,2** | 73,1 |
| 8 192 | 132 | 63,5 | **64,6** | — |
| 12 288 | 196 | **56,3** | 55,8 | — |
| 16 384 | 256 | **49,8** | 49,2 | — |

Les deux descentes n'ont pas le même point d'équilibre : deux têtes ne valent que quand le travail
manque vraiment, quatre valent bien plus loin. **Un seul seuil ne pouvait pas les servir toutes les
deux** ; le moteur en a désormais deux (160 pour huit têtes vers quatre, 64 pour quatre vers deux).
Validation après compilation (48 pas, trois tours alternés, charge 1,4 à 1,7) : **+2,4 %** à 4 096
(76,2 → 78,0) et à 8 192 (62,3 → 63,8), inchangé à 512, 2 048 et 16 384, perplexité identique au
dernier chiffre (5,3609, token par token sur 4 095 positions notées).

**Deux pièges évités, tous deux par des témoins prévus d'avance.** Mesuré d'abord sur le modèle de
référence du service, le mécanisme ne rendait rien (0,3 %, dans le bruit) : il a huit têtes de clés,
donc deux fois plus de travail en vol, et un réglage d'occupation est invisible sur un modèle qui ne
manque pas de travail. Et la moyenne brute à 16 384 positions annonçait +2,4 %, là où le régime ne
change pas et où aucun gain n'est possible : une mesure aberrante dans un tour (43,2 contre 48,0 et
48,8). **Un écart là où la théorie en interdit un est un défaut de mesure, pas une découverte.**

**Une trouvaille pour V5, à côté.** llama.cpp a `kernels/mul_mm_tensor.metal` — un produit de matrices
dense qui déquantifie ses poids à la volée **sur les accélérateurs neuronaux** —, il s'en sert pour
tous ses produits (`use_tensor = has_tensor && !prec_f32`), et `GGML_METAL_TENSOR_DISABLE` les coupe à
l'exécution. Le même binaire, avec et sans, donne donc ce que les accélérateurs valent pour un produit
dense quantifié dans un moteur réel : c'est exactement le chiffre que la condition de réouverture de
V5 réclamait, et il est mesurable sans écrire une ligne.

---

## Le 9 décembre, justesse : le GGUF de Granite 4.2 8B est 10,9 % moins juste que son fichier MLX

Second volet du point 3 du chantier, jamais instruit. Les deux fichiers étaient déjà sur la machine ; même
texte, même découpage (512 tokens, 8 morceaux, seule la seconde moitié notée) :

| | Fichier | Perplexité | Top-1 | Tokens |
|---|---|---|---|---|
| Gulliver, GGUF Q4_K_M | **5,35 Go** | **19,5491** ± 1,5067 | **45,83 %** | 23 647 |
| MLX, fichier 4 bits | 4,60 Go | **17,6244** ± 1,2835 | 45,25 % | 23 644 |

Le fichier le plus gros est le moins juste, et trois causes sont écartées : la **tokenisation** (3 tokens
d'écart sur 23 644, mêmes 2 040 positions notées), la **mémoire de conversation** (19,5491 en 8 bits contre
19,5349 en demi-précision, 0,07 %) et le **moteur** — c'est le point le plus instructif, car le **top-1 va en
sens inverse de la perplexité** : le GGUF choisit le bon mot un peu plus souvent tout en ayant une perplexité
bien pire. Un moteur fautif dégraderait les deux. Ce profil est celui d'une distribution moins fidèle : le
fichier désigne aussi bien le vainqueur, mais répartit moins bien le reste.

L'écart vient donc des **poids**, c'est-à-dire de la fabrication du fichier. Indice : ses métadonnées ne
portent aucune clé `quantize.imatrix.*` — quantifié sans **matrice d'importance**. Un relevé sur les
80 fichiers GGUF de la machine montre que cette absence suit l'éditeur : les grands préparateurs (bartowski,
unsloth, mradermacher) en mettent une, les dépôts officiels des éditeurs de modèles souvent pas — et ce
fichier vient d'IBM. **Mais l'échantillon ne permet pas d'en faire la cause** : des fichiers sans matrice
d'importance battent pourtant MLX, et aucune paire stricte (même modèle, avec et sans) n'existe sur la
machine. La consigne de choix des fichiers de l'agent hebdomadaire n'est donc pas modifiée.

**Tranché le même jour.** Le fichier manquant a été téléchargé : `bartowski/granite-4.2-8b-GGUF`, même
modèle, même schéma Q4_K_M, 5,54 Go, et celui-là **porte** une matrice d'importance.

| Fichier de Granite 4.2 8B | Taille | Matrice d'importance | Perplexité | Top-1 |
|---|---|---|---|---|
| GGUF d'IBM (celui qui était installé) | 5,35 Go | non | **19,5491** | 45,83 % |
| **GGUF de bartowski** | 5,54 Go | **oui** | **17,7191** | 45,49 % |
| Fichier MLX 4 bits | 4,60 Go | (sans objet) | 17,6244 | 45,25 % |

**L'écart avec MLX tombe de 10,9 % à 0,54 %** : la matrice d'importance explique **94 %** de l'écart. La cause
est la **fabrication du fichier**, ni le schéma Q4_K_M, ni le moteur, ni MLX — à égale qualité de préparation,
Gulliver et MLX sont à un demi pour cent l'un de l'autre sur ce modèle. Le top-1 confirme l'analyse plutôt
que de la contredire : il baisse légèrement pendant que la perplexité s'améliore de 10,4 %, la matrice
d'importance améliorant la répartition et non le choix du vainqueur.

**Dix pour cent de perplexité pour un fichier à choisir : c'est le meilleur rapport de tout le chantier**, neuf
fois le 1,15 % qu'un noyau réécrit a rendu le même jour. La consigne de l'agent hebdomadaire des modèles
demande désormais, à modèle égal, de préférer le fichier qui porte une matrice d'importance. Et le relevé des
modèles installés dit l'ampleur du sujet : **23 des 51 fichiers Q4_K_M n'en ont pas**, dont les deux Granite,
les sept Qwen3-VL — **le modèle de référence du service compris** — et les trois abliterated de mradermacher
pris hors de leurs dépôts « i1 ».

**Mais une seconde paire interdit de généraliser l'ampleur**, et c'est le modèle de référence du service qui
le montre. `bartowski/Qwen_Qwen3-VL-4B-Thinking-GGUF` (2,50 Go, même schéma, avec matrice d'importance)
contre le fichier installé, venu de Qwen et sans matrice :

| Qwen3-VL 4B Thinking | Matrice d'importance | Perplexité | Top-1 |
|---|---|---|---|
| Fichier installé (de Qwen) | non | 15,3686 | 43,92 % |
| **bartowski** | **oui** | **15,2576** | **44,51 %** |

**0,72 % seulement**, contre 10,4 % sur Granite, les deux critères allant cette fois dans le même sens. La
matrice d'importance améliore donc toujours et ne dégrade jamais, mais **son ampleur dépend de la qualité du
fichier d'origine** : celui de Qwen est déjà bon, celui d'IBM était mauvais. Préférer le bon fichier **au
téléchargement** est gratuit et toujours juste ; **remplacer** un fichier installé ne se justifie que sur
mesure — clairement pour Granite 4.2 8B, à peine pour Qwen3-VL 4B Thinking. Il n'y a pas de ménage en masse
à faire. Détail : mesure 92 des notes pour l'auteur.

---

## Le 9 décembre, pour finir : rien n'indique que les accélérateurs battraient MPS sur un produit dense

La lecture passe 68 % de son temps dans `MPSMatrixMultiplication`, et MLX — 11 % plus rapide en lecture — a
fait le choix inverse : ses propres noyaux, qui multiplient depuis le format quantifié sur les accélérateurs
neuronaux. Faut-il le suivre (chantier V5) ? Le moteur n'a pas de produit **dense** sur accélérateurs, et
écrire la sonde qui comparerait proprement les deux voies serait déjà l'essentiel du chantier. Mais
`mm_id_nax` (matrice-matrice indexé, écrit pour les experts) existe, il est juste, et les modèles à experts
l'emploient déjà en lecture : son débit donne un indice pour le prix d'un relevé.

Qwen3-30B-A3B Q4_K_M, question de 4 096 tokens, charge 1,39 :

| Poste | Temps | Part |
|---|---|---|
| **GPU au travail** (un envoi, aucune attente) | **2 017,7 ms** | 99,4 % du total |
| `mm_id_nax64_q4_K` (120 lancements) | 1 616,3 ms | 65,8 % des noyaux |
| `mm_id_nax64_q6_K` (24 lancements) | 255,3 ms | 10,4 % |
| `attention_flat_128` (48 lancements) | 249,7 ms | 10,2 % |

Ici tous les produits sont visibles, aucun ne passant par MPS : les produits quantifiés sur accélérateurs
prennent 76 % des noyaux. Sous l'hypothèse de 3,3 milliards de paramètres actifs par token, cela fait environ
**12 à 14 TFLOP/s**, contre environ **34** pour MPS sur le modèle dense.

**La comparaison n'est pas équitable** — l'indexé disperse ses accès, ses matrices sont plus petites et il
décode son format à la volée —, et un produit dense quantifié ferait certainement mieux que 14. Mais il
devrait faire mieux que 34, et rien ici ne le laisse espérer. **La piste est laissée fermée faute d'indice
favorable**, non réfutée : pour la rouvrir il faudrait le débit d'un produit dense quantifié sur une matrice
de la taille de celles du moteur, mesuré dans la même séance que MPS. Et l'ordre de grandeur reste parlant :
l'avance de MLX est de 11 % pour un poste qui pèse 68 % du temps — ses produits seraient donc 16 % plus
rapides que MPS, pas trois fois. Détail : mesure 91 des notes pour l'auteur.

---

## Le 9 décembre (Gulliver 9.1.8) : un aller-retour en mémoire de moins avant l'attention des questions

Premier chantier désigné par la mesure précédente. Sur le chemin des prompts, `prepare_queries` lisait les
requêtes, leur appliquait l'échelle et la rotation qui les aligne sur les clés 8 bits, et les **réécrivait en
place, en float** — après quoi `to_half` les **relisait** pour écrire la demi-précision que `attention_flat`
consomme : 67 Mo écrits et 67 Mo relus par couche, pour rien. Un noyau `queries_half` fait les deux en un
passage, sans toucher les requêtes en float, ce qui laisse le repli possible si `attention_flat` renonce.

**Justesse d'abord** : `test_metal` passe, et la perplexité est identique au dernier chiffre sur deux modèles
aux chemins différents (Qwen3-4B 17,7113 ± 1,2261 ; Gemma 3 4B, fenêtre glissante, 21,8963 ± 1,6971).

| Poste (question de 4 096 tokens) | Ancien | Fusionné |
|---|---|---|
| `prepare_queries` / `queries_half` | 55,86 ms | 54,30 ms |
| `to_half` | 48,39 ms (144 lancements) | 33,54 ms (108) |
| **Total** | **104,25 ms** | **87,84 ms (−15,7 %)** |

Soit **1,15 % de la lecture**, que le temps bout à bout confirme dans le même sens aux deux essais alternés
(1 595,2 contre 1 616,0 ms, puis 1 679,3 contre 1 696,4 : **1,0 à 1,3 %**, charge 6,4 à 6,7). La génération
est inchangée, le chemin des prompts ne s'appliquant pas à une passe d'un token.

**Le gain est trois fois moindre qu'espéré, et c'est instructif** : `queries_half` coûte presque autant que
`prepare_queries` (54,30 contre 55,86 ms) alors qu'il écrit moitié moins d'octets ; tout le gain vient du
quart de `to_half` qui disparaît. `prepare_queries` ne coûtait donc pas sa mémoire mais son **calcul**, la
rotation de Walsh-Hadamard et ses barrières. Quatrième démonstration indépendante de la même chose dans la
journée, après le cache 4 bits, la tuile et la granularité : dans ces noyaux, économiser des octets ne fait
pas gagner de temps. Détail : changement 90 des notes pour l'auteur.

---

## Le 9 décembre (Gulliver 9.1.7) : la lecture passe 68 % de son temps dans MPS, et 10 % à recopier

La mesure précédente laissait Gulliver 11 % derrière MLX en lecture sans savoir où le temps passait : sur une
question de 4 096 tokens lue en 1 473 ms, la somme des noyaux échantillonnés ne faisait que 582 ms, soit
40 %. L'angle mort : les produits de matrices du chemin des prompts passent par `MPSMatrixMultiplication`,
la bibliothèque d'Apple, qui s'encode hors de l'encodeur de calcul et échappe au profil. Le relevé de temps
du GPU (`GULLIVER_GPU_TIMING`), qui ne couvrait que les pas d'écriture, a été étendu aux lectures ; relevé et
profil dans le même lancement :

| Poste | Temps | Part du travail du GPU |
|---|---|---|
| Temps total du morceau, vu du processeur | 1 439,3 ms | — |
| dont préparation des commandes par le processeur | 10,7 ms | — |
| **GPU au travail** (un seul envoi, aucune attente) | **1 425,8 ms** | **100 %** |
| Noyaux propres au moteur | 462,5 ms | 32 % |
| **MPS, par soustraction** | **963,3 ms** | **68 %** |

**Le GPU est occupé 95,6 % du temps, et la question entière tient dans un seul envoi** : rien à gagner du
côté de l'ordonnancement, de l'attente ou du processeur. Trois inégalités valident le relevé (travail ≥
noyaux, étendue ≥ travail, total ≥ étendue) ; le profil ne coûte ici que 2,3 %.

**Dans les 32 % qui sont au moteur** : `attention_flat` 191,1 ms de calcul utile, 95,7 ms de normalisations
et d'activation, 24,1 ms de rangement du cache — et **148,7 ms, soit 10,4 % du temps de lecture, de pure
recopie et conversion** (`prepare_queries`, `to_half`, `restore_outputs`, `kv_gather`). À comparer aux 11 %
d'avance de MLX : fusionner ces recopies dans les noyaux qui les consomment viserait tout l'écart, pour un
chantier ordinaire, là où remplacer MPS viserait 68 % du temps mais contre une bibliothèque qui tourne déjà
à environ 34 TFLOP/s — et l'avance totale de MLX n'est que de 11 %. Le premier est le bon ordre.

**En passant** : le chemin des prompts déquantifie les poids en demi-précision et garde le résultat — 54,8 ms
au premier envoi (82 % de ses noyaux), puis plus rien. Bon choix pour une question longue ; à vérifier sur une
suite de questions courtes. Détail : mesure 89 des notes pour l'auteur.

---

## Le 9 décembre, après le chantier : l'écart d'écriture sur longue mémoire est passé de 25-45 % à 7 %

Le chantier Vitesse portait un écart relevé en 7.12.0 : l'écriture après 16 384 tokens 25 à 45 % sous
llama.cpp. Six versions ont travaillé ce noyau depuis ; avant de chercher plus loin, il fallait remesurer.
Qwen3-4B Q4_K_M, 16 384 tokens de question puis 64 d'écriture, GPU, deux essais en alternance, charge 1,75
à 2,09 (`tools/bench_moteurs.sh`, tableau complet dans `build/bench/moteurs-20261209-1436.md`) :

| Après 16 384 tokens | Gulliver | llama.cpp | MLX |
|---|---|---|---|
| **Lecture** | **1 810 tokens/s** | 1 171 (−35 %) | 2 012 (+11 %) |
| **Écriture**, cache en 8 bits de part et d'autre | 50,0 | 50,2 (±0 %) | 54,8 (+10 %) |
| Écriture, llama.cpp à son meilleur réglage | 50,0 | **53,5 (+7 %)** | — |
| Écriture, Gulliver en demi-précision | 42,6 (−15 %) | 50,2 | — |

**L'écart de 25 à 45 % est devenu 7 %**, nul au réglage par défaut de llama.cpp. En lecture, Gulliver garde
35 % d'avance sur llama.cpp et reste 11 % derrière MLX.

**Où ne sont pas les 7 %.** Le profil d'un pas se partage en attention 8,41 ms (43 %, à son optimum de
géométrie), poids 9,72 ms (50 %, à 252 Go/s soit 90 % du plafond) et petits noyaux 1,26 ms (7 %). Restaient
les trous entre les noyaux — et c'est là qu'un piège attendait : la somme des noyaux fait 19,39 ms contre
21,03 ms par pas **sous profil**, soit 1,64 ms de trous, exactement l'écart cherché. Mais le profil
échantillonne en créant **un encodeur par noyau**, là où le moteur n'en crée **qu'un par passe**, et hors
profil le pas tombe à 20,0 ms : le profil coûte 5 %, les trous réels valent environ 3 %, pour l'essentiel
incompressibles. **Le chantier « une seule commande par mot » était déjà fait** ; l'instrument donnait
l'illusion qu'il restait à faire.

**Où ils sont.** Par pas, Gulliver lit 3,66 Go (2,45 de poids, 1,21 de cache) en 20,0 ms, soit **183 Go/s** ;
llama.cpp le même volume en 18,7 ms, soit **196 Go/s**. Les deux sont loin du plafond (276 à 291) : l'écart
est une différence d'efficacité de lecture, pas de volume — ce qui renvoie à la lecture de ses noyaux Metal
plutôt qu'à une nouvelle mesure. Détail et encadrement de l'unité du compteur GPU : mesure 88 des notes pour
l'auteur.

---

## Le 9 décembre, dernière mesure : la granularité est déjà à son optimum, et c'est l'occupation qui borne

Si la passe groupée n'est bornée ni par la lecture (167 Go/s pour un plafond de 276 à 291) ni par le calcul
(1,34 TFLOP/s pour environ 9), qu'est-ce qui la borne ? Le témoin `GULLIVER_ATT_PART` impose la taille des
**parties** — les tranches de contexte, une par groupe de threads — et répond sans qu'on écrive une ligne.
Le réglage du moteur (256 positions au-delà de 2 048 de contexte) avait été choisi sur la passe d'**un**
token ; une passe de 8 en a huit fois plus de groupes. Qwen3-4B Q4_K_M, contexte 16 384, charge 1,6 à 2,2 :

| Parties | Groupes | Noyau | Réunion | Total par passe |
|---|---|---|---|---|
| 32 | 32 768 | 103,4 ms | 11,7 ms | 115,1 ms |
| 128 | 8 192 | 58,6 | 2,68 | 61,3 |
| **256 (le réglage en place)** | **4 096** | **54,7 et 56,7** | **1,24** | **56,0 à 58,0** |
| 512 | 2 048 | 60,2 | 0,74 | 60,9 |
| 2 048 | 512 | 63,3 | 0,33 | 63,7 |

**Le réglage en place est l'optimum, et le creux est net** (environ 8 % de perte de chaque côté) : rien à
gagner par un réglage qui dépendrait de la longueur de la passe, ce qui était l'hypothèse. Justesse bonne
dans les sept cas mesurés.

**La forme de la courbe nomme le coupable.** Vers les grandes parties, le noyau ralentit alors qu'il lit les
mêmes octets et fait les mêmes produits : seul le nombre de groupes change, 4 096 tombe à 512, soit 25 par
cœur sur 20 cœurs — trop peu de travail en vol pour masquer la latence, c'est l'**occupation**. Vers les
petites, la réunion explose *et* le noyau double : chaque groupe fait trop peu pour amortir son démarrage.

**Les quatre pistes du chantier sont donc instruites** : lire moins ne paie pas (cache 4 bits, tuile), le
chemin des prompts est plus lent, la granularité est déjà optimale. Pour gagner sur l'attention de
l'écriture il faudrait **changer d'algorithme**, pas de réglage ni de disposition des lectures. Détail :
mesure 87 des notes pour l'auteur.

---

## Le 9 décembre, au bout : la tuile ne gagne rien dans le moteur, et le chantier « lire moins » se ferme

Le noyau de la section suivante a été écrit dans le moteur, et il est **juste** : le contrôle de justesse du
banc donne 8 positions sur 8 d'accord sur le token le plus probable, logits à 0,1258 %. Il ne gagne rien.
Qwen3-4B Q4_K_M, passes de 8 tokens, deux séries alternées (`GULLIVER_ATT_TOK`), temps du noyau lus dans le
profil GPU :

| Contexte | Noyau d'aujourd'hui | La tuile | Écart |
|---|---|---|---|
| 2 048 | 6,254 et 6,254 ms | 6,470 et 6,474 ms | **+3,5 %** |
| 16 384 | 61,01 puis 57,78 ms | 60,81 puis 56,96 ms | **nul** (la dérive de la machine, 5 %, dépasse l'écart) |

Le calcul des octets dit pourquoi. Pour un contexte de 16 384, le noyau d'aujourd'hui lit 9,66 Go par passe
en 57,8 ms, soit **167 Go/s** ; la tuile lit 4,83 Go — la moitié — en 57,0 ms, soit **85 Go/s**. Elle divise
la lecture par deux et met le même temps : à la passe groupée, l'attention n'est pas limitée par la lecture
du cache, elle est limitée par le **calcul**. Le plafond de la puce (276 à 291 Go/s) n'est atteint dans
aucun des deux cas.

**La sonde avait la bonne géométrie et le bon volume, mais pas le bon facteur limitant.** Sa grille balaie
un volume qui ne tient dans aucun cache : elle tourne dans un régime borné par la mémoire, où diviser les
octets par deux paie plein pot. C'est la leçon de méthode de la soirée : un banc hors moteur doit reproduire
ce qui **borne** le noyau, pas seulement ce qu'il **fait** — et le débit obtenu, comparé au plafond de la
machine, le dit en une division.

Ce résultat explique d'un seul coup les trois refus de la soirée, qui paraissaient indépendants :

| Piste | Octets économisés | Temps gagné |
|---|---|---|
| Cache d'attention en 4 bits | −47 % | −10,6 % |
| Chemin des prompts pour 8 tokens | recopie le cache | 1,64 fois plus lent |
| La tuile de 2 tokens | −50 % | **0 %** |

**Le chantier « lire moins » est clos** ; ce qui reste, s'il reste quelque chose, est du côté « calculer
moins » ou « occuper mieux ». Le code de la tuile a été retiré : le garder derrière son témoin imposerait à
tout futur changement de `attention_dec`, le noyau le plus chaud du moteur, de rester correct pour un chemin
qui ne sert pas. Non-régression vérifiée : 58,7 ms d'attention, aucune instance `_t2` dans le profil,
justesse 8 sur 8. Détail : `logs/plan-partage-tokens.md`, mesure 86 des notes pour l'auteur.

---

## Le 9 décembre, tard : la tuile vaut −28,5 % **dans la sonde**, et ses trois surcoûts craints ne coûtent rien

> Ce gain **ne s'est pas transporté dans le moteur** : voir la section au-dessus. La mesure ci-dessous reste exacte dans son régime, borné par la mémoire ; le noyau du moteur, lui, est borné par le calcul.

Dernière mesure de la soirée, dans la sonde, avant d'écrire le noyau : la **tuile**, un groupe qui sert deux
tokens au lieu d'un, donc 8 requêtes pour une lecture du cache. La mesure précédente avait chiffré le
partage, mais sans le **masque par token** (le token `k` voit `L + k` positions), sans l'**adressage croisé**
des requêtes (deux tokens séparés par `q_stride`) ni la **dispersion des sorties**. Les trois sont ajoutés
ici. Charge 2,31, géométrie du moteur, volume égal :

| Cas (Qwen3-4B, HD 128, REP 4) | ms par couche | Passe de 8 tokens |
|---|---|---|
| Référence : 4 requêtes, borne commune (aujourd'hui) | 0,2151 | 1,721 ms |
| + masque par token, adressage croisé, sorties dispersées | 0,2043 | 1,634 (−5,0 %) |
| **La tuile : 8 requêtes pour une lecture** | 0,3076 | **1,230 (−28,5 %)** |

**Les trois surcoûts craints ne coûtent rien** — le cas du milieu est même 5 % plus rapide, le masque
élaguant du travail que la borne commune faisait faire. Dans le moteur, l'attention d'une passe de 8 tokens
passerait de 46,74 à environ 33,4 ms et la passe de 63,6 à 50,3, soit **−21 %**, donc autant sur le gain du
décodage spéculatif (+16 à +35 % aujourd'hui). Reste à écrire le noyau : les instances à 8 requêtes par
lecture existent déjà, ce qui manque est l'adressage et le masque dans `attention_dec`, plus le cas d'une
passe de longueur impaire — le cas normal d'un brouillon partiellement accepté. Détail :
`logs/plan-partage-tokens.md`.

---

## Le 9 décembre, tard : le chemin des prompts ne convient pas à une passe de 8 tokens

Le moteur a deux chemins pour l'attention (bascule `step = T <= 8`). Mesure des deux sur la même passe, par
le témoin `GULLIVER_STEP_MAX` (Gulliver 9.1.6), Qwen3-4B Q4_K_M après 16 384 tokens, profils GPU purs, les
deux dans la même minute (machine partagée : temps absolus gonflés d'un quart, seul le rapport vaut) :

| Chemin pour une passe de 8 tokens | Attention | Passe entière |
|---|---|---|
| **Étapes** (`attention_dec_4_128` ×36) | **58,59 ms** (74,4 %) | 79,66 ms |
| **Prompts** (`attention_flat_128` ×36 et `kv_gather` ×36) | 76,74 + 19,55 = **96,29 ms** | 140,69 ms |

**1,64 fois plus lent sur l'attention, 1,77 sur la passe : écarté.** Le chemin des prompts **recopie tout le
cache** avant de l'attaquer (un cinquième de son coût), ce qui s'amortit sur 16 384 requêtes mais pas sur 8.

**La seule piste qui reste** : une **tuile** dans le noyau des étapes, un groupe traitant plusieurs tokens
pour que les lignes du cache servent plusieurs requêtes. Chiffrée par la mesure précédente à **−26 %** sur
l'attention de la passe, soit environ −19 % sur la passe, donc sur le gain du décodage spéculatif. Les
noyaux à 8 requêtes par lecture existent déjà ; ce qui manque est l'adressage (les requêtes d'un groupe
viendraient de 2 tokens, avec un masque, les deux ne voyant pas le même nombre de positions). Détail :
`logs/plan-partage-tokens.md`, mesure 85 des notes pour l'auteur.

---

## Le 9 décembre, tard : le partage des lectures entre les tokens d'une passe — le chantier qui s'ouvre

Une passe de plusieurs tokens (décodage spéculatif) lance l'attention d'une étape avec une grille
`(parties, têtes de clés, tokens)` : chaque groupe ne traite qu'un token, donc **les 8 tokens d'une passe
relisent 8 fois le même cache**. Les produits par les poids, eux, partagent déjà (une passe de 8 tokens à
1,37 fois une passe d'un token).

Mesuré dans la sonde, à **octets constants**, géométrie du moteur, Qwen3-4B, charge 1,44 :

| Requêtes servies par une lecture | ms par couche | Coût relatif |
|---|---|---|
| 1 | 0,1636 | 1,00 |
| 2 | 0,1693 | 1,03 |
| 4 (Qwen3-4B aujourd'hui) | 0,2078 | 1,27 |
| 8 | 0,3065 | **1,87** |

**Huit fois le travail pour 1,87 fois le temps** : le partage paie, et pour la raison qui bloquait les
chantiers précédents — à octets constants, chaque octet sert huit calculs, ce qui masque la latence que le
noyau ne masquait pas. Par tuiles de 2 tokens : 1,226 ms par couche contre 1,662 aujourd'hui, **−26 %** ;
par tuiles de 4, environ **−37 %** si la courbe se prolonge. L'attention faisant la grande majorité du coût
d'une passe de 8 tokens après un long contexte, c'est du même ordre sur le gain du décodage spéculatif
(+16 à +35 % aujourd'hui). Le fork a déjà la brique : `attention_mtile` partage les lignes entre les tokens
d'une tuile pour les prompts. Manque un banc qui fasse une passe de plusieurs tokens d'une même séquence
après un long prompt. Détail : mesure 84 des notes pour l'auteur.

---

## Le 9 décembre, tard : un cache en 4 bits ne vaut pas son chantier

Suite immédiate du point précédent, qui désignait le cache comme seul levier. Mesuré dans la sonde, en
géométrie du moteur, avant d'écrire une ligne dans le moteur, avec un critère posé d'avance (moins de
0,135 ms par couche chez Qwen, soit −35 %) :

| Cache | Qwen3-4B (têtes de 128) | Gemma 3 4B (têtes de 256) |
|---|---|---|
| 8 bits, la référence | 0,2083 ms par couche | 0,2884 ms |
| **4 bits** (−47 % d'octets), 2 positions d'avance | **0,1862 (−10,6 %)** | **0,2093 (−27,4 %)** |

**Critère non atteint : chantier abandonné.** −47 % d'octets ne donnent que −10,6 % de temps chez Qwen, ce
qui confirme que ce noyau est limité par l'**occupation** et non par les octets. Le gain aurait valu −3,8 %
du pas, pour six noyaux, le pool, le chemin processeur, le réglage du service et un risque de justesse sur
un cache relu à chaque pas.

**Conclusion du chantier V2** : à 16 384 positions sur Qwen3-4B Q4_K_M, un pas lit 3,78 Go ; le plancher
absolu à 284 Go/s serait 13,3 ms et il en prend 21,49 — environ 4 ms perdues par l'attention faute
d'occupation (irrécupérables, les couches étant séquentielles), 1,9 ms sur les poids (90 % du plafond) et
2 ms de petits noyaux. **Le pas d'écriture est près de son plafond architectural.** Restent deux
changements de nature, non des réglages : plus de travail par lancement (les brouillons, déjà en place) ou
l'attention d'une étape sur les **accélérateurs neuronaux** (V5), aujourd'hui employés à la seule lecture.
Détail : `logs/plan-cache-4-bits.md`, mesure 83 des notes pour l'auteur.

---

## Le 9 décembre au soir : l'attention de l'écriture n'avait pas de gisement, et le vrai levier est le cache

La sonde du cache (section suivante) annonçait que le noyau d'attention de l'écriture tournait à la moitié
de ce que sa structure permet. **C'était un défaut de l'instrument** : ses 36 lancements relisaient la même
zone, et tous ses paliers avaient été pris dans un régime — un lancement balayant 1,2 Gio avec 36 700
groupes — que l'architecture d'un transformer interdit au moteur, dont les 36 couches sont séquentielles et
n'offrent que 0,21 ms de travail chacune. Un champ `row0` donne maintenant à chaque lancement sa tranche.

**Les quatre cas, à volume égal, Qwen3-4B (HD 128, REP 4), charge 2,0 à 2,7 :**

| Cas | Temps | Débit |
|---|---|---|
| 34 lancements de 512 groupes, zones **distinctes** (la géométrie du moteur) | 7,09 ms | **171,0 Go/s** |
| 34 lancements, la même zone (l'ancien palier) | 6,95 ms | 174,5 Go/s |
| **1** lancement de 512 groupes (une couche seule) | 0,21 ms | 171,7 Go/s |
| 1 lancement, tout le tampon (l'ancien régime) | 12,27 ms | 209,3 Go/s |

Ni la froideur des zones ni le nombre de lancements n'y sont pour rien : **un seul** lancement va déjà à la
vitesse des 34. Ce qui coûte 19 %, c'est la petitesse de la grille. Le moteur, mesuré dans la même séance,
prend **0,2164 ms par couche** contre 0,2085 pour la sonde en géométrie réelle : **3,8 % d'écart**, donc le
noyau tourne à **96 %** de ce que sa géométrie permet. Les neuf hypothèses réfutées depuis le pas 4
s'expliquent d'un coup : il n'y avait presque rien à prendre.

**Le vrai poste, démontré sur le même modèle en deux formats, cache en 8 bits dans les deux cas :**

| Poste | Q8_0 (4,28 Go) | Q4_K_M (2,50 Go) | |
|---|---|---|---|
| Produits par les poids | 15,810 ms (61,6 %) | 9,726 ms (50,1 %) | **−38,5 %** pour −41,6 % d'octets |
| Attention de l'étape | 7,790 ms (30,3 %) | 7,759 ms (40,0 %) | **identique** : le témoin |
| Pas complet | 26,90 ms | 21,49 ms | |

Les poids suivent les octets presque exactement (270,7 puis 256,7 Go/s, plafond de puce 284 le même soir :
90 à 95 %). **L'étape d'écriture est limitée par la mémoire sur ses deux postes**, et le seul levier qui
reste est de lire moins d'octets. Par pas en Q4_K_M : 2,50 Go de poids et **1,28 Go de cache**, ce dernier
à 165 Go/s. Un **cache en 4 bits** diviserait ses octets par deux, soit environ **−3,6 ms sur 21,5
(−17 %)** — plus que les trois versions de la journée réunies. Prochaine étape du chantier Vitesse ; prix à
mesurer, la justesse. Détail : mesure 82 des notes pour l'auteur, `logs/plan-attention-ecriture.md`.

---

## Le 9 décembre (Gulliver 9.1.4) : l'attention de l'écriture gardait quatre positions de valeurs d'avance, et ces registres manquaient

Première conséquence de la sonde du cache (section précédente), qui avait nommé la cause : le noyau de
l'attention des étapes d'écriture n'est pas limité par la mémoire mais par les **registres** de chaque
voie de calcul, donc par le nombre de voies que la puce garde en travail.

**Le changement** : la boucle des valeurs chargeait quatre positions d'avance quel que soit le modèle, et
son tableau intermédiaire tient `4 × PER` nombres par voie. Ce nombre devient une constante de
compilation qui dépend de la forme du modèle : **deux** quand chaque tête de clés sert quatre têtes de
requête ou plus, quatre sinon. La sonde a mesuré les trois valeurs, et elles ne vont pas dans le même sens
selon le modèle :

| positions d'avance | Gemma 3 4B (2 têtes par tête de clés) | Qwen3-4B (4 têtes) |
|---|---|---|
| 2 | 9,62 ms | **11,80 ms** |
| 4 (avant) | **9,41 ms** | 12,48 ms |
| 8 | 11,20 ms | 13,39 ms |

**Gain dans le moteur**, ordre A B B A, pauses de deux minutes, sur le temps GPU du noyau :

| Modèle | avant | après | écart |
|---|---|---|---|
| Qwen3-4B après 16 384 tokens | 8,2465 et 8,2280 ms | 7,7922 et 7,7303 ms | **−5,78 %**, plages sans recouvrement |
| Gemma 3 4B (non concerné, témoin) | 1,8301 et 1,8354 ms | 1,8257 et 1,8479 ms | +0,2 %, dans le bruit |

Soit environ **2,4 % du pas d'écriture** de Qwen3-4B. La sonde annonçait −5,4 %, le moteur rend −5,78 % :
elle prédit juste, et c'est la première fois du chantier qu'une mesure hors du moteur permet d'écrire le
changement du premier coup.

**Justesse** : l'ordre des sommes ne change pas, donc le résultat est **identique au chiffre près** —
perplexité de Qwen3-4B à 16 384 positions, avant et après : 8,7400 ± 0,2831, premier choix 55,50 %, le
relevé « avant » répété pour vérifier qu'il se reproduit. Test complet passé.

**Pourquoi le pas d'écriture complet n'est pas donné ici** : d'autres sessions de travail occupaient le
Mac ce soir-là, et le pas dérivait de 32 % quand le temps du noyau ne bougeait que de 3,4 %. Le temps GPU
du noyau est pris par horodatage sur le GPU et ne mesure que la durée du noyau : sur une machine partagée,
c'est la seule mesure fiable.

---

## Le 9 décembre, la sonde du cache d'attention : le noyau tourne à la moitié de ce que sa structure permet

Les deux gains de la journée (9.1.2 et 9.1.3) ont porté sur la **forme** du travail de l'attention, et
`attention_dec` reste à **129 Go/s** chez Gemma 3 et **148** chez Qwen3-4B, pour un plafond de puce de
290 Go/s. Pour savoir pourquoi, on a mesuré hors du moteur, avec une sonde neuve
(`macos/metal-sonde/att_probe.swift`) : elle reproduit la boucle du noyau sur un tampon de 1224 Mio, puis
on lui ajoute une à une les parties du vrai noyau. Aucun modèle, aucune justesse en jeu, aucun risque.

| | HD 256, REP 2 (Gemma 3 4B) | HD 128, REP 4 (Qwen3-4B) |
|---|---|---|
| lecture coalescée pure (plafond du tampon) | 290,9 Go/s | 289,5 Go/s |
| les clés, dans le motif exact du moteur | 235,1 | **290,8** |
| les clés par la mémoire de groupe (préchargement) | 183,2 | 252,9 |
| tout : clés, softmax, valeurs à part, épilogue, 36 lancements | 263,3 | 231,3 |
| **`attention_dec` dans le moteur** | **129** | **148** |

**Six hypothèses réfutées en une séance**, chacune à l'endroit où elle se croyait la plus forte :

| Hypothèse | Mesure | Verdict |
|---|---|---|
| la déquantisation du cache coûte | noyau lancé sans lire les échelles (résultat faux, temps seul lu) | au plus 4 % : **non** |
| le motif transposé des clés coûte | le motif du moteur atteint 290,8 Go/s | **non**, il est au plafond |
| précharger les lignes en mémoire de groupe aiderait | 13 à 22 % **plus lent** | **non**, et le changement était prévu au plan |
| la chaîne du softmax en ligne freine | +0,6 et +1,6 % | **non**, gratuite |
| l'épilogue n'est amorti sur rien | +0,5 et +2,9 %, même à deux itérations par groupe | **non**, gratuit |
| les groupes sont trop courts | de 128 à 16 384 positions par groupe : 5 % d'écart | **non** |

Ce qui coûte un peu : le découpage en 36 lancements, un par couche (+4,8 et +9,6 %).

**Le gisement, chiffré** : la sonde fait tout le travail du noyau et va deux fois plus vite. Il reste donc
**3,06 ms à prendre chez Qwen3-4B** (37 % du noyau, 15 % du pas d'écriture) et **0,97 ms chez Gemma 3**
(53 % du noyau, 7 % du pas). C'est plus que les deux gains de la journée réunis.

**La cause n'est pas encore nommée**, et aucun changement n'a été livré pour cela : il reste une seule
différence entre la sonde et le moteur, l'**indirection par la table des blocs** du cache, paginé en
blocs de 256 positions que le pool attribue au fil du prompt, donc entrelacés entre les 36 couches au
lieu d'être contigus. C'est la mesure du prochain pas.

**Une mesure fausse, repérée et corrigée en séance** : au premier jet, la sonde lisait les valeurs sur les
mêmes lignes que les clés, donc le cache les servait, et elle affichait 326 Go/s — **au-dessus du plafond
de la puce**, ce qui est impossible. Un débit supérieur au plafond n'est jamais un bon résultat.

---

## Le 9 décembre (Gulliver 9.1.3) : l'attention d'une couche à fenêtre glissante travaillait à un seizième de son parallélisme

Suite du relevé par noyau de la section ci-dessous, qui avait désigné l'attention comme premier poste d'une étape d'écriture. Il restait à savoir **pourquoi** elle ne lit qu'à 37 à 56 % du plafond de la puce quand les produits par les poids y sont à 100 %. Deux pas y ont répondu en partie, et le second a trouvé la cause chez les modèles à fenêtre glissante.

**Ce que la lecture du code a montré.** L'attention d'une étape se découpe en parties de 256 positions, une par groupe de threads du GPU. Le noyau faisait partir la partie `p` à la position `p × 256`. Mais une fenêtre glissante garde les positions **de la fin** : à 16 384 positions avec une fenêtre de 1 024, les positions utiles sont les 15 360 à 16 383, soit les parties **60 à 63**. Les soixante premières n'avaient rien à calculer. Une couche à fenêtre travaillait donc avec **quatre** parties là où une couche ordinaire en occupe soixante-quatre — et Gemma 3 4B a 29 couches à fenêtre sur 34.

**Une mesure a d'abord réfuté l'explication qui venait à l'esprit.** On pouvait croire que les soixante parties vides coûtaient leur lancement. Elles ne coûtent rien : en donnant des parties de 1 024 positions (donc une seule partie utile au lieu de quatre), l'attention de Gemma passe de **2,427 à 5,765 ms**, soit **2,35 fois plus lent**. Ce qui manque n'est donc pas la suppression des parties vides, mais des parties **utiles**.

**Le balayage qui a orienté le correctif**, Gemma 3 contre Qwen3-4B (qui n'a pas de fenêtre), relevé par noyau, ordre A B C C B A :

| Taille d'une partie | Gemma 3 : attention | réunion | bilan | Qwen3-4B : attention | réunion | bilan |
|---|---|---|---|---|---|---|
| 256 (le défaut) | 2,427 ms | 0,302 ms | — | 8,304 ms | 0,634 ms | — |
| 128 | **1,956** (−0,471) | 0,479 (+0,177) | −0,294 | 7,908 (−0,396) | 1,166 (+0,532) | +0,136 |
| 64 | 2,083 (−0,344) | 0,835 (+0,533) | +0,189 | 9,562 (+1,258) | 2,515 (+1,881) | +3,139 |

Le découpage fin gagne sur l'attention et le perd sur la réunion, qui suit le nombre **total** de parties, vides comprises. D'où le correctif en deux morceaux : faire partir les parties du **début de la fenêtre**, ce qui les rend toutes utiles, puis n'en donner à une couche à fenêtre que ce que sa fenêtre demande.

**Résultat**, pas réel sans relevé, Mac refroidi, ordre A B B A, pauses de deux minutes :

| | Avant | Après | Écart |
|---|---|---|---|
| Gemma 3 4B, écriture après 16 384 tokens | 13,34 et 13,19 ms | **12,71 et 12,55 ms** | **+5,0 %** (75,4 → 79,2 jetons/s) |
| Qwen3-4B, idem | 20,57 et 19,34 ms | 20,27 et 19,19 ms | −1,1 %, plages recouvertes : bruit |
| Noyau de l'attention (Gemma 3) | 2,427 ms | **1,803 ms** | **−25,7 %** |
| Réunion des parties (Gemma 3) | 0,302 ms | **0,247 ms** | −18 % |

**Un bug trouvé par la mesure, et une faute de méthode rattrapée.** La réunion des parties comptait les parties à lire d'après la longueur de la conversation seule, sans regarder la fenêtre d'une couche ni le nombre de parties réellement écrites : dès que ces parties sont devenues plus courtes, elle en a lu **128 là où huit étaient écrites**, donc les parties des têtes voisines, **et son résultat était faux**. Le défaut est invisible avant cette version, aucun réglage n'y conduisant. Quant à la faute : la vérification de perplexité qui avait d'abord déclaré la justesse intacte **ne testait rien**, car elle tourne avec un contexte de 512 positions, où la fenêtre de 1 024 de Gemma 3 n'est pas plus courte que le contexte — le chemin changé n'y était jamais exécuté. Refaite à 16 384 positions, elle donne Qwen3-4B **identique au bit** et Gemma 3 à **3e-4** (arrondi d'un découpage différent), avec cette vérification de plus : ramené au découpage d'avant, le code neuf rend **exactement** la perplexité d'avant.

**Où en est l'écart avec les autres moteurs.** Gemma 3 4B passe de 74,0 jetons/s (mesure du 8 décembre) à **79,2** avec les versions 9.1.2 et 9.1.3 : l'écart avec MLX (92,0) tombe de 24 % à **16 %**. Mais `attention_dec` reste à **129 Go/s** chez Gemma et **148** chez Qwen, pour un plafond de 264,5 : les deux pas ont traité la **forme** du travail (largeur des lectures, découpage des parties), pas la raison pour laquelle ce noyau ne lit qu'à la moitié du débit de la puce. C'est la question suivante, et la seule qui reste de cette taille.

---

## Le 9 décembre (Gulliver 9.1.2), relevé par noyau : où passe une étape d'écriture, octet par octet

La section suivante avait désigné un chantier — « le débit des produits par les poids en écriture » — à partir des tailles de fichiers. Le relevé par noyau le **raye**, et nomme le vrai poste. Méthode : `GULLIVER_GPU_PROFILE=16` met chaque noyau dans un encodeur à lui, horodaté par le GPU ; sur `bench_runtime <modèle> 10 16384 64 0 q8 metal`, une passe est exactement une étape d'écriture, et les deux derniers rapports ne contiennent plus rien de la lecture du prompt (deux rapports consécutifs identiques au dixième de point). Les octets sont **comptés** au tenseur près par le listage du GGUF, et les compteurs d'appels du relevé ferment le compte : tous les poids quantifiés sont lus à chaque token. Le plafond de la puce, mesuré le même jour sur le même fichier par `macos/metal-sonde` (lecture pure, sans calcul) : **264,5 Go/s**.

| Ce qui lit, par étape d'écriture après 16 384 tokens | Octets | Temps | Débit | Part du plafond |
|---|---|---|---|---|
| Produits par les poids, Gemma 3 4B | 2 367 Mio | 9,423 ms | **263,4 Go/s** | **100 %** |
| Produits par les poids, Qwen3-4B | 2 375 Mio | 9,796 ms | **254,2 Go/s** | **96 %** |
| Attention, Qwen3-4B, cache en demi-précision | 2 304 Mio | 10,873 ms | 222,2 Go/s | 84 % |
| Attention, Qwen3-4B, cache sur 8 bits | 1 224 Mio | 8,662 ms | **148,2 Go/s** | **56 %** |
| Attention, Gemma 3 4B, cache en demi-précision | 436 Mio | 3,103 ms | 147,3 Go/s | 56 % |
| Attention, Gemma 3 4B, cache sur 8 bits | 232 Mio | 2,484 ms | **97,8 Go/s** | **37 %** |

La répartition du temps d'une étape, elle, se lit directement :

| Noyau | Qwen3-4B | Gemma 3 4B |
|---|---|---|
| `attention_dec_*` | **8,662 ms — 42,5 %** | 2,484 ms — 17,7 % |
| `mv_q4_K_1l` (produits en Q4_K) | 7,033 ms — 34,5 % | 5,956 ms — 42,5 % |
| `mv_q6_K_1l` (produits en Q6_K) | 2,763 ms — 13,6 % | 3,467 ms — 24,8 % |
| `rms_norm` | 0,471 ms — 2,3 % | 0,885 ms — 6,3 % |
| sept autres noyaux | 1,44 ms — 7,1 % | 1,21 ms — 8,7 % |
| pas réel **sans** relevé | **19,6 ms (51,0 tokens/s)** | **13,25 ms (75,5 tokens/s)** |

**Ce que cela change.**

- **Les produits par les poids n'ont plus de marge** : 96 à 100 % du plafond de lecture pure, et le noyau du moteur bat celui de la sonde (5,956 ms contre 6,79 pour les mêmes 1 458 Mio en Q4_K). Le chantier qui était inscrit en tête visait **le seul poste déjà saturé**.
- **L'attention est le premier poste en longue conversation** : **42,5 %** d'une étape de Qwen3-4B après 16 384 tokens, contre 8,0 % après 512 ; son cache y pèse 1 224 Mio, la moitié des poids du modèle. C'est elle qui creuse l'écart aux autres moteurs quand la conversation s'allonge, et non les produits.
- **Le cache sur 8 bits ne rend que le quart de ce qu'il promet** : il divise les octets par 1,88 et le temps par 1,25 seulement, pour un calcul rigoureusement identique.
- **Un chiffre de la section suivante était faux, et il l'était par ma faute.** « MLX tire de la mémoire 1,7 à 1,8 fois ce que Gulliver en tire » venait de la **taille des fichiers** : or le fichier MLX de Gemma 3 contient la tour de vision SigLIP, **795,1 Mio que l'écriture de texte ne lit jamais** (`skip_vision: true`). Son texte seul fait 2 442,1 Mio contre 2 368,3 pour le GGUF, soit **+3,1 %** et non +38 % ; le rapport des débits est **1,28**. Ce qui a mis la puce à l'oreille est arithmétique : 1,8 aurait demandé **300 Go/s**, au-dessus du plafond de 264,5. Une fois les octets comptés, l'avance de MLX s'explique autrement : à 263 Go/s sur ses produits, il les finit en 9,72 ms et garde **1,15 ms** pour tout le reste de l'étape, là où Gulliver en garde **3,8**.
- **Ce que le relevé a fait écrire, et ce que la mesure en a gardé** (9.1.2) : les lectures du cache ont été élargies (valeurs par `char4`, clés par seize éléments, échelle lue une fois par groupe de 32). Gain, Mac refroidi, pauses de deux minutes, ordre A B B A : Qwen3-4B **20,00/19,97 → 19,18/19,16 ms (+4,2 %)**, Gemma 3 4B **13,37/13,65 → 13,28/13,25 (+1,8 %)**, plages sans recouvrement. **Mais c'est un dixième du gisement visé** : la largeur n'était pas la cause principale. Le fait qui désigne la vraie cause : **Gemma 3, qui lit cinq fois moins d'octets, est à 37 % du plafond quand Qwen est à 56 %** — un noyau limité par le débit ne se dégrade pas quand on lui donne moins à lire ; un noyau limité par la chaîne de dépendances de son softmax en ligne, si. Les « 148 Go/s » mesuraient une latence, non un débit.
- **Réserve de méthode, et elle a coûté une séance.** La première série de mesures a donné, pour la **même** configuration, 19,97 puis 20,50 puis 23,77 ms, la charge **descendant** : c'était la **chauffe** du Mac mini après un quart d'heure de mesures GPU enchaînées (le même noyau passant de 8,662 à 12,076 ms, +39 %). Alterner dans la même séance ne suffit donc pas quand la machine dérive pendant la séance : au-delà de dix minutes, il faut l'ordre **A B B A** et une pause de deux minutes avant chaque lancement.

---

## Le 9 décembre (Gulliver 9.1.1) : le défaut de l'écriture est résorbé contre llama.cpp — et l'avance de MLX n'est pas son format (mais pas non plus son débit)

Mesure de la nuit du 9 décembre (`BENCH_SIZES=16384 bash tools/bench_moteurs.sh 2`, trois modèles l'un après l'autre), Mac calme (charge 0,9 à 3,1 ; puce 42,1 → 69,9 °C), Gulliver 9.1.1, llama.cpp 1.0.0 (build 12359), MLX 0.32.4. Les deux moteurs comparés tournent sur le GPU, deux essais en alternance, écriture de 64 jetons après une question de 16 384 tokens — c'est-à-dire **le cas que ce document nommait « le vrai défaut du moteur de Gulliver »**.

| Écriture après 16 384 tokens | Gulliver (8 bits) | llama.cpp (défaut) | llama.cpp (8 bits) | MLX |
|---|---|---|---|---|
| Qwen3-VL 4B Thinking Q4_K_M (le service) | 46,5 | 50,3 (+8 %) | 53,6 (+15 %) | 56,1 (+21 %) |
| Qwen3-4B Q4_K_M | 47,8 | 49,7 (+4 %) | 52,7 (+10 %) | 56,3 (+18 %) |
| Gemma 3 4B Q4_K_M | 74,0 | 78,4 (+6 %) | 72,6 (**−2 %**) | 92,0 (+24 %) |

| Lecture de 16 384 tokens | Gulliver | llama.cpp | MLX |
|---|---|---|---|
| Qwen3-VL 4B Thinking Q4_K_M | 1 739 | 1 156 (−34 %) | 1 977 (+14 %) |
| Qwen3-4B Q4_K_M | 1 828 | 1 195 (−35 %) | 2 049 (+12 %) |
| Gemma 3 4B Q4_K_M | 2 976 | 2 552 (−14 %) | 2 991 (+1 %) |

- **Le défaut nommé est résorbé contre llama.cpp.** Il était de **25 à 45 %** le 27 novembre (Qwen3-VL 4B 39,8 contre 49,8 ; Gemma 3 4B 54,6 contre 79,4) ; il est de **4 à 8 %** au réglage par défaut de chaque moteur, et Gulliver **passe devant** sur Gemma 3 à réglage égal (74,0 contre 72,6). Gulliver a gagné 17 % sur Qwen3-VL et **36 %** sur Gemma 3 pendant que llama.cpp ne bougeait pas : le mérite revient aux noyaux de l'attention de l'écriture et des produits par les poids (changements 35, 36, 50 et 54 des notes pour l'auteur), pas à une régression de l'autre.
- **Ce qu'il reste contre llama.cpp, et il faut le dire** : à **réglage égal** (clés et valeurs en 8 bits des deux côtés), llama.cpp garde **10 à 15 %** sur les deux Qwen. Le réglage par défaut de llama.cpp (clés en demi-précision) le désavantage, et comparer les défauts flatte Gulliver.
- **L'explication que ce document donnait de l'avance de MLX était fausse** : il disait qu'elle venait « surtout de son format, plus compact que Q4_K_M, et non de son moteur ». Les tailles de fichiers le démentent — le MLX 4 bits est **9 % plus petit** que le GGUF pour Qwen3-4B (2 174 contre 2 382 Mo), mais **25 % plus gros** pour Qwen3-VL 4B (2 966 contre 2 382) et **38 % plus gros** pour Gemma 3 4B (3 281 contre 2 375), où **MLX écrit tout de même 24 % plus vite**. L'avance de MLX est donc dans son **moteur**.
- **Mais le chiffre qu'on en avait tiré était faux lui aussi, et il l'était de la même façon.** Cette ligne concluait d'abord que « MLX tire de la mémoire 1,7 à 1,8 fois ce que Gulliver en tire ». C'était déduit de la **taille des fichiers**, non des octets lus — l'erreur exacte que le changement 77 venait de dénoncer. Le fichier MLX de Gemma 3 contient la **tour de vision SigLIP, 795,1 Mio, que l'écriture de texte ne lit jamais** (`skip_vision: true` dans son `config.json`) : le texte seul y fait **2 442,1 Mio**, contre 2 368,3 pour le GGUF, soit **+3,1 %** et non +38 %. Le rapport des débits est donc **1,28** : MLX tire 235,6 Go/s, Gulliver 183,8, et le plafond de la puce est à 264,5 Go/s — les 1,8 auraient demandé 300 Go/s, **physiquement impossible**, et c'est ce qui a mis la puce à l'oreille. Un chiffre déduit d'une taille de fichier n'est pas une mesure.
- **Ordre des chantiers**, établi par le relevé par noyau du 9 décembre (changement 78 des notes pour l'auteur) et non plus par les tailles de fichiers : (1) **l'attention de l'écriture**, qui fait **42,5 %** d'une étape de Qwen3-4B après 16 384 tokens (contre 8,0 % après 512) et dont le chemin 8 bits ne lit qu'à 148 Go/s là où son chemin 16 bits atteint 222, pour un plafond de puce de 264,5 ; (2) les petits noyaux de l'étape (normes, préparation des requêtes, réunion des parties : 10 à 15 % du temps pour presque aucun octet, donc de la latence de lancement à regrouper) ; (3) lecture des mélanges d'experts ; (4) lecture des très longues questions, où MLX garde 12 à 14 % sur les Qwen (mais ±0 sur Gemma 3) ; (5) les 10 à 15 % que llama.cpp garde en écriture à réglage égal, probablement le même sujet que (1). **Rayé de cet ordre** : « le débit des produits par les poids en écriture », qui en était le premier point — ces produits lisent à **96 à 100 % du plafond de la puce** et n'ont plus de marge.
- **Réserve de méthode** : la première mesure de cette nuit portait sur Qwen3-4B Q4_K_M, que le tableau du 27 novembre ne mesure pas ; elle ne pouvait donc rien dire de l'évolution. Les trois modèles ont été refaits, dont les deux du tableau d'origine, avant d'écrire une ligne ici.

---

## Le 27 novembre (Gulliver 7.12.0) : faut-il passer à MLX ?

Mesure du vendredi 27 novembre (`tools/bench_moteurs.sh 2` puis `tools/justesse_moteurs.sh`), Mac calme (charge 1,1 à 2,0, partage d'écran coupé, puce de 65 à 72 °C), pour savoir si MLX mérite de remplacer le moteur de Gulliver. Écart à Gulliver : **+** quand l'autre moteur est plus rapide.

| Qwen3-VL 4B Thinking (le service) | Gulliver | llama.cpp | MLX |
|---|---|---|---|
| Lecture, 512 tokens | 2 925 | 2 499 (−15 %) | 2 799 (−4 %) |
| Lecture, 4 096 tokens | 2 735 | 2 015 (−26 %) | 2 856 (+4 %) |
| Lecture, 16 384 tokens | 1 597 | 1 103 (−31 %) | 1 964 (+23 %) |
| Écriture après 512 | 90,3 | 90,2 (±0 %) | 106 (+17 %) |
| Écriture après 4 096 | 74,6 | 78,0 (+4 %) | 87,5 (+17 %) |
| Écriture après 16 384 | 39,8 | 49,8 (+25 %) | 55,8 (+40 %) |
| Perplexité (plus bas = mieux) | 15,37 | 15,38 | 16,78 (+9,2 %) |

- **Lecture : Gulliver passe devant llama.cpp** sur tous les modèles et toutes les longueurs (5 à 41 % devant), sauf les questions de 512 tokens de LFM2.5 (25 % derrière) et du 30B à experts (18 % derrière). **Face à MLX**, il est à égalité à 512 et 4 096 tokens (−5 à +12 %), derrière à 16 384 (+3 à +25 %), et nettement derrière sur le 30B à experts (+34 à +42 %).
- **Écriture : MLX garde 14 à 27 % d'avance** sur les fichiers 4 bits, mais pas sur LFM2.5 en 8 bits (+5 %, −1 %, −10 %), où les deux moteurs lisent autant d'octets. L'avance de MLX en écriture vient donc surtout de son format, plus compact que Q4_K_M, et non de son moteur. **[Démenti le 9 décembre : voir la section ci-dessus. Le MLX de Gemma 3 4B est 38 % plus gros que le GGUF et écrit tout de même 24 % plus vite ; l'avance vient du moteur, pas du format.]**
- **Ce format coûte de la justesse** sur quatre modèles sur six : perplexité 3,7 à 9,2 % plus haute (Gemma 3, Qwen3-VL 2B et 4B, Qwen3-30B). Elle est égale sur LFM2.5 et 3 % plus basse sur Qwen3-4B. Gulliver et llama.cpp restent à 0,6 % au plus l'un de l'autre sur le même fichier.
- **Le vrai défaut du moteur de Gulliver : l'écriture après une longue conversation.** Après 16 384 tokens, llama.cpp écrit 25 à 45 % plus vite sur le même fichier (Qwen3 4B 50,0 contre 39,8 ; Gemma 3 4B 79,4 contre 54,6), MLX 40 à 67 %. C'est l'attention d'une étape sur une longue mémoire, à reprendre de MLX en premier. **[Résorbé le 9 décembre : il reste 4 à 8 % au réglage par défaut, et Gulliver passe devant sur Gemma 3 à réglage égal.]**
- Ordre des chantiers qui en sort : (1) attention de l'écriture sur une longue mémoire ; (2) lecture des mélanges d'experts ; (3) lecture des très longues questions (16 384 tokens) ; (4) questions courtes des petits modèles (LFM2.5 à 512). **[Remplacé par l'ordre de la section du 9 décembre.]**

**Sur les deux modèles conseillés de la semaine** (même séance, versions MLX 4 bits téléchargées pour l'occasion : `lmstudio-community/granite-4.2-8b-MLX-4bit`, `mlx-community/gemma-4-26b-a4b-it-4bit` ; charge 1,3 à 2,3, sauf 10 au début de la mesure de Gemma 4) :

| | Gulliver | llama.cpp | MLX |
|---|---|---|---|
| Granite 4.2 8B, lecture 512 / 4 096 / 16 384 | 1 409 / 1 407 / 970 | 1 238 / 1 095 / 731 | 1 438 / 1 452 / 1 212 |
| Granite 4.2 8B, écriture après 512 / 4 096 / 16 384 | 49,1 / 43,3 / 29,1 | 49,5 / 44,5 / 33,2 | 54,4 / 49,1 / 36,3 |
| Granite 4.2 8B, perplexité | 19,55 | 19,63 | 17,62 (17,95 avec BOS) |
| Gemma 4 26B-A4B, lecture 512 / 4 096 / 16 384 | 1 420 / **714** / **260** | 1 998 / 1 855 / 1 428 | 2 256 / 2 570 / 2 266 |
| Gemma 4 26B-A4B, écriture après 512 / 4 096 / 16 384 | 52,8 / 44,4 / 27,6 | 64,5 / 58,5 / 52,2 | 89,8 / 75,5 / 54,1 |
| Gemma 4 26B-A4B, perplexité | 2 938 | 2 881 | 122,7 sans BOS, 1 734 avec |

- **Granite 4.2 8B** suit le tableau des petits modèles : Gulliver devant llama.cpp en lecture, à égalité avec MLX jusqu'à 4 096 tokens ; MLX écrit 11 à 25 % plus vite. Mais ici, le fichier de MLX est **plus juste** : perplexité 8 à 10 % plus basse que le GGUF (lu de la même façon par Gulliver et llama.cpp), avec ou sans BOS.
- **Gemma 4 26B-A4B : un défaut de Gulliver, corrigé en 7.13.0** (lecture de 16 384 tokens 263 → 1 505 tokens/s, devant llama.cpp ; changement 61 des notes pour l'auteur). Sa lecture s'effondre avec la longueur (1 420, puis 714, puis 260 tokens/s), alors que llama.cpp tient 1 428 à 16 384 tokens sur le même fichier ; l'écriture après 16 384 tokens est deux fois plus lente que celle de llama.cpp. Les autres modèles ne s'effondrent pas : la cause est propre à Gemma 4, sans doute ses couches globales à têtes de 512 valeurs, que l'attention en tuiles ne prend pas. Chantier prioritaire.
- **Justesse de Gemma 4 : éclaircie le 2026-12-07.** La question posée ici — « l'écart vient soit du fichier, soit d'un trait de Gemma 4 que les deux traitent de la même façon » — a sa réponse : **c'est un trait de l'architecture**. Les modèles Gemma 4 dont la perplexité est très haute (12b 386, 26B-A4B 3 022, GemClone-31B 14 393) **partagent leurs clés et leurs valeurs sur leurs couches globales** : leur fichier n'a pas d'`attn_v` aux couches 5, 11, 17, 23, 29, 35, 41 et 47, soit exactement leurs huit couches globales. E2B et E4B ne le partagent pas, et restent à 36-70 comme les autres familles. Le partage économise la moitié de la mémoire de conversation de ces couches et se paie en finesse de prédiction, pas en justesse des réponses (98 et 100 sur 100 à l'épreuve). **Gulliver est juste** : sur le même texte et le même fichier, il donne 36,63 contre **36,54** à llama.cpp pour E4B (0,2 %) et 386,05 contre **389,12** pour le 12b (0,8 %). Ce qui reste à expliquer est l'écart de **MLX**, qui donne 1 734 avec le BOS forcé contre 2 938 et 2 881 aux deux autres : même ordre de grandeur, mais 40 % de moins, sur une troisième implémentation du même partage. **Et ces perplexités ne se comparent pas** à celles des autres modèles : depuis Gulliver 8.11.0, le conseil de la semaine les marque d'un « † » et le dit. Détail et preuves : [logs/plan-1-9-perplexite-gemma.md](../../logs/plan-1-9-perplexite-gemma.md).

## Le 22 novembre (Gulliver 6.22.0)

Mesure du dimanche 22 novembre à 6 h 58 (page « Mesures de la semaine »), après une journée de chantier. Écart à Gulliver : **+** quand l'autre moteur est plus rapide, **−** quand il est plus lent. L'écriture est mesurée sans brouillon, pour les trois moteurs.

| Modèle du service (Qwen3-VL 4B) | Gulliver | llama.cpp | MLX |
|---|---|---|---|
| Lecture, 512 tokens | 2 679 | 2 579 (−4 %) | 2 781 (+4 %) |
| Lecture, 4 096 tokens | 2 258 | 2 057 (−9 %) | 3 099 (+37 %) |
| Lecture, 16 384 tokens | 1 256 | 1 205 (−4 %) | 2 076 (+65 %) |
| Écriture après 512 | 82,0 | 92,0 (+12 %) | 106 (+29 %) |
| Écriture après 16 384 | 47,4 | 50,2 (+6 %) | 55,9 (+18 %) |

- **Lecture : Gulliver passe devant llama.cpp** sur presque tous les modèles et toutes les longueurs (de 1 à 9 % devant), sauf les questions courtes du 2B et de LFM2 (12 et 16 % derrière) et le mélange d'experts Qwen3-30B-A3B (69 % derrière à 512 tokens, 4 à 9 % au-delà). Hier matin, il était derrière partout, jusqu'à 2,3 fois. MLX reste devant, surtout sur les longues questions (+23 à +116 %).
- **Écriture : Gulliver reste derrière llama.cpp**, de 6 à 18 % en général (24 à 36 % sur le 30B à 512 et 4 096 tokens, 47 % sur Gemma 3 après 16 384), fait jeu égal sur LFM2 et passe devant sur le 2B après 16 384 tokens (5 %). Hier matin, l'écart était de 30 à 70 %. Les brouillons (6.22.0) ne comptent pas dans ces tableaux : sur une recopie ou une question sur un document, ils font écrire Gulliver 1,3 à 3 fois plus vite (voir plus bas).
- **Justesse : inchangée.** Sur le même fichier, Gulliver, llama.cpp et l'original restent à 0,35 % au plus les uns des autres.
- **Corrigé en 6.22.1** : dans cette mesure, Qwen3-30B-A3B avec la mémoire de conversation en demi-précision lisait à 120 jetons/s au lieu de 1 136 (−89 %). Le contrôle du GPU au chargement lui appliquait la limite des modèles ordinaires, et une quasi-égalité entre deux experts renvoyait tout au processeur. Il lit désormais à 1 208 jetons/s et écrit à 75, avec la même perplexité (réglage non employé par le service, qui est en 8 bits).
- **La place du Mac compte** : une série de six essais d'affilée (Gemma 3 4B après 16 384 tokens) a vu l'écriture baisser de 69,3 à 59,9 jetons/s, puis revenir à 71,5 après deux minutes de repos. Refaite après que le Mac mini a été surélevé (il aspire son air par-dessous), elle ne baisse plus du tout (74,8 à 75,0), et la puce ne dépasse pas 43 °C. La cause la plus probable est donc la chaleur, sans preuve : la première série n'avait pas de relevé de température. Depuis, chaque campagne note la température de la puce au début et à la fin.
- **Une mesure écartée** : celle de la nuit du 21 au 22, lancée par l'agent en priorité de tâche de fond. macOS l'avait cantonnée aux cœurs lents, et ses chiffres étaient faux (l'Albireo d'origine dix fois plus lent). L'agent tourne désormais en priorité normale.

## Quel modèle employer avec Gulliver (conseil)

D'après la mesure du 22 novembre (Gulliver 6.22.0) et, pour l'écriture, Gulliver 6.23.0 (produits par les poids repris de llama.cpp, +5 à +8 %). Chaque semaine, la page « Mesures de la semaine » refait ce conseil à partir de ses propres chiffres, en mesurant aussi tous les modèles installés dans Gulliver, et l'onglet « Modèles » l'affiche avec un bouton « Choisir » qui applique le modèle et ses réglages (Gulliver 6.25.0).

| Besoin | Modèle conseillé | Pourquoi | Ce qu'il coûte |
|---|---|---|---|
| **Tout faire, images comprises** (le réglage par défaut) | **Qwen3-VL 4B Thinking** (le modèle du service, 2,5 Go) | Voit les images, raisonne, écrit vite : 89 jetons/s après 512 tokens en 6.23.0, lit une question de 4 096 tokens à 2 258 jetons/s | Rien de plus |
| **Les réponses les plus justes, en texte seul** | **Qwen3-30B-A3B Instruct** (18,6 Go) | Perplexité 10,94 contre 15,37 pour le modèle du service, 29 % plus basse sur le même découpage en mots : le modèle le plus juste mesuré. Ses 128 experts n'en font travailler que 8 par mot : il écrit presque aussi vite qu'un 4B (72 à 76 jetons/s) | Plus de mémoire (le fichier entier reste chargé, à l'aise sur 64 Go) ; lit les longues questions 1,5 fois moins vite (1 447 jetons/s à 4 096 tokens) ; ne voit pas les images |
| **Aller vite sur des tâches simples** | **Qwen3-VL 2B Instruct** (1,1 Go) | Deux fois plus rapide que le 4B (164 jetons/s en 6.22.0, 175 en 6.23.0), même famille, voit les images | Se trompe davantage (perplexité 18,67) |
| Le plus rapide de tous | LFM2.5-1.2B (1,3 Go) | 194 jetons/s en écriture | Petit modèle, à réserver aux tâches très simples |

En une phrase : **garder le modèle du service par défaut, et passer à Qwen3-30B-A3B quand la justesse de la réponse compte plus que les images et la lecture de très longs documents.** Le Mac mini a la mémoire qu'il faut pour les deux.

Deux précautions. La perplexité mesure la façon dont un modèle prévoit un texte français (dix épisodes du blog), pas la qualité de ses raisonnements ; elle ne se compare qu'entre modèles qui découpent le texte de la même façon (les Qwen3 entre eux : Gemma 3 et LFM2 ont leur propre découpage, leurs chiffres ne se rangent pas sur la même échelle). Et l'écriture est mesurée sans brouillon : sur une recopie ou une question sur un document, les brouillons la multiplient par 1,3 à 3 pour tous ces modèles.

## En bref, au départ (21 novembre, Gulliver 6.16.0)

| | Gulliver | llama.cpp | MLX | Albireo d'origine (sur ce Mac) |
|---|---|---|---|---|
| Lire une question | 3e | 2e : +19 % à +174 % | **1er** : +32 % à +460 % | 4e : environ 100 fois plus lent |
| Écrire la réponse | 3e | 2e : +8 % à +84 % | **1er** (sauf un cas) : +13 % à +129 % | 4e : −62 % à −79 % |
| Justesse, même fichier | référence | identique (0,02 à 0,35 %) | autre fichier : de −3 % à +9 % | identique (0,02 à 0,23 %) |

En clair :

- **MLX est aujourd'hui le plus rapide partout**, sauf l'écriture après une longue question sur LFM2, où llama.cpp le devance.
- **Gulliver est troisième** : environ 1,3 à 5,6 fois derrière MLX en lecture, 1,1 à 2,3 fois en écriture.
- **Gulliver calcule aussi juste que llama.cpp et que l'original** : sur un même fichier, leurs perplexités se confondent.
- **Le portage a déjà beaucoup gagné sur l'original** : sur ce Mac, l'Albireo d'origine lit environ cent fois moins vite et écrit 2,6 à 4,8 fois moins vite que Gulliver. Ce n'est pas l'original sur un bon PC Windows (voir plus bas), mais c'est la mesure de ce que le fork a apporté sur cette machine.

## Deux vitesses, deux limites

Un moteur fait deux choses différentes, qui ne butent pas sur la même limite.

- **La lecture de la question** (« lecture », en jetons par seconde). Tous les mots de la question passent ensemble dans le modèle. C'est un travail de calcul pur : comme une usine qui reçoit un camion entier de pièces, elle va aussi vite que ses machines. La limite est la puissance de calcul du GPU, et l'art est de bien l'occuper.
- **L'écriture de la réponse** (« écriture »). Le modèle écrit un mot à la fois, et pour chaque mot il doit relire **tous** ses poids dans la mémoire. C'est comme relire tout un dictionnaire pour écrire chaque mot : on va aussi vite qu'on tourne les pages. La limite est la vitesse de la mémoire.

Le plafond de la mémoire se calcule. La sonde Metal du portage a mesuré que le GPU du Mac mini lit au plus **254 à 260 Go/s**. Qwen3-4B en Q4_K_M pèse **2,50 Go** : il ne peut donc pas écrire plus d'environ **100 à 104 mots par seconde**, quel que soit le moteur.

| Qwen3-4B, après 512 tokens | Écriture | Part du plafond de la mémoire |
|---|---|---|
| MLX (fichier de 2,26 Go, plafond environ 112 à 115) | 106 mots/s | environ 93 % |
| llama.cpp (2,50 Go) | 92 mots/s | environ 89 % |
| Gulliver (2,50 Go) | 71 mots/s | environ 69 % |

Les deux autres moteurs tournent donc presque aussi vite que la mémoire le permet. **Gulliver laisse environ 30 % de côté** : c'est la marge à gagner à l'écriture.

## Les mesures de vitesse

Jetons par seconde, deux essais en alternance (moyenne). Gulliver avec le réglage du service (mémoire de conversation en 8 bits), llama.cpp avec ses réglages par défaut, tous deux sur le GPU, comme MLX ; l'Albireo d'origine sur le processeur. Entre parenthèses, l'écart à Gulliver : **+** quand le moteur est plus rapide que Gulliver, **−** quand il est plus lent.

### Le modèle du service, Qwen3-VL 4B Thinking (Q4_K_M)

| Question | Lecture, Gulliver | llama.cpp | MLX | Albireo d'origine |
|---|---|---|---|---|
| 512 tokens | 2 153 | 2 590 (+20 %) | 2 930 (+36 %) | 19,2 (−99 %) |
| 4 096 tokens | 1 461 | 2 063 (+41 %) | 3 055 (+109 %) | 16,1 (−99 %) |
| 16 384 tokens (environ 40 pages) | 535 | 1 209 (+126 %) | 2 074 (+288 %) | non mesuré |

| Question | Écriture, Gulliver | llama.cpp | MLX | Albireo d'origine |
|---|---|---|---|---|
| 512 tokens | 70,7 | 92,2 (+30 %) | 106 (+50 %) | 21,4 (−70 %) |
| 4 096 tokens | 58,6 | 78,1 (+33 %) | 88,4 (+51 %) | 12,1 (−79 %) |
| 16 384 tokens | 32,0 | 50,7 (+58 %) | 56,4 (+76 %) | non mesuré |

### Les autres modèles, en résumé

| Modèle | Lecture : écart de llama.cpp / de MLX | Écriture : écart de llama.cpp / de MLX |
|---|---|---|
| Qwen3-4B Q4_K_M | +19 à +128 % / +32 à +287 % | +30 à +58 % / +50 à +76 % |
| Qwen3-VL 2B Q4_K_M | +22 à +116 % / +45 à +281 % | +33 à +62 % / +56 à +79 % |
| Gemma 3 4B Q4_K_M | +36 à +127 % / +40 à +173 % | +29 à +39 % / +50 à +59 % |
| LFM2.5-1.2B Q8_0 | +58 à +97 % / +73 à +201 % | +8 à +37 % / +13 à +18 % |
| Qwen3-30B-A3B Q4_K_M (mélange d'experts) | +133 à +174 % / +171 à +460 % | +66 à +84 % / +85 à +129 % |

Chaque plage va de la question la plus courte (512 tokens) à la plus longue (16 384), ou du plus petit écart au plus grand. Le mélange d'experts est le point le plus faible de Gulliver.

### Les réglages essayés

- **Mémoire de conversation (« clés et valeurs ») en 8 bits ou en demi-précision** : pour Gulliver, presque aucune différence sur le GPU ; la demi-précision va de 0 à 5 % plus vite. Pour llama.cpp, les 8 bits écrivent un peu moins vite sur les questions courtes et un peu plus vite sur les longues.
- **Un piège trouvé** : sur le mélange d'experts (Qwen3-30B), Gulliver en demi-précision lit **74 à 84 % moins vite** qu'en 8 bits. Son contrôle du GPU, qui compare chaque passe à celle du processeur avant de lui confier le travail, trouve des écarts de 1,2 à 4 % et renvoie tout le calcul au processeur. En 8 bits, le réglage du service, le contrôle passe. À regarder : le seuil du contrôle, ou l'origine de ces écarts.

## D'où viennent les écarts

### La lecture : l'attention, et le calcul lui-même

L'écart de lecture grandit avec la longueur de la question : de +20 % à 512 tokens à +126 % (llama.cpp) et +288 % (MLX) à 16 384, sur le modèle du service. C'est la signature de l'**attention**, l'étape où chaque mot de la question regarde tous les mots qui le précèdent. Son coût grandit comme le carré de la longueur : deux fois plus de mots, quatre fois plus de travail. Elle finit par dominer tout le reste.

- Les trois moteurs font ce calcul **d'un seul tenant** (« attention fusionnée »), avec des entrées en demi-précision et des sommes en float32. Une première version de ce document disait l'attention de Gulliver « en float32 » : c'était faux, son noyau `attention_mtile` (Gulliver 4.11.0) charge déjà ses entrées en demi-précision.
- L'écart tient à **l'organisation du noyau** (lecture du code, à confirmer par la mesure) : Gulliver avance par pas de 32 positions avec 4 à 5 attentes entre les fils du GPU à chaque pas ; ses scores font un aller-retour par la mémoire partagée pour le softmax, ligne par ligne ; et ses tuiles sont petites (8 mots de la question pour Qwen3-4B), si bien que la mémoire de conversation est relue des milliers de fois. MLX garde ses scores dans les registres, la mémoire la plus rapide du GPU. C'est comme un cuisinier qui reposerait chaque ingrédient dans le placard entre deux gestes, quand l'autre garde tout sur le plan de travail.

Même sur les questions courtes, MLX garde +32 à +73 % d'avance. **La lecture de son code (MLX 0.32.4) en donne la raison principale** : sur un M5 avec macOS 26.2 ou plus, il fait ses calculs de matrices sur les **accélérateurs neuronaux** de la puce (« NAX » dans son code : des circuits de calcul de matrices dans chaque cœur du GPU, accessibles par la bibliothèque `MetalPerformancePrimitives` de Metal 4). Il s'en sert pour les produits de matrices, les poids compressés en 4 bits, les mélanges d'experts, l'attention et la couche delta de Qwen 3.5. Gulliver n'utilise pas encore ces circuits : c'est comme avoir un robot ménager dans le placard et tout faire au fouet. C'est la piste V5, désormais la première à essayer.

### L'écriture : 30 % sous le plafond de la mémoire

À l'écriture, Gulliver va à environ 69 % du plafond de la mémoire, llama.cpp à 89 %, MLX à 93 %. La sonde Metal a montré que le noyau qui lit les poids Q4_K atteint seul 84 à 86 % du plafond : la perte n'est donc pas surtout dans la lecture des poids, mais **autour** d'elle. Pistes, **non vérifiées** à ce jour :

- le temps de chaque mot ne se résume pas aux poids : normes, attention, choix du mot, et le dialogue entre le processeur et le GPU à chaque mot (un mot en prend environ 14 ms) ;
- l'attention de l'écriture relit la mémoire de conversation en 8 bits et doit la « déballer », d'où l'écart qui grandit avec la longueur ;
- llama.cpp et MLX enchaînent leurs noyaux en une seule commande au GPU par mot, avec moins d'attentes.

Piste : mesurer une étape d'écriture noyau par noyau (capture Metal), pour savoir où passent ces 30 %, avant de changer quoi que ce soit (V2).

### Le mélange d'experts : les produits groupés

Sur Qwen3-30B-A3B, l'écart est le plus grand (lecture +133 à +460 %, écriture +66 à +129 %). Dans un mélange d'experts, chaque mot n'active que 8 experts sur 128 : il faut trier les mots par expert et faire beaucoup de petits produits. llama.cpp et MLX ont des noyaux mûrs pour ça ; le noyau `mm_id` de Gulliver est passé en demi-précision en 6.8.0, mais reste loin derrière (V3).

### L'Albireo d'origine : le même code, sans accélération

L'original compile tel quel sur Mac, mais il n'a pour accélérateurs que CUDA et OpenVINO, absents ici : il tourne sur le processeur seul. Ses calculs rapides sont écrits pour les processeurs Intel et AMD (AVX2) ; sur la puce Apple, il prend sa version « de secours », sans instructions spéciales. D'où ses 16 à 48 jetons/s en lecture. **Ce n'est pas l'original sur un bon PC Windows**, qui irait bien plus vite : c'est l'original sur ce Mac, et donc la mesure de ce que le portage a apporté ici. Il ne lit pas les familles que seul le fork a ajoutées (LFM2, Gemma 3), et ses mesures s'arrêtent à 4 096 tokens : au-delà, une seule prendrait plus d'un quart d'heure.

### MLX : un autre fichier, et un autre moteur

MLX ne lit pas les fichiers GGUF : il a son propre format, et chaque modèle a sa version MLX (4 bits, ou 8 bits pour LFM2). Il est rapide à la fois parce que ses noyaux sont très bien écrits pour la puce Apple, et parce que ses fichiers sont un peu plus petits (2,26 Go contre 2,50 pour Qwen3-4B). Une mise en garde : jusqu'au matin du 21 novembre, nos mesures utilisaient MLX 0.29.3 (le Python 3.9 du Mac ne permettait pas mieux), qui lisait 3,3 fois moins vite ; MLX 0.32.4 tourne sur un Python récent de Homebrew.

## La justesse

> **Contre le modèle d'origine (depuis Gulliver 6.31.1)** : `tools/justesse_reference.py` compare Gulliver au modèle publié par ses auteurs sur Hugging Face, calculé en pleine précision (float32) par PyTorch sur le GPU du Mac. Qwen3-VL 4B Thinking, 20 morceaux de 512 tokens du texte de mesure, 22 novembre : origine 13,532 ; Gulliver (Q4_K_M) 13,802 sur le processeur, 13,802 sur le GPU ; llama.cpp (même fichier) 13,811. Gulliver fait le même premier choix que l'origine pour 89,8 % des positions, et découpe le texte exactement comme elle. L'écart de 2 % est donc celui de la compression en 4 bits, que llama.cpp paie autant : le moteur n'y ajoute rien.

> **Correction du 22 novembre 2026** : dans les tableaux de justesse de ce document et des mesures jusqu'au 22 novembre, la colonne « Gulliver, GPU » a en fait été calculée **sur le processeur** : une passe du GPU ne rend au plus que 8 lignes de logits, et l'outil (`perplexity_runtime`), qui en demandait des milliers, retombait sur le processeur sans le dire. Ses chiffres restent justes, mais pour le processeur. Depuis Gulliver 6.29.1, l'outil passe sur le GPU par paquets de 8 tokens et le dit ; le GPU y donne les mêmes perplexités que le processeur à quelques dix-millièmes près (Qwen2.5-Coder 1,5B : 12,5959 contre 12,5970 ; Ministral 3 8B : 5,8183 contre 5,8187).

Aller vite ne sert à rien si le calcul est faux. On mesure la **perplexité** : à quel point le modèle est « surpris » par un vrai texte, ici dix épisodes du blog du portage, en français, en 8 morceaux de 512 tokens, comme le fait l'outil `llama-perplexity` de llama.cpp (seule la seconde moitié de chaque morceau est notée). Plus elle est basse, mieux le modèle prévoit le texte. **Deux moteurs justes donnent la même perplexité sur le même fichier.**

| Modèle | Gulliver, GPU | Gulliver, processeur | llama.cpp, GPU | Albireo d'origine | MLX (son fichier) |
|---|---|---|---|---|---|
| Qwen3-4B Q4_K_M | 17,705 | 17,703 (−0,01 %) | 17,709 (+0,02 %) | 17,713 (+0,05 %) | 17,172 (−3,01 %) |
| Qwen3-4B Q8_0 (référence) | 16,515 | 16,513 (−0,01 %) | 16,510 (−0,03 %) | 16,506 (−0,05 %) | — |
| Qwen3-VL 4B Thinking (service) | 15,365 | 15,362 (−0,01 %) | 15,379 (+0,10 %) | 15,357 (−0,05 %) | 16,778 (+9,20 %) |
| Qwen3-VL 2B | 18,671 | 18,671 (±0,00 %) | 18,666 (−0,03 %) | 18,674 (+0,02 %) | 19,754 (+5,80 %) |
| Gemma 3 4B | 21,912 | 21,887 (−0,11 %) | 21,836 (−0,35 %) | ne lit pas ce modèle | 22,706 (+3,62 %) |
| LFM2.5-1.2B Q8_0 | 22,414 | 22,441 (+0,12 %) | 22,428 (+0,06 %) | ne lit pas ce modèle | 22,449 (+0,15 %) |
| Qwen3-30B-A3B (mélange d'experts) | 10,938 | 10,902 (−0,34 %) | 10,926 (−0,12 %) | 10,963 (+0,23 %) | 11,549 (+5,58 %) |

- **Gulliver, llama.cpp et l'Albireo d'origine calculent la même chose** : sur un même fichier, leurs écarts (0,35 % au plus) sont au moins vingt fois plus petits que l'incertitude de la mesure (environ ±1, ±0,7 pour le mélange d'experts).
- **Les fichiers de MLX ne sont pas toujours meilleurs.** Sur Qwen3-4B, le sien prévoit mieux le texte que le Q4_K_M (17,17 contre 17,71, la référence 8 bits étant à 16,51) ; sur les autres, il fait moins bien, jusqu'à +9 % sur le modèle du service. Une partie de la vitesse de MLX se paie donc en justesse sur ces modèles-là. Une correction de ce document : sa première version, écrite avec le seul Qwen3-4B, disait le format de MLX « à la fois plus petit et plus juste ». Ce n'est vrai que pour ce modèle.

## Depuis ces mesures

- **Gulliver 6.17.0** garde les poids développés en demi-précision d'une passe de lecture à l'autre, au lieu de les redévelopper à chaque passe : la lecture d'une question de 512 tokens passe de 2 060-2 159 à **2 593-2 708 jetons/s** sur le modèle du service, **devant llama.cpp** (2 590), encore derrière MLX (2 930). À 4 096 tokens, le gain est de 1 % : l'attention domine (V1).
- **Gulliver 6.18.0** fait l'attention de la lecture sur les accélérateurs neuronaux du M5 (Metal 4, organisation reprise de MLX) : sur le modèle du service, 4 096 tokens passent de 1 467 à **2 100-2 128 jetons/s** (devant llama.cpp, 2 063), 16 384 tokens de 524 à **984-1 021** (llama.cpp 1 209, MLX 2 074) ; en 6.18.1, avec 128 lignes de requête par tuile, **2 186-2 280** et **1 093-1 255**, à égalité avec llama.cpp sur les longues questions. Justesse identique.
- **Gulliver 6.19.0** réécrit l'attention de l'écriture (32 positions à la fois, lectures groupées) : sur le modèle du service, l'écriture passe de 70,7 à **78,4 jetons/s** après 512 tokens, de 58,3 à **66** après 4 096, de 28-31 à **41-42** après 16 384 (llama.cpp : 92, 78, 51 ; MLX : 106, 88, 56). Un profil par noyau montre ce qui reste : les produits par les poids, environ 75 % d'un pas.
- Une sonde a montré que les produits de matrices de Gulliver (par MPS) passent **déjà** par les accélérateurs neuronaux du M5 (31,6 Tflop/s) : l'avance de MLX en lecture tient donc surtout à son attention et à ce qui entoure les produits, pas aux produits eux-mêmes.

### Après la sieste du 21 novembre (Gulliver 6.19.2, mesure de 17 h 50)

Mêmes mesures que plus haut, deux essais en alternance, sans l'Albireo d'origine (ses chiffres ne bougent pas). Charge du Mac : 4 à 9 pendant la mesure. Écart à Gulliver entre parenthèses.

| Modèle | Question | Lecture : Gulliver | llama.cpp | MLX | Écriture : Gulliver | llama.cpp | MLX |
|---|---|---|---|---|---|---|---|
| Qwen3-VL 4B Thinking (service) | 512 | **2 744** | 2 590 (−6 %) | 2 901 (+6 %) | 82,1 | 92,1 (+12 %) | 106 (+29 %) |
| Qwen3-VL 4B Thinking (service) | 4 096 | **2 263** | 2 046 (−10 %) | 2 917 (+29 %) | 69,2 | 77,9 (+13 %) | 88,3 (+28 %) |
| Qwen3-VL 4B Thinking (service) | 16 384 | **1 208** | 1 183 (−2 %) | 2 036 (+69 %) | 44,0 | 50,5 (+15 %) | 56,2 (+28 %) |
| Qwen3-VL 2B | 4 096 | **5 457** | 4 896 (−10 %) | 7 572 (+39 %) | 131 | 142 (+9 %) | 168 (+28 %) |
| Qwen3-VL 2B | 16 384 | **3 111** | 2 911 (−6 %) | 5 018 (+61 %) | **84,7** | 81,5 (−4 %) | 90,5 (+7 %) |
| LFM2.5-1.2B Q8_0 | 4 096 | **8 567** | 8 331 (−3 %) | 11 590 (+35 %) | 187 | 188 (+1 %) | 189 (+1 %) |
| Gemma 3 4B | 4 096 | 1 731 | 2 757 (+59 %) | 3 207 (+85 %) | 69,0 | 87,2 (+26 %) | 101 (+46 %) |
| Qwen3-30B-A3B (mélange d'experts) | 4 096 | 870 | 1 564 (+80 %) | 2 769 (+218 %) | 65,7 | 81,3 (+24 %) | 90,3 (+38 %) |

En une phrase : **Gulliver lit désormais plus vite que llama.cpp** sur les modèles Qwen et sur LFM2 aux longues questions, et l'écart d'écriture avec llama.cpp est passé d'environ +30 % à +12 % ; MLX reste devant, et Gulliver reste loin sur Gemma 3 (têtes de 256 valeurs, que les nouveaux noyaux ne prennent pas encore) et sur le mélange d'experts (V3). Tableau complet : page « Mesures de la semaine ».

### Plusieurs mots par passe (Gulliver 6.22.0)

Écrire, c'est une passe par mot, et chaque passe relit tous les poids du modèle : c'est la mémoire qui fixe la cadence, comme un livreur qui ferait l'aller-retour à l'entrepôt pour chaque colis. Si l'on pouvait vérifier plusieurs mots d'une seule passe, le même aller-retour servirait plusieurs fois. Deux changements le permettent :

- **Les passes de plusieurs mots sur les accélérateurs du M5** (`mv_nax`). Jusque-là, une passe de 4 mots coûtait 2,7 fois une passe d'un mot : le GPU faisait une multiplication par poids et par mot sur ses unités ordinaires, et le calcul, plus que la mémoire, fixait le temps. Désormais chaque poids est développé une fois, et les multiplications passent par les unités matricielles. Une passe de 8 mots ne coûte plus que 1,37 fois une passe d'un mot. Plusieurs réponses à la fois en profitent directement : 4 réponses passent de 123 à **239 jetons/s** au total, 8 de 130 à **465**.
- **Les brouillons** (repris de l'Albireo d'origine 1.0.27) : quand les derniers mots écrits figurent déjà dans la conversation, le moteur propose leur suite, et le modèle vérifie jusqu'à 7 mots d'un coup. Sur le modèle du service, en choix glouton :

| Tâche | Sans brouillon | Avec (7 mots) |
|---|---|---|
| Recopier un texte | 78,5 | **245** (×3,1) |
| Répondre à une question sur un document | 76,6 | **96,3** (+26 %) |
| Écrire du code | 79,2 | **85,7** (+9 %) |
| Résumer un document | 76,3 | **82,5** (+8 %) |
| Réponse libre | 79,3 | 80,0 (+1 %) |

Le texte écrit est le même avec et sans brouillon sur quatre tâches sur cinq ; sur la réponse libre, il diverge au 2 335e caractère sur 3 586, à un endroit où deux mots étaient presque à égalité : les sommes d'une passe de plusieurs mots ne se font pas tout à fait dans le même ordre. La perplexité calculée par passes de 8 mots (15,372) est celle d'un mot à la fois (15,368), à l'incertitude près (±0,95).

Les tableaux d'écriture plus haut sont mesurés **sans** brouillon, pour Gulliver comme pour llama.cpp et MLX, qui savent aussi en faire (llama.cpp par `llama-lookup` ou un petit modèle, MLX par un petit modèle) mais pas dans leur réglage par défaut : la comparaison reste à faire à armes égales. Reste aussi à faire passer les mélanges d'experts par le même chemin : Qwen3-30B-A3B gagne 6 % sur une question sur un document mais perd 2,5 % en réponse libre.

### Plusieurs personnes à la fois (Gulliver 6.34.0)

La mesure « comme un utilisateur » (6.30.0) envoie trois documents de 4 000 tokens à la fois : chacun recevait son premier mot après 6 s environ, deux fois plus tard que chez llama.cpp (3,2 s en moyenne). La cause tenait en un réglage de l'original : tant qu'une réponse s'écrit, une passe ne lisait que 64 tokens de prompts, au lieu de 512. C'est comme un guichet qui, dès qu'un client signe, ne traiterait plus que deux lignes du dossier suivant à chaque tour : le dossier traîne, et le client qui signe attend lui aussi. Avec 512 tokens par passe, et le prompt le plus court servi d'abord (Qwen3-VL 4B, GPU, mesures alternées) :

| Situation | Avant | 6.34.0 |
|---|---|---|
| Une discussion écrit pendant qu'un document de 8 000 tokens arrive | 19 jetons/s ; premier mot du document après 11,4 s | **31** jetons/s ; **4,8 à 5,1 s** |
| Trois documents de 4 000 tokens ensemble, premier mot | 6,0 s en moyenne, 6,5 s au pire | **4,2 s** en moyenne (le premier en 2,0 s), 6,3 s au pire |

Llama.cpp reste devant sur la seconde ligne (3,2 s) : il lit chaque document un peu plus vite. Avec les noyaux de la nuit (6.40.0, mesure du 23 novembre à 0 h 15, deux tours), l'attente moyenne descend à **3,8-3,9 s** (1,8-1,9 s pour le premier servi, 5,7-6,1 s pour le dernier). À comparer de nouveau dans la mesure de la semaine.

### Les modèles en Q8_0 sur le GPU (Gulliver 6.34.0)

Depuis la 6.32.0, les modèles denses compressés en Q8_0 (8 bits par poids, plus fidèles que Q4_K mais deux fois plus lourds) calculent sur le GPU. Mesure du 22 novembre au soir (`bench_runtime`, question de 512 tokens, 64 mots écrits, mémoire de conversation en 8 bits ; deux tours en alternance avec llama.cpp, `llama-bench -fa 1 -ctk q8_0 -ctv q8_0` ; charge 4,4 à 6,6) :

| Modèle (Q8_0) | Lecture, Gulliver | Lecture, llama.cpp | Écriture, Gulliver | Écriture, llama.cpp | Gulliver sur le processeur (18 fils) |
|---|---|---|---|---|---|
| Qwen3-4B | 2 755 à 2 896 | 2 750 | 58,5 | 57,7 à 58,7 | lecture 168 à 188, écriture 42 à 46 |
| Ministral 3 3B | 3 359 à 3 364 | 3 198 à 3 243 | 69,5 | 65,3 à 66,4 | lecture 197 à 217, écriture 46 à 52 |

En Q8_0, Gulliver fait jeu égal avec llama.cpp (Qwen3-4B) ou passe devant de 4 à 5 % (Ministral 3 3B), en lecture comme en écriture. L'écart d'écriture qui reste tient donc aux formats en 4 et 6 bits (Q4_K, Q6_K), ceux des modèles du service : c'est là que porte V2.

### L'écriture du modèle du service, réglage contre réglage (Gulliver 6.35.0)

La mesure de la semaine compare Gulliver, mémoire de conversation en 8 bits (le réglage du service), à llama.cpp dans son réglage par défaut, en demi-précision. À réglage égal (22 novembre au soir, `bench_runtime` et `llama-bench -fa 1`, question de 512 tokens, deux tours en alternance) :

| Qwen3-VL 4B Thinking Q4_K_M | Gulliver | llama.cpp |
|---|---|---|
| Lecture, mémoire en 8 bits | 2 748 à 2 900 | 2 523 à 2 529 |
| Écriture, mémoire en 8 bits | 89,7 à 89,8 | 87,9 à 88,2 |
| Lecture, mémoire en demi-précision | 2 860 à 2 893 | 2 569 à 2 595 |
| Écriture, mémoire en demi-précision | 90,8 à 90,9 (90,7 de moyenne en 6.35.0, mesuré à part) | 94,5 à 94,8 |

En 8 bits, Gulliver devance llama.cpp en lecture (+9 à +15 %) et en écriture (+2 %). En demi-précision, il lit plus vite mais écrit encore 4 % moins vite : son GPU passe 10,45 ms par mot, quand llama.cpp boucle tout le mot en 10,57 ms. La 6.35.0 gagne 1 % en envoyant la première couche au GPU sans attendre l'écriture des autres ; quatre autres essais de la nuit, plus lents, ont été écartés (détail dans les notes pour l'auteur, changement 48).

### La lecture, des conversions en moins (Gulliver 6.36.0)

Avant chaque produit, la lecture d'une question convertit son entrée en demi-précision, le format que le GPU multiplie le plus vite. Les requêtes, les clés et les valeurs d'une couche lisent la même entrée, convertie jusqu'ici trois fois ; la porte et la montée, deux fois. C'est comme photocopier trois fois la même page pour trois lecteurs assis à la même table. Une seule conversion sert désormais à tous, et l'activation de la porte s'écrit directement en demi-précision. Modèle du service (trois tours en alternance) : 512 tokens lus à **2 920-3 075** jetons/s au lieu de 2 790-2 853 (+5,5 %), 4 096 tokens à **2 384-2 409** au lieu de 2 341-2 355 (+2,2 %). À 16 384 tokens, rien ne change : l'attention y prend l'essentiel du temps, et c'est là que MLX garde son avance.

### Ce que la nuit du 22 novembre a appris sur l'attention

Sur les longues questions, l'écart avec MLX tient à l'attention. Seule, celle de MLX passe 19,1 ms par couche pour 8 192 tokens (près de 29 Tflop/s), celle de Gulliver environ 52 (10,6 Tflop/s). Les deux noyaux sont bâtis pareil (tuiles de 64 lignes, pas de 32 positions, quatre simdgroups, produits par les accélérateurs). Une différence mesurée : celui de Gulliver manque de registres et en range 272 octets en mémoire, au cœur de sa boucle, celui de MLX 128 (`tools/gpu_debordements.sh`). Six réglages simples ont été essayés et mesurés ; tous allaient moins vite (journal du 22 novembre). La suite demande une refonte du noyau, vérifiée trace à l'appui. Même constat pour le mélange d'experts à 512 tokens : son produit groupé prend 81 % du temps, et trois réglages simples n'y ont rien gagné.

### L'attention des longues questions, à la façon de MLX (Gulliver 6.37.0)

La même nuit, l'attention a été réécrite d'après celle de MLX (licence MIT). À chaque couche, les clés et valeurs de la question sont d'abord rangées à la suite, en demi-précision, comme les fiches d'un classeur remises dans l'ordre avant la lecture. Ensuite, chaque groupe de calcul du GPU les lit directement, en restant au même pas que ses trois voisins, pour que ce qu'un groupe vient de lire serve aussi aux autres. Deux détails de MLX ont fait la différence : dérouler entièrement les petites boucles, et cette halte commune au milieu du calcul. L'attention seule passe de 52 à 21 ms par couche à 8 192 tokens (MLX : 19). Modèle du service, en alternance : 4 096 tokens lus à **2 493-2 614** jetons/s (2 223-2 334 avant), 16 384 tokens à **1 534-1 571** (996-1 148), désormais devant llama.cpp (1 205) ; MLX reste devant (2 076). Justesse inchangée.

En 6.41.0, la même attention couvre les têtes de 256 valeurs, sans fenêtre (Qwen 3.5, couches globales de Gemma 3) : deux groupes de calcul s'y partagent les dimensions, comme dans MLX. Qwen3.5-4B lit 4 096 tokens 5 % plus vite et 16 384 tokens 15 % plus vite (1 391-1 397 jetons/s). En 6.42.0, elle prend aussi les couches à fenêtre glissante : Gemma 3 4B +7 % à 4 096 tokens.

### Le mélange d'experts, même leçon (Gulliver 6.38.0)

Le produit groupé des experts, qui faisait 81 % de la lecture d'une question sur Qwen3-VL 30B-A3B, déroule désormais entièrement ses petites boucles, comme l'attention de MLX. Sans rien changer aux calculs, ce modèle lit 512 tokens à **1 452-1 466** jetons/s au lieu de 1 168-1 194 (+23 %), et 4 096 tokens à **1 708-1 795** au lieu de 1 548-1 639 (+10 %), devant llama.cpp (1 345-1 516). À 512 tokens, llama.cpp reste devant (1 835-1 950). En 6.40.0, le même produit lit ses entrées par morceaux de 16 colonnes au lieu de 64, ce qui laisse tourner plus de calculs à la fois : **1 695-1 701** jetons/s à 512 tokens (+19 % de plus), LFM2.5-8B-A1B +13 %, Qwen3.6-35B-A3B +6 %.

### Le modèle de l'humain, Ministral 3 8B (Gulliver 6.38.0)

Mesure du 22 novembre à 23 h 35, deux tours en alternance avec llama.cpp (`llama-bench -fa 1 -ctk q8_0 -ctv q8_0`), mémoire de conversation en 8 bits, charge 2 à 6 :

| Ministral 3 8B Q4_K_M | Gulliver | llama.cpp |
|---|---|---|
| Lecture, 512 tokens | 1 008 à 1 309 | 1 073 à 1 201 |
| Lecture, 4 096 tokens | **1 217 à 1 325** | 954 à 1 011 |
| Écriture (128 mots) | **49,9 à 50,4** | 47,2 |

Gulliver lit 25 à 30 % plus vite les longues questions et écrit 6 % plus vite ; sur les questions courtes, les deux se valent.

### L'écriture du modèle à experts rattrape llama.cpp (Gulliver 6.43.0 et 6.44.0)

Le 23 novembre au matin, Qwen3-VL 30B-A3B écrivait 8 % moins vite que llama.cpp. Remesuré à format égal de la mémoire de conversation, l'écart n'existait qu'en demi-précision (Gulliver 82, llama.cpp 90) ; en 8 bits, les deux faisaient jeu égal (81 contre 77 à 81). La trace « Metal System Trace » d'un pas a désigné trois noyaux qui attendaient plus qu'ils ne calculaient :

- la descente des experts (768 colonnes) : un groupe de 32 fils avait trop peu à lire ; deux lignes par groupe (6.43.0, +1,6 %) ;
- l'attention de l'écriture : avec quatre têtes de clés et une conversation courte, 16 groupes de calcul seulement pour tout le GPU ; les têtes de requête se partagent entre plusieurs groupes tant qu'il y en a moins de 64 (6.44.0, +3 %) ;
- le routeur des experts : 64 additions à la chaîne par fil pour lire 1 Mo ; quatre valeurs à la fois et quatre sommes en parallèle (6.44.0, +4 %).

| Qwen3-VL 30B-A3B, écriture après 512 tokens (mémoire en 8 bits) | Tokens/s |
|---|---|
| Gulliver 6.42.2 | 82,8 à 85,6 |
| Gulliver 6.44.0 | **90,6 à 91,7** |
| llama.cpp, demi-précision / 8 bits | 89,5 à 92 / 77 à 81 |

Mesures alternées, trois tours, charge 4 à 7 (un autre projet tournait). Les deux changements de la 6.44.0 donnent aussi +3,5 % à Qwen3.6-11B-A3B et +4 % à LFM2.5-8B-A1B. La justesse est inchangée (perplexité token par token du 30B 10,9345 contre 10,9347 ; juge de référence du 4B identique).

### Ce que l'avance de MLX à l'écriture doit au format (23 novembre)

Écrire, c'est relire tous les poids à chaque mot. Sur Qwen3-VL 4B Thinking, les deux fichiers ne pèsent pas pareil :

| Qwen3-VL 4B | Lu par mot | Écriture (tokens/s) | Débit tiré de la mémoire |
|---|---|---|---|
| Gulliver 6.44.0 (GGUF Q4_K_M) | 2,49 Go | 88 | 219 Go/s |
| llama.cpp (même fichier) | 2,49 Go | 92 | 229 Go/s |
| MLX (son fichier 4 bits, groupes de 64) | 2,26 Go | 106 | 240 Go/s |

Le Q4_K_M garde 0,73 Go de poids en 6 bits (la sortie, et la moitié des valeurs et des descentes) ; le fichier de MLX met tout en 4 bits, vision à part. Sur les 20 % d'avance de MLX, environ 10 % tiennent donc au fichier plus léger, qui est aussi moins juste (perplexité 16,78 contre 15,36 à 15,38 pour le GGUF, mesure de la semaine du 22 novembre), et environ 10 % à l'efficacité (240 Go/s contre 219, pour un plafond d'environ 254). C'est cette seconde moitié que le chantier peut gagner sans rien perdre en justesse ; llama.cpp, sur le même fichier, est à mi-chemin.

### Les modèles arrivés le 23 novembre (Gulliver 6.42.0)

L'agent du lundi à 1 h a installé 18 nouveaux modèles du catalogue (empreintes vérifiées). Passés au banc dans la foulée (`bench_runtime`, 512 tokens lus, mémoire de conversation en 8 bits) : **tous calculent sur le GPU**, sauf Qwen2.5-0.5B (déjà connu : des largeurs qui ne sont pas des multiples de 256). Contre llama.cpp, sur cinq d'entre eux (un tour, charge 2 à 8 ; Granite et EuroLLM remesurés sur deux tours en alternance, charge 3 à 4,6) :

| Modèle | Lecture, Gulliver | Lecture, llama.cpp | Écriture, Gulliver | Écriture, llama.cpp |
|---|---|---|---|---|
| Phi-4-mini | 3 251 | 2 794 | 90,9 | 89,8 |
| DeepSeek-R1-Distill-Llama 8B | 1 343 | 1 168 | 53,0 | 53,5 |
| Granite 4.2 8B | 1 222-1 365 | 1 112-1 212 | 48,5-48,8 | 48,0 |
| EuroLLM 9B | 950-1 216 | 980-1 036 | 46,4-46,7 | 46,0-46,3 |
| Mistral Small 3.2 24B | 428-467 (au calme) | 378 | 19,4 | 19,0 |

La mesure de la semaine (lundi 8 h) les reprendra tous, en alternance et au calme.

## Pour que Gulliver soit le plus rapide

Le chantier « Vitesse » de la feuille de route, dans l'ordre du gain attendu (deux pistes au même but sont essayées toutes les deux, mesurées, et la meilleure est gardée) :

1. **V1, l'attention des questions en demi-précision, d'un seul tenant, sur le GPU** : les longues questions, où l'écart est le plus grand. *Fait pour les têtes de 64 et 128 valeurs (6.37.0) ; reste les têtes de 256 et 512 valeurs et les fenêtres glissantes.*
2. **V2, l'étape d'écriture mesurée noyau par noyau**, pour aller chercher les 30 % qui manquent sous le plafond de la mémoire. *Mesurée le 22 novembre : le GPU passe 10,45 ms par mot, les produits par les poids en font 82 % à environ 85 % du débit de la mémoire ; avec la mémoire de conversation en 8 bits, Gulliver écrit déjà plus vite que llama.cpp.*
3. **V3, les mélanges d'experts**, et le contrôle du GPU qui les renvoie au processeur en demi-précision. *Produit groupé +23 % à 512 tokens (6.38.0) ; llama.cpp reste devant sur les questions courtes (1 835-1 950 contre 1 452-1 466).*
4. **V4, un format de poids plus compact** : à juger sur la vitesse et sur la perplexité, modèle par modèle, puisque celui de MLX n'est pas toujours meilleur.
5. **V5 ou V6, pour la lecture** : les accélérateurs neuronaux du M5 par Metal 4, ou le Neural Engine.
6. **V7 ou V8, pour l'écriture** : le décodage spéculatif (un petit modèle propose plusieurs mots, le gros les vérifie d'un coup) ou la devinette par répétition. La devinette (V8) est faite en 6.22.0 (ci-dessus) ; reste le petit modèle (V7), à comparer.
7. **V9, une seule commande au GPU par mot**, et **V10, lire mistral.rs**, en plus de MLX et llama.cpp.

Chaque changement sera mesuré en alternance contre la version d'avant, et sa justesse vérifiée par la perplexité, avant d'être gardé.

## Pour les curieux : refaire les mesures

| Mesure | Commande |
|---|---|
| La mesure de la semaine, tous les modèles de Gulliver | `bash tools/bench_modeles.sh 2` |
| Comme le lundi (attente d'une machine au repos, page datée) | `bash tools/bench_hebdo.sh` |
| Les mises à jour des modèles, sans rien lancer | `build/macos-gulliver/bin/modeles_semaine build/gulliver-home --essai` |
| Moteurs comparés sur six modèles fixes, vitesse | `bash tools/bench_moteurs.sh 2` |
| Moteurs comparés sur six modèles fixes, justesse | `bash tools/justesse_moteurs.sh` |
| Un seul modèle | `BENCH_ONLY="Gemma" bash …/bench_moteurs.sh 1` |

- Gulliver : `tests/bench_runtime` (vitesse) et `tests/perplexity_runtime` (justesse), du build `build/macos-gulliver`.
- llama.cpp : `llama-bench` et `llama-perplexity` de Homebrew, avec `-ngl 99` (tout sur le GPU).
- MLX : `mlx_lm.benchmark` et `tools/perplexity_mlx.py`, dans l'environnement `build/mlx-venv` (Python 3.13 de Homebrew).
- L'Albireo d'origine (mesuré jusqu'au 22 novembre 2026) : son propre `tests/bench_runtime.cpp`, compilé tel quel, et un `perplexity_albireo.cpp` du fork, retirés depuis.
- Les modèles de comparaison (Qwen3-4B en Q4_K_M, en Q8_0, et les versions MLX des six modèles) sont dans `build/bench-moteurs/models/`, téléchargés depuis Hugging Face (`Qwen/Qwen3-4B-GGUF`, empreintes SHA-256 vérifiées ; `mlx-community`).
- Charge du Mac : 1,2 au début des mesures de vitesse, 9,5 à la fin, pendant les mesures de l'original sur le processeur ; les essais alternés restent proches les uns des autres.
- Mesure précédente, avant Gulliver 6.7.0 : « Gulliver contre llama.cpp » (20 novembre), dans la même rubrique.
