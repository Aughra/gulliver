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

## Étape 5 : relais (réponses Mistral en blocs typés, question vide)

**Constat, avant** : le relais ne lit le contenu d'une réponse que s'il est un texte simple. Un moteur Mistral qui
raisonne envoie une liste de blocs (`{"type":"thinking","thinking":[{"type":"text",…}]}`, `{"type":"text",…}`) :
tout est perdu, la réponse arrive vide. Et une question sans texte ni image part quand même au moteur externe, avec
une liste de messages vide. L'original a corrigé les deux points les 12 et 13 décembre (Albireo 1.1.7).

**Critère**, sur le faux serveur de `test_host`, sans appel payant : une réponse en blocs typés, en flux comme en
entier, rend le même texte et le même raisonnement qu'une réponse simple, valeurs restituées comprises ; une question
vide est refusée par un 400 sans qu'aucune requête n'atteigne le serveur ; les tests d'avant ne changent pas.

1. `host/relay.cpp` : `typed_content(content, écrire)`, appelée par les deux chemins de lecture (flux, réponse entière).
2. `relay_service::submit` : refus 400 `invalid_value` quand rien de ce que le relais transmettrait ne porte de texte
   ni d'image.
3. `tests/test_host.cpp` : modes « typed » et « typed_whole » du faux serveur ; questions vides.
4. `web/openapi.json` si la route décrit ses refus, manuel, notes pour l'auteur, différences, notes de version,
   journal, reprise, version corrective.

**Ce qui pourrait casser** : un raisonnement écrit deux fois si un moteur donne le champ et les blocs ; une
discussion refusée alors qu'elle a une image seule.

### Les trois relectures

- **Passe 1, retirer** : pas de fournisseur « Mistral » à part, l'interface d'OpenAI suffit ; pas de contrôle ajouté
  au moteur local, qui n'envoie rien dehors.
- **Passe 2, ajouter** : un bloc `thinking` peut porter un texte simple au lieu d'une liste ; un bloc inconnu
  (`reference`) est ignoré ; des espaces seuls comptent comme vide ; avec Claude, le message système ne compte pas,
  car il voyage à part et la liste serait vide.
- **Passe 3, changer** : le refus passe avant la file des travaux et réemploie `messages_of`, pour juger exactement ce
  qui partirait plutôt que ce qui est reçu ; les blocs de raisonnement sont écartés si le champ simple est là.

## Étape 6 : la règle anti-exfiltration au service (morceau 13, avec celle du morceau 2)

**Constat, avant** : `/web/fetch` lit toute adresse publique. La règle « seulement les adresses des questions, des
résultats de recherche et des liens des pages lues » ne vit que dans la page (`allowedAddresses`, `web/js/web.js`).
Un autre client (un script, plus tard Temper) qui laisse un modèle choisir l'adresse n'a aucune protection.

**Critère** : `/web/fetch` refuse une adresse absente de la liste jointe à la demande (403 `address_not_allowed`) et
une demande sans liste (400 `invalid_addresses`), sans qu'aucune requête ne parte ; dans la page, ce qui était lu
l'est toujours, y compris un lien d'une discussion rouverte après un redémarrage du service.

1. `host/web_access.{h,cpp}` : `web_fetch` lit `addresses`, la liste des adresses permises (20 000 au plus).
2. `web/js/web.js` : chaque lecture joint sa liste : celles de la discussion pour `fetch_page`, les résultats d'une
   recherche ou les liens de la page lue pour les pages lues avec elles.
3. `tests/test_host.cpp` : refus avec un serveur local qui compte ses requêtes, formes équivalentes d'une adresse.
4. `web/openapi.json`, guide ANSSI (R25, avec la limite), manuel, différences, inventaire, notes de version, journal,
   reprise, version mineure. Aucune route nouvelle : rien à classer dans `cloudflare/lib/routes.js`.

**Ce qui pourrait casser** : une page ouverte avant la mise à jour n'envoie pas la liste et reçoit un refus jusqu'à
son rechargement ; une très longue discussion ; une adresse permise écrite sous une autre forme.

### Les trois relectures

- **Passe 1, retirer** : la mémoire des adresses par session et par discussion, et la route `/web/links`, prévues par
  `logs/plan-web-service.md`. Les questions et les liens y venaient déjà de la page : cette mémoire ne protégeait pas
  mieux contre un client malhonnête, et un redémarrage l'aurait vidée, donc aurait refusé des liens permis.
- **Passe 2, ajouter** : la limite, à écrire telle quelle dans le guide ANSSI : la règle protège d'un modèle détourné,
  pas d'un client qui déclare une fausse liste ; la redirection d'une page permise reste suivie, comme avant.
- **Passe 3, changer** : pas de portage de `new URL()`. Les deux côtés passent par l'analyse d'adresse que le service
  a déjà (`parse_address`) : on compare exactement ce qui partirait sur le réseau, sans second analyseur à tenir égal
  à celui du navigateur.
