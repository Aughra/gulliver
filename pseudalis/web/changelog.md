# Notes de version de Pseudalis

Pseudalis pour macOS sur puce Apple, version dérivée de Pseudalis Community (Cydral Technology), maintenue par papy cyber. Le fork numérote Pseudalis à part de l'original à partir de 2.0.0. Les numéros suivent la gestion sémantique des versions : majeur pour une rupture, mineur pour une fonction nouvelle, correctif pour une correction. Les versions sont présentées de la plus récente à la plus ancienne ; avant 2.0.0, la section porte le numéro de la version de l'original sur laquelle reposait le fork.

> **Fin de ces notes.** Depuis Gulliver 8.0.0 (3 décembre 2026), Pseudalis est l’anonymisation de Gulliver : elle porte la version de Gulliver, et ses changements sont dans les notes de version de Gulliver.

## 4.1.1 — 3 décembre 2026

### Plateforme

- **Le code passe à `gulliver/pseudalis/`**, à la racine du dépôt, avec Gulliver, qui sort du dossier de dlib. Aucun changement de comportement.

---

## 4.1.0 — 3 décembre 2026

### Plateforme

- **Un seul code avec Gulliver.** Pseudalis vit dans l'espace de noms `gulliver::pseudalis` et prend le code commun de Gulliver au lieu de ses propres copies : le JSON (`common/json.h`), le journal (`common/log.h`), la plate-forme (`common/platform.h`), les erreurs à montrer (`host/user_error.h`) et le chiffrement (`host/crypto.h`). Ses copies sont retirées (8 fichiers). Il ne garde à lui que deux choses (`common/commun.h`) : son journal, un second exemplaire de celui de Gulliver, écrit dans son dossier (`logs/service.log`), et son dossier de données (`PSEUDALIS_HOME`). Le moteur prend aussi le JSON de Gulliver.
- Vérifié sur les objets compilés : aucun fichier de Pseudalis n'appelle le journal ni le dossier de données de Gulliver.
- **Une seule commande pour tous les tests** : le test complet de Gulliver (`tools/test_macos_copie.sh`) enchaîne celui de Pseudalis sur la même copie des programmes ; ses étapes s'ajoutent au résumé (« pseudalis: … ») et ses échecs au total. Lancé seul sur une copie, le test de Pseudalis ne la reconfigure pas.

---

## 4.0.11 — 2 décembre 2026

### Plateforme

- **Une seule construction avec Gulliver.** `pseudalis/CMakeLists.txt` fait partie de la construction de Gulliver (`add_subdirectory`) et ne se lance plus seul : `cmake -S dlib/dlib/external/gulliver -B build/macos-gulliver` bâtit le service, les deux moteurs, les tests et les outils des deux applications. Le moteur se construit directement dans `bin/lib/libpseudalis-engine.dylib`, sans copie ; `build/macos-pseudalis` ne sert plus.
- **Programmes renommés** pour ne plus croiser ceux de Gulliver, fichiers source compris : `test_pseudalis_engine`, `test_pseudalis_host`, `test_pseudalis_crypto`, `test_pseudalis_unicode`, `test_pseudalis_outils` (ex-`test_outils_moteur`), `test_pseudalis_modeles` (ex-`test_modeles_moteur`) dans `tests/`, et `pseudalis_bump_version`, `pseudalis_essai`, `pseudalis_juge` (ex-`juge_moteur`) dans `tools/`.
- Le moteur reste lié comme avant (zlib, libc++, libSystem), sans les cadriciels que Gulliver lie à ses propres programmes : même taille et mêmes fonctions exportées que celui de la construction séparée.
- Vérifié : construction sans avertissement ; juge, 0 différence sur 28 documents (182 demandes) ; test complet de Pseudalis par Gulliver, 41 étapes sur 41 ; test complet de Gulliver, 0 échec.

---

## 4.0.10 — 2 décembre 2026

### Plateforme

- **Le code de Pseudalis est rangé dans le dossier de Gulliver** (fusion, phase 3, étape 3.4, fin de la phase) : `dlib/dlib/external/pseudalis/` devient `dlib/dlib/external/gulliver/pseudalis/`, sans changement de contenu. Le dossier de dlib ne contient plus rien de Pseudalis. La construction reste à part (`cmake -S dlib/dlib/external/gulliver/pseudalis -B build/macos-pseudalis`), et Gulliver copie toujours son moteur.
- Vérifié : constructions de Pseudalis et de Gulliver sans avertissement depuis le nouveau dossier ; test complet de Pseudalis par Gulliver ; test complet de Gulliver.

