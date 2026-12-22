# Notes pour l'auteur — Pseudalis sur Mac Apple Silicon

> Dans le fork, Pseudalis est devenu « Pseudalis » de Gulliver (Gulliver 8.0.0, 2026-12-03 : dossier `pseudalis/`). Ces notes parlent du code de Pseudalis chez l’original et gardent son nom ; les chemins du fork cités avant cette date sont ceux de leur époque.

Ces notes viennent d'un fork de Dlib-Transformer-extensions, [Aughra/gulliver](https://github.com/Aughra/gulliver), qui fait tourner Gulliver et Pseudalis sur les Mac à puce Apple. Elles recensent ce que le portage révèle sur **Pseudalis** : bugs, tests fragiles, remarques. Les points de dlib et de Gulliver, et ceux qui touchent les deux applications, sont dans les [notes générales](../notes-pour-l-auteur.md) ; cette page y renvoie.

Chaque entrée donne l'endroit exact dans l'original, ce qui se passe, comment le reproduire, la correction du fork (avec son commit) ou une suggestion marquée **non testée**, ce qui est vérifié, et une ligne **« Mac ou Windows »** : « aussi sous Windows » quand le défaut est dans du code commun (le fork n'a pas de machine Windows : c'est déduit du code), « propre au Mac » ou « à Linux » sinon.

- **Comparé à** : `Cydral/Dlib-Transformer-extensions`, branche `main`, commit `184ea00` (Pseudalis 1.0.5). Les numéros de ligne renvoient à ce commit.
- **Machine** : MacBook Air M2 (8 cœurs, 24 Go), macOS 27, Apple clang 21.0.0, CMake 4.1.2, Ninja.

## Résumé

| N° | Nature | Où | En une ligne | Mac ou Windows |
|---|---|---|---|---|
| P1 | Test fragile | `pseudalis/tools/test_linux.sh:202, 315, 328, 330` | Deux étapes attendent un temps fixe au lieu d'attendre le résultat, et échouent sur une machine lente (corrigé dans le fork). | Linux et Mac (script non lancé sous Windows) |
| 4 | Robustesse | `pseudalis/host/main.cpp:307` | En `--console`, un service lancé en arrière-plan ne s'arrête pas par SIGINT sur macOS (corrigé dans le fork). Voir les [notes générales](../notes-pour-l-auteur.md), entrée 4. | Propre au Mac |
| 5 | Avertissements | code de dlib employé par Pseudalis | Deux avertissements `-Wunused-but-set-variable` avec Apple clang (corrigés dans le fork). Voir les notes générales, entrée 5. | Code commun, avertissements propres à clang |
| 21 | Remarque, sécurité | `pseudalis/common/platform.cpp:622, 636, 700` | Hors de Windows, les contrôles de dossiers répondent toujours « oui » ; Pseudalis s'en sert avant de faire confiance au dossier de Gulliver. Voir les notes générales, entrée 21. | Propre à Linux (et au Mac) |
| P2 | Remarque | `pseudalis/host/gulliver_client.h:24` | Le commentaire disait les contrôles d'appartenance « sans vérification » sur macOS, alors que le fork les a rendus réels (entrée 21) ; corrigé. | Propre au fork |
| P3 | Remarque, sécurité | `dlib/privacy` (`pii_types.h`, `pii_detector.h`) | Les mots de passe, codes PIN, clés d'API et jetons sortent en clair d'un document protégé (corrigé dans le fork). | Aussi sous Windows (déduit du code) |
| P4 | Remarque, sécurité | `dlib/privacy` (`pii_detector.h`, `document_anonymizer.h`) | Dans un CSV aux intitulés collés (`FirstName`) ou sans intitulé, des noms et des villes sortent en clair (corrigé dans le fork). | Aussi sous Windows (déduit du code) |
| P5 | Bug | `dlib/privacy/ooxml_anonymizer.h:949, 1197` | Le code des champs de Word est lu comme une phrase : mots-clés et signets masqués, liens et renvois cassés (corrigé dans le fork). | Aussi sous Windows (déduit du code) |

