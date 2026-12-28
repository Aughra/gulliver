# Plan : relier la bibliothèque à Tortue Tech et aux mails de Robby (2026-12-28)

Demande de l'humain : « relie gulliver à tortue tech, mais AVEC les mails », après avoir lu que la page s'ouvre sans mot de passe
sur le réseau de la maison.

## Mesures qui décident

- Tortue Tech (`tortuetech_docs`) : 1 247 documents, 125 508 passages, 132 Mo de texte. Robby : 2 683 mails (16 341 passages,
  12 Mo) et 121 passages d'articles.
- `library_chunks` relit tout SQLite à chaque question : environ 700 Mo pour ce volume. Impossible : il faut un index en mémoire.
- Tortue Tech classe avec `multilingual-e5-large`, Gulliver avec Qwen3 Embedding 0.6B : vecteurs à recalculer. Mesuré : 45 passages
  par seconde, soit moins d'une heure pour tout. Les vecteurs de Robby ne ressemblent aux nôtres qu'à 92 à 98 % : recalculés aussi.

## Ce que le changement touche, dans l'ordre

1. `host/external_library.{h,cpp}` (neufs) : la base `externe/bibliotheque.db` sous `GULLIVER_HOME` (passages, vecteurs sur 8 bits,
   dates), et la recherche : vecteurs en mémoire (environ 145 Mo), chargés à la première question, relus quand la révision change ;
   rend les passages les plus proches (cosinus d'au moins 0,55, et 0,60 pour les mails depuis la 9.37.1), avec leur texte lu dans la
   base.
2. `tools/bibliotheque_externe.{h,cpp}` (neufs, programme du même nom) : `actualiser`, `etat`, `oublier SOURCE`. Lit Qdrant (clé en lecture
   seule) et la base de Robby (`psql`, session en lecture seule), compare les empreintes, classe le neuf par le service, retire ce qui a
   disparu. S'arrête de calculer quand Eux est ouvert ou que quelqu'un se sert de Gulliver.
3. `host/server.cpp` : `profile/search` avec `library` y cherche aussi ; `documents` dit ce qu'elle contient.
4. Réglage `external_library` : `off`, `docs`, `all` ; fiche dans l'onglet Service ; la liste « Documents du Mac » montre les deux sources.
5. Tests, `macos/bibliotheque-externe/` (agent, toutes les heures), OpenAPI, manuel, ANSSI, différences, notes, journal.

## Sécurité

- Clé Qdrant neuve, en lecture, pour la seule collection `tortuetech_docs`, dans `~/keys/` (0600), jamais affichée.
- Robby : son compte PostgreSQL ne peut pas créer de compte ; ses réglages sont lus à chaque passage, jamais recopiés, et la
  session est ouverte en lecture seule. Mieux, plus tard : un compte à part, limité à deux tables.
- Mails : pour l'administrateur principal seulement, depuis le Mac et la maison ; **jamais par Internet** (la passerelle), ce que
  l'humain n'a pas eu à trancher. Base en 0600.
- Un mail est écrit par n'importe qui : celui qui porte des signes de consignes cachées n'est pas cherché. Les référentiels gardent
  leurs exemples d'attaques (OWASP), sans leurs caractères invisibles.

## Vérifications

- Test unitaire : recherche égale à un calcul exact, mails refusés sans droit, passage retiré, base relue après une révision.
- Essai sur un service à part, avec un faux Qdrant ; puis sur les vraies données, dix questions de cybersécurité et une sur un mail.
- Temps d'une recherche sur 142 000 passages ; mémoire du service avant et après.

## Ce qui pourrait casser

- Un changement de modèle de recherche : la base porte son nom ; s'il diffère, rien n'est cherché et tout est reclassé.
- Tortue Tech arrêté ou base vide : ne jamais prendre une lecture ratée pour une suppression.
- `garde.sh` voit les demandes et fait attendre le maître : voulu, un seul calcul à la fois.

## Relectures

1. **Retiré** : le modèle e5 dans Gulliver (un moteur de plus), les vecteurs de Robby, un index approché (142 000 produits sur 8 bits
   tiennent en quelques dizaines de millisecondes), une carte par source.
2. **Ajouté** : `oublier`, le refus par Internet, le tri des mails piégés, la lecture ratée qui n'efface rien.
3. **Changé** : la base est à part de `gulliver.db`, que les sauvegardes et les écritures du service n'ont pas à porter.

## Seuils (9.37.1, 2026-12-28)

À 0,5, une question sans rapport recevait des mails. Meilleur cosinus mesuré, 14 questions sans rapport et 12 de cybersécurité :

| Source | Sans rapport, au plus | Cybersécurité |
|---|---|---|
| Mails (16 341 passages) | 0,59 | 0,52 à 0,75 |
| Tortue Tech (126 129 passages) | 0,54 | 0,71 à 0,79 |

Retenu : 0,60 pour les mails (20 passages au plus), 0,55 pour les référentiels et les articles (40 au plus, chacun).
Remesuré le 2026-12-28 sur la copie complète : seuils gardés.

## Limites connues

- Un texte abrogé passe devant son remplaçant : « délais de notification de NIS 2 » ramène la directive 2016/1148 (NIS 1) ; la
  question longue ramène aussi 2022/2555 et 2024/2690. Piste : une marque « abrogé » venue de l'index des référentiels.
- 6 mails sur 10 retrouvés par leur objet exact (objets répétés).
