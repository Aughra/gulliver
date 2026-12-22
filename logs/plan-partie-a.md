# Plan de la partie A (Pseudalis, relais, lecture du web)

Écrit le 2026-12-22, avant le code. Chaque étape finit par un commit et un push sur `dev`.

## Étape 2 : mots de passe, clés et jetons

**Critère** : « Mot de passe : … », « Code PIN : 4821 », `api_key = …`, `Authorization: Bearer …` sont masqués
et reviennent à l'identique ; « Mot de passe : oublié ? » reste lisible ; empreintes du corpus inchangées, ou
chaque écart expliqué.

1. `pii_types.h` : type `secret`, mot-clé `SECRET`.
2. `pseudonymizer.h` : étiquette à tirage aléatoire, comme la civilité. Deux fois le même mot de passe donnent
   deux étiquettes, et la longueur est arrondie à 16 octets : rien ne transparaît.
3. `pii_secrets.h` (neuf) : libellés et formes. `pii_detector.h` : `scan_secrets`, appelé après les adresses web.
4. `document_anonymizer.h` : substitut variable dans une colonne imposée ; type ajouté à la liste des colonnes,
   à la page et à `openapi.json`.
5. Tests dans `test_pseudalis_engine.cpp`, guide, notes de version, différences, journal, version mineure.

**Ce qui pourrait casser** : une adresse web sans donnée personnelle est une zone protégée, donc son
`?token=…` échapperait au masquage ; le lecteur appris consulte les mêmes libellés que le détecteur.

### Les trois relectures

- **Passe 1, retirer** : pas d'ajout dans `field_labels()`, que d'autres lectures emploient ; pas de blocs de clé
  privée en une seule étiquette (trop longue pour la page) : une étiquette par ligne.
- **Passe 2, ajouter** : adresses avec identifiants (`postgres://nom:secret@hôte`), secret dans une adresse web,
  colonnes intitulées « password », valeur sur la ligne ou dans la cellule suivante.
- **Passe 3, changer** : le secret passe devant l'e-mail et la date (un mot de passe peut contenir `@`), sauf
  s'il est à l'intérieur d'une adresse web déjà masquée en entier.

## Étape 3 : tableaux (intitulés collés, tableaux sans en-tête)

**Constat, avant** (essais inventés, service réel) : `FirstName,LastName,DateOfBirth,City` ne type aucune colonne
et laisse des noms et des villes en clair ; sans en-tête, « Marchetti;Awa;F;Rennes » n'est pas masqué du tout en
fichier, alors que la même ligne l'est en grande partie en texte.

**Critère** : ces tableaux sont masqués en fichier et en texte ; un tableau de produits ne perd pas un mot de plus
qu'avant ; empreintes du corpus inchangées, ou chaque écart expliqué.

1. `pii_detector.h`, `field_label()` : intitulé non reconnu, relu en séparant les mots collés par leurs
   majuscules (`FirstName` → « first name »), puis comparé aux intitulés de plusieurs mots écrits sans espace
   (`firstname`). `lookup_label()` reste intact : le lecteur appris s'en sert.
2. `document_anonymizer.h`, `delimited()` : sans en-tête, chaque ligne est aussi relue comme une phrase, là où les
   noms ont leur contexte ; une case entière y trouvée prend ce type si elle a la forme d'un nom.
3. `complete_columns()` : dans un petit tableau, le seuil de trois valeurs s'adapte au nombre de lignes.
4. Tests, guide, notes de version, différences, notes pour l'auteur, journal, version mineure.

**Ce qui pourrait casser** : un tableau de produits lu comme une liste de personnes ; un intitulé ordinaire pris
pour un champ ; le temps de lecture des gros CSV.

### Ce que la mesure a changé

La relecture par ligne trouvait les noms, pas les villes, et prenait « Comptable » pour un lieu : elle ne garde plus
que les noms et les attributs. Le point 3 est remplacé par `complete_people()` : le seuil par colonne n'apportait
rien à un petit tableau, alors qu'une ligne « nom et autre trait » dit bien qu'on lit une liste de personnes.

