# Dlib Transformer Extensions sur macOS, épisode 96 : les voisins de table

> **Repère de vitesse** : Qwen3-30B (modèle à experts) lit 4 096 tokens à environ 2 300 tokens/s au banc du moteur (trois passes, 2 293 à 2 311), contre 1 914 avant ; il écrit toujours à 75 environ.

Suite de l'épisode 95 : le calcul des experts occupait 59 % d'une longue lecture. On a ouvert le chantier.

## Chercher avant de réécrire

Plutôt que de modifier le moteur à l'aveugle, on a essayé des variantes du calcul dans la sonde, une seule différence à la fois : morceaux plus gros, plus petits, nombres moins précis, données préparées d'avance.

La plupart n'ont rien donné. Le calcul proprement dit ne pesait qu'environ 12 % du temps : le reste se passait à aller chercher les données.

## Changer les places

La carte graphique fait travailler de petites équipes côte à côte. Chaque équipe multiplie un bloc de texte par un morceau des connaissances d'un expert. Jusqu'ici, deux équipes voisines recevaient deux blocs de texte différents : chacune allait chercher ses pages loin, et les mêmes pages étaient rapportées encore et encore.

Désormais, les voisines travaillent sur le même bloc de texte, chacune avec un morceau différent. Comme deux voisins de table qui lisent le même livre : il n'est sorti de l'étagère qu'une fois. Cette explication est déduite des mesures, on ne l'a pas observée directement dans la puce.

Le changement tient en quelques lignes : on a échangé les deux sens de la grille.

## Ce que ça donne

| Lecture, tokens par seconde | Avant | Après |
|---|---|---|
| Qwen3-30B, 4 096 tokens | 1 914 | 2 303 |
| Qwen3-30B, 512 tokens | 1 675 | 1 715 |
| Gemma 4 26B, 4 096 tokens (une passe) | 1 838 | 2 197 |

Les réponses sont les mêmes : la mesure de justesse donne le même chiffre avant et après, à la dernière décimale affichée. Le test complet passe.

## Ce que ça ne dit pas

L'épisode 95 estimait le gain possible à 17 à 21 % ; on obtient environ 20 %. Pourtant, dans la sonde, notre calcul reste derrière celui d'Apple : 5,72 millièmes de seconde contre 4,50. MLX avait été mesuré à 2 514 tokens/s dans une autre séance ; on ne l'a pas remesuré, et ces deux chiffres ne se comparent qu'avec prudence. Le juge de référence, le modèle d'origine, n'a pas été lancé faute de l'avoir sur la machine.

## La suite

Remesurer les trois moteurs dans une même séance, et chercher ce qui sépare encore le calcul des experts de celui d'Apple.

## Explication de la marmotte

Imagine que ta classe prépare des exposés. Il y a des livres à la bibliothèque, à l'autre bout du couloir, et des petites tables de quatre.

Avant, chaque table voisine travaillait sur un livre différent. Tout le monde faisait des allers-retours, parfois pour le même livre rapporté plusieurs fois.

On a simplement changé le plan de classe : les tables voisines travaillent sur le même livre, chacune sur un chapitre différent. Personne ne travaille plus vite, mais on marche beaucoup moins.

Et le résultat des exposés est exactement le même : seul l'ordre de travail a changé.

> **Carnet de bord**
>
> - **Résultat** : lecture de 4 096 tokens 20 % plus rapide sur les modèles à experts, même justesse.
> - **Choix** : garder le seul changement d'ordre ; les nombres moins précis apportaient peu et ralentissaient les questions courtes.
> - **Difficulté** : le temps perdu n'était pas dans le calcul, là où on le cherchait, mais dans les données rapportées.
> - **Conseil** : avant d'accélérer un calcul, vérifier que c'est bien lui qui prend le temps.
