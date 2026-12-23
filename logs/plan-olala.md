# Plan : lire Olala dans Gulliver (étape 11 du chantier)

Olala 1.0 mini (`OVHaiLLM/Olala-v1.0-mini-7A1B`, OVHai LLM, France, Apache-2.0) : 6,8 milliards de paramètres,
1,5 actif par token, 36 couches (29 à mémoire Mamba-3, 7 d'attention), texte seul, 32 768 tokens de contexte.
Fichier : `build/essais-olala/Olala-v1.0-mini-7A1B-q6_k.gguf` (6,3 Go, empreinte vérifiée), architecture `olala`.

**Juge** : le code PyTorch des auteurs (`build/hf-models/olala-1.0-mini-7a1b/`), parce que llama.cpp ne sait pas
encore calculer ce modèle (sa demande 33432 est ouverte). Le juge a besoin d'`einops`, posé dans
`build/torch-venv` seulement : Gulliver n'en dépend pas.

## Ce qui est déjà vérifié

- Les formules de l'original (C++) et celles des auteurs (Python) disent la même chose : mémoire, attention, experts,
  pas géodésique.
- Les vecteurs de mots du fichier ne sont pas normalisés (longueur moyenne 6,24, comme chez les auteurs). Il faut
  ramener chacun à la longueur 1 avant la première couche. Aucune métadonnée du GGUF ne le dit : c'est une règle de
  l'architecture.

## Les sous-étapes

| N° | Quoi | Fichiers | Vérifié par |
|---|---|---|---|
| 11a | Configuration : réglages lus, bornés, refus clairs ; taille de l'état | `engine/model_config.{h,cpp}`, `common/architectures.h` | `test_runtime synthetic`, refus un par un |
| 11b | Calcul sur le processeur | `engine/cpu_olala.cpp` (neuf), `cpu_runtime.{h,cpp}`, `CMakeLists.txt` | modèle synthétique : d'un coup = token par token = paquets ; reprise d'un état ; deux séquences ensemble |
| 11c | Juge | `tools/justesse_reference.py` | même premier choix que les auteurs, écart des logits, perplexité |
| 11d | Format de discussion « channels » : consigne, raisonnement, outils | `engine/chat_format.{h,cpp}`, `engine.cpp` | rendu comparé au gabarit jinja des auteurs ; `test_chat_format` |
| 11e | Service : import, réglages, vraie réponse ; livraison processeur | docs, version | test complet, essai dans un service isolé |
| 11f | GPU : noyaux de la mémoire, de l'attention, des experts | `metal_kernels.metal`, `metal_device.*`, `cpu_runtime_metal.cpp` | GPU contre processeur, perplexité, vitesse alternée |

Chaque sous-étape compile et passe ses tests avant la suivante. 11a à 11e font une version ; 11f une autre.

## Détails qui comptent

- **État d'une séquence** : 29 couches × 422 400 nombres (angles, mémoires, clé et entrée du token précédent), puis
  7 couches × 3 072 (dernière clé et dernière valeur avant décalage) : 49 Mo. L'ordre reste celui de
  `sequence_state_floats()` : couches à mémoire, puis couches d'attention.
- **Points de reprise** : chaque couche copie son état au token marqué par `token_checkpoint_`.
- **Attention** : le plafond doux des scores (`150·tanh(s/150)`) s'ajoute dans `attention()` après le calcul des
  scores ; il ne s'exécute que si le modèle le demande, donc rien ne bouge pour les autres.
- **Fenêtre glissante** : 32 768 ; le contexte est borné à cette valeur, la fenêtre ne coupe donc jamais rien.
- **Première position** : la clé du premier token n'est pas décalée, mais elle est gardée pour le suivant.
- **GPU** : refusé avec une raison claire jusqu'à 11f ; calculé depuis la 9.29.0.

## Ce qui pourrait casser ailleurs

- `attention()` sert à tous les modèles : perplexité de Qwen3-4B (14,8828) et Qwen3.5-4B (12,1774) à revérifier.
- Le catalogue compte les architectures (`common/architectures.h`) : tests de `host` et textes qui les nomment.
- La mesure du lundi reconstruit le moteur depuis l'arbre de travail : il doit être entier et testé avant lundi 8 h.

## Trois relectures

1. **Retiré** : la norme par `rope`, le mode multi-fenêtres et `d_state` impair, que ce modèle n'emploie pas : ils
   sont refusés, pas programmés. Retiré aussi le passage par le chemin commun des experts de Mistral : autre
   activation, autre somme ; une fonction courte à part se relit mieux.
2. **Ajouté** : la normalisation des vecteurs de mots, trouvée en mesurant le fichier ; le juge avant le format de
   discussion, car un format juste sur un calcul faux ne se voit pas ; la non-régression des deux Qwen.
3. **Changé** : le GPU passe en dernier et dans sa propre version, pour que lundi trouve un moteur complet même si
   ses noyaux ne sont pas finis ; l'essai PyTorch se fait service arrêté (27 Go en mémoire).

## Le plan de 11f : Olala sur le GPU

But vérifiable : `gpu_ready()` accepte Olala ; perplexité GPU à moins de 1 % de celle du processeur (512 positions, en
paquets de 8 et en lecture d'un coup) ; écriture et lecture plus rapides, en mesures alternées ; les autres modèles
gardent leurs chiffres au même nombre près.

| Étape | Fichiers | Ce qui se fait | Vérification |
|---|---|---|---|
| f1 | `metal_kernels.metal`, `metal_device.{h,cpp}` | plafond doux des scores : champ `cap` en fin de `attention_args`, posé par `kv_layout::cap` (0 = aucun), appliqué avant le masque dans les trois noyaux d'attention | Qwen3-4B et Qwen3.5-4B au même chiffre |
| f2 | les mêmes | noyaux neufs : `relu_square`, `turn_towards`, `mamba3`, `factor_rows`, `shift_rows`, `heat_queries`, `signal_gate` | chacun contre un calcul C++ simple, dans `test_runtime` |
| f3 | `cpu_runtime_metal.cpp` | `set_gpu` (géométrie, matrices, vecteurs), `grow_gpu` (tampons), `run_gpu` (branche à part, sans norme finale) | petit modèle fabriqué : GPU contre processeur, pas à pas et d'un coup, deux séquences, reprise |
| f4 | aucun | vrai modèle, service arrêté si la mémoire l'exige | perplexité, vitesse alternée, texte glouton |
| f5 | `hub.cpp`, `model_assess.cpp`, tests, docs | `processor_architectures` vide, `model_on_gpu` vrai, version suivante | test complet |

Les noyaux :

- **`mamba3`** : un groupe par (tête, segment), un fil par ligne de mémoire (P) ; tokens l'un après l'autre. Les angles,
  clés et lectures tournées sont préparés en commun (mémoire de groupe), puis chaque fil tient sa ligne de N canaux.
  L'état se met à jour sur place, dans la même zone que le processeur et dans le même ordre.
- **`shift_rows`** : une clé dépend de la clé non décalée d'avant : les lignes brutes restent dans un tampon à part, la
  sortie va dans un autre ; la première du segment lit l'état, la dernière brute y est écrite, après la lecture.
- **`heat_queries`** : `softmax_scaler[tête] × log(min(position + 1, fenêtre))`, avant la rotation du cache 8 bits.
- **`signal_gate`** : après `restore_outputs`, retire la tête de bruit de chaque groupe, puis applique la porte.

Trois relectures :

1. **Retiré** : le détour par les tampons de copies du flux de Mistral ; Olala n'a qu'un courant, `x`. Retirée aussi
   l'idée de glisser la chaleur par tête dans `rms_norm`, dont les poids servent à toutes les têtes.
2. **Ajouté** : la borne de l'argument de `tanh`, qui déborde sur Metal pour les grandes valeurs ; deux séquences dans
   une même passe ; la sauvegarde des lignes brutes avant l'écriture de l'état.
3. **Changé** : le plafond passe en premier, seul, car il touche tous les modèles : sa non-régression se juge avant
   d'ajouter le reste. Si f4 n'est pas juste dimanche soir, `set_gpu` garde son refus et lundi mesure le processeur.

## Avancement

- 2026-12-23 : 11f fait (9.29.0). Neuf noyaux Metal. Écart de 2 à 6 % sur les textes longs : le plafond doux de
  l'attention (`cap · tanh(x / cap)`) manquait dans `attention_nax`, la version des accélérateurs du M5 ; corrigé, et
  `test_metal` le contrôle (défaut remis : deux contrôles échouent). 4 096 tokens : 8,7926 (GPU) contre 8,7959
  (processeur). Juge, 1 020 positions : 16,704 GPU, 16,710 pas à pas, 16,736 processeur, 16,627 auteurs.

- 2026-12-23 : 11d fait. Format « channels » : six conversations (simple, raisonnement moyen et haut, consigne, outils
  avec et sans raisonnement) écrites mot pour mot comme par le gabarit jinja des auteurs. Effort de raisonnement « medium » par
  défaut, comme chez eux. Reste à voir de vraies réponses (11e).
- 2026-12-23 : 11e fait (9.28.0). Essai dans un service isolé : import 5 s, réponse juste en français, appel d'outil et
  retour d'outil corrects, raisonnement coupé ou réglé. Trouvé en essayant : nom interne à rallonge (remplacé par celui
  du fichier au-delà de 60 lettres), raisonnement non annoncé, contexte annoncé à 100 000 au lieu de 32 768. Le banc du
  lundi le mesure sans changement (processeur). Reste 11f : le GPU.
- 2026-12-23 : 11a, 11b et 11c faits. Juge : le code PyTorch des auteurs (`tools/justesse_reference.py …
  --code-des-auteurs`, service arrêté). Sur 510 positions : perplexité 14,1618 contre 14,0561, même premier choix
  94,7 %, divergence 0,005 ; l'écart qui reste mêle l'arrondi du fichier Q6_K et le cache sur 8 bits. Petit modèle
  synthétique : d'un coup = par morceaux = repris, et 27 réglages faux refusés. Qwen3-4B et Qwen3.5-4B : perplexités
  identiques à la 9.27.0, processeur et GPU.
- 2026-12-23 : plan écrit, fichier et formules vérifiés.