### Les trois relectures

- **Passe 1, retirer** : pas de liste de prénoms ni de villes ajoutée ; pas de rapprochement avec l'adresse
  e-mail de la ligne : la relecture par ligne suffit d'abord, on mesure ensuite.
- **Passe 2, ajouter** : formes collées d'au moins sept lettres seulement (« nea », « nele » restent des mots) ;
  un tableau de produits dans les tests, avec le nombre exact de cases touchées.
- **Passe 3, changer** : la ligne n'est relue que si une case à forme de nom reste sans réponse (un gros fichier
  bien compris ne coûte rien de plus), et elle passe avant le complément des colonnes, qui profite de ses trouvailles.

## Étape 4 : champs des documents Word, et curseur de sensibilité

**Constat, avant** (Word inventé, 25 champs) : le détecteur lit le code d'un champ comme une phrase. `HYPERLINK`,
`BIBLIOGRAPHY` et `CITATION Mar12` deviennent des personnes, `STYLEREF` un lieu, `_Ref123456789` un identifiant :
liens, renvois et bibliographie du document protégé ne marchent plus. Pire, un mot-clé pris pour un nom est appris
et peut être masqué ailleurs dans le texte. Côté seuils, 0,5 et 0,9 sont écrits en dur dans le moteur.

**Critère** : après masquage, chaque champ garde son mot-clé, ses options, ses signets et ses noms de champ de
fusion ; adresses, bulles et textes cités restent masqués ; la restitution rend le document à l'identique ; corpus
du juge sans écart au réglage normal ; le curseur change le résultat sans redémarrage et survit à un redémarrage.

1. `engine/privacy/word_fields.h` (neuf) : `field_structure(code, coupures)` rend les morceaux de structure d'un
   code de champ. Testé seul.
2. `ooxml_anonymizer.h` : les unités de `instrText`, `delInstrText` et `fldSimple` portent la marque « champ » ; leur
   structure est remplacée par des espaces, à longueur égale, avant l'apprentissage et la détection ; toute valeur
   trouvée est ensuite rognée hors de la structure.
3. Curseur : réglage `sensitivity` de 1 à 3 dans `settings.json` (2 = normal = 0,5 et 0,9) ; `engine::set_sensitivity`,
   `psd_set_sensitivity`, chargeur, service (au démarrage et à chaque changement), route `/v1/settings` existante,
   page, `openapi.json`. Les valeurs des autres crans se choisissent sur le corpus.
4. Tests : moteur (champs, aller-retour, crans), hôte (réglage), page ; juge ; guide, manuel, notes, différences,
   journal, version mineure.

**Ce qui pourrait casser** : une donnée personnelle cachée dans un morceau déclaré « structure » resterait en clair ;
la restitution d'un document protégé par une version d'avant ; un ancien moteur sans la fonction du curseur.

### Les trois relectures

- **Passe 1, retirer** : pas de nouvelle route ni de table en base, `settings.json` et `/v1/settings` suffisent ; pas
  d'interprète complet des champs, seulement une liste des mots-clés connus ; un mot-clé inconnu reste lu comme du
  texte, donc masqué par prudence.
- **Passe 2, ajouter** : code coupé entre plusieurs morceaux et champs imbriqués (`IF { MERGEFIELD … }`), que les
  coupures déjà relevées séparent ; `\l` d'un lien : signet s'il n'y a pas d'adresse, sinon partie de l'adresse, donc
  lue ; les règles sûres (e-mail, IBAN, secrets, termes imposés) ne dépendent pas du curseur, et la page le dit.
- **Passe 3, changer** : la structure est effacée **avant** la détection au lieu d'écarter les valeurs après, sinon
  le mot-clé fausse la lecture du nom qui le suit ; la restitution ne regarde pas la structure, donc les documents
  d'avant reviennent toujours.

### Ce que la mesure a changé

Le curseur devait avoir quatre crans. Le quatrième, essayé à 0,2 et 0,5 puis à 0,1 et 0,3, ne masquait rien de plus
que le troisième : il est retiré, et le troisième prend 0,2 et 0,5.
