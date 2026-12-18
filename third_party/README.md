# Bibliothèques d'autres projets

Le code de projets extérieurs que Gulliver compile avec lui. Chacune garde sa licence, copiée dans son dossier et dans `bin/licenses` au build.

| Dossier | Projet | D'où vient la copie |
|---|---|---|
| `httplib/` | cpp-httplib (HTTP et HTTPS, un seul en-tête) | publication 0.67.0, avec une retouche reprise de dlib (`httplib/README.txt`), 2026-11-20 |

Ces copies sont celles de Gulliver, seules dans le dépôt depuis le retrait de dlib (2026-12-03). On n'y touche que pour une correction nécessaire ou une mise à jour, notée au journal du fork (feuille de route, fil rouge, morceau 2). Dernière vérification des versions publiées : 2026-11-20 (cpp-httplib 0.63.0 → 0.67.0, Mbed TLS 3.6.7 → 3.6.8 ; SQLite, libpng et libjpeg déjà à jour). libpng et libjpeg sont retirées le même jour : les images sont décodées par ImageIO, de macOS (Gulliver 6.11.0). SQLite aussi : Gulliver utilise celui de macOS (Gulliver 6.12.0). Mbed TLS enfin : le chiffrement passe par Network.framework (Gulliver 6.12.1 à 6.14.1). PDFium est retirée en 7.3.0 : le texte des PDF est lu par PDFKit, de macOS.
