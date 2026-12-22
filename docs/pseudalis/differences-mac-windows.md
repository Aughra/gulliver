# Ce que le fork Mac change dans Pseudalis, et pourquoi

Un tableau par thème. Chaque ligne dit ce que fait l'original (Pseudalis pour Windows, de Cydral), ce que fait le fork sur Mac, pourquoi, et le gain mesuré quand il y en a un. Le détail se trouve dans les [notes de version de Pseudalis](../../pseudalis/web/changelog.md) (« v. x.y.z »), les [notes pour l'auteur de Pseudalis](notes-pour-l-auteur.md) et le [journal](../../logs/journal-modifications.md). Ce qui touche dlib et Gulliver est dans le [tableau général](../differences-mac-windows.md).

Base de comparaison : l'original au commit `184ea00` (Pseudalis 1.0.5), dernière fusion. Dernière mise à jour de ce tableau : Gulliver 9.9.0, 22 décembre 2026 (dans le fork, Pseudalis fait partie de Gulliver depuis la 7.46.2 et porte sa version depuis la 8.0.0 ; il a porté le nom « l'anonymisation de Gulliver » de la 8.0.0 à la 8.11.2, et a repris le sien avec la 9.0.0).

## 1. Système

| Ce qui change | Original (Windows) | Fork (Mac) | Pourquoi | Gain mesuré | Où |
|---|---|---|---|---|---|
| Plateforme | Windows 11, avec des variantes Linux de développement | macOS sur puce Apple seulement ; le code de Windows, de Linux et des x86 est retiré | Le but du fork | — | v. 1.0.5 (fork) |
| Moteur | Bibliothèques de moteur chargées à l'exécution (variantes, dont AVX2) | Une seule bibliothèque, `bin/lib/libpseudalis-engine.dylib`, chargée au démarrage (compilée dans le service de 1.0.5 à 3.6.0) | Une seule puce visée ; puis Gulliver charge le moteur sans compiler dlib | — | v. 1.0.5 (fork), 3.7.0 |
| Chiffrement | Fonctions de dlib (`dlib/crypto`) | CommonCrypto et Security de macOS, octets identiques (`tests/test_crypto`) | Pseudalis sans dlib, puis dans Gulliver | — | v. 3.5.0 |
| Moteur sans dlib | Moteur bâti sur `dlib/privacy`, `dlib/dnn` (transformer des passages) et le SVM structurel de dlib (marqueur de séquences) | Copie du code dans le moteur (`engine/`, espace `psd`), outils de macOS (CommonCrypto, zlib), marqueur et transformer calculés par le moteur, résultats identiques au bit près (juge, `test_modeles_moteur`) | Fusion dans Gulliver : Pseudalis sans dlib (décision de l'humain) | 2,1 fois plus rapide : 0,45 s contre 0,97 s pour 30 029 octets (Mac mini, alterné) ; 9,2 Mo au lieu de 12,1 | v. 4.0.2 à 4.0.7 |
| Pseudalis rangé dans Gulliver, construit avec lui, sans dlib | Code sous `dlib/dlib/external/pseudalis`, construction à lui, avec dlib (SQLite, cpp-httplib, Mbed TLS) ; poids des modèles dans un exemple de dlib | Code sous `pseudalis` ; poids copiés dans `engine/modeles/`, SQLite de macOS ; tests de comparaison par empreinte des résultats de dlib ; relais de Gulliver sans chemin HTTPS ; une seule construction avec Gulliver (programmes `test_pseudalis_*`, `pseudalis_*`)  ; renommé « Pseudalis » de Gulliver (8.0.0 : `pseudalis/`, `/pseudalis/`, données sous `GULLIVER_HOME`, version de Gulliver, sels et signatures renouvelés) ; un seul code (`gulliver::pseudalis`, JSON, journal, plate-forme, erreurs et chiffrement de Gulliver) et une seule commande pour tous les tests | Fusion dans Gulliver, phase 3 (le ménage) | — | v. 4.0.8 à 4.1.1, Gulliver 8.0.0 |
| Hôte | Un service à lui, sur son port, avec son serveur HTTPS, son autorité locale et son accès réseau | Plus de service à lui : ouvert dans le service de Gulliver (`/pseudalis`), avec sa connexion et ses règles d'accès ; un verrou (`service.lock`) réserve le dossier de données à un seul programme ; la construction ne bâtit plus que le moteur | Une seule application (décision de l'humain, 2026-12-01) | — | v. 3.8.0, 3.9.0, 4.0.0 |
| Lecteur | Un dossier des données, montré par Windows sous une lettre | Le même dossier (`drive`), ouvert dans le Finder | macOS n'a pas de lettres de lecteur | — | v. 1.0.5 (fork) |
| Icône, Explorateur, installateur, mises à jour | Icône de la zone de notification, commandes de l'Explorateur, installateur signé, flux de mises à jour | Retirés ; le service se lance en ligne de commande | Propres à Windows | — | v. 1.0.5 (fork) |
| Contrôles de dossiers | Complets sous Windows ; « toujours oui » ailleurs | Propriétaire, droits POSIX et ACL de macOS | Sécurité (notes générales, entrée 21) | — | v. 1.0.5 (fork) |
| zlib | Copie compilée avec dlib | zlib de macOS | Moins de code embarqué | — | v. 1.0.5 (fork) |
| Norme du C++ | C++14 | C++23, pour tout Pseudalis et pour les sources de dlib qu'il compile | Même norme que Gulliver (décision de l'humain) ; aucun calcul ne change | — | v. 3.4.1 |

