# Plan : affiner un modèle sur les thèmes de papy cyber (décidé le 2026-12-23)

Demande de l'humain : « J'aurais préféré du fine-tune sur mes thèmes habituels, cyber, ia, gestion de la ville du projet
eux ». Les 202 thèmes généraux (`atelier/themes.txt`) ont servi à l'apprenti, qui doit savoir parler de tout ; ils ne
conviennent pas à un modèle spécialisé.

## Choix

- **Élève : Qwen3 4B Instruct 2507**, en LoRA de rang 16, base compressée (pic mesuré : 8,7 Go). Le 350M est trop petit
  pour devenir compétent : il reste l'apprenti qui fait gagner de la vitesse.
- **Maître : Qwen3 30B A3B Instruct 2507 (version abliterated, déjà installée)**. Même famille, et le même
  vocabulaire (vérifié : 151 936 tokens et 151 387 fusions identiques) : les distributions du maître sont utilisables. Il refuse moins les questions de sécurité.
- **Trois parts égales** : cybersécurité, IA, ville d'Eux. `atelier/themes-papy-cyber.txt` pour les questions.
- **Eux** : les vraies consignes du jeu (`Conseil.cs` : conseiller, maire en JSON) et les fiches de
  `v2/unity/Assets/StreamingAssets/Doctrines/`, avec des états de ville tirés au hasard. Le dépôt `eux` est lu, jamais modifié.
- Aucune conversation de l'humain.

## Étapes

1. Vérifier : même vocabulaire pour les deux modèles ; `atelier_maitre` sait lire le maître (MoE) et son gabarit de discussion.
2. Questions cyber et IA, relues par sondage avant d'écrire les réponses.
3. Leçons d'Eux : `atelier_maitre` doit accepter une consigne système et des textes de plusieurs lignes (à coder).
   Une réponse du maire qui n'est pas un JSON valide, ou qui sort des bornes du jeu, est jetée.
4. Réponses, puis distributions. Mettre de côté avant tout affinage une leçon sur vingt, et des fiches entières d'Eux jamais vues.
5. Mesurer la vitesse sur 20 pas, en déduire la durée, puis affiner.
6. Juger, élève contre 4B d'origine : leçons de contrôle, sondes de cybersécurité, épreuve de 40 questions (rien ne doit
   baisser), part de JSON valides du maire, perplexité sur un texte ordinaire.

Critère : gardé s'il gagne sur les leçons de contrôle **et** sur les sondes ou le JSON du maire, sans perdre à l'épreuve.

## Durée mesurée (2026-12-24, 1 h 51 à 2 h 11)

Le maître, sur le processeur à côté du service, écrit 58 avis en 20 minutes (174 par heure, environ 110 tokens chacun).
**Décidé : garder les trois parts entières.** Estimations, à remesurer sur les premières réponses de chaque part : 3 h
pour les avis restants, 5 à 6 h pour les 200 maires, 12 à 16 h pour les 916 réponses sourcées (textes longs à lire), puis
environ 9 h de fine-tuning. Cela tient avant le lundi 28 à 1 h. Si un retard dépasse une demi-journée, réduire les trois
parts ensemble pour qu'elles restent égales.

## La consigne du maire a changé (2026-12-24)

