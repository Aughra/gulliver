# Dlib Transformer Extensions sur macOS, épisode 94 : le suspect n'était pas seul

> **Repère de vitesse** : Qwen3-30B (modèle à experts) lit 4 096 tokens à 1 861 tokens/s et écrit à 76 (mesure de l'épisode 93, inchangée).

Suite de l'épisode 93 : MLX lit plus vite que Gulliver les modèles à experts, et un suspect est tout désigné, le calcul des experts.

## Un banc d'essai pour le suspect

Un modèle à experts ressemble à un cabinet de 128 spécialistes, dont huit sont appelés pour chaque mot. Avant de refaire leur bureau, on a voulu savoir s'il était mal agencé. Une petite sonde fait tourner le vrai calcul de Gulliver, seul, à côté de celui qu'Apple fournit tout fait (MPS), aux mêmes tailles.

| Question (tokens) | Gulliver | Apple (MPS), expert par expert |
|---|---|---|
| 512 | 10,1 | 4,1 |
| 4 096 | 16,2 | 23,6 |

Les chiffres sont en milliers de milliards d'opérations par seconde. Sur une question courte, le calcul de Gulliver gagne largement. Sur une longue, Apple prend l'avantage, avec une aide : on lui a préparé les données sans chronométrer la préparation.

## Ce que cela change

Une bonne idée est tombée en route : découper le travail en paquets plus petits, pour moins en gâcher. C'est plus lent, parce que chaque paquet oblige à relire les notes de l'expert.

Surtout, le compte ne tombe pas juste. D'après la sonde, les experts occuperaient environ 41 % d'une longue lecture, et non les 80 % que suggérait le premier relevé. Même en rattrapant Apple, on ne gagnerait qu'environ 13 % : MLX resterait devant. Cette part est une estimation, pas encore vérifiée dans le moteur.

## La suite

Avant tout grand chantier : mesurer où passe le reste du temps.

## Explication de la marmotte

Imagine que tu trouves ta course trop lente et que tu accuses tes chaussures. Tu les essaies seules, sur un tapis, à côté d'une paire du commerce.

Sur les petites distances, les tiennes sont meilleures. Sur les longues, l'autre paire va plus vite. Changer de chaussures aiderait donc un peu.

Mais en additionnant les temps, les chaussures n'expliquent pas tout le retard. Il reste à chercher ailleurs : le sac, le trajet, les arrêts.

> **Carnet de bord**
>
> - **Résultat** : à 4 096 tokens, 16,2 Tflop/s pour Gulliver contre 23,6 pour MPS ; à 512, 10,1 contre 4,1.
> - **Choix** : ne pas réécrire le calcul des experts tout de suite.
> - **Difficulté** : le premier relevé, des chronomètres qui se chevauchent, faisait paraître les experts bien plus lourds.
> - **Conseil** : essayer le suspect seul avant de le reconstruire.