## 2. Accès et sécurité

| Ce qui change | Original (Windows) | Fork (Mac) | Pourquoi | Gain mesuré | Où |
|---|---|---|---|---|---|
| Administration | Jeton d'administration (`admin.token`), donné par l'icône dans l'adresse de la page | Plus de jeton : l'administration est ouverte sur le Mac, comme Gulliver ; gardes Host et origine conservées | Demande de l'humain : rien sur le Mac n'ouvrait la page avec le jeton | — | v. 2.0.0 |
| Port par défaut | 8444 | 8444, réglé à 18444 sur le Mac du fork | L'accès réseau de Gulliver prend aussi 8444 | — | guide |
| Pseudonymes | Balises `[[TYPE:valeur chiffrée#contrôle]]` (FF1 sur AES-256), restaurables avec la clé de l'installation | Pseudonymes sans balise, sous une clé jetable par document : les mêmes dans un document, d'autres ailleurs, sans retour ; seul l'original conservé rend un fichier | Décision de l'humain : « la pseudo n'a pas besoin d'être inversée », « plus besoin de clé » | — | v. 3.0.0 |
| Textes du relais de Gulliver | Balises ou substituts sous la clé de l'installation ; Gulliver demande leurs valeurs par `/v1/text/restore` | `"session": true` : clé de séance tirée au démarrage, en mémoire seulement ; les valeurs viennent dans la réponse (`values`), en un seul appel | Les pseudonymes sans retour (3.0.0) ne permettaient plus au relais de rendre les vrais noms | — | v. 3.1.0 |
| Détecteurs réentraînés (1.0.11) | Les mêmes | Les mêmes poids et règles, repris tels quels ; une entrée de liste de dlib mise entre parenthèses pour clang | Reprise à la main des versions de l'original non fusionnées | Débit inchangé (1,46-1,48 s pour 30 000 octets) | v. 3.3.0 |
| Colonnes imposées des CSV, colonne IP des deux formes (1.0.8 à 1.0.10) | Avec balises ou substituts au choix, restaurables par la clé ; carte dans l'application | Les mêmes colonnes, leurs valeurs en pseudonymes sans retour (clé jetable du fork) ; section du menu de la page ; code de dlib repris tel quel | Reprise à la main des versions de l'original non fusionnées | — | v. 3.2.0 |
| Code mort retiré (1.0.6) | Retiré dans l'original avec l'icône de Windows et la langue du navigateur | Dix-sept fonctions inutilisées retirées ; le reste de 1.0.6 ne concerne pas le fork | Même nettoyage | — | v. 3.1.1 |
| Mots de passe, codes, clés et jetons | Laissés en clair : aucun détecteur ne les vise | Type `SECRET` : intitulé, forme, adresse web, colonne ; une étiquette différente à chaque apparition | Un document protégé ne doit pas laisser sortir un accès (notes, P3) | — | v. 9.6.0 de Gulliver |
| Tableaux de personnes aux intitulés collés ou sans intitulé | `FirstName` n'est pas reconnu ; sans en-tête, chaque case est lue seule, et des noms et des villes restent en clair | Intitulés collés reconnus ; sans en-tête, la ligne est relue d'un seul tenant et une liste de personnes est complétée | Les exports de logiciels ont souvent cette forme (notes, P4) | Corpus de 28 fichiers inchangé à l'octet près | v. 9.7.0 de Gulliver |
| Champs des documents Word | Le code d'un champ est lu comme une phrase : `HYPERLINK` ou un signet peuvent être masqués, et le lien ou le renvoi ne marche plus | Mot-clé, options, signets et noms de champ de fusion gardés ; adresses, bulles et textes cités masqués | Un document protégé doit rester un document qui marche (notes, P5) | Corpus de 28 fichiers inchangé à l'octet près | v. 9.8.0 de Gulliver |
| Sensibilité de la détection | Seuils fixes (0,5 et 0,9) | Réglage à trois niveaux ; le normal garde ces seuils | Choisir entre masquer trop et laisser échapper | Texte difficile inventé : 16, 19 et 24 passages masqués du plus bas au plus haut | v. 9.8.0 de Gulliver |
| Coffre des originaux | Chiffré (AES-256-CTR, HMAC-SHA-256) | En clair ; les anciens blobs sont réécrits en clair au démarrage | Décision de l'humain : plus de chiffrement en sortie | — | v. 2.2.0 |
| Export de la clé | Protégé par une phrase secrète (PBKDF2, 600 000 itérations) | En clair en 2.2.0, puis retiré en 3.0.0 avec la section de la clé : plus aucune clé à garder | Décision de l'humain : plus de chiffrement, plus de clé | — | v. 2.2.0, v. 3.0.0 |
| Accès depuis le réseau | Aucun : le service n'écoute que sur 127.0.0.1 | Réglage `lan` : second serveur en http au port `lan_port` (8445), sans mot de passe, adresses du Mac seulement (IPv4 ou `.local`) | Ouvrir Pseudalis depuis l'iPad (demande de l'humain) | — | v. 2.1.0 |
| Langues | Anglais, français, allemand, italien, espagnol | Français seulement, page de l'interface comprise ; les détecteurs lisent toujours les autres langues | Le fork ne fait que du français (demande de l'humain : « tout en français ») | — | v. 1.0.5 (fork), v. 2.0.0, v. 2.0.1 |

