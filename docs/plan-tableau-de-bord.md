# Plan : le tableau de bord de Gulliver

> État : réalisé en 9.39.0. Un changement en route : les recherches dans les documents ne sont pas dans la liste des réponses,
> car l'indexation en fait des milliers, qui en chasseraient les réponses. Elles restent dans les totaux.
> Suite, à la demande de papy cyber (9.40.0) : l'écran « Demandes » donne aussi les textes, discussions privées comprises. Le critère 3
> et le risque « Vie privée » ci-dessous valent pour la route sans `texts=1`.

## But

Une page `/tableau/` qui montre d'un coup d'œil ce que fait le moteur, dans l'esprit de la console de Basalt. Basalt lui-même est
écarté : il est fait pour les cartes NVIDIA RTX 50, pas pour un Mac. On reprend l'idée, ni son code ni son dessin.

## Ce que montre la page

```
 ÉCRITURE              LECTURE                MÉMOIRE
 53,5 jetons/s         707 jetons/s           modèles 21 Go · conversations 0,1 / 6,6 Go
 [courbe en direct]    [courbe en direct]     libre 28 Go · puce 49 °C
 -------------------------------------------------------------------
 JETONS PAR REQUÊTE    DERNIÈRE REQUÊTE       TOTAUX
 [barres : relu du     prompt, part en cache  depuis le démarrage, aujourd'hui,
  cache, lu, écrit]    attente, vitesses      30 jours ; meilleures vitesses
```

(Chiffres d'illustration.)

| Élément | Source | Existe déjà ? |
|---|---|---|
| Vitesses en direct, requêtes en cours et en attente, température | `GET /gulliver/v1/speed` | oui |
| Modèles chargés, mémoire des conversations, totaux du démarrage | `GET /gulliver/v1/status` | oui |
| Totaux par jour | `GET /gulliver/v1/usage` | oui |
| Dernières requêtes, une par une | `GET /gulliver/v1/requests` | **non, seule route à écrire** |

Le nid d'abeilles des « experts » n'est pas repris : il montre le partage entre la mémoire de la carte graphique et celle du
processeur. Sur un Mac à puce Apple, c'est la même mémoire. La case « Mémoire » prend sa place.

## Critère vérifiable

1. Après une question posée à Gulliver, la page montre une barre de plus, et ses jetons et vitesses sont ceux que la réponse de
   l'interface donne dans `usage` et `timings`.
2. La page ouverte ne ralentit pas l'écriture au-delà du bruit de mesure (essais alternés A, B, A, B).
3. Aucun texte, titre ni nom de profil ne sort de la nouvelle route.

## Fichiers

- `host/service.h`, `host/service.cpp` : garder les 100 dernières requêtes en mémoire, sous verrou.
- `host/server.cpp` : la route, et les appels à `record_usage`.
- `web/tableau/index.html`, `tableau.css`, `tableau.js` : la page, sur le modèle de `web/temperature/`, en SVG, sans dépendance.
- `web/js/status.js` : un clic sur « Lecture » ou « Écriture » ouvre le tableau, comme « Puce » ouvre la température.
- `web/openapi.json`, `cloudflare/lib/routes.js` et son test, un scénario dans `tools/page_test/scenarios/`.
- `docs/manuel-gulliver.md`, `docs/securite-anssi-pa-119.md`, `docs/differences-mac-windows.md`, `web/changelog.md`, un épisode de
  blog, le journal et la reprise.

## Étapes

1. **Service** : `record_usage` reçoit la fin de réponse entière du moteur (`done`) et le modèle, et en garde : heure, genre
   (discussion ou recherche), modèle, jetons lus, relus du cache et écrits, attente, durées, vitesses. Route et description OpenAPI.
2. **Page** : les six cases, thème clair et sombre, lisible sur téléphone. Lecture de `/speed` chaque seconde, du reste toutes
   les cinq secondes ; rien quand l'onglet est caché.
3. **Lien** depuis la page principale.
4. **Vérifications**, puis documents, version mineure (`bump_version minor`), commit et push sur `dev`.
5. **Mise en service** : relancer Gulliver coupe les réponses en cours ; seulement quand personne ne s'en sert.

## Tests

`test_openapi`, `node --test cloudflare/test/`, `page_test.sh` avec le nouveau scénario, `test_macos_copie.sh`, et la comparaison de
vitesse page ouverte et page fermée.

## Risques

- **Vie privée** : la liste dit quand Gulliver a servi. Elle ne garde ni texte ni profil, et elle est **refusée par Internet** ; en
  ligne, la page le dit à la place des barres. À la maison, elle se lit comme les autres mesures.
- **Mesure du lundi 4 janvier** : ne pas toucher aux fichiers de `GRADING` (`tools/bench_modeles.sh`), sinon toutes les notes repassent.
  Le vérifier avant de coder ; si un fichier du plan y est, attendre la fin de la mesure.
- **Redémarrage** : les 100 requêtes et les meilleures vitesses repartent de zéro ; les totaux par jour restent.

## Ce qu'on ne fait pas

Ni choix du modèle, ni journal, ni réglage dans cette page (ils sont dans les Paramètres), ni alerte, ni historique des
requêtes sur le disque.

## Les trois passes

- **Passe 1, retirer** : la table SQLite des requêtes (100 en mémoire suffisent), le relevé des vitesses chaque seconde par le service
  (la page trace ce qu'elle lit depuis son ouverture), et le nid d'abeilles des experts, sans objet sur Mac.
- **Passe 2, ajouter** : le refus par Internet, l'arrêt des lectures quand l'onglet est caché, la mesure du coût de la page, le
  contrôle de `GRADING` avant lundi, et la mise en service sans couper une réponse.
- **Passe 3, changer** : une seule fonction `record_usage` élargie, au lieu d'une seconde à appeler à côté des six appels actuels ;
  les meilleures vitesses ne comptent que les requêtes d'au moins 64 jetons lus ou 8 écrits, les seuils du moteur, car une
  réponse de deux mots donne une vitesse trompeuse.
