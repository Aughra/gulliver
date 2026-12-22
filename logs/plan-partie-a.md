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