Eux a changé dans la nuit : la dépense permise, l'impôt le plus haut et le prix de l'îlot sont lus dans la ville, et une
phrase rappelle ce qui se vote à part. **Décidé** : apprendre la consigne d'aujourd'hui, celle que le jeu enverra, et non
celle de la veille. Pour une grande ville sans loi votée, les bornes sont les mêmes (300 sous, 120 %, 120 sous l'îlot) : la
façon de juger les réponses ne change pas, et les avis déjà écrits servent tels quels.

- `atelier/eux.h` lit une constante du même fichier et une variable écrite avec un point ; `test_atelier_eux` le vérifie.
- Première relecture, ajouté : une constante faite d'elle-même est refusée. Deuxième, retiré : lois, bourg et mandat du
  maire, qui demanderaient d'autres villes et d'autres avis. Troisième, changé : les valeurs sont dans `eux.h`, pour le test.
- Limite : ces leçons ne montrent ni un bourg, ni une ville sous une loi votée.

## Ce qui peut mal tourner

- L'élève imite le maître, erreurs comprises : il gagne du style et des réflexes, pas des faits que le maître ignore. Les faits
  exacts (normes, guides) restent l'affaire de la recherche dans les documents.
- Mémoire : le maître occupe 18,6 Go, et le service reste toujours chargé (Eux et Kate en dépendent). Sur le GPU, à côté du
  service et pendant qu'Eux joue, il a fait passer le swap de 9,8 à 29,9 Go et une demande au service a dépassé 60 s
  (2026-12-23). **Il tourne donc sur le processeur** (`ATELIER_GPU=0`, `ATELIER_COEURS=6`) : ses poids restent des pages du
  fichier, que macOS peut jeter sans rien écrire. Essai avec 8 cœurs, à côté de l'affinage du 350M : 20 questions en 49 s,
  aucun swap de plus, une réponse du service en 5,0 s (2 à 7 s quand Eux joue). Sur un
  passage plus long (6 cœurs), le swap est monté une fois de 10,9 à 15,4 Go, puis plus rien ne s'est écrit : sans doute des
  pages inactives rangées pour faire place au fichier. Jamais pendant un test complet.
- Questions à écarter avant les réponses : celles qui renvoient à un texte ou à un code absent (« [code fourni] »).
- Le service comme auteur des leçons : mesuré et écarté tant qu'Eux joue (réponses courtes jusqu'à 11 s).
- Lundi 28 décembre, 1 h et 8 h : rien ne doit tourner.

## Relectures

1. **Retiré** : le 350M comme élève (trop petit pour se spécialiser).
2. **Ajouté** : les fiches d'Eux mises de côté, et le tri des JSON du maire.
3. **Changé** : la vérification du vocabulaire passe en premier, car tout le reste en dépend.

# Plan de codage : les leçons de la ville d'Eux (étape 3)

## Ce que le changement touche, dans l'ordre

1. **`atelier/eux.h`** (neuf) : tout ce que Gulliver sait du jeu, sans GPU ni modèle.
   - `consigne_cs(source, nom)` : relit une consigne dans le texte de `Conseil.cs` (chaînes C# mises bout à bout,
     `{nom}` et `fiche` remplacés). La consigne n'est pas recopiée dans Gulliver : si le jeu change, les leçons suivent.
   - `roles_cs(source)` : la table rôle → fiche de `ChargeurFiches.cs`.
   - `ville` : l'état tiré au hasard et `decrire()`, mot pour mot comme `EtatVille.Decrire()`.
   - `decision(texte, ville, conseillers)` : trois verdicts, `illisible`, `hors des bornes`, `juste` (avec la raison).
2. **`atelier/situations-eux.txt`** (neuf) : une situation par ligne, `{Q}` pour un quartier.
3. **`atelier/eux_main.cpp`** (neuf, cible `atelier_eux`), trois commandes :
   - `conseillers <depot eux> situations.txt <conseils> <graine> dossier` : écrit `conseillers.jsonl` et
     `conseillers-controle.jsonl` (fiches et situations jamais vues) ;
   - `maire <depot eux> reponses.jsonl sortie.jsonl` : regroupe les avis d'un même conseil et écrit la demande au maire ;
   - `juger reponses.jsonl [garder.jsonl]` : compte les décisions justes ; avec le deuxième fichier, garde celles-là.
4. **`atelier/maitre.cpp`** : `reponses` et `questions` inchangées pour un `.txt`. Si le fichier finit par `.jsonl`, chaque
   ligne est `{"system","user",…}` ; la réponse part dans les leçons **et** en texte dans `<lecons>.jsonl`.
   Un maire jeté : `reponses` ne connaît pas le jeu ; `atelier_eux trier lecons.bin reponses.jsonl gardees.bin` le fait après.