## 3. Interface

| Ce qui change | Original (Windows) | Fork (Mac) | Pourquoi | Gain mesuré | Où |
|---|---|---|---|---|---|
| Application | Une page en colonne, à faire défiler | Menu à gauche, une section à la fois, état dans le menu, thème sombre | Plus pratique (demande de l'humain) | — | v. 2.0.0 |
| Débit | — | Débit du moteur en direct dans le menu (Ko/s lus et écrits, `GET /v1/speed`) | Voir le travail du moteur (demande de l'humain) | — | v. 2.0.0 |
| Passage à Gulliver | — | Sélecteur « Gulliver \| Pseudalis » quand Gulliver tourne sur le Mac, aussi depuis un autre appareil par les accès réseau | Le même Mac, la même famille d'outils | — | v. 2.0.0, v. 2.1.0 |
| Page de l'interface | Swagger UI brut | En-tête en français, démarrage rapide à copier, thème sombre, filtre | Plus pratique et plus lisible | — | v. 2.0.0 |
| README | En anglais | Traduit en français | Demande de l'humain | — | v. 2.0.0 |

## 4. Tests

| Ce qui change | Original (Windows) | Fork (Mac) | Pourquoi | Gain mesuré | Où |
|---|---|---|---|---|---|
| Test complet | `tools/test_linux.sh`, avec des attentes à temps fixe | `tools/test_macos.sh`, qui attend le repos du lecteur (`scans`, `idle`) ; port réglable (`PSEUDALIS_TEST_PORT`) | Des étapes échouaient sur une machine lente | 34 étapes sur 34, en mode économie d'énergie compris | notes, P1 |
