# Plan : refuser le texte binaire, garder un message par ligne au journal (9.35.0)

Demande de l'humain (2026-12-24), d'après l'idée de l'original (Albireo 1.1.9, Pseudalis 1.1.3), réécrite pour Gulliver.

**Critères**

1. Un corps JSON dont une chaîne ou un nom de membre contient un caractère nul ou des octets hors UTF-8 reçoit 400, code
   `binary_content`, avec l'endroit ; il n'atteint ni le moteur, ni un fichier, ni le journal. Vrai aussi pour Pseudalis.
2. Aucun client en règle n'est gêné : accents, emoji, tabulations et retours à la ligne passent ; Gulliver ne rend jamais un
   caractère nul qu'il refuserait ensuite, et la page nettoie ce qu'elle envoie.
3. Un message du journal tient sur une ligne, dans le fichier, la page et la console, pour les deux journaux.

**Étapes**

| Ordre | Fichier | Changement | Vérification |
|---|---|---|---|
| 1 | `common/json.h` | `first_binary_string()` : l'endroit de la première chaîne fautive, 200 octets au plus | `test_host` |
| 2 | `common/text_safe.h` (neuf) | `log_text()` et `without_nul()` | `test_host` |
| 3 | `common/log.cpp` | `write()` passe le message par `log_text()` | `test_host`, fichier relu |
| 4 | `host/server.cpp`, `pseudalis/host/server.cpp` | refus dans `parse_body`, seul passage des corps JSON | essai par HTTP |
| 5 | `engine/engine.cpp`, `host/relay.cpp`, extraction des documents | un caractère nul rendu devient U+FFFD | `test_host` |
| 6 | `web/js/json_text.js` (neuf) et les modules qui envoient ; page de Pseudalis | nettoyage avant l'envoi | ESLint, page d'essai |
| 7 | `openapi.json` (deux), manuel, notes de version, différences, version | | `test_openapi`, test complet |

**Ce qui pourrait casser** : une conversation déjà enregistrée avec un caractère nul (la page la nettoie en la renvoyant) ;
un gros corps ralenti par le contrôle (un passage linéaire, après l'analyse) ; un test qui attend un message du journal sur
plusieurs lignes ; les leçons en cours, écrites par une copie du programme, non concernées.

**Trois relectures**

1. *Retiré* : le changement de `json::dump()`, qui aurait touché aussi la base et le moteur de Pseudalis (décalage des
   positions). *Ajouté* : les noms de membres, pas seulement les valeurs.
2. *Ajouté* : l'étape 5. Sans elle, une réponse contenant un caractère nul rendrait la conversation impossible à continuer.
   *Changé* : la page est nettoyée dans la même version que le refus, jamais après.
3. *Changé* : au journal, une barre oblique inverse reste telle quelle (les messages existants ne changent pas).
   *Ajouté* : les marques qui renversent le sens d'un texte, qui trompent l'œil autant qu'un retour à la ligne.
