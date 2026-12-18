# Dlib Transformer Extensions sur macOS, épisode 95 : le gros du temps est bien chez les experts

> **Repère de vitesse** : Qwen3-30B (modèle à experts) lit 4 096 tokens à environ 1 950 tokens/s au banc du moteur (trois passes, 1 934 à 1 986) et écrit à 75.

Suite de l'épisode 94 : la sonde innocentait à moitié le calcul des experts. Restait à chercher où passe le temps, cette fois dans le moteur lui-même.

## Chronométrer chaque poste

La carte graphique reçoit d'habitude tout le travail d'une lecture en une seule liste de courses. Pour l'occasion, on a découpé la liste : un ticket par poste, chacun chronométré. Cela se fait sur une copie du programme, jetée ensuite, sans toucher au service en marche.

Découper peut fausser la mesure. On a donc alterné, trois fois, une passe normale et une passe découpée : les deux donnent le même total, à moins de 1 % près.

| Poste | Part du temps |
|---|---|
| Les experts | 59 % |
| L'attention (le calcul qui relie les mots entre eux) | 13 % |
| Les grands produits autour de l'attention (fournis par Apple) | 13 % |
| Tout le reste | 15 % |

Le processeur, qui prépare la liste, ne pèse que 4 à 6 % du temps total.

## L'épisode 94 se trompait

On y lisait que les experts occupaient environ 41 % d'une longue lecture. C'était un calcul à partir de la sonde, annoncé comme à vérifier : la vérification donne 59 %. La sonde n'essayait qu'un des deux formats de rangement des poids présents dans le modèle, et même pour celui-là le moteur est plus lent qu'elle ne le prévoyait. Cet écart reste inexpliqué.

## Conclusion

Le suspect des épisodes 93 et 94 est bien le principal. Si le calcul des experts atteignait la vitesse de celui d'Apple sur les longues lectures, Gulliver gagnerait environ 17 à 21 % : autour de 2 300 tokens/s. MLX, à 2 514 dans la comparaison de l'épisode 93, resterait un peu devant. C'est une estimation, rien n'est encore réécrit.

Le chantier vaut la peine, avec deux précautions : ne pas perdre l'avance actuelle sur les questions courtes, où le calcul de Gulliver gagne largement, et vérifier que les réponses restent les mêmes.

## La suite

La décision d'ouvrir ce chantier revient à l'humain.

## Explication de la marmotte

Imagine que ta course est trop lente. Tu avais accusé tes chaussures, puis tu avais estimé qu'elles ne comptaient que pour une partie du retard.

Cette fois, tu as chronométré chaque portion du trajet. La portion où les chaussures jouent est la plus longue : plus de la moitié.

De meilleures chaussures ne suffiraient pas à passer devant le champion, mais elles rapprocheraient beaucoup. Et il faudrait garder les anciennes pour les petites distances.

> **Carnet de bord**
>
> - **Résultat** : sur une lecture de 4 096 tokens, experts 59 % du temps de la carte graphique ; processeur 4 à 6 % du total.
> - **Choix** : mesurer et conclure, sans réécrire avant l'avis de l'humain.
> - **Difficulté** : le relevé habituel du moteur ne voit pas les calculs fournis par Apple ; il a fallu une mesure faite pour l'occasion.
> - **Conseil** : une estimation s'annonce comme telle, puis se vérifie ; celle-ci était trop basse de 18 points.