---

## 4.0.9 — 2 décembre 2026

### Plateforme

- **Pseudalis se construit sans dlib** (fusion, phase 3, étape 3.3). Sa construction ne fait plus `add_subdirectory` de dlib et ne lit plus aucun de ses fichiers (vérifié sur les dépendances enregistrées par Ninja, dans un dossier de construction neuf) :
  - les poids des deux modèles appris (`slm_document_anonymizer_ex.h`, écrit par l'exemple de dlib qui les entraîne) sont copiés dans `engine/modeles/` ; `PSEUDALIS_MODELS_HEADER` désigne toujours un autre en-tête, celui d'un nouvel entraînement ;
  - le SQLite des tests est celui de macOS, comme dans Gulliver, qui compile déjà le service de Pseudalis avec lui ; le magasin règle lui-même WAL, `synchronous=FULL`, les clés étrangères et `secure_delete` ;
  - `test_host` n'a plus besoin de cpp-httplib ni de Mbed TLS.
- Vérifié : construction sans avertissement ; juge, 0 différence sur 28 documents (182 demandes) contre la référence 4.0.1 ; les quatre empreintes de dlib retrouvées ; test complet de Pseudalis par Gulliver.

---

## 4.0.8 — 2 décembre 2026

### Plateforme

- **Les tests de comparaison se passent de dlib** (fusion, phase 3, étape 3.2). `test_outils_moteur`, `test_modeles_moteur`, `test_crypto` et `test_unicode` ne comparent plus chaque résultat à celui de dlib (et de Mbed TLS pour le base64) : chacun garde l'empreinte SHA-256 des résultats de dlib sur les mêmes entrées (`tests/empreinte.h`), relevée une fois par le même test compilé contre dlib. Une seule différence d'un octet change l'empreinte. Empreintes relevées et retrouvées par le code de Pseudalis : 64 400 résultats pour les petits outils du moteur, 12 000 textes (graines 20261202, 1 et 2) pour les deux modèles appris, 12 000 résultats pour le chiffrement du service, 9 954 810 pour les outils de texte.
- `test_modeles_moteur` ne lit plus le corpus du juge : ses textes sont tous composés par lui. Il tourne en 47 s au lieu de 112 s pour la version dlib.
- `test_host` ne prend plus à dlib son HMAC ni sa liste des types : il passe par le HMAC du service et la copie du moteur.
- Le test complet gagne deux étapes, `test_crypto` et `test_unicode`, qui n'y étaient pas : 42 étapes sur 42.

---

## 4.0.7 — 2 décembre 2026

### Performances

- Protection d'un texte de 30 029 octets sur le Mac mini, mesures alternées (6 essais) : 0,45 s (66 Ko/s) contre 0,97 s (31 Ko/s) pour le moteur 4.0.1 sur dlib, soit 2,1 fois plus vite.

### Plateforme

- **Le moteur de Pseudalis ne contient plus dlib** (phase 2 de la fusion, étape 2.7 : fin de la phase). `libpseudalis-engine.dylib` se construit sans `dlib/all/source.cpp` ni le dossier de dlib dans ses chemins d'inclusion ; il ne contient plus aucun symbole de dlib et passe de 12,1 à 9,2 Mo. Il se compile désormais avec les avertissements de Pseudalis (`-Wall -Wextra`), sans avertissement. `engine/base/dlib_restant.h` est retiré ; `test_engine` passe par les copies du moteur.
- Restent sur dlib, jusqu'à la phase 3 : les tests qui comparent le moteur et le service à dlib (`test_outils_moteur`, `test_modeles_moteur`, `test_crypto`, `test_unicode`), le SQLite et le cpp-httplib des tests.
- Vérifié : juge, 0 différence sur les 28 documents (182 demandes) ; `test_engine` vert ; test complet de Pseudalis par Gulliver 40 étapes sur 40.

---

## 4.0.6 — 2 décembre 2026

### Plateforme

- **Le modèle des passages ne passe plus par le réseau de neurones de dlib** (phase 2, étape 2.6). Le petit transformer qui repère les passages (dimension 64, 2 couches, 2 têtes) est lu tel que dlib l'a écrit et calculé par le moteur lui-même (`engine/privacy/pii_span_network.h`), en C++ simple, avec les mêmes opérations dans le même ordre que le code processeur de dlib. Les logits et la confiance de chaque passage sont identiques au bit près. Pour y arriver, chaque couche a été comparée à celle de dlib : le produit de matrices de dlib fusionne ses multiplications-additions, sa norme RMS non, sa rotation RoPE en partie, et le produit des scores de l'attention change de forme selon la taille (vectorisé par le compilateur pour les fenêtres de moins de 29 octets) ; le moteur reproduit chacun de ces cas.
- Le calcul ne garde rien d'un appel à l'autre : plusieurs fils appellent le modèle en même temps, sans verrou ni copies du réseau.
- L'entraînement du modèle sort du moteur : il reste à dlib et à l'atelier.
- Vérifié : `test_modeles_moteur`, trois graines, 12 042 textes, 117 606 passages du modèle et 108 230 du marqueur, 0 texte qui diffère ; juge : 0 différence (182 demandes) ; `test_engine` vert.

---

## 4.0.5 — 2 décembre 2026

### Plateforme

- **Le marqueur de séquences ne passe plus par le SVM de dlib** (phase 2, étape 2.5). Le moteur lit les poids du marqueur au format de dlib par sa propre lecture (`base/serialisation.h` : entiers, chaînes, booléens, flottants, matrices), et calcule l'étiquetage le plus probable lui-même (Viterbi d'ordre 1, pas à pas comme dlib, égalités comprises). L'entraînement du marqueur, qui demande le SVM structurel de dlib, sort du moteur : Pseudalis ne s'entraîne jamais.
- Nouveau test `test_modeles_moteur` : les deux modèles appris lus des mêmes octets par dlib et par le moteur, sur les textes du corpus du juge et 4 000 textes composés au hasard ; marqueur : 36 008 passages, 0 texte qui diffère (confiance comprise, au bit près). Une transition volontairement inversée y fait différer 415 textes : le test voit bien. Le test complet le lance : 40 étapes.
- Vérifié par le juge : 0 différence (182 demandes) ; `test_engine` vert.

