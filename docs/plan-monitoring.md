# Plan : le tableau complet, d'après la page de Basalt

> État : « go » donné le 31 décembre 2026. Étapes 1 à 4 livrées en 9.41.0 ; l'étape 5 attend la mesure du lundi 4 janvier 2027. Suite de `docs/plan-tableau-de-bord.md` (9.39.0 à 9.40.0).
> Source lue en entier : `docs/running.md` et `docs/console.md` de Basalt (licence MIT). On reprend l'organisation et le modèle de
> données, en citant Basalt ; le code est écrit pour Gulliver, aucun fichier n'est copié.

## But

`/tableau/` devient une vraie console de surveillance : un bandeau toujours visible (écriture, lecture, experts), cinq onglets, et
des chiffres poussés par le service au lieu d'être redemandés par la page.

## Ce qui change entre une carte NVIDIA et ce Mac

| Chez Basalt | Sur le Mac | Dans Gulliver |
|---|---|---|
| Couleur d'un expert : carte, autre carte, RAM, disque | une seule mémoire, partagée par la puce et le GPU | une seule couleur ; la légende dit « 100 % mémoire du Mac » |
| Luminosité : fréquence de consultation | le GPU choisit les experts | **mesurable**, en recopiant ses choix (étape 5) |
| Liseré braise : expert servi hors du GPU | n'arrive jamais | retiré |
| VRAM | mémoire unifiée | mémoire des modèles, des conversations, libre |
| Trafic PCIe | pas de bus entre les deux | retiré |
| Puissance de la carte | lecture sans droits d'administrateur pas vérifiée | absente au départ ; ajoutée seulement si l'essai marche |
| « Slots » fixes | places d'un modèle, 8 par défaut | une carte par place occupée, et le nombre de places libres |
| Pilote, fréquences | sans équivalent lisible | version de macOS, état thermique |

Rien n'est inventé : une mesure absente ne s'affiche pas.

## Architecture

```
 moteur (stats) ─┐
 service (100 dernières demandes, records) ─┤   un seul fil            GET /gulliver/v1/state/stream
 Mac (GPU, processeur, mémoire, température) ┴─► « publieur » ─► dernier instantané ─► 8 pages au plus
                                             1 fois par seconde, et dès qu'un état change (regardé toutes les 100 ms)

 journal du service ────────────────────────────► GET /gulliver/v1/logs/stream ─► onglet Journal
```

Comparaison : aujourd'hui, chaque page téléphone chaque seconde pour demander les nouvelles. Demain, le service est une radio : il
parle une fois, toutes les pages écoutent.

- **Le publieur dort quand personne n'écoute** : aucun coût pour le moteur si aucun tableau n'est ouvert. Seul l'historique d'une
  minute du matériel repart alors de zéro.
- Une page lente saute des instantanés, elle n'en accumule pas : chacune ne lit que le dernier.
- `GET /gulliver/v1/state` donne le même instantané une fois. Par Internet, la page s'en sert toutes les cinq secondes, sans les
  demandes ni le journal ; le flux, lui, est refusé.

### L'instantané

```
{ time, started_at, version,
  model:   { id, state, context, experts, layers },
  live:    { phase: "thinking"|"answering"|"tool"|null, read, write, active, waiting },
  best:    { read, write },
  queue:   [ { id, model, prompt_tokens, waited_ms } ],
  slots:   [ { id, model, origin, started, prompt_tokens, prompt_done, cached_tokens, generated_tokens, context } ],
  requests:[ les 100 dernières, sans texte ],
  cache:   { conversations, bytes, budget },
  totals:  { since, requests, prompt_tokens, cached_tokens, generated_tokens },
  hardware:{ gpu, cpu, chip_max, thermal, memory, disk_read, history (60 mesures d'une seconde) },
  experts_map: { total, layers, sampled: [ { layer, expert, routed, recent } ] } }
```

`recent` baisse de 0,85 par seconde, `routed` compte les consultations par seconde, 640 experts au plus pris dans toutes les couches :
les règles de Basalt.

## La page

- **Bandeau** : Écriture et Lecture (vitesse, courbe de 60 s, bulle avec le record et le cache), Experts (carte des 640). Un modèle
  dense montre ses poids à la place. Aucun modèle chargé : colonnes de basalte animées, immobiles si le système demande moins de
  mouvement.
- **En-tête** : « Réfléchit », « Répond » ou « Appelle un outil » quand une seule demande tourne.
- **Onglets**, touches `1` à `5` et `L`, adresse `#tab=req|stats|slots|hw|logs` :
  - **Demandes** : file d'attente, puis une ligne par réponse (heure, modèle, origine, durée, jetons lus, part du cache, vitesses,
    premier jeton, jetons écrits). Un clic ouvre la demande dans l'écran « Demandes ».
  - **Chiffres** : barres par demande, dernière demande, records, cache, totaux.
  - **Places** : une carte par place.
  - **Matériel** : GPU, processeur, mémoire, température, lectures du disque.
  - **Journal** : toutes les lignes ou les avertissements. Même règle d'accès que `GET /gulliver/v1/logs`.
- **Pied** : dernière ligne du journal, totaux, et le **coût qu'une API aurait facturé** d'après des prix tapés par papy cyber.
- **Écran « Demandes »** : quatre vues comme chez Basalt (Lire, Outils, Requête, Réponse), demandes en cours et en erreur en plus,
  filtres, recherche et clavier (`j`, `k`, `/`, `c`).

