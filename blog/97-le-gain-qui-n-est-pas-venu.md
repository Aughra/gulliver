# Dlib Transformer Extensions sur macOS, épisode 97 : le gain qui n'est pas venu

> **Repère de vitesse** : Gemma 4 26B-A4B écrit à environ 53 tokens/s (19 ms par mot) et lit 4 096 tokens à 1 787 tokens/s dans le banc des trois moteurs ; rien n'a changé à cette étape.

Suite de l'épisode 96 : les trois moteurs ont été remesurés ensemble, et le plus grand écart restait l'écriture de Gemma 4.

## Un adversaire qui ne porte pas le même sac

MLX affichait environ 90 tokens/s contre 53. Avant de courir après ce chiffre, on a ouvert son modèle : presque tous ses poids y sont rangés en 4 bits, quand le nôtre en garde une grande partie en 8 bits. C'est comme comparer deux randonneurs dont l'un porte un sac deux fois plus léger. La comparaison juste est llama.cpp, qui lit le même fichier : 64 tokens/s, soit 22 % de mieux que nous.

## Trois pistes

- **Le processeur** : hors de cause, la carte graphique travaille 18 des 19 millisecondes de chaque mot.
- **Le nombre d'ordres envoyés à la carte** : en ajoutant 270 ordres vides par mot, on perd 0,3 milliseconde. Ce n'est pas le frein.
- **La lecture des poids en 8 bits** : on les lisait un par un, on a essayé quatre par quatre. Résultat : 19,00 millisecondes contre 19,00. Le changement a été retiré.

L'explication probable est que la carte attend la mémoire plus qu'elle ne calcule. Elle n'est pas vérifiée.

## Une mesure fausse en chemin

Pour connaître le prix des petites normalisations (des remises à l'échelle des nombres), on les a d'abord lancées deux fois. Le temps a plus que doublé. Trop beau pour être vrai : la seconde passe retravaillait des nombres déjà modifiés, ce qui faussait sans doute tout le calcul. La mesure a été refaite avec des ordres vides.

## Pour les curieux

- Banc : `bench_runtime`, contexte 8 192, question de 512 tokens, 64 mots écrits, ancien et nouveau en alternance.
- Profil : `GULLIVER_GPU_PROFILE`, temps de la carte graphique : `GULLIVER_GPU_TIMING` (18,1 ms sur 18,4).

## La suite

Gemma 4 lit moins vite quand on lui réserve une très grande mémoire de conversation. On regarde pourquoi.

## Explication de la marmotte

Imagine que tu recopies un énorme livre. Tu peux écrire plus vite, mais si quelqu'un te tourne les pages lentement, ça ne change rien : tu attends la page.

Ici, pour chaque mot qu'il écrit, le modèle relit une grande pile de nombres. Aller les chercher dans la mémoire prend du temps.

On a essayé de rendre le calcul plus malin. Le temps n'a pas bougé, sans doute parce que l'attente vient des pages.

> **Carnet de bord**
>
> - Résultat : aucun gain ; 19,00 ms par mot avant comme après.
> - Choix : retirer le changement, car un code modifié sans gain ne fait qu'ajouter des risques.
> - Difficulté : l'écart avec llama.cpp, environ 3 ms par mot, reste inexpliqué.
> - Conseil : avant de comparer deux moteurs, vérifier qu'ils lisent les mêmes poids.