---

## 4.0.4 — 2 décembre 2026

### Plateforme

- **Le ZIP, les documents et la détection, hors des deux modèles appris, ne prennent plus rien à dlib** (phase 2, étapes 2.2 à 2.4). Le compresseur et le décompresseur deflate, les paquets Office, le texte et la réécriture des PDF, le lecteur XML, la reconnaissance des types de fichiers, les règles de détection, les lexiques, les dates, le pseudonymiseur et les anonymiseurs se compilent seuls, sans le dossier de dlib. Il leur suffisait de l'erreur de base, de la constante pi (même valeur que dlib) et des vérifications internes (`PSD_CHECK`).
- Le compresseur reste celui copié de dlib : zlib écrit d'autres octets (essayé sur 4 fichiers du corpus, 3 diffèrent), et la règle de cette phase est l'identité des documents produits.
- Vérifié par le juge : 0 différence sur les 28 documents (182 demandes) ; `test_engine` et `test_outils_moteur` verts.

---

## 4.0.3 — 2 décembre 2026

### Plateforme

- **Les petits outils du moteur ne viennent plus de dlib** (phase 2, étape 2.1). SHA-256, HMAC, PBKDF2 et AES passent par CommonCrypto, qui se sert des instructions AES de la puce ; HKDF, FF1 et le chiffrement des adresses IP sont bâtis dessus. Le CRC-32 vient de la zlib de macOS, le décodage base64 des modèles est réécrit, et le hasard reste celui d'`arc4random_buf`. L'erreur de base du moteur (`psd::error`) remplace celle de dlib, avec les mêmes textes.
- Nouveau test `test_outils_moteur` : chaque outil comparé à celui de dlib sur des entrées tirées au hasard, 63 400 comparaisons, 0 différence. Le test complet le lance : 39 étapes.
- Vérifié par le juge : 0 différence sur les 28 documents (182 demandes).

### Corrections

- Le base64 de dlib lisait sa table de décodage une case après sa fin pour l'octet `0xFF` (AddressSanitizer : `heap-buffer-overflow`) ; corrigé dans dlib, et le décodage du moteur saute cet octet comme tout caractère hors de l'alphabet.

---

## 4.0.2 — 2 décembre 2026

### Plateforme