## Critères vérifiables

1. Une seule connexion ouverte par page ; la neuvième est refusée proprement et la page passe à la lecture espacée.
2. Une demande de plus apparaît en moins d'une seconde ; ses chiffres sont ceux de `usage` et `timings`.
3. Pour chaque couche suivie, la somme des consultations vaut : jetons écrits × experts par jeton du modèle.
4. Tableau fermé : perplexité identique et vitesse sans écart au-delà du bruit (A, B, A, B). Tableau ouvert : moins de 1 % de perte.
   **Sinon la carte des experts est retirée**, le reste demeure.
5. Par Internet : ni flux, ni demandes, ni journal.
6. Téléphone et thème sombre sans débordement.

## Étapes

1. **Service** : publieur, `/state`, `/state/stream`, fermeture propre à l'arrêt, route par route dans OpenAPI et `cloudflare/`.
2. **Moteur, chiffres seuls** : phase, file, places, avancement de la lecture dans `stats`.
3. **Page** : bandeau, onglets, matériel, journal et son flux, coût.
4. **Écran « Demandes »** : quatre vues, demandes en cours et en erreur.
5. **Carte des experts** : le GPU recopie ses choix pendant l'écriture, seulement si un tableau est ouvert ; le processeur compte
   ensuite. Mesure de vitesse et de justesse avant de garder.
6. **Documents, version, blog**, puis compilation et relance du service quand aucune réponse n'est en cours. Elle met aussi en
   service la 9.40.0.

Chaque étape est commitée et poussée sur `dev` une fois testée.

## Fichiers

`host/state_feed.h` et `.cpp` (neufs), `host/server.cpp`, `host/service.*`, `host/thermal.*`, `common/log.*`, `engine/engine.cpp`,
`engine/cpu_runtime_metal.cpp`, `engine/metal_device.*`, `web/tableau/`, `web/openapi.json`, `cloudflare/` (routes et test),
scénarios `tableau` et `demandes`, un test C++ du publieur, manuel, sécurité, différences, notes de version, journal, reprise.

## Tests

Test C++ du publieur (huit abonnés, neuvième refusé, départ d'une page, arrêt du service), `test_openapi`, `cloudflare/test/`,
`page_test.sh`, `test_macos_copie.sh`, `justesse_moteurs.sh` et `perplexity_runtime … metal` pour l'étape 5.

## Risques

- **Vie privée** : la vue « Requête » montre tout ce que le modèle reçoit : consignes, notes de mémoire sur la personne, extraits de
  documents et de mails. Même règle que l'écran actuel : lisible par le Wi-Fi de la maison tant que la connexion est suspendue,
  jamais par Internet. Images et longs champs coupés, mémoire bornée, rien sur le disque.
- **Vitesse** : l'étape 5 touche au GPU ; d'où le critère 4.
- **Mesure du lundi 4 janvier** : aucun fichier de `GRADING` n'est dans ce plan. Mais un moteur changé juste avant brouille la
  comparaison : l'étape 5 n'est mise en service qu'après la mesure.
- **Connexions qui durent** : chacune occupe un fil du service (32 au plus sur le réseau de la maison) ; d'où la limite de huit.

## Ce qu'on ne fait pas

- **Discussion, choix des modèles, clé d'accès, réglages** : déjà dans Gulliver ; le tableau y renvoie.
- **Salty** : l'assistant de Gulliver existe ; lui donner l'état du moteur serait un autre chantier.
- **Banc d'essai et carte à partager** : Gulliver a déjà ses mesures, plus sérieuses qu'une passe ; la carte sert à publier.
- **Format Prometheus** : aucun programme ici ne le lit.
- **Langues** : français seulement.

## Les trois passes

- **Passe 1, retirer** : les routes séparées `/metrics` et `/slots` (tout est dans l'instantané), Prometheus, le banc, la carte à
  partager, PCIe et le liseré braise, sans objet sur Mac.
- **Passe 2, ajouter** : la lecture espacée quand le flux est refusé, le sommeil du publieur, l'arrêt propre, la règle d'accès du
  journal, le risque des notes de mémoire dans la vue « Requête », et l'attente de la mesure de lundi.
- **Passe 3, changer** : la carte des experts passe en dernier, car elle seule touche à la vitesse et peut être abandonnée sans rien
  casser ; le comptage se fait par recopie des choix du GPU, et non par un calcul de plus ; la puissance passe de « prévue » à
  « si l'essai marche ».

## Écarts au plan, notés en codant

- **Pied de page** : retiré. Totaux et coût sont dans l'onglet Chiffres ; la dernière ligne du journal reste dans son onglet, car
  elle demande la session de l'administrateur alors que le reste du tableau n'en demande pas.
- **Puissance** : lisible sans droits d'administrateur, pour tout le Mac ; elle est dans l'onglet Matériel.
- **Version de macOS** : pas affichée, elle est déjà dans les réglages du Mac.
- **Critère 4, sans la carte des experts** : tenu. Realtime1, 400 jetons, six essais de chaque en alternance, Mac au calme : médiane
  63,16 jetons/s fermé, 63,04 ouvert (-0,2 % ; moyennes -0,3 %).
- **Carte des experts, hors du service** : temps médian d'une étape avec le comptage, +0,03 % (Realtime1), +0,02 % (Qwen3.6 11B
  Niwaki), -0,04 % (LFM2.5 8B), +0,21 % (granite 1B) ; logits identiques bit à bit. Reste à la mesurer dans le service.