5. **`tests/test_atelier_eux.cpp`** : consigne relue d'une source d'essai, description d'une ville comparée à un texte attendu,
   décisions justes, hors bornes et illisibles. Il ne lit pas le dépôt `eux` (absent d'une autre machine).
6. `CMakeLists.txt`, `tools/test_macos.sh` : la cible et le test, après la livraison de la 9.32.0.

## Vérifications

- Test unitaire vert ; une consigne extraite relue à l'œil contre `Conseil.cs`.
- Dix réponses du maître lues avant d'en écrire des centaines.
- Une question `.txt` donne les mêmes tokens de leçon qu'avant le changement de `maitre.cpp`.

## Ce qui pourrait casser

- Un prompt du maire est long (environ 1 700 tokens) : la place réservée passe de 2 048 à la taille du plus long prompt.
- L'ordre des réponses n'est pas celui des demandes (huit à la fois) : chaque réponse garde sa demande avec elle.
- Le format de la description dépend du jeu : le test fige l'état du 2026-12-23.

## Relectures

1. **Retiré** : les répliques du débat (un tour de plus à écrire pour une phrase) et l'écriture des situations par le modèle.
2. **Ajouté** : le contrôle par fiches jamais vues, le verdict à trois niveaux, la comparaison du mode `.txt` avant et après.
3. **Changé** : le tri des décisions sort de `atelier_maitre`, qui ne doit rien savoir du jeu.

# Plan de codage : des réponses tirées de sources (étape 4, 2026-12-24)

## Pourquoi changer l'étape 4

Neuf réponses du maître lues : il **invente** hors de ses connaissances sûres (un « temple de la Salamandre » aux
Buttes-Chaumont, le décodage spéculatif pris pour du préchargement de pages web), et il écrit long, avec des emojis, jusqu'à la
coupure à 400 tokens. Faire apprendre cela à l'élève lui apprendrait à inventer. On lui apprend plutôt un **réflexe** utile à
Gulliver : lire les extraits qui accompagnent la question, y répondre fidèlement et sobrement, et dire quand ils ne suffisent pas.

## Ce que le changement touche, dans l'ordre

1. **Sources**, dans `build/themes/sources/` (jamais commitées), une par fichier : les référentiels de
   `~/ressources-tortuetech/referentiels/` (hors alpinisme, cuisine et jardinage), des articles de Wikipédia en français (texte seul,
   CC BY-SA 4.0 ; titres, adresses et numéros de version notés dans `sources.tsv`), des documents de mesure de Gulliver.
2. **`atelier/sources.h`** (neuf) : charger un dossier, le découper (`rag_chunk`), chercher par les mots (`rag_engine`), et bâtir
   la demande dans le format de Gulliver (`excerpts_block`, et le vrai `system_prompt` du service).
3. **`atelier/sources_main.cpp`** (neuf, cible `atelier_sources`) : `demandes questions.txt dossier graine sortie controle`.
   Une question sur vingt va au contrôle ; une sur dix reçoit exprès les extraits d'une autre question (cas « les
   extraits ne le disent pas »).
4. **`atelier/maitre.cpp`** : champ facultatif `system_lecon` d'une demande : le maître reçoit `system` (avec les consignes de
   sobriété), la leçon garde `system_lecon`, celui de Gulliver. À compiler seulement quand le maître ne tourne plus.
   Le maître dit aussi si sa réponse est finie (`finie`), pour écarter les réponses coupées.
5. Tri des réponses : coupées, avec emoji, ou qui affirment un nombre absent des extraits et de la question.
6. **Affinage sur les seuls tokens choisis** (`lambda` 0) : les distributions seraient calculées sans la consigne de sobriété et
   tireraient l'élève vers les réponses longues. Cela évite aussi un passage entier du maître.

## Vérifications

- Test unitaire : demande bâtie, extraits de la bonne source, cas sans réponse, même graine, mêmes demandes.
- Dix demandes et dix réponses lues avant d'écrire les autres.

## Ce qui pourrait casser

- Une recherche par les mots trouve mal une source en anglais pour une question en français : Wikipédia couvre ces thèmes.
- Un extrait hors sujet reçoit une réponse inventée : c'est ce que cherchent la lecture et le tri des nombres.
- Prompts plus longs (environ 1 500 tokens) : budget de 4 000 caractères par question.

## Relectures

1. **Retiré** : la recherche par le sens (elle chargerait le service) et les distributions.
2. **Ajouté** : `system_lecon`, le cas « ne le disent pas », le tri des nombres, la trace des sources.
3. **Changé** : les sources avant le code, pour choisir le budget sur des textes réels.

## La consigne des réponses sourcées, corrigée (2026-12-24)