- **Le moteur porte sa propre copie du code de dlib.** Le chiffrement, le ZIP, les documents et la détection des données personnelles (`dlib/crypto`, `dlib/zip`, `dlib/documents`, `dlib/privacy`, `crc32`, `base64` et la reconnaissance des types de fichiers) sont repris dans `engine/`, dans l'espace de noms `psd`. Le moteur ne les prend plus à dlib. Ce qu'il emprunte encore à dlib (sérialisation, SVM structurel du marqueur de séquences, réseau de neurones du modèle des passages, erreurs et assertions) passe par un seul fichier, `engine/base/dlib_restant.h`, que les étapes suivantes videront. Vérifié par le juge : 0 différence sur les 28 documents (182 demandes), `test_engine` vert.

---

## 4.0.1 — 1er décembre 2026

### Plateforme

- **Le juge de la phase 2.** Le moteur va être réécrit sans dlib, morceau par morceau. Chaque morceau doit donner exactement ce que donnait le moteur d'avant. `tools/juge_moteur` fait passer un corpus de documents par deux moteurs, avec la même clé : protection avec et sans étiquettes, restauration, nom, détection, protection d'un texte. Il compare les résultats et les octets écrits. Pour que deux versions donnent les mêmes octets, son moteur à lui (`pseudalis-engine-juge`, construit à la demande, jamais livré) tire son hasard d'une suite figée ; un vrai moteur refuse de compiler avec ce hasard. Le corpus, 28 documents pleins de données personnelles inventées, est écrit par `tools/juge_corpus.sh`. Vérifié : 0 différence entre la référence et sa copie (182 demandes), 10 documents qui diffèrent face à un moteur au vrai hasard.

---

## 4.0.0 — 1er décembre 2026

### Plateforme

- **Pseudalis n'a plus de service à lui : il vit dans Gulliver.** Le programme `pseudalis-service` est retiré, avec son serveur HTTPS (port 18444), son accès réseau, ses certificats et son autorité locale, ses téléchargements et son client de Gulliver. Le service de Gulliver ouvre Pseudalis quand `PSEUDALIS_HOME` est donné, et le sert sous `/pseudalis/` sur son propre port, avec sa connexion (Gulliver 7.37.0 et suivantes). Les données ne bougent pas : clés, coffre, base et lecteur restent dans `PSEUDALIS_HOME`.
- La construction de Pseudalis ne bâtit plus que son moteur (`bin/lib/libpseudalis-engine.dylib`), ses tests et ses outils ; la page est copiée par celle de Gulliver. Construire Pseudalis avant Gulliver.
- Le test complet (`tools/test_macos.sh`) construit Gulliver après Pseudalis et passe par son service d'essai : 38 étapes sur 38.

### Retiré

- `host/main.cpp`, `host/standalone.cpp`, `host/certificates.{h,cpp}`, `host/http_fetch.{h,cpp}`, `host/gulliver_client.{h,cpp}`, et les gardes propres au service séparé (en-tête `Host`, origine, réseau de la maison) : Gulliver garde les routes de Pseudalis avant qu'elles tournent.

---

## 3.10.0 — 1er décembre 2026

### Interface

- **La page de Pseudalis s'ouvre dans Gulliver.** Servie sous `/pseudalis/` par Gulliver, elle envoie la séance de Gulliver (`js/session.js`), que le service demande depuis la maison, et son sélecteur « Gulliver | Pseudalis » ramène à la page de Gulliver dans le même onglet. Servie par le service séparé, elle ne change pas.

---

## 3.9.0 — 1er décembre 2026

### Plateforme

- **Pseudalis s'ouvre dans Gulliver.** Le service de Pseudalis (dossier de données, moteur, coffre, lecteur, routes) est maintenant aussi compilé dans le service de Gulliver 7.37.0, qui le sert sous `/pseudalis`. Le test complet passe, 37 étapes sur 37, sur le service séparé comme sur Gulliver : `PSEUDALIS_TEST_GULLIVER=<construction de Gulliver>` rejoue ses étapes sur un service d'essai de Gulliver.

### Sécurité

- La base demande l'effacement sûr (`PRAGMA secure_delete`) : les pages libérées sont écrasées. Le service séparé l'avait déjà par sa copie de SQLite ; Gulliver se sert de celui de macOS, qui ne l'a pas par défaut.

---

## 3.8.0 — 1er décembre 2026

### Plateforme

