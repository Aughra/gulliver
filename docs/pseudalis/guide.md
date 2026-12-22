# Pseudalis de Gulliver — guide Pseudalis protège les données personnelles des documents : chaque nom, adresse, numéro, identifiant ou date est remplacé par un pseudonyme, le même dans tout le document et un autre ailleurs, sans retour possible ; seul l'original conservé rend un fichier (3.0.0). Ce guide décrit la version du fork pour macOS à puce Apple (Gulliver **8.0.0**) : la construire, la lancer, s'en servir, la tester. Il suit le code ; les choix et l'historique sont dans les [notes de version](../../pseudalis/web/changelog.md), le [tableau des différences avec Windows](differences-mac-windows.md) et le [blog de Pseudalis](../../blog/pseudalis/README.md).

Pseudalis fait partie de Gulliver. Son moteur vient de [`dlib/privacy`](https://github.com/Aughra/gulliver/blob/archive/dlib-2026-12-03/dlib/dlib/privacy.h) et des modèles de reconnaissance de l'exemple `slm_document_anonymizer_ex`, compilés dans le moteur (leurs poids sont copiés dans `engine/modeles/` depuis la 4.0.9 ; un nouvel entraînement se donne par `-DPSEUDALIS_MODELS_HEADER=…`) ; depuis la 4.0.7 (phase 2 de la fusion), il porte sa propre copie de ce code (`engine/base`, `crypto`, `zip`, `documents`, `privacy`, espace de noms `psd`) et ne compile plus une ligne de dlib ; depuis la 4.0.9, sa construction ne lit plus rien de dlib (SQLite de macOS) ; depuis la 4.1.0, il vit dans l'espace de noms `gulliver::pseudalis` et prend le code commun de Gulliver (JSON, journal, plate-forme, erreurs à montrer, chiffrement), sans copie à lui : il ne garde que son journal et son dossier de données (`common/commun.h`) : chiffrement par CommonCrypto, CRC-32 par la zlib de macOS, marqueur de séquences et modèle des passages calculés par lui, avec des résultats identiques au bit près à ceux de dlib.

## Construire

```sh
cmake -S gulliver -B build/macos-gulliver -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build/macos-gulliver
```

Depuis Pseudalis 4.0.0, Pseudalis n’a plus de service à elle : elle vit dans celui de Gulliver. Depuis Pseudalis 4.0.11, sa construction fait partie de celle de Gulliver (`pseudalis/CMakeLists.txt`, inclus par `add_subdirectory` ; lancé seul, il renvoie vers Gulliver) : une commande bâtit tout. Elle donne son moteur, `build/macos-gulliver/bin/lib/libgulliver-pseudalis.dylib` (bibliothèque sans dlib depuis la 4.0.7, qui n'expose que les 12 fonctions `psd_*`), et, dans `build/macos-gulliver/tests/`, les tests `test_pseudalis_engine`, `test_pseudalis_host`, `test_pseudalis_crypto`, `test_pseudalis_unicode`, `test_pseudalis_outils` et `test_pseudalis_modeles` (empreintes des résultats des fonctions de dlib que Pseudalis remplace, sur les mêmes entrées, depuis la 4.0.8 : chiffrement et base64 du service, outils de texte, petits outils du moteur, les deux modèles appris). Elle ne doit produire aucun avertissement. La même construction compile le code du service de Pseudalis dans celui de Gulliver et copie sa page (`web/`, avec la page de l'interface `web/docs`) dans `bin/web/pseudalis/`.

Depuis Gulliver 8.0.0, Pseudalis porte la version de Gulliver : `build/macos-gulliver/tools/bump_version` la change pour les deux (il met aussi à jour `pseudalis/web/openapi.json`), et ses changements entrent dans les notes de version de Gulliver. Les notes de Pseudalis (`pseudalis/web/changelog.md`) gardent son histoire, jusqu’à 4.1.1.

## Lancer

Pseudalis s’ouvre avec Gulliver, quand son dossier existe (commande du [manuel de Gulliver](../manuel-gulliver.md), partie 2) :

```sh
GULLIVER_HOME=$PWD/build/gulliver-home \
  build/macos-gulliver/bin/gulliver-service --console
```

- Les données de Pseudalis vivent dans `pseudalis/`, sous le dossier de Gulliver (`build/gulliver-home/pseudalis` sur le Mac) : Gulliver l’ouvre quand ce dossier existe ; sans lui, il démarre sans Pseudalis et ne crée rien (Gulliver 8.0.0 ; avant, `PSEUDALIS_HOME`).
- Le journal de Gulliver dit « pseudalis: open, data in … », ou pourquoi elle ne l'est pas (« not open: … ») ; celui de Pseudalis reste dans `pseudalis/logs/service.log`.
- Un seul programme à la fois tient le dossier (verrou `service.lock`).

L'application s'ouvre à `https://localhost:18443/pseudalis/` sur le Mac, ou par le sélecteur « Gulliver | Pseudalis » sous le logo de Gulliver ; la page de l'interface à `/pseudalis/docs/`.

### Depuis l'iPad ou le téléphone

Par l'accès réseau de Gulliver (port 8444, onglet Service de Gulliver) : `http://<adresse du Mac>:8444/pseudalis/`, réservé à la session de l'administrateur. Par Internet (passerelle de Cloudflare), Pseudalis est refusé. Les réglages `port`, `lan`, `lan_port` et `proxy` de Pseudalis, gardés dans `settings.json`, n'ont plus d'effet depuis la 4.0.0.

## L'application

| Section du menu | Ce qu'elle fait |
|---|---|
| Protéger des fichiers | Word, Excel, PowerPoint, PDF, textes, CSV, images, archives ZIP, TAR ou TAR.GZ, et dossiers entiers (rendus en archive ZIP) ; les originaux peuvent être conservés |
| Restaurer des fichiers | Rend l'original conservé d'un fichier protégé, ou d'une copie de celui-ci |
| Protéger un texte | Protège un texte collé, ou montre les valeurs trouvées, en couleurs |
| Originaux conservés | La liste des originaux gardés, à télécharger ou à oublier |
| Réglages | Balises par défaut, lettre du lecteur, ordre des dates, sensibilité, taille maximale d'un fichier, durée et espace des originaux, description des images par Gulliver |
| Termes imposés | Des termes toujours protégés, quel que soit le détecteur |
| Colonnes imposées | Dans un fichier CSV à en-tête, les colonnes nommées (et leur type : personne, e-mail, IP…) dont chaque valeur prend un pseudonyme sans détection (3.2.0) |

Le menu donne aussi l'état du service, le débit du moteur en direct (documents lus et copies protégées écrites, en Ko/s, sur les cinq dernières secondes, avec un « ? » qui explique la mesure), le lien vers la page de l'interface et le thème (système, clair, sombre). L'application et la page de l'interface sont en français seulement ; le service répond en français (descriptions d'images comprises), et son ancien réglage `language` n'a plus d'effet. Le sélecteur « Gulliver | Pseudalis » mène à Gulliver quand il tourne sur le Mac.

Depuis la 2.0.0, il n'y a plus de jeton d'administration : toutes les sections s'affichent, et toutes les routes répondent sur le Mac sans en-tête particulier.

## Mots de passe, clés et jetons

Depuis Gulliver 9.6.0, Pseudalis protège aussi les secrets (type `SECRET`), comme on noircit un code de carte avant de photocopier un dossier. Il les trouve de quatre façons : l'intitulé qui les précède (« Mot de passe : », « Code PIN : », `api_key =`, `Authorization: Bearer`), leur forme (clés de services connus, jetons JWT, blocs `-----BEGIN … PRIVATE KEY-----`), leur place dans une adresse web (`?token=…`, `nom:secret@hôte`), et l'intitulé de leur colonne dans un tableau ou un CSV. On peut aussi imposer le type à une colonne.

Deux apparitions du même secret reçoivent deux étiquettes, et la longueur est arrondie : le document protégé ne dit pas qu'un mot de passe est réutilisé. Un secret de plus de 1 000 caractères prend plusieurs étiquettes.

Limites connues : `--password X` sans signe égal, une paire « identifiant / mot de passe » dans une seule valeur et un bloc de clé découpé en un paragraphe Word par ligne ne sont pas entièrement reconnus ; un mot ordinaire juste après « mot de passe : » est parfois protégé à tort. Relire un document sensible avant de l'envoyer reste nécessaire.

## Tableaux de personnes

Un CSV dont les intitulés sont collés (`FirstName`, `dateofbirth`) est lu comme s'ils étaient écrits en toutes lettres (depuis Gulliver 9.7.0).

Sans ligne d'intitulés, une case seule dit peu : « Rennes » pourrait être n'importe quoi. Pseudalis relit donc la ligne entière, comme on comprend un mot grâce à sa phrase. Quand au moins la moitié des lignes portent un nom et un autre trait d'une personne (sexe, date, e-mail, téléphone…), le tableau est tenu pour une liste de personnes, et ses cases restées sans réponse qui ont la forme d'un nom sont protégées. Les métiers et les mots courants restent lisibles, et un tableau de produits n'est pas concerné.

Limites connues : dans une telle liste, un mot rare avec une majuscule (un service, un produit) peut être pris pour un lieu ; un tableau sans intitulé qui ne contient que des noms et des villes, sans autre trait, peut en laisser en clair. Nommer les colonnes, ou les imposer, reste le plus sûr.

## Champs des documents Word

Un champ de Word est une petite consigne cachée dans le texte : « mets ici le numéro de la page », « ouvre ce lien ». Depuis Gulliver 9.8.0, Pseudalis garde la consigne (mot-clé, options, signets, noms des champs de fusion) et ne masque que ce qu'elle contient de personnel : adresse d'un lien, bulle, nom d'auteur, texte cité. Le sommaire, les renvois et les liens internes marchent donc encore dans le document protégé.

Limites connues : le nom d'un signet ou d'un champ de fusion reste en clair, même s'il contient un nom (`Prenom_Marchand`) ; un mot-clé inconnu est lu comme du texte ordinaire, donc parfois masqué.

## Sensibilité

Le réglage « Sensibilité » (`sensitivity` de `/v1/settings`, 1 à 3) règle l'assurance que les modèles doivent atteindre avant de masquer un nom, un lieu ou une organisation, comme un détecteur de fumée plus ou moins fin.

| Niveau | Seuils (passages, marqueur) | Texte difficile inventé | Documents publics |
|---|---|---|---|
| 1, basse | 0,8 et 0,97 | 16 passages masqués | 126 |
| 2, normale | 0,5 et 0,9 | 19 | 158 |
| 3, haute | 0,2 et 0,5 | 24 | 172 |

Dans les documents publics, qui contiennent peu de personnes, le surplus est surtout fait de mots masqués à tort. Plus bas que le niveau 3, les modèles ne rendent rien de plus. Les règles sûres (e-mail, IBAN, secrets, termes et colonnes imposés) valent à tous les niveaux, et le changement s'applique sans redémarrage. Même au niveau 3, un nom peut échapper, surtout écrit sans majuscule.

## Le lecteur

Le service surveille un dossier de ses données, `drive` : un fichier déposé y est protégé sur place, et un fichier refusé part dans `refused`. Sous Windows, ce dossier apparaît sous une lettre de lecteur ; sur le Mac, c'est un dossier ordinaire, que l'on ouvre dans le Finder. `GET /v1/drive` dit où il en est (`scans`, `idle`).

## L'interface

Les routes principales, sous `/pseudalis` dans Gulliver (`/pseudalis/v1/…`), décrites en détail par `web/openapi.json` et la page de l'interface :

| Route | Rôle |
|---|---|
| `POST /v1/anonymize`, `POST /v1/restore` | Protéger ou restaurer un fichier, envoyé tel quel dans le corps |
| `POST /v1/text/anonymize`, `/v1/text/restore`, `/v1/text/detect` | La même chose pour un texte, en JSON ; avec `"session": true`, la clé de séance du relais de Gulliver (3.1.0), et les valeurs des pseudonymes dans la réponse (`values`) |
| `POST /v1/names/anonymize`, `/v1/names/restore` | Les noms de fichiers |
| `GET /v1/lookup` | Si un fichier est un fichier protégé connu de cette installation |
| `GET /v1/records`, `GET /v1/records/{id}/original`, `DELETE /v1/records/{id}` | Les originaux conservés |
| `GET`/`PUT /v1/settings`, `GET`/`PUT /v1/terms`, `GET`/`PUT /v1/columns` | Réglages, termes imposés et colonnes imposées |
| `GET /v1/info`, `/v1/health`, `/v1/speed`, `/v1/drive`, `/v1/gulliver`, `/v1/logs`, `/v1/events` | État, débit, lecteur, Gulliver, journaux, événements |

Exemple :

```sh
curl -k https://localhost:18443/pseudalis/v1/text/anonymize \
  -H "Content-Type: application/json" -d '{"text": "Jean Dupont habite 12 rue des Lilas à Rennes."}'
```

## Avec Gulliver

**Pseudalis dans Gulliver (Pseudalis 3.9.0 à 4.0.0, Gulliver 7.37.0 et suivantes).** Gulliver ouvre ce dossier dans son propre service : la page est à `/pseudalis/` de l'adresse de Gulliver, l'interface sous `/pseudalis/v1/…`, et le moteur est `lib/libgulliver-pseudalis.dylib` à côté du programme de Gulliver (bâti là par la construction de Gulliver, dont celle de Pseudalis fait partie depuis la 4.0.11). Les images y sont décrites par le moteur de Gulliver lui-même. Le sélecteur « Gulliver | Pseudalis » passe d'une page à l'autre dans le même onglet, et la page de Pseudalis envoie la séance de Gulliver (`js/session.js`, 3.10.0) ; le relais de Gulliver protège ses textes par appel direct. Un seul programme à la fois tient le dossier (verrou). Plan et suite de la fusion : `docs/pseudalis/fusion-plan.md`.

Quand l'un des modèles de Gulliver lit les images, chaque image d'un document reçoit une description factuelle, qui ne nomme personne (réglage « description des images », `gulliver`) ; `GET /pseudalis/v1/gulliver` dit quel modèle la donne.

## Le dossier de données

| Élément | Contenu |
|---|---|
| `settings.json` | Les réglages |
| `keys/` | La clé maîtresse de l'ordinateur, en clair (dossier 0700, fichier 0600) |
| `vault/` | Les originaux conservés, leurs images et leurs descriptions, en clair depuis la 2.2.0 |
| `db/` | La base des enregistrements, des termes et de l'historique |
| `drive/`, `refused/` | Le lecteur et ses fichiers refusés |
| `certificates/` | L'autorité locale et le certificat de l'ancien service séparé (avant 4.0.0) ; plus lus |
| `logs/` | Le journal du service |
| `service.lock` | Le verrou du programme qui tient le dossier (3.8.0) : un second service sur le même dossier est refusé, « the data folder … is already open in another program » |

Un `admin.token` laissé par une version antérieure n'est plus lu.

## Tester

```sh
build/macos-gulliver/tests/test_pseudalis_engine            # le moteur
build/macos-gulliver/tests/test_pseudalis_host <dossier>    # le service et ses fichiers
build/macos-gulliver/tests/test_pseudalis_crypto [<dossier des clés>]   # chiffrement et base64, comparés à dlib et Mbed TLS
build/macos-gulliver/tests/test_pseudalis_unicode          # outils de texte, comparés à dlib/privacy
build/macos-gulliver/tests/test_pseudalis_outils    # SHA-256, HMAC, PBKDF2, AES, FF1, CRC-32, base64 du moteur, comparés à dlib
build/macos-gulliver/tests/test_pseudalis_modeles [graine]   # les deux modèles : empreinte de dlib (une autre graine : empreinte seule)
bash pseudalis/tools/juge_corpus.sh && cmake --build build/macos-gulliver --target pseudalis-engine-juge pseudalis_juge
build/macos-gulliver/tools/pseudalis_juge build/pseudalis-juge/reference/libgulliver-pseudalis.dylib \
  build/macos-gulliver/bin/lib/juge/libgulliver-pseudalis.dylib build/pseudalis-juge/corpus   # phase 2 : 0 différence attendue
GULLIVER_TEST_PORT=18473 bash tools/test_macos_copie.sh   # tout : Gulliver, puis Pseudalis
PSEUDALIS_TEST_PORT=18474 bash pseudalis/tools/test_macos.sh   # Pseudalis seule : 41 étapes, par Gulliver
```

`test_macos.sh` construit Gulliver et Pseudalis d'une seule construction (`build/macos-gulliver`, ou le dossier donné en argument) (une copie des programmes, sans `CMakeCache.txt`, est testée sans être reconstruite ; depuis la 4.1.0, le test complet de Gulliver le lance ainsi à sa fin, au port suivant le sien, et compte ses échecs), et lance un service d'essai isolé de Gulliver avec un dossier de Pseudalis à lui, au port 18444 par défaut (`PSEUDALIS_TEST_PORT` en donne un autre). Résultat attendu : **41 étapes sur 41**. Ses petits travaux (lecture du JSON, encodage des adresses, archives ZIP écrites et lues avec la zlib de macOS) passent par le programme `build/macos-gulliver/tools/pseudalis_essai` (C++ depuis 3.4.0, sans Python).

## Sécurité

- **Plus de chiffrement en sortie** (2.2.0, décision de l'humain du 2026-11-15) : le coffre garde les originaux en clair (les blobs chiffrés d'une version antérieure sont réécrits en clair au démarrage), et l'export de la clé est la clé en clair. Tout programme du Mac qui lit le dossier de données lit les originaux ; quiconque lit un export de la clé peut restaurer les copies protégées. Un export protégé d'une version antérieure s'importe encore, avec sa phrase secrète, par l'interface. Depuis la 3.0.0, plus rien n'est chiffré en sortie : les copies portent des pseudonymes faits sous une clé jetable par document, effacée aussitôt ; la clé de `keys/` ne sert plus qu'à relire les copies et les blobs d'une version antérieure et aux identifiants des images. Plus d'export ni d'import de la clé.
- **Clé de séance du relais de Gulliver** (3.1.0) : un texte envoyé avec `"session": true` est protégé sous une clé tirée au démarrage du moteur, gardée en mémoire seulement, et la réponse donne la valeur de chaque pseudonyme. Ces pseudonymes-là reviennent donc, le temps que le service tourne : c'est ce qui permet au relais de remettre les vrais noms dans la réponse d'un moteur extérieur. La route ne rend que les valeurs du texte qu'on lui envoie : elle n'ouvre aucun pseudonyme d'un document.
- **Dans Gulliver** (4.0.0) : les routes de Pseudalis suivent la règle des réglages de Gulliver. Tout programme du Mac qui joint le service de Gulliver peut lire les originaux conservés et changer les réglages, sans séance (choix de l'humain, 2026-11-15, le même que pour Gulliver ; il convient à un Mac à un seul utilisateur). Depuis le réseau de la maison, seule la session de l'administrateur de Gulliver y a droit. Par Internet, la passerelle de Cloudflare et le service refusent Pseudalis, page comprise.
- Le coffre garde les originaux de tous les documents, sans séparation par profil de Gulliver : c'est pourquoi Pseudalis reste réservée à l'administrateur hors du Mac.
- Avec l'accès réseau (2.1.0), **tout appareil du Wi-Fi** peut s'en servir sans mot de passe : protéger, restaurer, lire les originaux conservés, exporter la clé, changer les réglages, et le trafic passe en clair (http). C'est le choix de l'humain (2026-11-15), comme pour Gulliver ; à ne pas activer sur un Wi-Fi partagé ou public. Le serveur du réseau n'accepte que les requêtes qui nomment le Mac par une adresse IPv4 ou un nom en `.local` (421 sinon) et refuse une requête venue d'une autre origine (403), pour qu'un site web ne puisse pas le piloter par le navigateur (rebinding DNS compris).