Sur les 13 premières réponses où les extraits couvraient le sujet, 7 parlaient des extraits, souvent pour dire que la réponse
manquait avant de la donner. L'élève aurait appris à refuser à tort. Le calcul a été arrêté au bout de 8 minutes.

- `consigne_sourcee` : répondre tout de suite, et dire à la fin seulement ce qui manque.
- `consigne_absente` : dire en deux phrases que la réponse n'y est pas, sans énumérer.
- `trier` écarte aussi une réponse de plus de 500 octets qui commence par dire que les extraits n'ont pas la réponse.

Les demandes gardent les mêmes extraits : seule la consigne du maître a été remplacée.

Relecture des 16 premières réponses après correction : plus aucun refus suivi d'une réponse. Près d'une réponse sur deux finit
par « Il manque une partie importante… », le plus souvent sans raison. `trier` retire cette phrase (9.34.4), sans refaire le
calcul. Essai sur 19 réponses : 17 gardées, dont 8 raccourcies. Limite connue : une réponse sur le sel prend SHA-1 en exemple,
comme sa source ; à surveiller dans les leçons sur les mots de passe.

# Plan de codage : écarter les réponses brodées sur un sujet absent (2026-12-26)

## Pourquoi

Cinq réponses tirées au hasard parmi les 536 écrites : trois ne tiennent pas (QLoRA jamais expliqué, cache KV et IDOR brodés),
car les extraits ne parlent pas du sujet. Compté sur l'ensemble : 67 réponses (12,5 %) portent sur un terme précis de la
question absent des extraits, sans le dire. L'élève apprendrait à inventer. `trier` retire en plus la phrase « Il manque… » de
ces réponses, alors qu'elle y est justifiée.

## Ce que le changement touche, dans l'ordre

1. `atelier/sources.h` : `termes_absents(demande)` rend les termes précis de la question (sigle, nom propre, mot avec chiffre)
   que les extraits n'ont pas ; `avoue(reponse, termes)` dit si la réponse le reconnaît, dans sa première phrase ou dans une
   phrase qui nomme le terme ; `defaut` écarte la réponse qui ne le reconnaît pas.
2. `atelier/sources_main.cpp` : la phrase finale sur ce qui manque reste quand un terme est absent.
3. `tests/test_atelier_sources.cpp` : un cas par règle.
4. Version, notes de version, journal, reprise.

## Vérifications

Test vert ; nombre de réponses gardées avant (471) et après ; dix réponses écartées et dix gardées relues à l'œil.

## Ce qui pourrait casser

- « RAG » se trouve dans « fragment » : comparer des mots entiers, sans la casse, pluriel admis.
- Moins de leçons : de 67 au plus ; les trois parts devront rester égales.

## Relectures

1. **Retiré** : la demande au maître de réécrire ces réponses (des heures de calcul pour 12 % des leçons).
2. **Ajouté** : garder « Il manque… » quand c'est vrai ; le pluriel des sigles.
3. **Changé** : une excuse vague à la fin ne suffit pas, il faut que la phrase nomme le terme absent.

# Plan de codage : dire au maire ce qu'il peut commander (2026-12-26)

Depuis la 0.68.1, `Decrire()` ajoute au jeu ce que la caisse peut payer et ce que chaque quartier accepte (îlots, squares).
Les 200 demandes au maire, pas encore envoyées au maître, ne l'ont pas. Même décision que le 2026-12-24 : apprendre la
consigne d'aujourd'hui.

1. `atelier/eux.h` : `quartier::squares` (−1 : pas compté), lu et écrit dans le JSON ; `avec_limites(texte, ville)` ajoute les deux
   lignes à une description ; `juger` refuse plus de squares que le quartier n'en permet.
2. `atelier/eux_main.cpp` : `maire` tire les squares au sort (graine : le numéro du conseil) et complète la description.
3. `tests/test_atelier_eux.cpp`, puis `maire.jsonl` réécrit, une demande relue contre `EtatVille.cs`.

Relectures. 1. **Retiré** : refaire les 600 avis des conseillers (3 h 30 de calcul ; deux lignes de plus ne les rendent pas faux), les
urgences, les rues et le bourg. 2. **Ajouté** : le refus par le juge. 3. **Changé** : une seule fonction ajoute les lignes, pour les avis
déjà écrits comme pour une ville neuve. Le tri des anciens avis ne doit pas bouger (546 gardés).