- **Le service s'ouvre sans serveur.** Le service se découpe en deux. D'un côté, ce qui ouvre le dossier de données, les clés, le coffre, la base, le moteur et le lecteur, et démarre les tâches de fond. De l'autre, le serveur HTTPS du service séparé (`host/standalone.cpp`). Les routes de l'interface s'installent sous un préfixe, sur le serveur de l'hôte. Gulliver pourra ainsi héberger Pseudalis dans son propre service, sans compiler les certificats ni les téléchargements.
- Les descriptions d'images passent par une interface que l'hôte fournit. Le service séparé joint toujours Gulliver par son interface pour cela.
- L'analyse de l'adresse d'un proxy est sortie des téléchargements (`host/proxy.cpp`), sans changement.

### Sécurité

- **Un seul programme à la fois sur un dossier de données.** Un verrou (`service.lock`) refuse un second service sur le même dossier, avec le message « the data folder … is already open in another program ». Deux programmes ne peuvent donc plus traiter ensemble les mêmes fichiers du lecteur. Vérifié : le second service est refusé, le premier continue.

---

## 3.7.0 — 1er décembre 2026

### Plateforme

- **Le moteur devient une bibliothèque à part.** La détection et le remplacement des données personnelles sont construits dans `bin/lib/libpseudalis-engine.dylib`, que le service charge au démarrage, au lieu d'être compilés dans le service. La bibliothèque porte dlib et n'expose que les 12 fonctions de son interface (`psd_*`) ; elle est refusée quand son interface n'est pas celle de la version. La variable `PSEUDALIS_ENGINE` en désigne une autre. Gulliver pourra charger ce moteur de la même façon, sans compiler dlib. Le test complet passe (37 étapes sur 37).

---

## 3.6.0 — 1er décembre 2026

### Plateforme

- **Le service ne lit plus les outils de texte de dlib.** Les règles des termes et des colonnes imposés (lettres, fins de ligne, clés sans casse ni accents qui repèrent les doublons) passent par `common/unicode_text.h`, copie propre à Pseudalis de `dlib/privacy/unicode_text.h`, que le moteur reprendra à son tour. Comparée à l'original sur chaque caractère d'Unicode et 200 000 textes au hasard (17 millions de comparaisons), elle donne les mêmes résultats (`test_unicode`).
- **L'encodage base64 ne passe plus par Mbed TLS.** Les images envoyées à Gulliver et les fichiers renvoyés par l'interface sont encodés par Pseudalis lui-même, avec les mêmes octets que Mbed TLS (3 000 comparaisons de plus dans `test_crypto`). Le décodage, qui ne servait nulle part, est retiré.
- Ce qui reste de dlib dans le service tient au protocole HTTPS (cpp-httplib et Mbed TLS) : il disparaîtra quand Pseudalis entrera dans Gulliver, qui sert déjà ses pages par le TLS de macOS.

---

## 3.5.0 — 1er décembre 2026

### Plateforme

- **Le chiffrement vient de macOS.** La clé maîtresse, le coffre et la clé de la pseudonymisation passent par CommonCrypto et Security (AES-256 en mode compteur, HMAC-SHA-256, HKDF-SHA-256, générateur aléatoire du système, effacement des secrets par `memset_s`) au lieu des fonctions de dlib. Les octets sont identiques : 9 000 comparaisons au hasard avec les fonctions de dlib, et la dérivation de la vraie clé maîtresse, donnent les mêmes résultats ; les clés, le coffre et les pseudonymes déjà donnés restent lisibles. Premier pas de Pseudalis sans dlib, avant son entrée dans Gulliver.

---

## 3.4.1 — 28 novembre 2026

### Plateforme

- **C++23.** Pseudalis se compile en C++23, comme Gulliver, au lieu de C++14 : tous ses programmes, ses tests et les sources de dlib qu'il compile avec son moteur. Le programme d'essai, qui demandait C++17 à part, suit la règle commune. Compilation sans erreur ni avertissement ; `test_engine`, `test_host` et le test complet (37 étapes) passent.

---

## 3.4.0 — 28 novembre 2026

### Corrections

- **Pseudalis démarre de nouveau.** Le moteur ne lisait plus ses modèles (« the models of the engine cannot be read: Error deserializing object of type bool »), et le service s'arrêtait dès le démarrage.
  - Cause : un changement du fork dans dlib, la fenêtre glissante d'attention ajoutée pour Gemma 3 (Gulliver 6.8.4), puis deux autres champs, avaient allongé l'enregistrement de la couche d'attention sans en changer l'étiquette. Les modèles de l'original ne se relisaient plus.
  - Correction : la couche relit l'ancien format tel qu'il est, et écrit le nouveau sous une étiquette à lui.
  - Le test du moteur et le test complet (37 étapes) passent de nouveau.

