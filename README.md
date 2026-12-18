# Gulliver pour macOS

Ce dépôt est un fork de [Cydral/Dlib-Transformer-extensions](https://github.com/Cydral/Dlib-Transformer-extensions), maintenu par papy cyber. Il ne contient plus que **Gulliver**, un service de discussion avec des modèles de langage qui tourne en local sur un Mac à puce Apple, avec Pseudalis, son anonymisation de documents (fusionné dans Gulliver).

## Ce qu'il y a ici

| Dossier | Contenu |
|---|---|
| [`engine/`](engine), [`host/`](host), [`common/`](common), [`web/`](web) | le moteur (processeur et GPU par Metal), le service, leur code commun et la page web |
| [`pseudalis/`](pseudalis) | Pseudalis, l'anonymisation de documents |
| [`atelier/`](atelier), [`bench/`](bench), [`tests/`](tests), [`tools/`](tools) | l'atelier d'entraînement, le banc des modèles, les tests et les outils |
| [`docs/`](docs) | le [manuel](docs/manuel-gulliver.md), le [mémo du portage](docs/memo-portage-macos-arm64.md), la [feuille de route](docs/feuille-de-route.md) les notes pour l'auteur de l'original et la [documentation d'origine (Albireo, Windows)](docs/albireo-original.md) |
| [`blog/`](blog/README.md) | l'histoire du portage, épisode par épisode |
| [`macos/`](macos) | les agents du Mac (mesure du lundi, veille des modèles, surveillant) et les outils de mesure |
| [`cloudflare/`](cloudflare) | la discussion en ligne, calcul sur le Mac |

## Construire et tester

```sh
cmake -S . -B build/macos-gulliver -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build/macos-gulliver
GULLIVER_TEST_PORT=18473 bash tools/test_macos_copie.sh   # tous les tests complets
```

Gulliver ne vise que macOS sur puce Apple. Il ne dépend que de macOS et de cpp-httplib (dans `third_party/`).

## dlib et l'original

dlib, les exemples d'entraînement (`examples/`) et leurs modèles (`models/`) ont été retirés de ce dépôt le 3 décembre 2026 : Gulliver n'en lisait plus rien. Leur dernier état est gardé à l'étiquette [`archive/dlib-2026-12-03`](https://github.com/Aughra/gulliver/tree/archive/dlib-2026-12-03), avec le Readme de l'original, et l'original continue d'avancer chez [Cydral](https://github.com/Cydral/Dlib-Transformer-extensions). Le code repris de dlib garde sa licence et la mention de ses auteurs (`resources/dlib-license.txt`).

## Licence

Boost Software License 1.0 ([LICENSE](LICENSE)).
