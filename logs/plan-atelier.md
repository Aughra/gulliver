# Étape 11 — l'atelier : garder le meilleur élève, essayer la moyenne des poids

> Plan du 2026-12-23, écrit avant le code et repassé trois fois. Travail en autonomie (demande de l'humain).

## Où on en est

`atelier_eleve instruire` entraîne l'apprenti deux époques, mesure la validation tous les 50 pas sur 120 leçons, et
écrit le **dernier** état à la fin de chaque époque. S'il se dégrade en route, on garde quand même le dernier.

Ce que dit la courbe du dernier entraînement (`eleve7-fuite-corrigee.log`) : la validation baisse sans jamais remonter,
de 1,6247 à 1,3602 ; l'accord finit à 67,68 % après un plus haut de 67,74 %. **Le meilleur élève y est le dernier.**
Garder le meilleur est donc d'abord une protection (époques en plus, taux trop fort, corpus trop petit) ; un gain,
s'il existe, viendra de la moyenne.

Image : garder le meilleur, c'est rendre sa meilleure copie, pas la dernière. La moyenne, c'est tracer le trait
moyen entre les derniers essais d'un dessin qui tremble.

## Le changement

| Fichier | Quoi |
|---|---|
| `atelier/meilleur.h` (neuf) | le choix du meilleur (perte la plus basse, jamais un « pas un nombre »), la part de la moyenne à chaque pas, la lecture du réglage |
| `atelier/eleve.cpp`, `instruire` | moyennes glissantes mises à jour dans la boucle d'AdamW ; à chaque validation, l'élève et ses moyennes sont candidats ; copie du meilleur en mémoire ; seul le meilleur est écrit |
| `tests/test_atelier_tampon.cpp` | contrôles du choix et de la moyenne |
| documents | mémo, notes pour l'auteur (changement 94), différences, manuel, feuille de route, reprise, journal, notes de version |

- Moyenne : `moy ← β·moy + (1−β)·poids` après chaque pas, β = min(réglage, (1 + pas) / (10 + pas)), pour que les
  premiers pas ne pèsent pas trop. Réglage : `ATELIER_MOYENNE=0.97,0.99` (plusieurs à la fois), `0` pour aucune.
- Le choix se fait sur la **perte**, plus fine que l'accord (qui bouge de 0,06 point sans raison).
- Le choix se fait sur 120 leçons ; le bilan final donne aussi les 119 leçons **qui n'ont servi à aucun choix**.
- Copie du meilleur en mémoire vive (1,4 Go), pas sur le SSD (demande de l'humain : ne pas user le SSD).

## Vérifier

1. `atelier_eleve verifier` inchangé ; `test_atelier_tampon` passe ; un défaut remis dans le choix est attrapé.
2. Les 50 premiers pas identiques chiffre pour chiffre à `eleve7-fuite-corrigee.log` : la moyenne ne touche pas
   l'entraînement.
3. Un entraînement entier, moyennes 0,97 et 0,99 : le dernier état redonne 1,4014 et 66,20 % sur les 239 leçons ;
   on lit ensuite ce que valent les moyennes, sur les 119 leçons neuves.
4. **Critère pour garder la moyenne par défaut** : perte plus basse *et* accord au moins égal sur les 119 leçons.
   Sinon elle reste un réglage, éteint.
5. Les tokens/s dans le moteur ne se mesurent que si l'accord gagne au moins 0,5 point : en dessous, l'écart se
   perdrait dans le bruit de la mesure.

## Résultat de l'entraînement entier (2026-12-23, 570 pas, 1 h 15)

- Le dernier état redonne 1,4014 et 66,20 % sur les 239 leçons : les moyennes ne touchent pas l'entraînement.
- Sur les 119 leçons neuves : élève 1,4420 et 64,75 % ; moyenne 0,97 : 1,4410 et 64,81 % ; moyenne 0,99 : 1,4416 et 64,87 %.
- **Décision : les moyennes restent éteintes.** Le critère du point 4 est rempli à la lettre, mais il était trop
  indulgent : il ne fixait aucun gain minimal, et 0,06 point est justement ce dont l'accord bouge sans raison. Un seul
  entraînement ne départage pas un écart si petit, et chaque moyenne coûte 1,4 Go.
- Les tokens/s ne sont pas mesurés (gain sous 0,5 point, point 5).

## Ce qui pourrait casser

- Mémoire : +1,4 Go pour le meilleur, +1,4 Go par moyenne. Regarder la mémoire avant, rien de lourd à côté.
- Une époque trop courte pour une validation n'écrirait rien : valider aussi à la fin de chaque époque.
- Un entraînement qui n'améliore rien : le dire, ne rien écrire, et sortir en erreur.

## Les trois relectures

1. **Retiré** : l'arrêt anticipé (la courbe ne remonte jamais, il ne servirait pas) ; une copie sur disque par
   validation (4,5 Go écrits pour rien).
2. **Ajouté** : les 119 leçons jamais vues par le choix, sans quoi le meilleur serait jugé sur ce qui l'a fait
   choisir ; plusieurs moyennes dans un seul entraînement, au lieu d'un entraînement par réglage.
3. **Changé** : le choix sur la perte et non sur l'accord ; le critère du moteur, d'abord « toujours mesurer »,
   soumis à un gain d'au moins 0,5 point.