### Plateforme

- **Tout en C++, plus de Python.** `tools/bump_version.py` est remplacé par le programme `bump_version` (dans `build/macos-pseudalis/tools/`) : mêmes arguments, mêmes fichiers modifiés, identique à l'ancien sur cinq changements de suite. Les 27 commandes Python du test complet (`tools/test_macos.sh`) passent par le programme d'essai `essai` (même dossier) : lecture du JSON, encodage des adresses, vérification de la séance du relais, fiches des originaux, et archives ZIP écrites et lues avec la zlib de macOS, sans le code de Pseudalis que le test vérifie.

### Retiré

- `tools/make_images.py`, qui produisait les icônes Windows, les images de l'installateur et les icônes de l'application web de l'original : la version pour macOS ne s'en sert pas. Les sources SVG restent dans `resources/art` et `web/img`.
- `tools/bump_version.py`, porté en C++ (ci-dessus).

---

## 3.3.1 — 20 novembre 2026

### Plateforme

- Swagger UI, la feuille de style, le thème et la traduction française de la page de l'interface sont désormais dans le dossier de Pseudalis (`web/docs`) : sa construction ne lit plus rien dans le dossier de Gulliver, dont les bibliothèques changent de son côté. Aucun changement de la page.

---

## 3.3.0 — 16 novembre 2026

### Protection

- Détecteurs réentraînés, repris de l'original (Pseudalis 1.0.11) : l'étiqueteur de séquences à neuf et le modèle d'empans à partir de celui de 1.0.5, sur un complément d'exports sans en-tête, de pages de titre, de courriers de santé, de rapports économiques et de fichiers source dans les cinq langues. Mieux reconnus : les noms et les villes seuls dans les cellules d'un fichier sans en-tête, une ville après une date, les caisses de santé et les cabinets, les nationalités après leurs indices italiens, espagnols et allemands, les numéros de médecins après leurs libellés (LANR, BSNR, GMC) et leurs ordres, le numéro de sécurité sociale espagnol, le numéro NHS, et la fin de validité d'une carte après ses mots (« expiry date 07/29 »), décalée comme un mois et son année. Laissés lisibles : les identifiants, mots-clés et littéraux du code (True, False, None, null), les médicaments, examens et termes de statistique, les étapes numérotées des diapositives.
- Débit inchangé : un texte de 30 000 octets protégé en 1,46 à 1,48 s (1,44 à 1,46 s avec les détecteurs de 3.2.0, mesures non alternées).

### Corrections

- Une liste de mots de dlib, reprise de l'original, faisait refuser l'exemple de l'anonymiseur par clang (concaténation de chaînes prise pour une virgule oubliée) : l'entrée est mise entre parenthèses.

---

## 3.2.0 — 16 novembre 2026

### Protection

- Colonnes imposées, reprises de l'original (Pseudalis 1.0.8 à 1.0.10) : dans un fichier CSV à en-tête, chaque valeur d'une colonne nommée par l'administrateur prend le pseudonyme du type de la colonne, sans détection. L'en-tête est cherché par ces noms parmi les 16 premières lignes, sous un titre ou la ligne `sep=` d'Excel, sans tenir compte de la casse ni des accents ; un texte d'un autre nom est lu comme un CSV quand son en-tête et les deux lignes qui le suivent contiennent autant de fois le séparateur. Les valeurs de ces colonnes, apprises comme valeurs de leur type, sont remplacées aussi ailleurs dans le fichier.
- Une colonne de type IP prend les adresses IPv4 et IPv6 mélangées, chacune avec le pseudonyme de sa forme, sa longueur de préfixe, ses crochets et son port gardés ; IPV4 et IPV6 ne sont pas des types de colonne.
- Un texte protégé dont les octets sont devenus de l'ASCII pur garde la trace de l'encodage de son original (Windows-1252 par exemple), pour qu'une restauration le rende dans cet encodage.

### Accès et documents

- Section « Colonnes imposées » dans le menu de la page : nom de la colonne, type, ajout, retrait, enregistrement, erreurs en français. Routes `GET` et `PUT /v1/columns` (100 colonnes au plus, noms de 200 caractères au plus).

---

## 3.1.1 — 16 novembre 2026

### Corrections

