# Plan : l'épreuve sur documents, chaque lundi (9.38.0)

Demande de l'humain, 2026-12-30 : « compare les meilleurs modèles après marlin, et seulement pour des questions et des docs en
francais. et cette passe devra etre faite tout les lundi, il faudra l'ajouter ds les tests ».

## Étapes

1. `tools/epreuve_documents.json` : 30 questions figées avec leurs extraits (10 à lire, 10 à rapprocher ou calculer, 8 sans
   réponse, 2 avec un ordre piégé). Guide de la CNIL (Licence ouverte), mails et notes inventés.
2. `bench/epreuve_core` : les extraits mis en forme par `excerpts_block`, comme le service ; compte des réponses inventées.
3. `bench/conseil_core` : lignes `docs|id|note|inventées|absentes`, section du tableau, rôle « documents ».
4. `tools/bench_modeles.sh` : les 4 meilleurs de l'épreuve et le modèle du service ; `tools/bench_hebdo.sh` : le mail.
5. Page, `web/openapi.json`, manuel, notes de version, tests (`test_bench_epreuve`, `test_bench_conseil_cli`).

## Relectures

- Passe 1 (retirer) : pas de Qdrant ni de vrais mails de Robby dans ce jeu. Le dépôt est public, l'index change chaque jour, et une
  mauvaise note pourrait venir de la recherche.
- Passe 2 (ajouter) : le compte des inventions, car répondre à côté est pire que dire « introuvable ».
- Passe 3 (changer) : les modèles trop gros et les « abliterated » ne la passent pas ; le conseil « pour tout faire » ne bouge pas.

## Ordre d'exécution le 2026-12-30

La mesure du lundi tourne depuis 12 h 40 : ni compilation, ni changement de version, ni commit avant sa fin (elle note la version et
le commit). Ensuite : compiler, tester, passer Marlin-4B contre Qwen3.5-4B (`BENCH_TRIAL`), puis l'épreuve sur documents aux
meilleurs de la semaine, à partir du fichier `.raw`.

## Ajout : ne repasser que ce qui a changé (même jour, « oui, change la mesure du lundi comme ça »)

- Constat : du 14 au 21 décembre, 59 notes d'épreuve sur 59 et 60 perplexités sur 60 identiques ; l'épreuve prend environ 8 min
  par modèle.
- Empreinte d'une note : nom, taille et date du fichier, perplexité, questions, code de notation (`note_key`, `bench_modeles.sh`).
- `epreuve --notes FICHIER --id ID --key EMPREINTE [--fresh]` reprend ou range la note ; ligne `repris|id|date` pour le conseil.
- Passage complet le premier lundi du mois, sauf si un passage complet a moins de 14 jours : celui du 30 décembre sert de base, et le
  lundi 4 janvier ne repasse pas tout.
- Après la mesure du 30 décembre : remplir `notes.json` depuis ses résultats, puis `touch build/bench/hebdo/notes-completes`.

## Ajout : la limite de mémoire du service à 48 Go (même jour, « oui, baisse à 48 Go après la mesure »)

- `model_fits` : 70 % de la mémoire au lieu de 81 %, modèle seul compris (code `memory_too_small`). Le plus gros installé,
  NemoChonk (41,4 Go), tient avec le modèle de recherche (0,6 Go).
- Écrit pendant la mesure ; à compiler, tester et mettre en service après elle, avec la 9.38.0.
- La limite de 6 Go de débordement sur le SSD pendant la mesure des gros modèles reste.

## Ajout : retirer tous les modèles sous 50 à l'épreuve (même jour, « oui, retire tous les modèles sous 50 le lundi »)

- `conseil.json` : `remove_low`, à côté de `remove` (le dernier du classement, une fois par semaine, inchangé).
- Restent : les modèles actifs, chargés pour un profil, conseillés, et le choix de la semaine d'avant.
- Au-delà de 5 modèles sous 50 d'un coup, aucun ne part à ce titre : une panne de la mesure est plus probable.
- Ce soir, l'ancien programme ne retire que le dernier. Après compilation : refaire `conseil.json` depuis le `.raw`, lancer
  `retrait_modeles … --essai`, vérifier la liste (attendus : drama-3, DT-OCR, Infinity-Parser3), puis le lancer pour de bon.

## Ajout : réponses interrompues et questions plus dures (2026-12-31, 9.38.1)

- Une réponse sans `finish_reason` est interrompue : reposée par 4, puis par 1 ; s'il en reste, pas de note.
- 40 questions au lieu de 30, dont 8 plus dures et 2 sans réponse de plus. Réponses fausses relues une à une : ce sont bien des erreurs
  des modèles, le jeu est figé.
- Notes rangées depuis le second passage, et reprise vérifiée.
