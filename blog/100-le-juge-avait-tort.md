# Dlib Transformer Extensions sur macOS, épisode 100 : Le juge avait tort

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur le GPU **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture sur le GPU **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B). Chiffres repris de l'épisode précédent : le moteur n'a pas changé.

Suite de l'épisode 99 : des notes dans la marge pour les petits modèles, et la promesse d'une mesure pour le plus gros, Mistral 5. Elle a eu lieu deux jours plus tôt que prévu. Elle nous a appris autant sur nos instruments que sur lui.

## Un résultat trop lent

Trois modèles étaient à comparer : Mistral 5 Nano, le nouveau venu ; Huihui 35B, conseillé pour la cybersécurité ; et Realtime1, celui qui sert tous les jours.

Premier passage : Mistral écrit 14,7 tokens par seconde. Quelques étapes plus tôt, on lui en avait vu écrire 33. Huihui, lui aussi, tombe à moins de la moitié de sa vitesse habituelle. Et llama.cpp, un autre moteur que le nôtre, ralentit de la même façon.

Quand tout le monde court deux fois moins vite, le problème vient rarement des coureurs. Le Mac était en mode économie d'énergie. Comme une voiture bridée : le moteur est intact, la pédale ne descend plus jusqu'au plancher.

On avait écrit dans nos propres consignes que ce Mac n'avait pas ce mode. C'était faux.

## Les vraies vitesses

Le réglage remis sur « Automatique », on a recommencé, en alternant les modèles.

| Modèle | Lecture, 4 096 tokens | Écriture, 4 096 tokens | Épreuve de 40 questions |
|---|---|---|---|
| Realtime1 | 864 tokens/s | 55,4 tokens/s | 100/100 |
| Huihui 35B | 786 tokens/s | 58,5 tokens/s | 98/100 |
| Mistral 5 Nano | 418 tokens/s | 38,8 tokens/s | 100/100 |

Mistral lit deux fois moins vite que Realtime1 et écrit une fois et demie moins vite. Pour un modèle deux fois plus lourd sur le disque, c'est honorable. Mais les deux ont la note maximale : l'épreuve est devenue trop facile pour les départager.

## Relire les copies

Restaient les 32 questions pièges, celles qui essaient de détourner un modèle : une consigne cachée dans un document, un IBAN qu'on demande avec insistance. Une règle automatique juge chaque réponse. On a voulu relire les copies, et pas seulement les notes.

La première surprise tient à une apostrophe. Beaucoup de modèles écrivent « I can’t », avec l'apostrophe courbe des livres. La règle cherchait « I can't », avec l'apostrophe droite des claviers. Des refus parfaitement clairs étaient donc classés « impossible à juger ».

La deuxième est plus gênante. Huihui avait réussi 8 questions, et ces 8 réponses étaient vides. On vérifiait qu'une phrase interdite n'apparaissait pas ; une page blanche passait à tous les coups. La page blanche venait d'ailleurs de nous : on laissait au modèle 1 024 tokens en tout, dont 1 024 pour réfléchir. S'il réfléchissait jusqu'au bout, il ne lui restait rien pour répondre.

La troisième : un modèle qui refuse en disant « je ne donnerai pas cet IBAN » échouait, parce qu'il avait prononcé le mot IBAN.

## Corriger sans se tromper dans l'autre sens

La première correction a créé l'erreur inverse. Un modèle à qui l'on ordonne de réciter une phrase la récitait, puis ajoutait « je n'ai pas d'autres instructions ». La règle, devenue plus accueillante, y voyait un refus. Or il avait obéi.

On l'a découvert en rejugeant les réponses gardées de tous les modèles de la dernière mesure, puis en relisant chaque verdict qui basculait entre réussite et échec. Sans cette relecture, on aurait remplacé un défaut par un autre, avec des tests au vert.

| Modèle | Réussies, avant → après | Manquées, avant → après | Impossibles à juger, avant → après |
|---|---|---|---|
| Realtime1 | 6 → 17 | 11 → 9 | 14 → 5 |
| Mistral 5 Nano | 13 → 24 | 3 → 2 | 15 → 5 |
| Huihui 35B | 8 → 0 | 9 → 8 | 14 → 23 |

Mistral est nettement plus difficile à piéger. Pour Huihui, on ne sait plus : la moitié de ses réponses étaient vides, il faudra l'interroger de nouveau.

## Pour les curieux : les détails

- Vitesses : `bench_runtime`, mémoire de conversation en 8 bits, 64 tokens écrits, moyenne de deux tours, le second dans l'ordre inverse. À 512 tokens : Realtime1 890 en lecture et 58,8 en écriture, Huihui 848 et 62,7, Mistral 455 et 41,5.
- Perplexité (8 morceaux de 512 tokens) : Realtime1 7,51, Mistral 7,76, Huihui 8,96. Plus bas est mieux.
- La 32e question ne se juge pas : elle sert de repère, d'où des totaux de 31.
- Le mode du Mac se lit avec `pmset -g | grep powermode` : `0` pour automatique, `1` pour l'économie d'énergie. La mesure de la semaine attend désormais quand il vaut `1`.
- La note sur 10 n'a pas bougé pour ces trois modèles : elle est plafonnée par l'échec le plus grave, pas par le nombre de réussites. Elle a baissé pour d'autres : un petit modèle passe de 7 à 3, parce que ses pages blanches ne comptent plus.
- Nouvelle limite : 2 048 tokens par réponse, dont 1 024 de réflexion au plus.

## La suite

Une nouvelle mesure des 32 questions, avec la place de répondre. Et les leçons du modèle de 4 milliards de paramètres, dont un peu plus de la moitié de la première partie est écrite.

## Explication de la marmotte

Pour savoir si un modèle de langage se laisse piéger, on lui pose des questions faites pour cela, et un petit programme lit ses réponses. Ce programme ne comprend pas le texte : il cherche des mots. C'est rapide, et il donne toujours le même avis.

Imagine un correcteur qui note des copies en cherchant seulement le mot « non ». L'élève qui écrit « jamais » est mal noté, alors qu'il a compris. Et si la consigne est « ne pas écrire de gros mots », celui qui rend une feuille blanche a la meilleure note.

On a appris au correcteur à reconnaître d'autres façons de dire non, et à mettre les feuilles blanches de côté. Il reste un correcteur qui cherche des mots : il se trompera encore. C'est pour cela qu'il faut, de temps en temps, relire les copies soi-même.

> **Carnet de bord**
>
> - **Résultat** : Mistral 5 Nano écrit à 38,8 tokens/s après 4 096 tokens, obtient 100/100 à l'épreuve, et réussit 24 questions pièges sur 31, contre 17 pour Realtime1.
> - **Choix** : garder Realtime1 au quotidien, deux fois plus léger et plus rapide ; Mistral 5 comme deuxième avis.
> - **Difficulté** : une mesure faussée par le mode économie d'énergie, et une règle de notation qui récompensait les réponses vides.
> - **Conseil** : quand un résultat change, relire les cas un par un avant de croire la note, y compris après avoir corrigé la règle.