Ce que le fork change dans Pseudalis par choix (plus de jeton d'administration, français par défaut, application réorganisée) n'est pas un défaut de l'original : c'est dans les [notes de version](../../pseudalis/web/changelog.md) et le [tableau des différences](differences-mac-windows.md).

---

## 1. Bugs et tests fragiles

### P1. Deux étapes du test de Pseudalis attendent un temps fixe

- **Où** : `dlib/dlib/external/pseudalis/tools/test_linux.sh` :
  - ligne 202 (`sleep 8`), avant « drive signatures » ;
  - lignes 315 (`sleep 8`), 328 (`sleep 6`) et 330 (`sleep 4`), avant « copies on the drive ».
- **Ce qui se passe** : toutes les autres étapes du lecteur attendent leur résultat avec `wait_for <secondes> <vérification>`, en réessayant chaque seconde. Ces deux-là dorment un temps fixe, puis ne vérifient qu'une fois. Sur une machine lente, le lecteur n'a pas fini au moment de la vérification, et l'étape échoue alors que le service fonctionne.
- **Constaté sur le Mac** : un premier passage a donné 26 étapes sur 28, avec « drive signatures » et « copies on the drive » en échec. Il a très probablement tourné avec le mode économie d'énergie de macOS actif (voir la remarque 18 des [notes générales](../notes-pour-l-auteur.md)), qui rend la machine environ dix fois plus lente. Ce n'est pas vérifié pour ce passage précis, mais le mode était actif lors des mesures faites juste après. Mode coupé : 28 sur 28, avec et sans les modifications du fork.
- **Correction suggérée au départ** (non testée) : remplacer chaque `sleep` fixe par un `wait_for` sur la condition que l'étape vérifie ensuite. **Elle ne suffit pas**, et c'est une erreur de ces notes : ces étapes vérifient qu'il ne se passe *rien* (l'archive renommée reste en place, l'archive oubliée revient telle quelle, une copie ne crée pas de nouvel original). Attendre que « rien ne se passe » réussit dès le premier essai, avant même que le lecteur ait vu le fichier. Il faut un signe que le lecteur a fini son travail.
- **Corrigé dans le fork** (2026-11-14, commit [eb83ae4](https://github.com/Aughra/gulliver/commit/eb83ae4)) : le lecteur compte ses parcours et dit s'il est au repos. Dans `pseudalis/host/drive_folders.cpp`, `drive_host::status()` donne deux champs de plus, `scans` (parcours finis, comptés dans `scanner_loop`) et `idle` (rien en changement, en attente, dans la file ni en cours de traitement : `pending`, `seen_folders`, `busy` et `queue` vides). `GET /v1/drive` les lit à l'instant (`service::drive_status()`), sans la mise en cache de deux secondes de `status()`. Le script remplace les quatre `sleep` par `settle`, qui attend deux parcours de plus qu'au moment de l'appel, puis le repos (60 s au plus) :

  ```sh
  drive_state() { api "$URL/v1/drive" | python3 -c 'import json, sys
  d = json.load(sys.stdin); print(d.get("scans", 0), 1 if d.get("idle") else 0)'; }
  settled() { set -- "$1" $(drive_state); [ "${2:-0}" -ge $(( $1 + 2 )) ] && [ "$3" = 1 ]; }
  settle() { wait_for 60 settled "$(drive_state | cut -d' ' -f1)"; }
  ```

  Deux parcours, parce que celui qui est en cours au moment de l'appel a pu lister le dossier avant le changement ; le suivant le voit forcément, et le fichier vu reste « en attente » jusqu'à son traitement, donc `idle` ne peut pas être vrai trop tôt. Le script du fork est `pseudalis/tools/test_macos.sh` (le `test_linux.sh` de l'original, adapté au Mac).
- **Un second délai trop court, trouvé grâce à cette correction** : avant de renommer l'archive, l'étape « drive signatures » attend sa protection par `wait_for 90 archive_done` (ligne 199 de `test_linux.sh` au commit `184ea00`), sans vérifier que l'attente a réussi. Sur le Mac en mode économie d'énergie, la protection de cette archive de 421 595 octets a pris plus de deux minutes : le test a renommé l'archive d'origine, que le lecteur a refusée (`refused/files/grosse.zip.bak`, identique à l'original), puis le lecteur a écrit l'archive protégée sous son ancien nom. L'ancien `sleep 8` masquait ce défaut, puisqu'il vérifiait avant le passage du lecteur. Le fork porte l'attente à 300 s (elle s'arrête dès que l'archive est prête) et fait échouer l'étape avec la raison quand elle expire. Vérifié : `test_macos.sh` de Pseudalis passe **34 sur 34** sur le Mac en mode économie d'énergie (le premier passage, avec 90 s, avait donné 33 sur 34).
- **Mac ou Windows** : Linux et Mac. Le script ne tourne pas sous Windows, et Pseudalis n'a pas de script de test pour Windows. Sur une machine Linux lente ou chargée, l'échec devrait se reproduire, d'après le code (non vérifié).

## 2. Remarques

### P2. Un commentaire de `gulliver_client.h` décrivait des contrôles qui vérifient désormais

- **Où** : `dlib/dlib/external/pseudalis/host/gulliver_client.h` (ligne 24 dans le fork), commentaire de la classe `gulliver_client` : « Sur macOS, les contrôles d'appartenance employés ici sont actuellement des fonctions sans vérification ».
- **Ce qui se passe** : c'était vrai de l'original hors de Windows (entrée 21 des notes générales). Depuis les commits [4c0947b](https://github.com/Aughra/gulliver/commit/4c0947b) et [0d4946d](https://github.com/Aughra/gulliver/commit/0d4946d) du fork, `owned_by_system`, `secure_folder` et `folder_admin_only` vérifient le propriétaire, les droits POSIX et les ACL sur macOS ; le commentaire est resté.
- **Corrigé dans le fork** (2026-11-15, Pseudalis 2.0.0) : le commentaire dit maintenant que ces contrôles vérifient le propriétaire, les droits POSIX et les ACL. Rien à changer dans l'original, dont les fonctions ne vérifient en effet rien hors de Windows. Vérifié : `common/platform.cpp` de Pseudalis appelle bien `acl_get_link_np`.
- **Mac ou Windows** : propre au fork.

### P3. Les mots de passe, clés et jetons restent en clair

- **Où** : `dlib/dlib/privacy/pii_types.h`, énumération `pii_type` : aucun type ne désigne un secret, et aucune lecture de `pii_detector.h` ne les cherche.
- **Ce qui se passe** : un texte comme « Mot de passe : … », « Code PIN : 4821 », `api_key = …` ou `Authorization: Bearer …` est rendu tel quel, au milieu de noms et d'adresses bien protégés. Le lecteur peut croire le document sûr à transmettre. Une adresse web sans donnée personnelle est même une zone protégée du masquage, `?token=…` compris.
- **Comment le reproduire** : envoyer `{"text": "Jean Dupont, mot de passe : Tr0ub4dor&3"}` à `POST /v1/text/detect` ; seul le nom est trouvé.
- **Corrigé dans le fork** (Gulliver 9.6.0) : un type `secret` (mot-clé `SECRET`) et un fichier neuf, `pseudalis/engine/privacy/pii_secrets.h` (intitulés, formes connues, valeurs à écarter), appelé dans `pii_detector.h` après la lecture des adresses web :

  Avant :

  ```cpp
  scan_urls(text, t, c, masked);
  scan_hosts(text, t, c);
  std::sort(masked.begin(), masked.end());
  ```

  Après :

  ```cpp
  scan_urls(text, t, c, masked);
  scan_hosts(text, t, c);
  scan_secrets(text, t, c, masked);
  std::sort(masked.begin(), masked.end());
  ```

  L'étiquette est tirée au hasard à chaque apparition et la longueur arrondie à 16 octets, pour ne révéler ni la réutilisation ni la taille d'un mot de passe.
- **Vérifié** : 22 formes masquées puis restaurées à l'identique, 13 phrases ordinaires laissées lisibles (`test_pseudalis_engine.cpp`), sur Mac. Non testé sous Windows.
- **Limites** : `--password X` sans signe égal et une paire « identifiant / mot de passe » dans une seule valeur ne sont pas reconnues.
- **Mac ou Windows** : aussi sous Windows (code commun ; déduit du code, non vérifié).

### P4. Les tableaux aux intitulés collés ou sans intitulé sont mal protégés

- **Où** : `dlib/dlib/privacy/pii_detector.h`, ligne 273, `lookup_label()` ; `dlib/dlib/privacy/document_anonymizer.h`, ligne 831, `delimited()`.
- **Ce qui se passe** : `normalize_label()` sépare « first_name » mais pas « FirstName » ni « firstname », et l'intitulé reste inconnu. Quand trop peu d'intitulés sont reconnus, ou qu'il n'y en a pas, chaque case est lue seule, sans contexte : un nom ou une ville isolés peuvent rester lisibles à côté d'un numéro de téléphone masqué.
- **Comment le reproduire** : protéger un fichier `.csv` inventé de quelques lignes comme `Martin;Chloé;F;Rennes;chloe.martin@example.fr`, sans ligne d'intitulés ; puis le même avec `LastName;FirstName;Gender;City;Email`.
- **Corrigé dans le fork** (Gulliver 9.7.0), en deux endroits.

  Avant, l'intitulé se lisait ainsi :

  ```cpp
  lookup_label(normalize_label(raw))
  ```

  Après, avec `glued_label()`, qui sépare les mots collés puis compare aux intitulés connus écrits sans espace (sept lettres au moins) :

  ```cpp
  pii_type type = privacy_impl::lookup_label(privacy_impl::normalize_label(raw));
  if (type == pii_type::none) type = glued_label(raw);
  ```

  Avant, rien n'était prévu quand `header` était faux. Après, dans `delimited()`, `read_rows()` relit la ligne entière d'un seul tenant, puis `complete_people()` protège les cases en forme de nom encore lisibles, si la moitié des lignes au moins portent un nom et un autre trait personnel (sexe, date, e-mail, téléphone…).
- **Vérifié** : tableaux inventés masqués puis restaurés à l'identique, métiers, produits et livraisons laissés lisibles (`test_pseudalis_engine.cpp`), sur Mac ; corpus de 28 fichiers sans aucune différence. Non testé sous Windows.
- **Limites** : dans une liste de personnes, un mot rare avec une majuscule peut être pris pour un lieu ; une liste sans autre trait que des noms et des villes peut en laisser en clair.
- **Mac ou Windows** : aussi sous Windows (code commun ; déduit du code, non vérifié).

### P5. Le code des champs de Word est masqué comme du texte

- **Où** : `dlib/dlib/privacy/ooxml_anonymizer.h`, lignes 949 (`w:fldSimple`) et 1197 (`w:instrText`, `w:delInstrText`), numéros relevés dans la dernière copie de dlib gardée par le fork.
- **Ce qui se passe** : le code d'un champ (` HYPERLINK "…" \o "…" `, ` PAGEREF _Toc123 \h `) passe au détecteur comme une phrase. `HYPERLINK` ou `BIBLIOGRAPHY` peuvent être pris pour une personne, `STYLEREF` pour un lieu, `_Ref123456789` pour un identifiant. Le champ ne marche plus dans le document protégé, et un mot-clé pris pour un nom est appris, donc parfois masqué ailleurs.
- **Comment le reproduire** : protéger un document Word qui contient un sommaire, un renvoi, une citation et un lien, puis mettre à jour les champs (F9).
- **Corrigé dans le fork** (Gulliver 9.8.0). Avant, dans les attributs :

  ```cpp
  else if ((an == "instr" && local == "fldSimple") ||
  ```

  Après, le champ est marqué, et sa structure est remplacée par des espaces, à longueur égale, avant la lecture (`word_fields.h`, fichier neuf) :

  ```cpp
  else if (an == "instr" && local == "fldSimple")
      attribute_unit(st, a, pii_type::none, true);
  // puis, pour chaque unité marquée :
  return privacy_impl::without_structure(u.text, privacy_impl::field_structure(u.text, u.cuts));
  ```

  Toute valeur trouvée est ensuite coupée autour de la structure (`outside_structure()`).
- **Vérifié** : mots-clés, options et signets gardés, adresse et nom masqués, document rendu à l'identique (`test_pseudalis_engine.cpp`), sur Mac ; corpus de 28 fichiers sans aucune différence. Non testé sous Windows, ni ouvert dans Word.
- **Limites** : un signet ou un champ de fusion qui porte un nom reste en clair ; un mot-clé inconnu est lu comme du texte.
- **Mac ou Windows** : aussi sous Windows (code commun ; déduit du code, non vérifié).