- Code que plus rien n'appelait retiré, comme dans l'original (Pseudalis 1.0.6) : dix-sept fonctions et une structure (copie et identité de fichiers, lecture sans lien, lancement de processus, comparaison de versions, empreinte de certificat, résolution de noms, liste des images d'un enregistrement, nombre de termes imposés), soit 451 lignes, sans changement visible. Le reste de 1.0.6 (icône de Windows, langue du navigateur, import d'une mise à jour depuis un dossier) ne concerne pas le fork, en français seul et sans programme de mise à jour.

---

## 3.1.0 — 16 novembre 2026

### Protection

- Clé de séance pour le relais d'Albireo : `POST /v1/text/anonymize` accepte le champ `session`. Le texte est alors protégé sous une clé tirée au hasard au démarrage du moteur, gardée en mémoire seulement et jamais écrite. Une même valeur garde le même pseudonyme d'un texte à l'autre tant que le service tourne, et la réponse donne la valeur de chaque pseudonyme écrit (`values`). Albireo s'en sert pour envoyer une discussion à un moteur extérieur sans ses données personnelles, puis remettre les vraies valeurs dans la réponse.
- Les documents, les noms et les textes protégés sans ce champ gardent leur clé jetable : leurs pseudonymes ne reviennent pas, comme en 3.0.0. Un pseudonyme fait sous une clé jetable, présent dans un texte du relais, est reconnu et laissé tel quel.
- Un redémarrage du service change la clé de séance : une même valeur reçoit alors un autre pseudonyme.

---

## 3.0.0 — 15 novembre 2026

### Protection

- Pseudonymes sans retour : chaque fichier, texte ou nom est protégé sous une clé tirée au hasard pour lui seul, puis effacée. Une même valeur reçoit le même pseudonyme dans tout le document (archive comprise), un autre dans un autre document, et aucun pseudonyme ne peut plus revenir à sa valeur. Les copies protégées ne contiennent plus de balises `[[TYPE:…]]`, seulement des pseudonymes lisibles.
- Restaurer un fichier, c'est rendre son original conservé : un fichier dont l'original a été oublié, ou écrit ailleurs à partir d'un fichier protégé, ne peut plus être restauré. Un texte protégé ne se restaure pas. Les noms des dossiers du lecteur restent pseudonymisés.
- Un pseudonyme déjà écrit (un dossier renommé par le lecteur, un fichier extrait d'une archive protégée, un fichier modifié sur le lecteur) est reconnu et laissé tel quel.
- Les copies protégées par une version antérieure, avec leurs balises, se restaurent encore.

### Accès et documents

- La section « Clé de cet ordinateur », les routes `POST /v1/key/export` et `POST /v1/key/import`, les cases « Écrire les balises » et le bouton « Restaurer » d'un texte sont retirés ; le réglage `tags` vaut toujours `false`.

### Rupture

- Version majeure : deux routes et un comportement (la restauration à partir des balises, pour les nouvelles copies) disparaissent.

---

## 2.2.0 — 15 novembre 2026

### Sécurité

- Le coffre des originaux n'est plus chiffré : les originaux, leurs images et les descriptions d'Albireo sont gardés tels quels dans `vault/`. Les blobs chiffrés d'une version antérieure se lisent encore, et sont réécrits en clair au démarrage du service.
- L'export de la clé est la clé en clair (format version 2), sans phrase secrète : quiconque lit le fichier peut restaurer les copies protégées. Les champs de phrase secrète quittent la section « Clé de cet ordinateur ». Un export protégé d'une version antérieure (version 1) s'importe encore par l'interface, avec sa phrase.
- Ces deux changements suivent la décision de l'utilisateur de ne plus rien chiffrer en sortie de Pseudalis ; les balises des copies protégées, qui portent encore les valeurs chiffrées, suivront.

---

## 2.1.0 — 15 novembre 2026

### Accès et documents

- Accès depuis le réseau de la maison (iPad, téléphone) : réglage « Ouvrir Pseudalis aux appareils de la maison » et son port (8445 par défaut), dans la section Réglages. Un second serveur, en HTTP simple et sans mot de passe, répond sur chaque adresse du Mac avec les mêmes routes ; le service redémarre quand le réglage change. Réglages `lan` et `lan_port` dans l'interface de programmation.
- Le sélecteur « Albireo | Pseudalis » apparaît aussi depuis un autre appareil : il mène à l'accès réseau d'Albireo quand celui-ci est ouvert.

### Sécurité

- L'accès réseau n'a pas de mot de passe : tout appareil du réseau peut protéger et restaurer des fichiers, lire les originaux conservés, exporter la clé et changer les réglages. Il ne doit pas être activé sur un Wi-Fi partagé ou public.
- Le serveur du réseau n'accepte que les requêtes qui nomment le Mac par une adresse IPv4 ou un nom en `.local` (421 sinon), et refuse une requête venue d'une page d'une autre origine (403) : un site web ne peut pas piloter Pseudalis par le navigateur.

### Corrections

- Trois textes restés de la version Windows renvoyaient à « l'application ouverte depuis l'icône » ou au jeton d'administration ; ils renvoient à la section Réglages.

---

## 2.0.1 — 15 novembre 2026

### Accès et documents

- L'application est en français seulement : le choix de la langue et les textes anglais sont retirés, le service répond toujours en français (descriptions d'images comprises), et le réglage `language` n'a plus d'effet.
- La page de l'interface de programmation est en français : descriptions des routes et libellés de Swagger UI.
- Le débit du moteur a un bouton « ? » qui explique comment il est mesuré.

