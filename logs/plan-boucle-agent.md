# Plan : la boucle de l'agent au service (morceau 16, le dernier)

Écrit le 2026-12-23, avant tout code. État de départ : 9.33.x, `web/js/generation.js` (547 lignes).

## Ce que la page fait encore

`runTurn` tient la réponse du début à la fin : composer la requête (`fitContext`, dont le calcul est au service depuis la 9.33.0), lire le flux de `/v1/chat/completions`, exécuter les appels d'outils (le garde-fou et cinq outils sont au service depuis la 9.32.0), décider d'une étape de plus, arrêter les outils (`repeat`, `budget`, `limit`), finir sans outils (`closing`), puis ranger la discussion.

Une image : la page est à la fois le serveur en salle et le chef qui décide de l'ordre des plats. Le chef passe en cuisine ; la page garde la salle.

## Ce qui ne peut pas partir

| Reste dans la page | Pourquoi |
|---|---|
| `run_javascript` | son bac à sable est un cadre du navigateur ; l'exécuter au service ouvrirait le Mac au code écrit par un modèle |
| `search_discussions`, `search_documents` | lisent les discussions et l'index que la page tient (une discussion éphémère ne part jamais au service) |
| `web_search`, `fetch_page` | l'analyse du HTML est encore dans la page (reste du morceau 13) |
| le dessin, la sauvegarde, le titre, la file des résumés | c'est la page elle-même |

La boucle du service doit donc savoir demander un outil à la page et attendre sa réponse.

## La forme retenue

Une route en flux, `POST /gulliver/v1/profile/turn` : la page envoie la discussion une fois, le service enchaîne les étapes et diffuse des événements. Quand il a besoin de la page, il envoie `call` et attend `POST /gulliver/v1/profile/turn/<numéro>/result`.

| Forme | Pour | Contre |
|---|---|---|
| **Flux avec rappel de la page** (retenue) | la page n'a plus aucune décision ; un seul envoi de la discussion | un état court dans le service, à nettoyer si la page s'en va |
| Route sans état « que faire ensuite ? » | rien à nettoyer | un aller-retour de plus par étape, et la boucle reste dans la page |
| Tout au service, outils compris | la page n'a plus rien | demande le HTML au service et l'index des documents ; interdit pour `run_javascript` |

Événements : `step`, `delta` (tel que le moteur l'écrit), `progress`, `fitted`, `call` (statut et résultat), `need` (outil de la page, compression ou images à mesurer), `done`, `error`.

## Dans cet ordre (une version par étape)

1. **16a, la décision seule** : `host/agent_loop.{h,cpp}`, une machine à états sans réseau (étape finie → continuer, exécuter, fermer, arrêter), jugée contre la page sur des milliers de suites d'étapes tirées au hasard, comme les morceaux 14 et 15. Rien n'est branché. **Fait le 2026-12-23** : aucune différence sur 10 000 réponses (texte de `runTurn` exécuté tel quel, modèle et outils remplacés par des réponses tirées au hasard).
2. **16b, la route en flux** : numéro de réponse tiré au hasard, propriétaire vérifié à chaque `result`, au plus une réponse par discussion, attente d'un outil bornée à 2 min, fin dès que la page coupe. La génération passe par la même file que `/v1/chat/completions`. `web/openapi.json`, `cloudflare/lib/routes.js`.
3. **16c, la page** : `runTurn` lit les événements ; `fitContext` ne garde que la compression.

## Critères vérifiables

- 16a : mêmes décisions que la page sur 10 000 suites tirées au hasard.
- 16b : test de la route avec un faux moteur : page qui part, outil sans réponse, résultat d'un autre profil refusé, arrêt pendant une étape.
- 16c : les sept scénarios de la page passent, discussion identique à l'ancienne, étape par étape, à température 0.
- Le premier token n'arrive pas plus tard qu'avant (mesures alternées).

## Ce qui pourrait casser

- Une page fermée : aujourd'hui la réponse s'arrête avec elle ; il faut le même effet, sinon le GPU écrit pour personne.
- Le début du prompt doit rester identique d'une étape à l'autre, sinon le moteur relit tout.
- Une discussion éphémère ne doit laisser aucune trace au service (ni base, ni journal).
- Le tunnel Cloudflare : un flux qui attend un outil doit envoyer un battement régulier.

## Première relecture (retirer)

Retirés : un état gardé en base pour reprendre une réponse après un redémarrage (la page ne le fait pas aujourd'hui), et le passage du titre et de la mémoire dans la boucle (déjà à part).

## Deuxième relecture (ajouter)

Ajoutés : le contrôle du propriétaire sur `result` (sans lui, un profil pourrait glisser un texte dans la réponse d'un autre) ; un nombre d'étapes et une taille de résultat bornés par le service et non par la page ; le relais vers un modèle extérieur, qui doit passer par la même boucle.

## Troisième relecture (changer)

La machine à états passe en premier, seule : c'est elle qui se compare exactement. **16b et 16c attendent la mesure du lundi 28 décembre** : ils touchent au chemin de chaque réponse, et Eux et Kate dépendent du service. L'analyse du HTML (reste du morceau 13) n'est pas un préalable : `need` la couvre.
