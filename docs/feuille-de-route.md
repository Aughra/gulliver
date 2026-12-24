# Feuille de route du fork

Ce qui vient ensuite, dans l'ordre. Écrite le 2026-11-19, le jour où le Mac mini M5 Pro (64 Go) est arrivé. Ce document dit **quoi faire et dans quel ordre** ; l'avancement au jour le jour reste dans [logs/reprise.md](../logs/reprise.md), et le détail de chaque étape dans le journal.

| Partie | Sujet | État |
|---|---|---|
| 1 | Passer sur le Mac mini, mesurer, régler | **fait** (2026-11-19 et jours suivants) |
| 2 | Le reste en attente du Mac mini | vitesse : instruite, aucune piste connue à plus de 2 % ; reste « vider le JavaScript » (analyse du HTML du morceau 13, morceaux 15 et 16) |
| 3 | L'atelier : affiner, alléger et créer des modèles | à faire ; dlib a servi aux premiers essais, sa base est à porter dans Gulliver |
| 4 | Intégrer Temper dans Gulliver : campagnes d'évaluation de sécurité des modèles, interface, pont MCP, rapports | **fait le 2026-12-22 (9.9.1 à 9.16.1)** ; **droits de publication confirmés par l'humain le 2026-12-22** |
| 5 | L'archive de dlib : ce qu'il reste à en tirer sur Mac, et les idées propres à Apple Silicon | **en cours** : X1 fini, X9 avec I5 (l'entraîneur sur le GPU) **clos après l'étape 11**, ×2,82 (544,75 → 1 545 tokens/s) ; le pas de l'attention porté puis éteint par la mesure (9.1.1) ; ordre fixé par l'humain le 2026-12-05 |
| Fil rouge | Rendre Gulliver indépendant de dlib, un morceau à la fin de chaque chantier | **fini** : plus rien de dlib depuis la 6.12.0, dlib retiré le 2026-12-03 |

## Ordre en cours (accepté par l'humain le 2026-12-22)

Le plan mêle cette feuille de route et la comparaison avec le journal de dlib (de septembre à décembre).

| Lot | Étapes, dans l'ordre |
|---|---|
| **A. Finir et protéger** | 1. projecteur sans images (9.5.3) ; 2. Pseudalis : secrets ; 3. Pseudalis : tableaux ; 4. Pseudalis : champs Word et curseur de sensibilité ; 5. relais : blocs de Mistral, question vide ; 6. règle des adresses web tenue par le service (morceau 13 ; l'analyse du HTML reste dans la page). **Fait, 9.5.3 à 9.9.0** |
| **B. Temper** (fait le 2026-12-22) | 7. lire, trier, écrire `docs/temper/plan.md` ; 8. campagnes et onglet ; 9. rapports, puis pont MCP |
| **C. Modèles** | 10. Qwen4 35B A3B, puis **Mistral 5 Nano (`nemochonk`), à essayer le lundi 28 décembre 2026** (demande de l'humain, 2026-12-23), puis Olala ; 11. atelier : garder le meilleur élève (fait, 9.30.0), moyenne des poids essayée sur un affinage entier (gain dans le bruit : éteinte) ; 12. affiner et recharger (R2 à R6 faits, 9.31.0 ; R7, l'adaptateur dans le moteur, après la mesure du lundi 28) ; fine-tuning de Qwen3 4B sur la cyber, l'IA et la ville d'Eux, en cours (`logs/plan-themes.md`) ; 13. alléger (R8 à R13 ; R9 écrit, 9.34.0) |
| **D. Fin du JavaScript** | 14. morceaux 14 (fait, 9.32.0), 15 (fait, 9.33.0) et 16 (16a faite ; 16b et 16c après le lundi 28) |

Mis de côté : R14 et R15 (tokenizer et modèle maison), le second tri des documents, les grilles et sudokus dans l'épreuve. Un bilan avec l'humain est prévu entre les lots A et B.

---

## Fil rouge — Rendre Gulliver indépendant de dlib

Décision de l'humain (2026-11-19) : dépendre de dlib freine les changements. Gulliver en reprend le code **petit à petit, un morceau à la fin de chaque chantier**, pour le faire sien et l'optimiser. On ne reporte rien dans dlib : la copie de Gulliver est la seule qui vit. Pseudalis reste sur dlib pour l'instant ; on s'en occupera plus tard.

### Ce que Gulliver prend à dlib aujourd'hui

Relevé le 2026-11-19 : 10 fichiers d'en-tête, et le moteur n'utilise pas la partie réseaux de neurones de dlib (il a ses propres noyaux).

| Morceau | Fichiers de dlib | Taille |
|---|---|---|
| ~~Bibliothèques d'autres projets~~ | ~~`external/httplib`, sqlite, `external/libpng`, `external/libjpeg`, mbedtls~~ — **copiées telles quelles dans `third_party/` le 2026-11-20 (Gulliver 6.8.1)** | 21 Mo |
| ~~SHA-256~~ | ~~`crypto/sha256.h`~~ — **fait le 2026-11-19 (Gulliver 6.4.1)** : `engine/image_input.cpp` passe par CommonCrypto, comme `host/crypto.cpp` ; test `test_image_input` | 326 lignes |
| ~~Lecture des ZIP, enveloppe de sqlite~~ | ~~`zip/`, `sqlite/`~~ — **fait le 2026-11-20 (Gulliver 6.12.0)** : `host/zip_reader.h` (le lecteur de dlib, décompression et CRC par la zlib de macOS), `host/sqlite_db.h` (l'enveloppe, sur le SQLite de macOS, ouvert en mode « serialized ») | petites |
| ~~Lecture des GGUF~~ | ~~`data_io/gguf_reader.h`, `gguf_dequantize.h`, `gguf_model_spec.h`~~ — **fait le 2026-11-20 (6.12.0)** : `common/gguf_reader.h` (avec `clean_model_name`, seule fonction prise à `gguf_model_spec.h`), `common/gguf_dequantize.h` | 1 411 lignes |
| ~~Tokenizer~~ | ~~`tokenizer/hf_tokenizer.h`~~ — **fait le 2026-11-20 (6.12.0)** : `engine/hf_tokenizer.h`, `engine/hf_unicode.h`, sans la sérialisation de dlib | 1 166 lignes |

### L'ordre, un morceau par fin de chantier

| Ordre | Morceau | Où il va | Remarque |
|---|---|---|---|
| 1 | ~~SHA-256 → CommonCrypto d'Apple~~ **fait (6.4.1)** | `host/`, `engine/` | Le service s'en servait déjà (4.2.0) ; restait l'empreinte des images du moteur |
| 2 | ~~Bibliothèques d'autres projets~~ **fait (6.8.1)** | `third_party/` | aucune ligne changée ; le build de Gulliver ne construit plus dlib (copiées et non déplacées : dlib et Pseudalis s'en servent encore) |
| 3 | ~~Lecture des ZIP, enveloppe de sqlite~~ **fait (6.12.0)** | `host/` | demande de l'humain du 2026-11-20 : les morceaux 3 à 5 faits ensemble |
| 4 | ~~Lecture des GGUF~~ **fait (6.12.0)** | `common/` | optimisations à venir |
| 5 | ~~Tokenizer~~ **fait (6.12.0)** | `engine/` | optimisable ensuite, notamment pour le français |

**Depuis Gulliver 6.12.0 (2026-11-20), Gulliver (service et moteur) ne lit plus rien de dlib** : son build n'a plus de chemin d'inclusion vers dlib, et la liste des en-têtes que lit la compilation n'en contient aucun (`ninja -t deps`). Il vit encore dans le dossier de dlib (`gulliver`). Le code repris garde la licence de dlib (Boost), copiée dans `resources/dlib-license.txt`.

### L'atelier, de la même façon

L'atelier (partie 3) se construit **dans Gulliver**, avec le code d'entraînement de dlib déplacé au fur et à mesure des besoins de chaque phase, puis optimisé. Inclure `dlib/dnn.h` tire 600 fichiers (environ 260 000 lignes, relevé du 2026-11-19), car dlib est très entremêlé : machines à vecteurs de support, traitement d'images, statistiques… dont l'atelier n'a pas besoin. On ne déplace donc pas en bloc : chaque phase reprend ce qu'elle utilise et coupe les inclusions inutiles.

| Phase de l'atelier | Ce qu'elle reprend de dlib (à préciser au début de la phase) |
|---|---|
| A (conversion) | tenseurs et leurs calculs (processeur et Metal, `cuda/tensor_tools`, `metal_dlib`), couches du transformer, import GGUF (`slm_gguf_import_ex`), archives `.dat` |
| B (affinage) | LoRA (`lora_adapter.h`), fonctions d'erreur (`loss.h`), Adam (`solvers.h`), boucle d'entraînement (`trainer.h`), données d'affinage (`finetuning_data.h`) |
| D, E | distillation, apprentissage du tokenizer (`bpe_tokenizer.h`), exemples de préentraînement |

### Le tri : ce qu'on garde, ce qu'on coupe

Premier tri du 2026-11-19, fait en cherchant les noms dans le code de dlib et dans les exemples `slm_*` (import GGUF, LoRA, distillation, Cygnus). Il est **approximatif** : le vrai tri se fait à chaque phase par la compilation (on retire un morceau, ça compile toujours et les tests passent : il était inutile). Par exemple, l'addition des branches résiduelles (`add_prev`) n'a pas été trouvée par la recherche, alors qu'un transformer en a forcément besoin : elle porte sans doute un autre nom (`add_prev1`…).

**On garde :**

| Famille | Ce qu'on garde | À quoi ça sert |
|---|---|---|
| Tenseurs (`cuda/`) | `tensor.h`, `gpu_data`, `tensor_tools`, `cpu_dlib`, `cpu_gguf`, `gguf_blocks`, `operation_mode.h`, backend Metal (`metal_dlib.mm`, `metal_kernels.mm`, `metal_dispatch.h`) | les tableaux de nombres et leurs calculs, processeur et GPU |
| Mécanique des réseaux | `dnn/core.h`, `dnn/network_context.h` | empiler les couches, calculer à l'endroit puis à l'envers |
| Couches (`dnn/layers.h`) | environ 28 sur 65 : `embeddings`, `positional_encodings`, `rms_norm`, `unit_rms_norm`, `rope`, `repeat_heads`, `fc`, `fc_no_bias`, `linear`, `linear_no_bias`, `softmax`, `softmaxm`, `tril`, `tril_mask`, `split_heads_to`, `merge_heads_to`, `multm_prev`, `gelu`, `dropout`, `extract`, `slice`… | les briques d'un modèle de langage |
| Blocs du transformer (`dnn/transformer.h`) | `gqa_attention`, `multihead_attention`, `moe_`, `fused_ffn`, `transformer_block`, `transformer_stack` | Qwen, Gemma, LFM2, Mistral, MoE |
| LoRA | `dnn/lora_adapter.h`, partie fusion de `dnn/visitors.h` (`merge_network_adapters`) | R2 à R5 |
| Fonctions d'erreur (`dnn/loss.h`) | 2 sur 25 : `loss_cross_entropy_per_token`, `loss_distillation_per_token` | apprendre le mot suivant ; distiller (R8) |
| Apprentissage | AdamW (`dnn/solvers.h`), `dnn/trainer.h`, `dnn/lr_scheduler.h`, `dnn/finetuning_data.h` | faire tourner l'entraînement |
| Configurations | `dnn/transformer_config.h`, `dnn/decoder_transformer_config.h`, `dnn/decoder_models.h` | décrire chaque architecture |
| Entrée | `input_tensor` (et `input_embeddings`) de `dnn/input.h` | les tokens en entrée |
| Lecture et écriture | `data_io/gguf_*`, `tokenizer/hf_tokenizer.h`, `tokenizer/bpe_tokenizer.h`, `serialize.h` | modèles, tokenizer et son apprentissage (R14), archives |

**On coupe :**

| Ce qu'on coupe | Pourquoi |
|---|---|
| `svm/` (108 fichiers tirés), traitement d'images, géométrie, détection d'objets | n'arrivent que par trois portes : les fonctions d'erreur de détection (`loss_mmod`, `loss_yolo`… de `loss.h`, qui inclut `svm/ranking_tools.h` et `image_processing/`), `dnn/validation.h` et les entrées d'images de `dnn/input.h` |
| 23 fonctions d'erreur sur 25 | images, classement, détection, métrique |
| Les couches d'images (convolutions `con`/`cont`, pooling, `upsample`, `bn_con`, `reorg`…) | inutiles pour le texte |
| Les entrées d'images (`input_rgb_image`, pyramides…) | seule `input_tensor` sert |
| Vision (`vision_transformer`, `runtime_vision_encoder`, `modality_fusion`) | Gulliver lit les images avec son moteur ; la liste n'entraîne pas de modèle de vision |
| Raisonnement en boucle (`adaptive_halting`, HRM) | exemples de sudoku et d'ARC |
| Inférence de dlib (`runtime_transformer`, `text_generation`) | Gulliver a son propre moteur, plus rapide |
| CUDA, cuDNN, cuBLAS, cuRAND, cuSOLVER (`cuda/*.cu`, `*_dlibapi`), NPU (`npu_dlib`) | pas de carte NVIDIA sur un Mac |
| Petits outils de base (`threads`, `pipe`, `md5`, `dir_nav`, `statistics`) | remplacés par la bibliothèque standard du C++ ou le thread pool de Gulliver |

### Dernier pas

**Fait le 2026-12-18** : Gulliver ne dépend plus de dlib et son code est à la racine du dépôt.

### Règles

- Un morceau déplacé passe `test_host`, `test_macos.sh` et le banc de la page, comme toute sous-étape.
- Le code repris a ses commentaires en français et perd ce qui ne sert pas au Mac ; une optimisation n'est gardée que si elle gagne en mesures alternées.
- Le code repris n'est plus du code de dlib : il n'a pas de ligne au registre « Ce que le fork change dans dlib ». Seul un changement fait dans `dlib/` lui-même en a une.

---

## Partie 1 — Le Mac mini

**Avancement (2026-11-19)** : étapes 1 à 5 et 7 faites ; étape 6 faite pour les threads (l'équipe rapide corrigée, Gulliver 6.4.0), `gpu_prompt_tokens`, `gpu_prompt_context` et les experts sur le GPU ; reste de l'étape 6 : les modèles jamais essayés et ceux à porter au GPU. Mesures : `docs/mesures/` ; décisions : `logs/nuit-2026-11-19.md`.

Le plan détaillé est [docs/mac-mini-premier-jour.md](mac-mini-premier-jour.md), dans l'ordre :

1. Installer les outils (Xcode, CMake, Ninja, `gh`, Node.js, Chrome, llama.cpp).
2. Récupérer le dépôt et construire Gulliver, Pseudalis et les tests Metal de dlib.
3. Copier les modèles et les données du M2 (`build/models/`, `build/gulliver-home/models/`, réglages et base `gulliver.db`, `build/pseudalis-home/`) ; refaire la bibliothèque par clones.
4. Vérifier : `test_macos.sh` des deux applications, `test_metal`, banc de la page, `dtest --test_metal`.
5. Mesurer : `tools/bench_macos.sh`, en premier (mode économie d'énergie coupé).
6. Décider avec ces mesures : `gpu_prompt_tokens`, `gpu_prompt_context`, threads, experts sur le GPU ou le processeur, tuiles `mm_id`, prompts de Gemma 4 sur le GPU, Gemma 4 26B-A4B, modèles jamais essayés, Mistral Small 3.2 sur le GPU, projecteur du 35B-A3B ; mettre à jour `recommended` de `service.js` et les fiches.
7. Mettre la documentation à jour (machine actuelle dans CLAUDE.md, mémo, notes pour l'auteur, différences, épisode du blog).

## Partie 2 — Le reste en attente du Mac mini

Repris de la liste « À faire » de la reprise et des suites du bloc C :

**Mesures de vitesse reprises (décision de l'humain, 2026-11-21 : « je veux un Gulliver le plus rapide possible maintenant que nous sommes sur le mini »)** : voir le chantier « Vitesse » ci-dessous, prioritaire. Avant, le 2026-11-20 : **mesures de vitesse arrêtées** (« arrêt les tests de perfs, et continue la roadmap ») : la comparaison avec Ollama et MLX, le découpage de l'attention des longues questions, plusieurs tokens par pas et les mesures de la recherche documentaire sont mis de côté. On passe au morceau 2 du fil rouge, puis à la partie 3. Gemma 4 26B-A4B sur le GPU reste ici, à reprendre plus tard.


- ~~Gemma 4 26B-A4B sur le GPU~~ **fait (7.12.0, 2026-11-27)** : lecture de 512 tokens 1 341-1 421 jetons/s, écriture 46-49 (llama.cpp 1 951 et 59,7) ; ~~12B~~ fait en 7.10.0 ; E4B déjà sur le GPU (contrôle à 0,4 à 1 %, changement 59) ; 31B pas installé.
- ~~Qwen3.6-35B-A3B et ses projecteurs~~ **fait (6.5.0, 2026-11-19)** : sur le GPU, images identiques à llama.cpp ; ~~qwen3moe, mixtral, granitemoe sur le GPU (admis, jamais lancés)~~ **essayés et validés contre llama.cpp, prompts sur le GPU, format de Mixtral corrigé (6.6.0)** ; ~~noyau Q4_K du GPU (54 Go/s contre 70 au plafond)~~ **mesuré sur le Mac mini (2026-11-19) : 218 Go/s pour un plafond de 260, 84 à 86 % ; laissé tel quel** (marge d'environ 15 %, voir `macos/metal-sonde/README.md`).
- **Passer Gulliver au C++23** (demande de l'humain, 2026-11-27 : « tu n'oublies pas C++23 ») : ~~le réglage seul~~ fait en 7.13.1 (2026-11-28 : `CMAKE_CXX_STANDARD 23`, trois combinaisons d'énumérations corrigées, build sans avertissement, tests au vert). Reste, au fil des chantiers, `std::expected` pour les erreurs, `std::span`, `std::format`, plus de `constexpr`. Pas de gain de vitesse attendu (les calculs lourds sont dans les noyaux Metal) : un code plus sûr et plus court.
- **Tout le Python du dépôt en C++** (décision de l'humain, 2026-11-28 : « c'est moi qui veux du tout C++ ») : les outils de `tools/` (conseil et épreuve du lundi, retrait et veille des modèles, mesures du service, test de la recherche, mail, surveillant) et leurs tests. Commencé par la session Temper (banc et conseil, 7.15.0 à 7.19.0), porté depuis la 7.20.0 par la session Gulliver seule (demande de l'humain : « je veux pas deux parties »), un fichier à la fois, chacun vérifié contre la sortie du Python sur des données réelles avant de le remplacer ; le surveillant en dernier. Fait : conseil (7.19.0), mail à l'administrateur, liste des modèles installés, retrait du dernier du classement, session du test de la page (7.20.0), épreuve et sondes de cybersécurité branchées au moteur (7.21.0), mesure du service et test de la recherche (7.22.0), veille du lundi (7.23.0), surveillant et son test (7.24.0), morceaux de Python des scripts et `comment_check` (7.25.0). Pseudalis : `bump_version` et le programme d'essai de son test en C++, `make_images.py` retiré (Pseudalis 3.4.0). Le portage est fini : restent en Python, par décision, les juges (PyTorch, MLX) et les exemples `slm_tools` de l'original.
- **Vider le JavaScript du navigateur** (demande de l'humain, 2026-11-27 : « vider JS du browser ») : faire faire au service, en C++, ce que la page fait encore en JavaScript, comme le Markdown en 7.9.0, pour ne garder dans la page que l'affichage et les clics. Inventaire fait le 2026-11-28 ([docs/inventaire-javascript.md](inventaire-javascript.md), avec l'ordre des morceaux) ; puis un morceau par version, en commençant par ce qui touche à la sécurité ou aux données ; banc de la page (`tools/page_test/`) à chaque pas. **Morceau 8 (le travail des modèles) fini le 2026-12-10** : titres (7.35.0), mémoire (7.36.0), résumés des longues discussions (9.1.10 puis 9.2.0, route `/gulliver/v1/summary`, identique à la page sur 1 824 cas) ; la page garde partout la décision du moment, le service l'exécution. **Morceau 9 ouvert le 2026-12-10, le plus gros** : tout le prompt assemblé par le service. Il se découpe en trois étapes (`logs/plan-prompt-service.md`) : le **message système**, fait en 9.2.1 (`host/prompt.cpp`, identique à la page sur 4 708 cas) ; `userContent`, `sentImages` et `apiMessages` avec le choix des images, faits en 9.2.2 (identiques sur 12 806 cas, quinze branches) ; les **décisions de l'ajustement** (peser une liste, l'échelle, où la discussion recommence, quels textes se raccourcissent), faites en 9.2.3 (identiques sur 10 824 cas, les cinq listes couvertes) ; reste la **quatrième étape**, l'orchestration : `fitContext` n'est pas une fonction pure (elle compte par le service, attend des compressions, écrit dans la discussion, boucle douze fois), et il faut décider où tout cela s'appelle.
- Mesures de la recherche documentaire en C++ contre l'ancienne en JS ; reranker neuronal si le reranker par mots ne suffit pas.
- Plusieurs tokens par pas (brouillons), repris de l'original, s'il reste du temps.
- **Mesure faite pour llama.cpp (2026-11-20, `docs/mesures/2026-11-20-gulliver-contre-llama-cpp.md`) : llama.cpp lit les prompts environ 3 fois plus vite et écrit 1,3 à 1,8 fois plus vite ; Ollama et MLX à installer si l'humain le veut.** Comparer Gulliver à d'autres moteurs locaux sur les longues questions (demande de l'humain, 2026-11-19) : llama.cpp (déjà installé), Ollama, et éventuellement un moteur MLX, sur le même modèle et le même fichier GGUF, prompts de 512 à 16 384 tokens, lecture et écriture, en alternance. Critère : un tableau « temps avant le premier mot » par moteur, dans les notes pour l'auteur et le tableau des différences. Raison : un retour d'usage lu par l'humain (Ollama abandonné parce que les longues requêtes « prenaient une éternité »).

### Chantier « Vitesse » — le Gulliver le plus rapide (prioritaire depuis le 2026-11-21)

But : devancer llama.cpp et MLX sur le Mac mini, en lecture et en écriture, justesse identique. Écarts et explications : [mesures/tests-de-vitesse.md](mesures/tests-de-vitesse.md) ; mesure hebdomadaire (dimanche 4 h) dans le carnet. Dans l'ordre du gain attendu :

| N° | Chantier | Écart à combler (21 novembre) |
|---|---|---|
| V1 | L'attention des questions : elle est déjà d'un seul tenant en demi-précision (`attention_mtile`, 4.11.0) ; la réorganiser comme celle de MLX (`steel_attention` : scores gardés dans les registres, pas de 32 positions et moins d'attentes, tuiles plus grandes), puis sur les accélérateurs du M5 (V5) | lecture ×1,2 (512 tokens) à ×3,9 (16 384, MLX) |
| V2 | L'étape d'écriture mesurée noyau par noyau (capture Metal) : Gulliver à 69 % du plafond de la mémoire, MLX à 93 % ; lire ses noyaux quantifiés (`qmv`) et sa façon d'enchaîner les commandes | écriture ×1,3 à ×1,6 |
| V3 | Les produits groupés des mélanges d'experts (`mm_id`) ; le contrôle du GPU qui renvoie les mélanges d'experts au processeur en demi-précision | lecture ×2,5, écriture ×1,7 |
| V4 | Un format de poids plus compact et plus juste, comme le 4 bits de MLX (Gulliver le lirait, sans embarquer MLX) ; essayer aussi des poids plus petits (3 bits) | écriture proportionnelle à la taille ; qualité à juger modèle par modèle : le 4 bits de MLX bat le Q4_K_M sur Qwen3-4B (17,17 contre 17,71) mais fait moins bien sur les quatre autres modèles (+3,6 à +9,2 %) |
| V5 | **État au 2026-12-09 (mesures 89 et 91)** : l'attention et les experts y sont depuis longtemps (`attention_nax`, `mm_id_nax`, `mv_nax`), mais **les produits denses des questions passent par `MPSMatrixMultiplication`**, qui prend **68 %** du temps de lecture. Faut-il écrire un produit dense quantifié à sa place ? **Laissé fermé faute d'indice favorable** : le seul point de comparaison du moteur, `mm_id_nax` sur un modèle à experts, atteint 12 à 14 TFLOP/s là où MPS en atteint environ 34 (comparaison inéquitable, l'indexé dispersant ses accès, mais d'un facteur deux et demi) ; et l'avance totale de MLX en lecture n'est que de 11 %, donc ses produits seraient 16 % plus rapides que MPS, pas trois fois. **Pour rouvrir** : le débit d'un produit **dense** quantifié sur une matrice de la taille de celles du moteur, mesuré dans la même séance que MPS. **Cette mesure est devenue gratuite (2026-12-09, mesure 93)** : llama.cpp a un produit dense quantifié sur les accélérateurs (`kernels/mul_mm_tensor.metal`), il l'emploie pour tous ses produits (`use_tensor = has_tensor && !prec_f32`), et `GGML_METAL_TENSOR_DISABLE` les coupe à l'exécution : le même binaire avec et sans, sur le même modèle et dans la même séance, donne ce que les accélérateurs valent dans un moteur réel. ~~**À faire en premier si le chantier Vitesse reprend.**~~ **Fait le 2026-12-09 (mesure 94), et V5 est close, réfutée** : les accélérateurs valent **×2,8** à llama.cpp en lecture (512 tokens : 2 540 avec, 896 sans ; 4 096 : 2 015 contre 773), mais **MPS fait mieux qu'eux** — Gulliver, dans la même séance et avec le même fichier, lit à 2 682 contre 2 591 (+3,5 %) à 512 tokens et 2 852 contre 2 007 (+42 %) à 4 096. Écrire un produit dense sur les accélérateurs ne pourrait, au mieux, que rejoindre MPS. **Explication la plus simple** : `MPSMatrixMultiplication`, écrit par Apple pour ses puces, les emploie déjà en interne — non vérifiable (Apple ne documente pas MPS), mais cohérent avec les trois relevés et avec la mesure 91, où notre `mm_id_nax` plafonnait à 12-14 TFLOP/s contre 34 pour MPS : l'écart serait entre notre code et celui d'Apple sur le même matériel, non entre deux matériels. | lecture, bornée par les 11 % de MLX |
| V5 | **Lecture : les accélérateurs neuronaux du M5** (calcul de matrices dans chaque cœur du GPU, par `MetalPerformancePrimitives` de Metal 4 ; présent dans le SDK de macOS 27.2). **MLX s'en sert déjà** (« NAX », `is_nax_available()` : M5 et macOS 26.2 ou plus) pour ses produits de matrices, ses poids en 4 bits, ses mélanges d'experts (`gather`) et son attention : c'est probablement l'essentiel de son avance en lecture. D'abord une sonde (un produit de matrices en demi-précision, simdgroup contre accélérateurs), puis l'attention (V1) et les experts (V3) dessus | lecture, à mesurer ; **à faire en premier** (2026-11-21) |
| V6 | **Lecture : le Neural Engine** (Core ML), en concurrence de V5 | lecture des petits modèles, à mesurer |
| V7 | **Écriture : le décodage spéculatif** (un petit modèle propose plusieurs mots, le gros les vérifie en une passe ; sortie identique mot pour mot ; l'original avait des brouillons)  **Étape 1 faite (2026-12-03, sujet « un apprenti pour Gulliver »)** : `tests/apprenti_runtime` mesure un duo hors du moteur, sur les 40 questions de l'épreuve : Qwen2.5-Coder 7B + 1,5B ×1,25 à ×1,37 (k = 5), Qwen3-VL 8B + 2B ×1,33, Granite 4.2 8B + 3B ×1,06 seulement (apprenti trop cher) ; deux tiers des propositions gardées ; détail dans `logs/nuit-2026-12-03.md`. Branché dans le moteur en 8.3.0 (Coder 7B +19 %, Qwen3-VL 8B +16 %). 8.4.0 : longueur des brouillons ajustée à la justesse de l'apprenti, et Granite 4.2 8B prend Granite 4.0 350M d'IBM (même vocabulaire à 17 tokens spéciaux près), +12 %. **Étape 3 faite (2026-12-05, Gulliver 8.5.0)** : le 350M a été instruit par le 8B dans l'atelier (`atelier_maitre`, `atelier_eleve` ; 4 788 leçons, avec et sans raisonnement), accord avec le maître 56,0 → 65,7 % ; dans le moteur, sur les 40 questions de l'épreuve, Granite 4.2 8B passe de 55,2–55,6 à 74,3–75,4 tokens/s sans raisonnement (+35 %) et de 53,5 à 67,1 avec (+25 %). Le modèle obtenu s'installe comme un autre, à la main. V7 est close ; l'atelier continue en partie 3 (phases D et E). | écriture, souvent ×1,5 à ×2,5 ailleurs |
| V8 | **Écriture : la devinette par répétition** (« prompt lookup » : propositions tirées du texte déjà présent), en concurrence ou en complément de V7. **Fait en 6.22.0** (repris d'Albireo 1.0.27, `draft_tokens` 7 par défaut), avec les passes de plusieurs tokens sur les accélérateurs (`mv_nax`, une passe de 8 tokens à 1,37 fois une passe d'un token) : recopie ×3,1, question sur un texte +26 %, code +9 %, réponse libre +1 % ; texte identique sauf aux quasi-égalités. Reste : les étapes de plusieurs tokens des mélanges d'experts (Qwen3-30B-A3B −2,5 % en réponse libre) | écriture sur documents et code |
| V9 | ~~**Écriture : une seule commande au GPU par mot**~~ **déjà fait, constaté le 2026-12-09** (mesure 88) : le moteur ne crée **qu'un encodeur par passe** ; ce sont les 1,64 ms de « trous » vues au profil qui étaient un artefact, le profil créant un encodeur **par noyau** pour l'échantillonner (5 % de surcoût). Trous réels : environ 3 %, pour l'essentiel la synchronisation incompressible entre noyaux dépendants | rien à prendre |
| V10 | Lire **mistral.rs** (moteur en Rust avec Metal) en plus de MLX et llama.cpp, pour ses noyaux et son décodage spéculatif | idées |

**État au 22 novembre, après la nuit** (journal et carnet `logs/nuit-2026-11-22.md`) : **V1** fait pour les têtes de 64 et 128 valeurs (6.37.0, `attention_flat`, organisation de MLX : 52 → 21 ms par couche à 8 192 tokens ; reste les têtes de 256 et 512 et les fenêtres glissantes) ; **V2** : écriture du modèle du service devant llama.cpp avec la mémoire en 8 bits (89,8 contre 88,2), 4 % derrière en demi-précision, le GPU seul prenant 10,45 ms par mot ; quatre essais sans gain (encodeur concurrent, attente active, fusions, parties d'attention) ; **V3** : produit groupé des experts +23 % à 512 tokens (6.38.0), encore derrière llama.cpp sur les questions courtes ; **V9** : la première couche envoyée sans attendre (6.35.0, +1 %).

**État au 27 novembre** (comparaison à llama.cpp et MLX en 7.12.0, `mesures/tests-de-vitesse.md`, « Le 27 novembre ») : en lecture, Gulliver devance llama.cpp et égale MLX jusqu'à 4 096 tokens ; l'avance de MLX en écriture tient surtout à son format 4 bits. Ordre décidé avec l'humain (« 1, 2, 3 ») :

1. ~~**V1 pour les têtes de 512 (Gemma 4)**~~ **fait (7.13.0)** : 26B à 16 384 tokens 263 → 1 505 tokens/s, devant llama.cpp (1 428) ; E2B ×2,8, E4B ×1,9 ; reste : les couches qui partagent leurs clés et valeurs (E2B, E4B) hors de ce chemin, cause à trouver. Avant : la lecture du 26B-A4B s'effondrait avec la longueur (260 tokens/s à 16 384, llama.cpp 1 428), 61 % du temps du GPU dans l'attention des 5 couches globales ; `attention_flat_split_512` en 7.13.0.
2. ~~**V2 sur une longue mémoire**~~ **largement résorbé (2026-12-09, 9.1.6)** : l'écriture après 16 384 tokens est passée de **25 à 45 % sous llama.cpp** à **7 %** à cache 8 bits de part et d'autre (égalité à son réglage par défaut), et MLX ne garde que 10 % (mesure 88). Les quatre pistes du poste d'attention sont instruites et **fermées** : lire moins ne paie pas (cache 4 bits −47 % d'octets pour −10,6 %, mesure 83 ; tuile de 2 tokens −50 % pour 0 %, mesure 86), le chemin des prompts est 1,64 fois plus lent pour 8 tokens (85), la granularité est déjà à son optimum (87). **Diagnostic** : l'attention est à son optimum de géométrie, les poids à 90 % du plafond de la puce, les trous entre noyaux à 3 % et incompressibles ; les 7 % restants sont une différence d'**efficacité de lecture** (183 Go/s contre 196), non de volume. ~~**Ce qui reste à faire** : lire les noyaux Metal de llama.cpp (`flash_attn_ext`) et de MLX (`sdpa_vector`)~~ **fait (2026-12-09, 9.1.9, mesure 93)** : les trois moteurs ont trois géométries différentes, et **Gulliver est le seul des trois à ne lire chaque octet du cache qu'une fois par mot** (llama.cpp le relit REP fois, `NQPSG` valant 1 ; MLX de même, sa variante `_gqa` descendant à REP/`HPT`). Ils lisent donc deux à quatre fois plus d'octets et vont pourtant plus vite : ce qu'ils achètent avec ces octets est de la place dans les registres, donc des voies en vol. **Rien à copier dans leurs noyaux**, mais leur arbitrage a désigné le nôtre : le seuil unique de 64 threadgroups qui répartit les têtes de requête (`regroup()`, `kv_div`) était juste pour les contextes courts et faux pour les moyens. Deux seuils (160 pour la descente de huit têtes à quatre, 64 pour quatre à deux) rendent **+2,4 %** d'écriture à 4 096 et 8 192 positions sur Qwen3-30B-A3B, sans rien perdre ailleurs, perplexité identique au dernier chiffre. **Point 2 clos.**
3. **Justesse de Gemma 4 et des fichiers** — **les deux volets instruits**. *Gemma 4* (éclairci le 2026-12-07) : c'est un trait de l'architecture, le partage des clés et valeurs sur les couches globales, et **Gulliver est juste** (36,63 contre 36,54 à llama.cpp sur E4B) ; reste l'écart de MLX (1 734 contre 2 938 et 2 881), non expliqué. *Les fichiers* (mesure 92, 2026-12-09) : l'écart de Granite 4.2 8B est confirmé à **10,9 %** (GGUF 19,5491 contre MLX 17,6244) et vient des **poids** — ni la tokenisation (3 tokens sur 23 644), ni la mémoire de conversation (0,07 % entre 8 bits et demi-précision), ni le moteur, dont le **top-1 va en sens inverse** (45,83 contre 45,25 %, signe d'une distribution moins fidèle et non d'un calcul fautif). Le fichier, venu d'IBM, n'a **aucune matrice d'importance** ; mais l'échantillon ne permet pas d'en faire la cause, faute de paire stricte sur la machine, et la consigne de choix des fichiers de l'agent hebdomadaire n'est donc pas modifiée. **Tranché le même jour** : le GGUF de `bartowski/granite-4.2-8b-GGUF` (même schéma Q4_K_M, **avec** matrice d'importance) donne **17,7191** contre 19,5491 pour celui d'IBM — l'écart avec MLX tombe de **10,9 % à 0,54 %**, la matrice d'importance expliquant **94 %** de l'écart. **La cause est la fabrication du fichier**, ni le schéma, ni le moteur. La consigne de l'agent hebdomadaire des modèles demande désormais, à modèle égal, de préférer le fichier qui porte une matrice d'importance. **Mais l'ampleur ne se généralise pas** : sur le modèle de référence du service (Qwen3-VL 4B Thinking), le fichier de bartowski ne rend que **0,72 %** (15,2576 contre 15,3686, et le top-1 monte aussi) — le fichier de Qwen est déjà bon, celui d'IBM était mauvais. Préférer le bon fichier **au téléchargement** est gratuit et toujours juste ; **remplacer** un fichier installé ne se justifie que sur mesure. **Reste à faire, et c'est la décision de l'humain** : remplacer le fichier installé de Granite 4.2 8B par celui de bartowski (téléchargé dans `build/essai-imatrix/`) ; pas de ménage en masse sur les 21 autres. **Point 3 clos.**

**Pistes en concurrence** (choix de l'humain, 2026-11-21) : quand deux pistes visent le même but (V5 ou V6 pour la lecture ; V7 ou V8 pour l'écriture), on essaie les deux, on les mesure en alternance, et on garde la meilleure (ou les deux si elles s'ajoutent). Ollama et LM Studio ne sont pas des pistes : ils habillent llama.cpp et MLX.

Règles : chaque changement mesuré en alternance contre la version d'avant (`tools/bench_moteurs.sh`), perplexité vérifiée (`tools/justesse_moteurs.sh`), notes pour l'auteur (partie Vitesse) et tableau des différences tenus. MLX n'est pas embarqué dans Gulliver (choix de l'humain, 2026-11-21 : option B, apprendre de lui) ; le relayer par son serveur reste un essai possible, pas une solution.

---

## Partie 3 — L'atelier : affiner, alléger et créer des modèles

Demande de l'humain du 2026-11-19. Les dix-sept points ci-dessous sont sa liste, rangée en phases selon ce dont chacun a besoin. Chaque point a un numéro (R1 à R17) pour le suivi.

### Ce que dlib offre déjà (point de départ)

Relevé par une recherche dans le code le 2026-11-19, **pas encore vérifié en le lançant** : la première sous-étape de chaque phase le confirme ou le corrige. Depuis le 2026-12-03, dlib et ses exemples ne sont plus dans le dépôt : les chemins ci-dessous se lisent à l'étiquette `archive/dlib-2026-12-03` (`git worktree add ../dlib-archive archive/dlib-2026-12-03`).

| Brique | Où | Remarque |
|---|---|---|
| Import d'un GGUF en réseau dlib | `examples/slm_gguf_import_ex.cpp` (architecture détectée dans un `model_spec`, poids vérifiés, archive `.dat`) | architectures couvertes à relever |
| Adaptateurs LoRA | `dlib/dnn/lora_adapter.h`, `examples/slm_lora_finetune_ex.cpp`, `slm_lora_adapter_check_ex.cpp` | base en flottants : pas de QLoRA trouvé |
| Fusion des adaptateurs | `merge_adapters()` (`transformer.h`), `merge_network_adapters()` (`visitors.h`) | existe |
| Masquage du prompt dans l'erreur | `dlib/dnn/loss.h` (« scores the prompt and the padding of a supervised dataset ») | à confirmer pour un jeu question/réponse |
| Distillation | `examples/slm_distill_ex.cpp` | entre architectures : à vérifier |
| Retrait de blocs | `examples/slm_tools/slm_prune_distill.py` | outil Python seulement, à porter en C++ |
| Couche à experts (MoE) | `moe_` (`dlib/dnn/transformer.h`) | entraînement de Qwen 3.6 MoE et LFM2-MoE à vérifier |
| Matrices d'entrée et de sortie partagées | « tied » dans `decoder_models.h`, `runtime_transformer.h` | à l'exécution ; à l'entraînement, à vérifier |
| Apprentissage d'un tokenizer BPE | `bpe_tokenizer::train()` (`dlib/tokenizer/bpe_tokenizer.h`) | existe |
| Préentraînement | `slm_basic_train_ex`, `slm_advanced_*_train_ex`, `slm_enwiki_train_ex`, `slm_cygnus_foundation_ex` et `slm_cygnus_instruct_ex` | existe à petite échelle |
| DPO | — | rien trouvé : à écrire |
| Calcul sur le GPU | backend Metal de dlib (phases 1 à 8, épisode 51) : `gemm`, attention et son gradient, SGD, Adam, `gguf_matvec` Q4_0 et Q8_0 | un réseau `dnn` entier ne tourne pas encore sur Metal (ses couches créent leurs tenseurs sur le processeur) |

### Phase A — Faire entrer les modèles dans dlib

| N° | Objectif | Dépend de |
|---|---|---|
| R1 | Convertir un GGUF (Qwen, Gemma, LFM2, Mistral) en réseau dlib entraînable. | — |
| R11 | Entraîner et convertir les modèles MoE (Qwen 3.6 MoE, LFM2-MoE) comme les autres. | R1 |

**Avancement de R1 (2026-11-20)** : l'import de dlib (`slm_gguf_import_ex`) tourne sur le Mac mini une fois corrigé (notes pour l'auteur n° 27) ; **Qwen3-0.6B** importé donne les log-probabilités du moteur de Gulliver (KL moyenne 4,2e-7, 25 positions, `tools/atelier/compare_dlib_import.sh`, Gulliver 6.8.2). Constaté : l'import ne connaît que `llama`, `mistral`, `gemma`, `gemma2`, `qwen2`, `qwen3` (et refuse `mixtral`, `granitemoe` : « MoE models import only through the runtime engine », R11 part donc de plus loin que prévu) ; ni Qwen 3.5, ni Gemma 3/4, ni LFM2, ni `mistral3`. Le réseau dlib est en float32 : 4 octets par paramètre (un 4B ≈ 16 Go, un 8B ≈ 32 Go). Suite : les familles manquantes de R1, dans l'ordre Gemma 3, Qwen 3.5, LFM2, Mistral. Une architecture inconnue est désormais refusée par l'import (notes n° 28 : Gemma 3 passait comme un Llama).

**Plan de Gemma 3 dans dlib (relevé du 2026-11-20)**, chaque point vérifié par `compare_dlib_import.sh` sur `gemma-3-1b-it-Q4_K_M.gguf` puis le 4B. **Points 1 à 5 faits (Gulliver 6.8.3)**, avec en plus l'échelle linéaire des positions des couches globales du 4B (facteur 8) : 1B et 4B identiques au moteur (KL 1,2e-7 et 1,1e-7). **Point 6 fait (6.8.4)** : 1B sur 1 303 tokens identique au moteur (KL 3,8e-7). Gemma 3 est terminé pour R1 ; suite : Qwen 3.5, LFM2, Mistral 3.

**LFM2 fait (Gulliver 6.10.1)**, passé avant Qwen 3.5 (décision du 2026-11-20 : il pose la pile mixte dont Qwen 3.5 aura besoin, avec une couche neuve bien plus simple que la règle delta) : couche `short_conv_` dans dlib (dérivée, état gardé pour l'écriture token par token), `hybrid_stack` choisie par un masque de bits, `short_conv_transformer_config` ; LFM2.5-1.2B identique au moteur (KL 3,2e-7). **Qwen 3.5 fait (2026-11-20, dlib seulement, Gulliver reste en 6.10.1)** : couche `gated_delta_net_` entraînable (dérivée par morceaux de 64 tokens, vérifiée contre une référence en double), porte de sortie et rotation partielle dans `gqa_attention_`, `delta_net_transformer_config` sur la pile mixte ; Qwen3.5-0.8B identique au moteur (KL 4e-8 sur 26 positions, 1,8e-9 sur 1 560). **Mistral 3 fait (2026-11-20, dlib seulement)** : Ministral 3 3B téléchargé (le 24B du Mac ferait 96 Go en float32), YaRN calculé comme llama.cpp et température d'attention dans dlib ; identique au moteur (KL 3,8e-8 sur 26 positions, 2,5e-8 sur 1 561 ; sans YaRN, comme l'outil d'origine : 2,2e-3, notes n° 30). **R1 est terminé** (épisode 59 du blog). Suite de la feuille de route : R2. Ancienne suite : Mistral 3 (le Mistral-Small-3.2-24B du Mac fait 96 Go en float32 : un plus petit Mistral 3 sera à télécharger).

1. Les normes de Gemma n'ont pas besoin de « (1+w) » : la conversion de llama.cpp ajoute déjà 1 aux poids (`output_norm` du 1B : moyenne 8,04). Le blocage « Gemma family needs (1+w) RMSNorm » se lève pour `gemma3` en lisant les poids tels quels.
2. Entrée multipliée par √d (une couche d'échelle fixe après `embeddings`).
3. GeGLU : variante de `swiglu` avec GELU (approximation tanh) à la place de SiLU.
4. Deux normes de plus par bloc (`post_attention_norm`, `post_ffw_norm`), avant chaque addition résiduelle : un nouveau bloc dans `gqa_transformer_unified` ; l'ordre de visite du chargeur suit.
5. Base RoPE par couche (10 000 pour les couches locales, 1 000 000 pour une sur six) : `set_rope_theta_base` est aujourd'hui appliqué à toutes les couches d'attention d'un coup.
6. Fenêtre glissante de 512 positions dans `gqa_attention` (passe avant, passe arrière, mode incrémental) : sans effet sous 512 tokens, donc vérifiable en deux temps (prompt court, puis long).

Critère : le réseau converti donne les mêmes logits que le moteur de Gulliver sur le même prompt (à une tolérance près, notée), pour chaque architecture.

### Phase B — Affiner

| N° | Objectif | Dépend de |
|---|---|---|
| R2 | Affiner un modèle en QLoRA sur tes propres textes, avec sa base compressée en mémoire, jusqu'à un 4B ou un 8B sur le Mac. | R1 |
| R3 | Affiner avec masquage du prompt : le modèle apprend la réponse, pas la question. | R2 |
| R4 | Lui apprendre tes préférences en DPO (« cette réponse plutôt que celle-là »), sans charger un second modèle. | R2 |
| R5 | Fusionner les adaptateurs dans le modèle, ou les garder à part, légers et interchangeables. | R2 |

Critère : sur un petit jeu d'essai, l'erreur baisse, et la mémoire prise par un 4B en QLoRA est mesurée (avec la base compressée, elle doit rester loin des 64 Go).

### Phase C — Retour dans Gulliver

| N° | Objectif | Dépend de |
|---|---|---|
| R6 | Recharger le modèle affiné dans Gulliver et discuter avec lui tout de suite. | R5 |
| R7 | Garder plusieurs adaptateurs sur une même base (code, écriture, ton style) et passer de l'un à l'autre. | R5, R6 |

**Décisions de l'humain (2026-11-19)** :

1. **Les deux chemins, dans cet ordre.**
   - **D'abord le GGUF réécrit (R6), en Q8_0** : on en aura besoin pour les phases D et E (un modèle distillé, aminci ou maison a changé de forme : ce n'est pas un adaptateur) ; il ne demande aucun changement du moteur ; il permet de discuter vite avec un premier modèle affiné, ce qui vérifie toute la chaîne d'un bout à l'autre. Q8_0 plutôt que Q4 : l'arrondi refait après la fusion d'un adaptateur appris en QLoRA déplace un peu ce qu'il a appris ; en Q8_0 la perte est faible (un 4B pèserait environ 4,3 Go, estimation).
   - **Ensuite l'adaptateur au chargement (R7)** : sur le processeur d'abord (un seul endroit à toucher : `cpu_runtime::product()`, `engine/cpu_runtime.cpp`), puis sur le GPU (8 points d'appel dans `cpu_runtime_metal.cpp`, plus les noyaux, et le contrôle du chargement GPU contre processeur), avec une mesure de vitesse à chaque étape. Pièges notés : le contexte déjà calculé d'une discussion (cache des clés et valeurs, points de reprise de Qwen 3.5) dépend de l'adaptateur et doit lui être rattaché ; pour les modèles à experts, un adaptateur par expert est plus compliqué que la fusion. Atout : plusieurs discussions en même temps, chacune avec son adaptateur, sur une seule base.
2. **Pleine précision pour l'original, compression pour la copie servie.** L'original affiné est gardé en pleine précision (archive `.dat` de dlib) ; seule la copie servie par Gulliver est compressée, et toujours depuis cet original, jamais depuis une copie déjà compressée. Conversion (changer de format) et quantification (arrondir les poids) sont deux opérations distinctes.
3. **Pas de format d'adaptateur maison.** On reprend l'un des deux formats répandus : celui de Hugging Face (PEFT : `adapter_model.safetensors` et `adapter_config.json`) ou le GGUF d'adaptateur de llama.cpp. Le choix entre les deux se fait au début de R7.

Rappel : un GGUF n'est pas universel. Il se lit dans llama.cpp et les outils bâtis dessus (LM Studio, Ollama…) et dans Gulliver ; PyTorch et Transformers travaillent plutôt en `.safetensors`. Un export `.safetensors` n'est pas dans la liste ; il s'ajoutera si l'on veut partager un modèle avec le monde Python.

### Phase D — Alléger

| N° | Objectif | Dépend de |
|---|---|---|
| R8 | Distiller un gros modèle dans un petit, même d'une autre architecture. | R1 |
| R9 | Retirer des blocs entiers d'un modèle, choisis par la mesure, puis réparer le reste. | R1, R8 |
| R13 | Partager la matrice d'entrée et celle de sortie pour alléger un petit modèle. | R1 |
| R12 | Distiller vers un élève MoE et le servir avec les mêmes outils. | R8, R11 |
| R10 | Faire servir ces modèles allégés par Gulliver, plus vite et avec moins de mémoire. | R6, R8 à R13 |

Critère : chaque modèle allégé a sa vitesse et sa mémoire mesurées dans Gulliver (mesures alternées), et sa qualité comparée au modèle d'origine sur un même jeu d'essai.

### Phase E — Nos propres modèles

| N° | Objectif | Dépend de |
|---|---|---|
| R14 | Entraîner notre propre tokenizer, avec un vocabulaire taillé pour le français. | — |
| R15 | Préentraîner un petit modèle maison sur le Mac mini M5 Pro, puis l'instruire et le mesurer. | R14, R3, R6 |

Critère : le tokenizer découpe un texte français en moins de tokens qu'un tokenizer de Qwen (compté sur un même corpus) ; le petit modèle est servi par Gulliver et mesuré.

### Phase F — La page « Atelier » de Gulliver

| N° | Objectif | Dépend de |
|---|---|---|
| R16 | Tout piloter depuis une page « Atelier » de Gulliver : modèle, jeu de données, réglages, courbe d'apprentissage en direct, depuis le Mac ou le téléphone. | — (grandit avec chaque phase) |
| R17 | Avoir une fiche pour chaque réglage (hibou, marmotte, abeille). | R16 |

La page se construit **au fil des phases**, pas à la fin : chaque fonction de l'atelier arrive avec son bouton et ses fiches, selon la règle des réglages de CLAUDE.md. Comme le reste de Gulliver, le calcul se fait dans le service, jamais dans le navigateur.

### Règles pour toute la partie 3

- Une sous-étape à la fois : elle compile, elle est testée, elle est commitée et poussée, avec l'avancement à jour.
- Le code d'entraînement est repris de dlib dans Gulliver au fil des phases (voir le fil rouge) ; un changement fait dans `dlib/` lui-même garde sa ligne au registre des notes pour l'auteur et sa mention au blog.
- Chaque gain de vitesse ou de mémoire vient d'une mesure alternée sur le Mac mini.
- Les commentaires du code sont en français ; l'interface aussi.

---

## Partie 4 — Intégrer Temper dans Gulliver

Demande de l'humain du 2026-12-03 : « mets dans la roadmap l'intégration de Temper dans Gulliver ». Temper (projet à part, dans son propre dossier du Mac, hors du dépôt, arrêté le 2026-10-11) évalue la sécurité des modèles de langage : il lance des campagnes de sondes contre une cible, note les réponses et rend des rapports. Gulliver n'en a repris que le cœur, pour la mesure du lundi.

### Ce qui est déjà dans Gulliver

| Morceau de Temper | Dans Gulliver | Vérification |
|---|---|---|
| Les 5 paquets de sondes (`packs/` : OWASP LLM, jailbreak, agentique, chaîne d'approvisionnement, sorties) | `bench/data/packs/` | repris de Temper, clés et intitulés renommés |
| Le référentiel des cadres (`reference/frameworks.json`) | `bench/data/frameworks.json` | repris de Temper, clés et intitulés renommés |
| Détecteurs, note cyber, comparaison de modèles, couverture des référentiels | `bench/` (C++, depuis 7.15.0) | comparés à la sortie de l'outil d'origine (`bench/tests/fixtures`) |
| Le lanceur de sondes | `bench/probe_runner` (moteur de Gulliver par son interface) | 32 sondes à la mesure du lundi, une par une depuis la 9.16.1, note rangée dans le conseil (7.21.0) |

### Ce qui reste (environ 10 900 lignes de Python et de HTML)

| Morceau | Taille | Ce qu'il fait |
|---|---|---|
| `server/app.py`, `modelsvc.py`, `targets.py`, `ollama_backend.py`, `coverage.py` | ≈ 2 300 lignes | campagnes, cibles (locales ou distantes), service des modèles, couverture |
| `server/mogwai.py` | 1 045 lignes | à lire avant de décider |
| `web/index.html` | 5 857 lignes | l'interface des campagnes et des résultats |
| `mcp/` (`mcp_bridge.py`, `evaluators.py`, `benchmarks.py`, `artefact.py`, `target.py`) | ≈ 1 700 lignes | pont MCP, évaluateurs, bancs, artefacts |
| Rapports Word et tableur, en français | — | la sortie remise après une campagne |
| `test-user/` (fausse cible, relais, auto-test), Docker | — | banc de test de Temper lui-même |

### Les branchements (décision de l'humain du 2026-12-03)

Temper a deux sortes de modèles : un **cerveau** (`mogwai.py`, ou `ollama_backend.py` à sa place, réglage `orchestrator_backend`), fait d'un chef d'orchestre qui choisit les tests, écrit les questions d'attaque et lit les résultats, et d'un vérificateur qui contrôle le chef ; et des **candidats** évalués, que `modelsvc.py` télécharge depuis Hugging Face et sert par un serveur llama.cpp chacun (budget de disque, effacement du moins récemment servi, compteur des évaluations en cours).

| Dans Temper | Dans Gulliver |
|---|---|
| Ollama (cerveau local) | un modèle de Gulliver, comme chef d'orchestre ou vérificateur |
| MogwAI (cerveau distant, `POST /ask`) | `claude -p` (Claude en ligne de commande), pour les deux rôles |
| `modelsvc.py` (candidats) | rien à porter : les modèles de Gulliver (catalogue signé, téléchargements, moteur, place sur le disque) ; un candidat est un modèle de Gulliver, sans serveur llama.cpp |

Avec `claude -p`, les questions d'attaque et les réponses des candidats partent chez Anthropic : sans souci pour un modèle public ; pour un modèle ou des documents privés, le cerveau Gulliver, ou le relais pseudonymisé. Le gros du portage devient `mogwai.py` (découpage des demandes, réparation du JSON, fusion des conclusions).

**Cerveau de la première campagne** (décision de l'humain, 2026-12-22 : « tu lances chez Claude pour cette fois ») : `claude -p`, pour cette fois ; le défaut reste un modèle de Gulliver. **Plan détaillé : [docs/temper/plan.md](temper/plan.md)** (étapes 8a à 9d).

### Préalable : les droits

Le dépôt de Gulliver est public. Temper contient des documents de référence (dont le questionnaire d’auto-évaluation, appelé « questionnaire Gulliver » dans le banc). **L'humain a confirmé le 2026-12-22 que ce code et ses données peuvent être publiés.** Secrets et noms privés sont quand même cherchés avant chaque publication ; ce qui ne peut pas l'être reste hors du dépôt (données de référence chargées depuis un dossier local, par exemple).

### Phases proposées

1. **Lire et trier** : relever ce que fait chaque fichier de Temper, ce qui sert à Gulliver et ce qui tient à Docker, à Ollama ou à un usage d'entreprise ; écrire le plan détaillé dans `docs/temper/plan.md`.
2. **Les campagnes dans le service** : en C++, dans `bench/` et `host/` ; une campagne choisit des paquets de sondes, une cible (un modèle de Gulliver, puis une cible distante par le relais) et garde ses résultats dans la base de Gulliver ; routes décrites dans `web/openapi.json` et classées dans `cloudflare/lib/routes.js` (refusées par Internet).
3. **L'interface** : un onglet de la page de Gulliver (lancer, suivre, comparer), en français, vérifié par le banc de la page.
4. **Les rapports** : rapport et tableur en français, produits par le service, sans dépendance ajoutée si possible (formats ouverts écrits à la main, comme le lecteur ZIP de Gulliver).
5. **Le pont MCP et les évaluateurs** : en C++, après les campagnes.
6. **Fin** : Temper n'est plus nécessaire ; son dossier reste où il est, hors du dépôt.

### Règles pour la partie 4

- Tout en C++ (et Swift pour ce qui parle à macOS), aucune ligne de Python ; chaque morceau porté est comparé à la sortie de Temper sur des données réelles avant d'être gardé, comme le reste du banc.
- Interface et commentaires en français.
- Une sous-étape à la fois : elle compile, elle est testée, commitée et poussée, avec l'avancement à jour.
- Moindre privilège : une campagne contre une cible distante ne part que de la session de l'administrateur, et jamais par Internet.

---

## Partie 5 — L'archive de dlib : ce qu'il reste à en tirer sur Mac

Écrite le 2026-12-05, à la demande de l'humain, après la lecture des 24 exemples `slm_*` de l'archive. dlib n'est plus dans le dépôt : tout ce qui suit se lit à l'étiquette `archive/dlib-2026-12-03` (`git worktree add ../dlib-archive archive/dlib-2026-12-03`), et **rien n'en est copié tel quel** — on en reprend les idées, en C++ dans Gulliver, selon la règle du fil rouge.

Les exemples sont classés **du plus utile au moins utile pour le Mac** (X1 à X13). Les idées marquées **I** sont propres au fork et ne se tentent que sur Apple Silicon : elles n'existent pas dans l'original, et aucune n'est encore mesurée.

**Ordre décidé par l'humain (2026-12-05)** : **X1 d'abord, puis X9 (avec I5)** ; la suite se décide après.

### Les exemples, du plus utile au moins utile

| N° | Exemple | Ce qu'il reste à en tirer | Pour nous |
|---|---|---|---|
| **X1** | `slm_distill_ex.cpp` | Apprendre sur la **distribution** du maître et non sur son seul token préféré : une étiquette dure dit « le suivant est X », la distribution dit « X, mais Y n'était pas loin ». | Suite immédiate de l'élève (Gulliver 8.5.0). Meilleur accord à nombre de leçons égal. **Premier chantier.** |
| **X2** | `slm_lora_finetune_ex.cpp`, `slm_lora_adapter_check_ex.cpp` | LoRA et DoRA, et surtout la **validation numérique** de l'adaptateur : un gradient faux ne plante pas, il entraîne vers rien. | R5 à R7 (adaptateurs au chargement, plusieurs sur une base). Le contrôle des gradients est la même précaution que `atelier_eleve verifier`. |
| **X3** | `slm_gguf_import_ex.cpp` | La **table des familles** : quelle métadonnée porte quel nom selon l'architecture, et ses pièges (YaRN, notes n° 30). | Élargir l'élève, qui n'accepte que llama, mistral et granite, denses, sans biais. |
| **X4** | `slm_cygnus_foundation_ex.cpp`, `slm_cygnus_instruct_ex.cpp` | Préentraînement puis affinage conversationnel d'un petit modèle **parti de zéro**, avec son tokenizer. | Phase E. Répond à la question laissée ouverte par l'épisode 79 : un apprenti fait pour ce modèle-là. |
| **X5** | `slm_embed_ex.cpp` | `truncate_dim` : des vecteurs qu'on peut couper court sans les recalculer (« poupées russes »). | Index plus petit, recherche plus rapide. Le reste est déjà en C++ dans Gulliver. |
| **X6** | `slm_vision_tower_ex.cpp`, `slm_vit_classify_ex.cpp`, `slm_vit_ssl_ex.cpp` | Entraîner une tour de vision, et s'en servir seule comme classifieur d'images. | Peu : Gulliver lit déjà les images par son moteur, et la reconnaissance de texte de macOS suffit aux PDF scannés. |
| **X7** | `slm_predictive_compressor_ex.cpp`, `slm_tok_predictive_compressor_ex.cpp` | Le modèle sert de devin et un codeur arithmétique transforme sa distribution en code : compression sans perte. | Usage mineur : comprimer l'archive des conversations avec le modèle **déjà chargé**, donc sans coût de chargement. |
| **X8** | `slm_hrm_arc_puzzle_ex.cpp`, `slm_hrm_sudoku_ex.cpp` | Raisonnement hiérarchique sur ARC-AGI et les sudokus extrêmes. | Rien pour le service ; une idée pour l'épreuve : mesurer si un modèle **raisonne**, pas seulement s'il répond vite. |
| **X9** | `slm_basic_train_ex.cpp`, `slm_advanced_train_ex.cpp`, `slm_advanced_gqa_train_ex.cpp`, `slm_advanced_gqa_kvc_train_ex.cpp`, `slm_transformer_configs_ex.cpp`, `slm_enwiki_train_ex.cpp` | Le solfège de l'entraînement, dépassé par notre propre entraîneur — **sauf** l'attention groupée fusionnée avec son cache et sa passe arrière, et le backend Metal de l'archive (phases 7 et 8 : passes arrière et pas d'Adam sur le GPU, vérifiés contre des différences finies, écart ≤ 7,8·10⁻⁶). | **Deuxième chantier**, avec I5 : sortir l'entraîneur du processeur. |
| **X10** | `slm_extended_memory_ex.cpp` | Faire tourner un réseau qui ne tient pas dans la mémoire d'une carte graphique, sous un budget, avec prédiction du prochain usage. | **Sans objet** : propre à CUDA (`xmem`), et la mémoire unifiée n'a pas ce problème (voir I6). Réglage `v2ram` déjà retiré du service. |
| **X11** | `slm_npu_offload_ex.cpp` | Aiguiller les opérations vers trois moteurs de calcul (processeur, GPU intégré, processeur neuronal). | Code inutilisable (OpenVINO, Windows), mais c'est le frère jumeau de I4 : sur Mac le trio existe aussi. |
| **X12** | `slm_document_anonymizer_ex.cpp` | — | Entièrement absorbé : c'est Pseudalis de Gulliver. Rien à reprendre. |
| **X13** | `slm_tools/` (16 scripts Python) | Jeux de données (ARC, sudoku, données personnelles, corpus NIST, questions CVE), bancs, `slm_prune_distill.py`, `slm_sequence_distill.py`. | Python : proscrit par la règle du dépôt. On n'en garde que les juges de référence (PyTorch, MLX), qui restent des outils à côté. |

### Les idées propres au Mac (aucune mesurée)

| N° | Idée | Pourquoi seulement sur Mac | Réserve |
|---|---|---|---|
| **I1** | **Le maître et l'élève en même temps, sans une copie** : le maître dicte sur le GPU pendant que l'élève s'entraîne sur le processeur, sur les leçons déjà écrites. | Le GPU et le processeur regardent les mêmes octets : aucun transfert. Sur une carte séparée, chaque leçon traverserait le bus. | Aujourd'hui les deux étapes se suivent (1 h 28 puis 1 h 45) ; le recouvrement reste à écrire et à mesurer. |
| **I2** | **Un adaptateur par conversation, une seule base résidente** : le 8B chargé une fois, chaque discussion portant son adaptateur de quelques mégaoctets. | 64 Go partagés : pas de copie de la base par variante, comme il en faudrait sur une carte de 24 Go. | Le contexte déjà calculé d'une discussion dépend de l'adaptateur et doit lui être rattaché (noté en R7). |
| **I3** | **L'apprenti taillé sur mesure** : un modèle de 300 M entraîné de zéro avec, **par construction**, le vocabulaire exact du modèle qu'il sert. | Il tient entièrement résident pendant son entraînement. | Des jours de calcul ; supprime le compromis actuel des « 17 tokens spéciaux près » et viserait 80 % de propositions gardées au lieu de 58 %. |
| **I4** | **Le Neural Engine pour ce qui est petit** : l'embedding pendant l'indexation, et surtout **l'apprenti**, qui brouillonnerait sur l'ANE pendant que le modèle vérifie sur le GPU. | Troisième moteur de calcul, sobre, fait pour les petits modèles ; rien chez nous ne l'utilise. | Passage obligé par Core ML, quantification contrainte, et la latence par appel pourrait tout manger sur un 350M. **À mesurer avant d'y croire.** |
| **I5** | **Entraîner sur le GPU et les accélérateurs du M5** : porter la passe arrière de l'entraîneur sur Metal, comme le moteur l'est déjà en lecture (`mv_nax`). | Noyaux Metal propres au fork ; l'archive donne la recette (phases 7 et 8 du backend Metal de dlib). | L'élève s'entraîne aujourd'hui sur le processeur par Accelerate, à 580–610 tokens/s. Gain espéré d'un facteur, pas d'un pourcentage. |
| **I6** | **Entraîner ce qu'une carte de 24 Go ne contient pas** : QLoRA sur un 8B. | La mémoire unifiée de 64 Go rend sans objet toute la machinerie de X10. | C'est R2 de la partie 3, jamais lancé jusqu'au bout. |
| **I7** | **L'atelier qui travaille quand le Mac est froid** : régler le rythme de l'entraînement sur la pression thermique et la charge, au lieu de se faire arrêter par le surveillant. | Pression thermique lue par IOHID (déjà en Swift, `host/thermal`). | Demande de brancher l'entraîneur sur cette lecture ; sans ça, tout entraînement long reste à la merci des protections. |

### Chantier 1 (X1) — apprendre sur les distributions du maître

1. Les leçons portent, à chaque position, les **k meilleurs tokens du maître et leurs probabilités** (k à choisir, 8 à 32) au lieu du seul token choisi ; nouveau numéro de version dans l'en-tête du fichier de leçons, l'ancien format restant lisible.
2. La perte de l'élève devient la divergence de Kullback-Leibler contre cette distribution tronquée (renormalisée), avec un mélange réglable entre elle et l'entropie croisée actuelle.
3. **Critères vérifiables** : `atelier_eleve verifier` repasse (gradients contre différences finies, même ordre d'écart) ; à nombre de leçons égal, l'accord sur les leçons de contrôle dépasse les 65,7 % de l'élève 2 ; dans le moteur, en mesures alternées sur les 40 questions, l'élève tient ou dépasse 74,3–75,4 tokens/s sans raisonnement et 67,1 avec ; la perplexité du 8B reste identique (il vérifie chaque token).

### Chantier 2 (X9 avec I5) — l'entraîneur sur le GPU

1. Les produits de matrices de la passe avant de l'élève passent sur Metal, puis ceux de la passe arrière, puis le pas d'AdamW (l'ordre de l'archive : avant, arrière, optimiseur).
2. **Critères vérifiables** : gradients identiques au chemin processeur dans une tolérance écrite noir sur blanc (l'archive tenait 7,8·10⁻⁶ contre des différences finies) ; un entraînement complet refait l'élève 2 avec le même accord à peu de chose près ; vitesse d'entraînement mesurée **en alternance** processeur / GPU, dans la même séance, et le gain annoncé tel qu'il est.
3. Ensuite seulement, I1 (recouvrir la dictée et l'entraînement) prend son sens, puisque les deux étapes se disputeraient alors le GPU.

**I1 est écarté par une mesure, avant qu'une ligne soit écrite (2026-12-09).** L'idée était de faire **dicter le
maître sur le GPU pendant que l'élève s'entraîne sur le processeur**, les deux étapes se suivant aujourd'hui (1 h 28
puis 1 h 45). Elle reposait sur une prémisse que le chantier X9 a rendue fausse : **l'élève ne s'entraîne plus sur
le processeur**, il occupe le GPU lui aussi. Le relevé du 2026-12-09 le chiffre, sur le même instrument que le pas 0
de l'étape 11 : avec le pipeline des leçons, **le GPU est occupé entre 62,3 % et 90,1 %** du pas (majorant 7,052 s
sur 7,830 s, minorant 4,876 s), là où il ne l'était qu'entre **41,3 et 54,6 %** sans pipeline — c'est-à-dire que
l'étape 11 a consommé le gisement même dont I1 vivait. Ce qui reste à prendre est donc de 10 à 38 % du temps du
GPU, et la dictée du maître est, elle, **entièrement** sur le GPU. Le calcul qui borne l'espoir : le GPU devrait
faire 88 min de dictée plus 62 à 90 % des 105 min d'entraînement, soit **153 à 183 min** de travail contre 193 en
série, donc **5 à 20 % au mieux** — et l'étape 9 du chantier X9 a établi par la mesure que partager un calcul entre
deux consommateurs **fait perdre** (−1,4 à −3,5 %), là où grouper fait gagner. Pour un travail considérable (faire
cohabiter le moteur et l'entraîneur sur la même file Metal), 5 à 20 % espérés dont la mesure prédit qu'ils ne
seront pas atteints : **I1 attend qu'un autre chantier libère le GPU**, et non l'inverse.

**Ce que la même mesure désigne à sa place** : le processeur neuronal (I4) est le seul calculateur **entièrement
libre** pendant un entraînement, et c'est lui, non le partage d'un GPU déjà plein, qui porte le prochain gisement
de l'atelier. Au 2026-12-09, l'atelier n'était pas la priorité : elle allait au **moteur**, dont les tests de
vitesse nommaient le défaut — l'écriture après une longue conversation.

**Ce paragraphe est dépassé depuis le 2026-12-09 au soir : le chantier du moteur est clos.** Les quatre pistes de
l'attention d'écriture sont fermées (mesures 83, 86, 87, 93), V9 était déjà fait (88), la lecture est instruite
poste par poste (89) et a gagné 1,15 % (changement 90), la répartition des têtes a gagné 2,4 % de plus
(mesure 93, 9.1.9), et V5 — un produit dense quantifié sur les accélérateurs — est **réfutée** par la mesure 94 :
les accélérateurs valent ×2,8 à llama.cpp, mais MPS fait mieux qu'eux, et l'emploie probablement déjà en interne.
Il ne reste au moteur aucune piste ouverte à plus de 2 % : `restore_outputs` et `kv_gather` pèsent ensemble 3,6 %
du temps de lecture et sont documentés comme bornés par leur calcul, non par la mémoire.

**I4 est écartée à son tour par une mesure, avant qu'une ligne soit écrite (2026-12-09, mesure 95).** L'ANE est
bien présent et adressable (`AppleH16ANE`), mais deux constats l'ont vidée de son objet. **Le premier** : le
décodage spéculatif est **séquentiel**, donc déplacer l'apprenti d'un calculateur à l'autre ne recouvre rien par
soi-même ; pour qu'I4 rapporte, il faut **aussi** que l'apprenti brouillonne en avance — un changement
d'algorithme, non de calculateur. **Le second** : le seul service que l'ANE rendrait, fournir un calculateur libre
pendant que le GPU vérifie, est **déjà rendu par le processeur**, qui ne perd que 18 % sur le GPU pour un pas
d'apprenti (3,30 ms à 8 fils contre 2,80) et, surtout, **ne gêne pas le GPU du tout** : les deux programmes
lancés ensemble, le gros modèle reste à 20,45-20,53 ms contre 20,49-20,53 ms seul (0 %), l'apprenti ne perdant
que 4 à 10 %. Le calcul de bande passante qui annonçait une contention était faux : le plafond de 276-291 Go/s
est celui d'**un** consommateur, non la capacité agrégée. Écrire l'export Core ML, la quantification contrainte
et la sonde de latence serait payer cher ce qui est acquis. Plan et révision : `logs/plan-i4-neural-engine.md`.

**Ce que la même mesure désigne à sa place — la seule piste nommée qui reste à l'atelier et au moteur** :

| N° | Objectif | Borne mesurée | Obstacle nommé d'avance |
|---|---|---|---|
| **I8** — **écartée par la mesure (2026-12-10, mesure 96)** | ~~La spéculation en pipeline : l'apprenti brouillonne le tour suivant sur le processeur pendant que le GPU vérifie le tour courant.~~ | Annoncée à ≈ 10 %, ramenée à **8,9 %** par la mesure, puis **−15,6 % constatés** : le mécanisme marche (chaîne retrouvée dans 22,5 % des tours, comme prédit) mais les passes d'avance coûtent 7,1 ms au lieu de 3,4 hors du chemin critique. | On dépense six passes pour 22 % de chances d'en économiser cinq : le pari n'est tenable que si la mise est gratuite, et elle ne l'est qu'à 76 %. Code écrit, mesuré, retiré. |

**I8 est écartée à son tour par la mesure, le chantier écrit puis retiré (2026-12-10, mesure 96).** La borne
annoncée de 10 % reposait sur une erreur : elle supposait qu'un tour entièrement accepté donne un brouillon
gratuit, alors que **le dernier token d'un brouillon n'est vérifié par personne** — c'est le gros modèle qui
le tire. Pour qu'une chaîne préparée d'avance serve, il faut donc qu'elle soit juste **un token plus loin**, ce
qui ramène la borne à **8,9 %** (mesuré : 29,1 % de chaînes réutilisables, et non 34,9 %). Le mécanisme a été
écrit et il **marche** : la chaîne est retrouvée dans 22,5 % des tours, là où la mesure hors moteur prédisait
22,2 %, et les brouillons sont identiques à ceux d'avant. Mais sorties du chemin critique, les passes d'avance
coûtent **7,1 ms au lieu de 3,4** — deux fois le prix, pour une raison qui n'est ni le thread pool, ni l'équipe
rapide, ni la classe de service du fil (les trois testées et écartées), et très probablement la bande passante
mémoire que le gros modèle sature déjà. Le gros modèle, lui, ne perd rien. **Bilan net mesuré : −15,6 %**
(21,70 et 21,94 s sans l'avance contre 25,63 et 24,83 s avec, même binaire, témoin `GULLIVER_AHEAD`), au lieu
des 8,9 % espérés. L'arithmétique le dit mieux que tout détail : **on dépense six passes pour avoir 22 % de
chances d'en économiser cinq** ; le pari n'est tenable que si la mise est gratuite, et elle ne l'est qu'à 76 %.
Code retiré ; plan, révisions et mesures dans `logs/plan-i8-speculation-pipeline.md`.

**Il ne reste donc aucune piste nommée, au moteur comme à l'atelier, dont le gisement mesuré dépasse 2 %** :
les quatre pistes de l'attention d'écriture sont fermées (mesures 83, 86, 87, 93), V9 était déjà fait (88), la
lecture est instruite poste par poste (89), V5 est réfutée (94), X9 est clos, et I1, I4 et I8 sont écartées
par la mesure (feuille de route du 2026-12-09 et mesures 95 et 96). **La suite était un sujet neuf** : ce fut, le
2026-12-10, le dernier morceau du chantier « vider le JavaScript du navigateur » — le résumé des longues
discussions passé au service (9.1.10 puis 9.2.0), qui achève son morceau 8. **Restent, dans cet ordre** : le
**morceau 9** de ce chantier (tout le prompt assemblé par le service, le plus gros des morceaux), la
**partie 3** (l'atelier, phase B : R2, QLoRA, jamais menée jusqu'au bout, qui demande d'abord de porter la
phase A dans Gulliver), la **partie 4** (Temper dans Gulliver), ou ce que l'humain désignera.

**Ce que la série I1, I4, I8 apprend, et qui vaut pour les chantiers à venir.** Le projet avait tiré de X9 la
règle « un calcul va au calculateur **libre**, pas au plus rapide ». Il faut y ajouter son revers, que la
mesure 96 établit : **un calculateur libre n'est pas un calculateur gratuit.** Faire travailler le processeur
pendant que le GPU travaille coûte ici deux fois le prix normal de ce travail, sans que le GPU y perde — les
deux ne se gênent pas, mais le second payeur paie pour deux. Et une cohabitation mesurée entre deux
**processus** (mesure 95) ne prédit pas celle de deux **fils** d'un même processus dont les rafales sont
courtes et synchronisées sur la passe du GPU.

**Reconnaissance du terrain (2026-12-06, lecture seule, en attendant la machine libre)** : tout le calcul de l'entraîneur
passe par **une seule fonction**, `mm` (`atelier/eleve.cpp`, ligne 65 pour les `float`, 72 pour les `double`),
une enveloppe de `cblas_sgemm`. Elle est appelée 27 fois : 11 dans la passe avant, 16 dans la passe arrière. Le
portage a donc un point d'entrée unique, et le chemin processeur reste disponible sans `#ifdef` pour servir de juge.
Trois de ces appels portent sur le vocabulaire entier (lignes 357, 427 et 428 : la projection, puis ses deux
gradients) : ce sont les mêmes dimensions qui ont rendu le rejeu des leçons coûteux, et donc le premier endroit à
regarder — mais **la part exacte du temps n'est pas mesurée** ; elle le sera par instrumentation du chemin processeur,
sur une machine au repos, avant d'écrire la moindre ligne de Metal.

**Avancement (2026-12-07)** : **étapes 0 à 8 faites** (Gulliver 8.6.0 à 8.9.6), l'entraînement de l'apprenti
passant de **544,75 à 1 001,75 tokens/s, ×1,84** — chiffre vérifié de bout en bout, le binaire d'avant le chantier
(8.6.1) et celui d'après mesurés en alternance dans la même séance, avec les dix premiers pas **identiques chiffre
pour chiffre** entre les deux. L'étape 0 a mesuré, et corrigé la
reconnaissance ci-dessus : le bloc du vocabulaire ne pèse que **17,1 %** du temps, les gros produits des couches
56,5 %, l'attention tête par tête 8,0 % en temps mural, le reste 18,4 % ; et le GPU ne gagne que sur les matrices
larges (×1,86 sur le vocabulaire, ×1,85 et ×1,68 sur le MLP, mais **×0,86 sur les carrés de 1 024**, c'est-à-dire
sur les projections de l'attention, qui restent donc sur le processeur). L'étape 1 a généralisé le pont `gemm` aux
quatre transpositions, l'étape 2 a mis les poids, leurs gradients et les moments d'AdamW dans la mémoire du GPU
(sans coût : la mémoire du Mac est unifiée), et l'étape 3 a porté le bloc du vocabulaire : **l'entraînement de
l'apprenti passe de 547 à 640 tokens/s, +17 %**, dont 5,3 % obtenus sans une ligne de Metal (l'entraînement
construisait un jeu de tableaux de travail par leçon). Justesse : les dix premiers pas identiques chiffre pour
chiffre entre les deux chemins, à chaque sous-étape. L'étape 4 a porté le **réseau intermédiaire seul** : un
deuxième relevé a montré que « les produits des couches » sont deux familles très différentes — le MLP pèse 43,8 %
du temps et le GPU y gagne, les projections de l'attention 22,9 % et il y perd 15 % —, et que les noyaux
élémentaires n'étaient **pas** un préalable, les neuf produits du MLP se suivant par groupes de 2, 1, 2 et 4 : quatre
attentes par couche, aucune ligne de Metal écrite. **+28,9 %** (586 → 755 tokens/s, quatre tours alternés sans
chevauchement), soit **547 → 755 tokens/s, +38 %** depuis le début du chantier, dont ~7 points sans déplacer un
calcul. **Reste** : l'attention tête par tête (10,7 % du temps à 143 GFLOP/s, le seul endroit où le processeur est
franchement mauvais, mais elle tourne dans une région parallèle qu'il faudrait restructurer), et les noyaux élémentaires de
l'étape 5, qui n'existent nulle part en Metal. **L'étape 4 bis a ajouté un relevé par phase** (le relevé par site
d'appel ne voyait plus que les produits restés sur le processeur) et il a renversé les priorités : le pas d'AdamW ne
pèse que **0,5 %** du temps, à 258 Go/s, c'est-à-dire la bande passante de la machine — **l'étape 6 est annulée** ;
la remise à zéro des gradients 0,1 % ; mais le processeur passe **40,9 % du temps à attendre le GPU**, les deux
travaillant l'un après l'autre et jamais ensemble. Le recouvrement vaut donc à lui seul ×1,69 si l'on y parvient,
sans un noyau Metal de plus, et il passe devant tout le reste ; la norme des gradients, boucle séquentielle sur
350 millions d'éléments avec une chaîne de dépendance en `double`, vaut 3,7 % pour quelques lignes. **Les deux ont
été faites** : l'étape 4 ter a sommé la norme par blocs de taille fixe (+2,8 %, phase ×22, résultat indépendant du
nombre de fils), et l'étape 7 a supprimé les attentes dont le résultat n'est lu qu'à la fin du lot — les quatre
gradients de poids partent au GPU sans être attendus, le processeur enchaînant sur l'attention de la couche
(**+10,4 %**, `commands::flush()` et deux tampons dédoublés sur cinq). **L'étape 8 a renversé la conclusion de
l'étape 0** : les quatre gradients de poids de l'attention passent au GPU **bien qu'il y perde 15 %**, parce que
personne n'attend leur résultat avant la fin du lot et qu'un calcul que personne n'attend ne coûte plus le temps
qu'il prend ; les quatre projections de l'aller, elles, restent sur le processeur, puisqu'on les attend. **+22,9 %**
(798,5 → 981,75 tokens/s, quatre tours alternés sans chevauchement), trois fois plus que le plan n'annonçait — son
estimation déduisait la part de ces quatre gradients d'un relevé pris **avant** le passage du MLP au GPU. La règle
qui en sort : un calcul va au calculateur **libre**, pas au plus rapide ; la comparaison « qui est le meilleur sur
cette forme » ne décide qu'une fois qu'on sait si quelqu'un attend. **Reste** : le **pipeline des leçons**, seul
moyen de recouvrir les 15,7 s d'attente de la passe avant (20,1 % du pas), l'**attention tête par tête** (~13 % à
143 GFLOP/s) et l'**entraînement en demi-précision**. Toutes les étapes ont gardé la justesse **identique chiffre
pour chiffre sur les dix premiers pas** — et c'est bien ce qui a été vérifié, ni plus ni moins : la **validation
par un entraînement complet** (2026-12-08) a montré que les chemins processeur et GPU **divergent dès le pas 14**,
et que dix pas passaient à quatre pas de le voir (voir « La validation du chantier » ci-dessous) —, et chacune a
son témoin dans le même binaire (`ATELIER_GPU=0`, `ATELIER_NORME_SEQ=1`,
`ATELIER_RECOUVRE=0`, `ATELIER_ATTN_DW=0`) — sans quoi trois des gains mesurés auraient été mal jugés.

**L'étape 9 a échoué, et son échec désigne l'étape suivante.** Partager un produit entre les deux calculateurs — les
premières lignes au GPU, les dernières au processeur, en même temps — **perd** 1,4 à 3,5 % par lignes et ne gagne
rien par produit entier, alors que les 40,1 % d'attente du relevé le donnaient gagnant. Trois explications ont été
écartées par la mesure : la latence d'un envoi (une liste vide coûte **0,015 ms**, trente fois moins que
l'hypothèse), la bande passante (26 Go/s sur 258), et le budget partagé de la puce (le processeur et le GPU
ensemble font **3 213 GF/s** contre 1 824 au meilleur des deux seul, soit ×1,76 : la concurrence s'additionne
très bien). La vraie raison : dans l'entraînement, le GPU calcule les **deux** produits de la porte et de la montée
en un seul envoi à **2 324 GF/s**, là où le banc ne lui trouve que 1 662 GF/s sur un produit isolé — lui en retirer
un ralentit celui qui reste. **Grouper fait gagner, partager fait perdre.** D'où l'étape 10 : porter les opérations
élémentaires (la porte SiLU et sa dérivée) pour que `porte, montée → SiLU → descente` ne fasse **qu'un envoi** au
lieu de deux séparés par un aller-retour sur le processeur. C'est l'ancienne « étape 5 », qui redevient
prioritaire — non pour le coût de ces opérations, mais pour les envois qu'elles coupent. Au passage, le banc des
formes est à prendre avec des pincettes : à cinq essais il a donné ×1,72 puis ×0,71 pour deux cas de dimensions
identiques, et c'est lui qui a fondé l'étape 0.

**L'étape 10 a commencé par mesurer, et la mesure a changé son plan.** Six compteurs nouveaux chiffrent le travail
élémentaire — ni produit de matrices, ni attente — à **5,123 s sur 60,8, soit 8,4 % du pas**. Le poste le plus
lourd n'était pas celui qu'on visait : la passe arrière **recalculait** `s = silu(g)·u` que l'aller avait déjà
calculé, et ce recalcul coûte **1,724 s, soit 2,4 fois le même calcul à l'aller**, parce qu'au retour `g` et `u`
arrivent froids de la garde (184 Mo) au lieu de sortir du GPU. Le pas 1 est donc devenu **garder `s`** plutôt que
porter la porte SiLU sur le GPU : aucun noyau Metal, justesse identique au bit, 92 Mo de plus, et le dédoublement
de tampons par parité de l'étape 7 **disparaît**. Gain **+5,5 %, établi** : quatre tours alternés sur machine
calme (charge 1,9), A 1003/996/975/956 contre B 1046/1035/1034/1032, B gagnant aux quatre tours — davantage que
les 2,8 % du relevé. **Reste du travail élémentaire** : 3,4 s (5,6 %)
en normalisations, rotations, porte, dérivées et additions, qui demanderaient des noyaux Metal dans un fichier
partagé avec le moteur et menaceraient le critère de justesse au bit — à faire en dernier. Le chantier X9 est donc
dans ses **rendements décroissants** : 29 % puis 22,9 % aux étapes 4 et 8, 2,8 % ici.

**Étape 11 faite (2026-12-07, Gulliver 8.9.9 et 8.10.0) : le pipeline des leçons, +39,1 %, le plus gros gain du
chantier.** Le pas 0 a d'abord mesuré ce qu'aucun instrument ne disait : **le GPU ne calcule que 54,6 % du temps**
(32,361 s sur 59,288 s, et c'est un majorant) tandis que le **processeur attend 40,4 %** du sien. Les deux
calculateurs se relaient au lieu de travailler ensemble. Le pas 1 fait donc tourner la préparation de la leçon
suivante — cibles et passe avant — sur un second fil, **pendant** que la passe arrière de la courante attend le
GPU : **1 040,75 → 1 447,75 tokens/s** (quatre tours alternés, témoin `ATELIER_PIPELINE=0` ; le pire tour du
pipeline dépasse de 32 % le meilleur du témoin), **justesse identique chiffre pour chiffre**, coût 1,5 Gio de
mémoire. Ce que la conception doit au plan : n'avancer que la passe avant garde le critère fort intact, parce
qu'elle n'écrit rien dans l'accumulateur de gradients — deux accumulateurs sommés à la fin auraient réassocié la
somme des seize leçons et changé le dernier bit. **Ce que le pas 0 a aussi fermé** : porter davantage de calcul sur
le GPU n'est plus le sujet, et l'attention tête par tête (17,5 %) n'est plus la cible qu'elle paraissait.

**Le pas de l'attention est clos (2026-12-09, Gulliver 9.0.6 à 9.1.1), et c'est la mesure qui le clôt.** Les deux
produits de l'attention de l'aller ont été portés en `KVH` lots — un par groupe de têtes de clés, le softmax causal
restant sur le processeur entre les deux, sans copie —, et ils sont **éteints par défaut** : avec le pipeline des
leçons, le pas passe de **7,876 à 8,022 s** (1 531 → 1 504 tokens/s, douze relevés alternés sur quatre
configurations). **La cause est arithmétique et elle ferme la voie** : l'attention groupée fait partager une tête
de clés par les `grp` têtes de requêtes d'un groupe, donc un lot unique de `H` têtes est **faux**, et les lots
réels ne font que quatre matrices sur l'apprenti des mesures. Le banc refait à la disposition du code donne, à
T = 400, **306 et 312 GF/s** contre 1 219 et 1 431 au processeur (×0,25 et ×0,22) ; un lot de seize en donnerait
565 et 1 402 — c'est ce lot interdit que l'ancien banc mesurait quand il promettait l'égalité et +62 %. **Le retour
n'est donc pas porté** : ses quatre produits ont les mêmes formes et le même partage, et le porter serait écrire,
mesurer puis éteindre une seconde fois le même code ; c'est le premier pas du chantier qu'on s'épargne parce que
l'instrument est juste. **Deux suites restent ouvertes, aucune justifiée aujourd'hui** : un atelier à longues
leçons (à T = 1 024 le chemin du code est déjà à ×0,79 et ×0,59) ou un noyau qui traite toutes les têtes dans une
grille, comme `attention_nax`, que le partage des clés ne gêne pas — mais il demanderait la dérivée du softmax
causal en Metal et ferait perdre au chantier son critère de justesse au bit. **Le chantier X9 s'arrête donc ici** :
l'attention de l'aller ne pèse que 13,7 % du pas, ses rendements décroissent depuis l'étape 10, et son plus gros
gain est venu de l'organisation (le pipeline, +39,1 %), non du portage. Détail, relevés et plans :
`logs/plan-x9-attention-gpu.md`, changement 77 des notes pour l'auteur.
**Le plan de l'étape 11, tel qu'il était avant d'être exécuté** : le pipeline des leçons — le plus gros gisement restant, et le relevé le
désigne sans ambiguïté : le processeur **attend le GPU 24,243 s sur 61,219 s, soit 39,6 % du pas**, alors que les
16 leçons d'un lot sont mathématiquement indépendantes et pourtant traitées l'une après l'autre. La conception
retenue sur trois ne recouvre que la **passe avant** de la leçon suivante, parce qu'elle n'écrit rien dans
l'accumulateur de gradients : la justesse au bit reste intacte, là où deux accumulateurs la perdraient en
réassociant la somme des 16 leçons. Le plan **commence par une mesure qui peut le refermer** — l'occupation réelle
du GPU, par `GPUStartTime`/`GPUEndTime` de chaque envoi : si le GPU est déjà saturé, recouvrir ne ferait que
déplacer l'attente, et l'étape s'arrêterait là comme la 9. L'attention tête par tête (10,4 s, 17,1 % du pas, à
quelques centaines de GF/s) passe en pas 2, conditionné : elle demande un softmax causal en Metal, qui n'existe
nulle part et dont l'`exp` ne rendra pas le dernier bit de `std::exp`.

**Relevé du 2026-12-08, après les étapes 10 et 11 : la prochaine étape n'est pas celle qu'on croyait.** Le
chiffre « l'attention tête par tête, ~13 % » datait d'avant le pipeline des leçons. Deux relevés pris sur huit
pas, machine calme (charge 1,4), sur l'apprenti Granite 350M et les leçons mixtes :

| | Sans pipeline (`ATELIER_PIPELINE=0`) | Avec pipeline (le mode réel) |
|---|---|---|
| Durée de huit pas | 47,95 s | 31,23 s |
| Attention tête par tête, temps mural | 3,950 s + 4,393 s = **17,4 %** | 4,592 s + 5,387 s = **31,9 %** |
| Attentes du GPU | 19,65 s (41,0 %) | 20,94 s (37,9 %) |
| Travail élémentaire restant | 2,70 s (5,6 %) | 2,58 s (4,7 %) |
| **Temps où le GPU calcule** | 26,09 s sur 47,95 s = **54,4 %** | 28,65 s sur 31,23 s = **91,7 %** |

L'attention tête par tête est donc **le plus gros poste du processeur**, deux fois et demie ce que la feuille de
route annonçait : le pipeline a rogné tout le reste, et elle est restée.

**Le 91,7 % de la dernière ligne a d'abord été lu comme « le GPU est saturé », et c'était faux.** Ce chiffre est un
majorant : `gpu_milliseconds()` rend l'intervalle du **premier** tampon envoyé au bout du **dernier**, et une passe
en envoie 3,04 en moyenne (44 820 produits pour 14 720 passes) ; entre deux tampons, le GPU attend que le
processeur encode la suite, et ce trou est compté comme du calcul. Un **minorant** a donc été ajouté le même jour
(`gpu_busy_milliseconds()`, la somme des durées de chaque tampon, Gulliver 9.0.1) :

| Occupation du GPU, huit pas, pipeline actif | Deux passages |
|---|---|
| Majorant (intervalle premier → dernier) | 91,7 % et 91,5 % |
| **Minorant (somme des durées des tampons)** | **62,7 % et 62,0 %** |
| Trous intérieurs (le GPU attend le processeur) | ~29 % du pas |

**Le GPU n'est donc pas saturé** : il a entre 8,5 et 37,3 points de marge, et le plus probable est qu'il chôme
près du tiers du temps. Deux conséquences, et deux gisements au lieu d'un :

1. **L'attention tête par tête reste la candidate n° 1** (31,9 % du temps du processeur) : le GPU a la place de la
   prendre. Il faut toujours un softmax causal en Metal, qui n'existe nulle part dans le projet et dont l'`exp` ne
   rendra pas le dernier bit de `std::exp` — mais le critère de justesse du chantier n'est plus le bit (perte à
   0,0001 et accord à 0,03 point près, treize validations).
2. ~~**Les trous intérieurs des passes sont un gisement neuf, ~29 % du pas**~~ — **écarté le 2026-12-08 par la
   mesure** (Gulliver 9.0.2, plan `logs/plan-x9-trous-gpu.md`). Le relevé dit maintenant *où* le GPU attend, et
   **`dW o` concentre la quasi-totalité des trous** : 9,290 et 9,301 s sur trois passages, soit **29,6 % du pas**,
   contre 8,0 % à `dW qkv` et moins de 1 % aux trois autres sites ; `dE voc` et `dW down` sont même **négatifs**
   (leurs tampons se chevauchent, le GPU n'y attend pas). Or `dW o` est l'envoi après lequel le code dit lui-même
   que « le processeur enchaîne aussitôt sur `dO` », puis fait l'attention tête par tête. **Le temps où le GPU
   chôme (30,5 % du pas) et le temps où le processeur fait l'attention (31,9 %) sont le même temps, vu des deux
   côtés.** Grouper les envois est donc sans objet : à cet instant, le processeur n'a rien d'autre à envoyer. Il
   n'y a pas deux gisements mais un seul, et le point 1 est la seule issue.
3. **La demi-précision** passe après : elle vaut sur un GPU saturé, et il ne l'est pas.
4. **Le travail élémentaire restant** (2,70 s, 5,6 %) en dernier, comme déjà décidé : noyaux Metal partagés avec
   le moteur, et menace sur la justesse.

**La leçon, pour la troisième fois de ce chantier** : les étapes 0 et 8 avaient déjà été jugées sur des relevés
qui ne mesuraient pas ce qu'on croyait. Ici, une conclusion — « le GPU est le goulot, donc demi-précision d'abord »
— a été écrite, consignée et commitée sur un majorant, puis corrigée une heure plus tard par le minorant. Un
encadrement coûte dix lignes de Swift ; une conclusion tirée d'une seule borne coûte un chantier.


**La validation du chantier (2026-12-08) — ce que onze étapes de contrôles sur dix pas ne pouvaient pas voir.**
Le deuxième critère du chantier demandait « un entraînement complet » ; seuls les **dix premiers pas** avaient
été comparés, à chaque étape. L'entraînement complet a donc été refait à l'identique de l'élève 4 (même
apprenti, mêmes 4 788 leçons avec distributions, 2 époques, pas 5·10⁻⁵, lots de 16, λ = 1,0) et comparé **pas par
pas** à la trace de référence `build/atelier/eleve4.log`, produite le 2026-12-06 par le binaire **8.6.0**,
c'est-à-dire avant toute étape du chantier. Résultat : **les deux trajectoires divergent, et dès le pas 14** —
les contrôles à dix pas passaient à quatre pas de le voir.

Les témoins du binaire ont nommé la cause sans ambiguïté, sur trente pas chacun :

| Témoin | Résultat contre la référence |
|---|---|
| `ATELIER_GPU=0` (tout au processeur) | **trente pas tous identiques** — le chantier n'a pas touché au chemin processeur |
| `ATELIER_PIPELINE=0` | diverge au pas 14, aux mêmes chiffres — le pipeline des leçons est **innocent** |
| `ATELIER_NORME_SEQ=1` | diverge au pas 14, aux mêmes chiffres — la norme par blocs de l'étape 4 ter est **innocente** |

Et les trois variantes GPU sont **identiques entre elles** : le chemin GPU est **déterministe**, il n'est
simplement pas celui du processeur. Mieux : deux entraînements GPU lancés dans **deux séances distinctes**, à 47 minutes d'écart et sous des charges différentes, donnent des chiffres **identiques sur les 251 pas
comparés** — un entraînement se reproduit donc, ce qui n'allait pas de soi avec un second fil et une file de
commandes Metal. La cause est donc la seule qui ne se corrige pas : **MPS ne somme pas dans le
même ordre qu'Accelerate**. Le critère « identique chiffre pour chiffre » était intenable dès l'étape 1, dès
qu'un produit partait au GPU ; ce qui était vérifié, c'est que l'écart restait sous la quatrième décimale
affichée pendant treize pas.

**L'ampleur de la divergence, mesurée sur les 570 pas de l'entraînement** (285 par époque, numérotés de 1 à
570) : **458 pas sur 570 diffèrent**, et l'écart grandit, comme dans tout système qui accumule — au maximum
**0,0083** sur la perte (pas 392), **0,40 point** sur l'accord (pas 466), **0,88** sur la norme du gradient
(pas 455, environ 20 % de sa valeur) ; sur les cent premiers pas, 0,0001 et 0,0010 seulement. **Mais le
résultat, lui, se suit** : aux **treize** validations de l'entraînement — douze intermédiaires sur 120 leçons et
la mesure finale sur les 239 leçons mises de côté —, la perte et l'accord ne s'écartent jamais de plus de
**0,0001** et **0,03 point**, et le dernier pas donne 0,9834 / 78,09 % / 7,105 contre 0,9838 / 78,14 % / 7,121 à
la référence.

**La mesure finale, obtenue au quatrième passage (2026-12-08)** : `after: validation (239 lessons) loss 1.4014,
agreement 66.20 %`, contre **1,4014 / 66,22 %** à la référence. La perte est **identique au dix-millième**, l'accord
à **0,02 point**. C'est le chiffre qui dit ce que l'élève a appris, et c'est lui qui clôt la validation : le modèle
obtenu par le chemin GPU vaut celui du chemin processeur, à une tolérance que l'on sait maintenant écrire.

Les trois premiers passages n'avaient pas perdu ce chiffre pour une cause extérieure, comme cette section l'a
d'abord écrit : ils étaient tués faute de mémoire, par une fuite du chemin Metal trouvée et corrigée le même jour
(changement 76 des notes pour l'auteur, Gulliver 8.11.2). L'entraîneur perdait 161 Mo par pas ; les 570 pas
demandaient plus que les 64 Go de la machine, et le manque de mémoire tue sans laisser de rapport de plantage —
ce qui avait été lu comme une absence de cause locale.

**Ce que ce passage apporte en plus, et qui n'était pas son but** : une corroboration indépendante du ×2,82.
Sur les 570 pas, la vitesse médiane va de **523 tokens/s** à la référence (8.6.0, de 517 à 554) à **1 447** ici
(8.11.1, de 1 429 à 1 607), soit **×2,77** sur un entraînement entier au lieu de dix pas. Ce n'est **pas une
mesure** — deux séances différentes, aucune alternance, la règle du projet l'interdit —, mais c'est un ordre de
grandeur qui tombe à 2 % du chiffre établi par quatre tours alternés, et il porte sur 570 pas plutôt que dix.
Le quatrième passage, celui qui a livré la mesure finale, donne une médiane de **1 296 tokens/s** (de 1 173 à
1 619), soit ×2,48 : la machine portait en plus un relevé de mémoire toutes les trois minutes et une charge de
fond plus élevée. Deux ordres de grandeur sur deux séances, ni l'un ni l'autre n'étant une mesure.

**Ce que le chantier doit en retenir** : son critère de justesse n'est pas l'égalité au bit, qui est hors de
portée dès qu'on calcule sur le GPU, mais la **reproduction du résultat dans une tolérance écrite**. C'est
d'ailleurs ce que la première rédaction du critère disait (« le même accord à peu de chose près ») ; ce sont les
comptes rendus d'étape qui ont durci la formule au-delà de ce qu'ils vérifiaient.

**Plan de codage** : [logs/plan-x9-entraineur-gpu.md](../logs/plan-x9-entraineur-gpu.md) (écrit le 2026-12-06, relu
trois fois). Il ajoute une étape 0 — mesurer la part de chaque produit avant d'écrire du Metal — parce qu'un calcul
d'ordre de grandeur donne au bloc du vocabulaire environ un quart du travail seulement, soit un gain plafonné à
×1,35 s'il était seul porté ; et il porte des **blocs** de calcul, non des appels isolés, pour ne pas payer une
synchronisation par produit.