---

## 2.0.0 — 15 novembre 2026

### Accès et documents

- L'administration n'a plus de jeton : les originaux conservés, la clé de l'ordinateur, les réglages et les termes imposés s'affichent toujours dans l'application, et leurs routes répondent sur le Mac sans l'en-tête `X-Pseudalis-Admin`, comme celles d'Albireo. Le service ne crée plus le fichier `admin.token`.
- L'application est en français par défaut, quelle que soit la langue du navigateur.
- L'application est réorganisée : un menu à gauche (protéger des fichiers, restaurer des fichiers, protéger un texte, originaux conservés, clé, réglages, termes imposés), une section à la fois, l'état du service dans le menu, un thème sombre (celui du système, ou celui du bouton du menu).
- Le débit du moteur s'affiche en direct dans le menu : les documents lus et les copies protégées écrites, en kilo-octets par seconde, sur les cinq dernières secondes (route `GET /v1/speed`).
- Un sélecteur « Albireo | Pseudalis » mène à Albireo quand il tourne sur le même Mac.
- La page de l'interface de programmation est refaite : en-tête en français, démarrage rapide (curl et Python, prêts à copier, avec l'adresse et le certificat de ce service), thème clair ou sombre, filtre des sections.

### Sécurité

- Sans jeton, tout programme du Mac qui joint `https://localhost` au port du service peut lire les originaux conservés et changer les réglages, comme pour Albireo. Restent les gardes de toutes les routes : l'en-tête Host doit nommer le serveur local, et une requête venue d'une page doit venir de ce serveur, pour qu'aucun site web ne pilote le service par le navigateur.

### Documents

- Le README est traduit en français. Pseudalis a sa propre documentation dans le fork : guide, notes pour l'auteur, tableau des différences avec Windows, blog et ces notes de version.

---

## 1.0.5 (fork) — du 6 au 15 novembre 2026

### Plateforme

- Pseudalis compile et tourne sur macOS à puce Apple (6 novembre) : chemin du programme par `_NSGetExecutablePath`, dates des fichiers par `st_mtimespec`.
- Le code propre à Windows, à Linux et aux processeurs x86 est retiré (11 novembre) : installateur, icône de la zone de notification, commandes de l'Explorateur, mises à jour par installateur, moteurs AVX2 ; le moteur est compilé dans le service.
- La page ne garde que le français et l'anglais (11 novembre) ; les modèles de reconnaissance de dlib lisent toujours les autres langues.
- Les contrôles de dossiers vérifient le propriétaire, les droits POSIX et les ACL étendues de macOS (12 et 13 novembre).
- Pseudalis se lie à la zlib de macOS (15 novembre), et dlib, sur laquelle il repose, ne vise plus que macOS.

### Corrections

- Le lecteur compte ses parcours et dit s'il est au repos (`scans` et `idle` de `GET /v1/drive`), ce qui permet au test complet d'attendre son travail au lieu d'un temps fixe ; 34 étapes sur 34 (14 novembre).
- En `--console`, un service lancé en arrière-plan s'arrête par SIGINT (14 novembre).
- Deux avertissements du compilateur dans le code de dlib qu'il emploie sont corrigés (14 novembre).

### Origine

- Fusions de l'original jusqu'à Pseudalis 1.0.5 (8 et 9 novembre) ; la dernière, le 9 novembre, prend l'original au commit `184ea00`. Le fork ne fusionne plus l'original depuis le 11 novembre.
