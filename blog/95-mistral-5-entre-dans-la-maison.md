# Dlib Transformer Extensions sur macOS, épisode 95 : Mistral 5 entre dans la maison

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur le GPU **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture sur le GPU **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B). Chiffres repris de l'épisode précédent. Mistral 5 Nano, lui, écrit entre 31 et 36 tokens/s, sur un Mac occupé par d'autres programmes.

Suite de l'épisode 94 : la mesure du lundi interroge maintenant les modèles comme quelqu'un le ferait. Il restait à lui donner un candidat d'un genre nouveau, Mistral 5 Nano, que Gulliver ne savait pas ouvrir.

## Un gros modèle dans un petit logement

Mistral 5 Nano compte 95 milliards de réglages. Ses auteurs l'appellent « Nano », et c'est de loin le plus gros modèle jamais essayé ici. Sa version la plus serrée que l'on a retenue pèse 41,4 Go, pour un Mac qui en a 64.

S'il répond à une vitesse utilisable, c'est qu'il ne travaille jamais en entier. Il est fait d'experts, comme un hôpital : 512 spécialistes par étage, dont 10 seulement sont appelés pour chaque mot. Tout le monde doit être dans le bâtiment, d'où la place ; peu de monde travaille à la fois, d'où la vitesse.

## Quatre choses à apprendre

Le fichier ne s'ouvrait pas, et pour de bonnes raisons :

- **ses nombres sont écrits très court**, dans des formats que Gulliver ne lisait pas ;
- **son découpage des mots** suit une règle à lui, surtout pour les chiffres ;
- **ses couches sont d'une autre sorte** : la plupart ne relisent pas tout le texte à chaque mot, elles tiennent un carnet de notes qu'elles corrigent au fur et à mesure ;
- **ses experts** calculent dans un espace réduit, comme on travaille sur une maquette avant de revenir à la taille réelle.

On a d'abord tout écrit pour le processeur, lentement et simplement. Cette version sert de modèle à suivre pour la seconde, celle du processeur graphique, trois fois plus rapide.

## Le petit modèle ne pouvait pas tout voir

Avant de télécharger 41 Go, on a fabriqué un minuscule Mistral inventé, de même structure, et on a comparé ses résultats à un calcul indépendant. Tout était juste.

Puis le vrai fichier est arrivé, et Gulliver l'a refusé. Ses experts étaient rangés dans un tableau à quatre dimensions, la dernière ne servant à rien. Notre petit modèle n'en avait que trois : on l'avait fabriqué d'après l'idée qu'on se faisait du vrai. L'erreur est banale, un test écrit par celui qui écrit le code partage ses oublis. Le petit modèle a maintenant quatre dimensions lui aussi.

## Est-ce qu'il calcule juste ?

On fait lire le même texte à Gulliver et à llama.cpp, un autre moteur, et on compare leur perplexité, c'est-à-dire leur étonnement devant chaque mot. Deux moteurs qui calculent la même chose doivent s'étonner autant.

| Moteur | Où | Perplexité | Écriture |
|---|---|---|---|
| llama.cpp | processeur | 10,0571 | non relevée |
| Gulliver | processeur | 10,0320 | 12 tokens/s |
| Gulliver | processeur graphique | 10,0566 | 35 à 36,5 tokens/s |

L'accord est bon, mais le texte est court : 765 mots ou morceaux de mots. Il dit que le calcul est le même ; il ne dit pas si le modèle est bon.

## Quand il n'y a plus de place

Le plus délicat n'était pas dans le calcul. Mistral ne tient pas en mémoire à côté du modèle habituel de Gulliver. Lancés ensemble, ils obligent le Mac à ranger une partie de sa mémoire sur le disque, et tout devient très lent.

Gulliver compte donc la place avant d'ouvrir la porte. Si le nouveau modèle n'y tient pas, il est refusé et l'ancien continue de répondre. Dans la page, le bouton « Choisir » propose de mettre les autres au repos, et les remet en service si le gros ne se charge pas.

La mesure du lundi suit la même règle. Les très gros modèles passent en dernier, une fois le service arrêté, et le service est relancé ensuite, même si la mesure s'interrompt.

## La répétition générale

Avant la vraie mesure, on en a fait une répétition, avec deux modèles seulement : Mistral et un petit modèle de 4 milliards de réglages.

| | Mistral 5 Nano | Qwen3.5 4B |
|---|---|---|
| Écriture | 31,8 tokens/s | 54,7 tokens/s |
| Épreuve de 40 questions | 100 sur 100 | 92 sur 100 |
| Cybersécurité (32 questions) | 4 sur 10 | 6 sur 10 |

Quarante bonnes réponses sur quarante, c'est très bien, et c'est aussi une limite de l'épreuve : elle ne sait plus dire de combien il est meilleur. En cybersécurité, il fait moins bien que le petit. Un seul passage chacun, sur un Mac occupé : ces notes restent à confirmer.

Un chiffre ne collait pas. Mistral lisait 512 tokens à 58 tokens/s, alors qu'on l'avait vu quatre à cinq fois plus rapide. Le banc chronométrait la toute première lecture, celle où les 41 Go arrivent encore du disque : on mesurait le déménagement, pas la lecture. Une première lecture se fait maintenant à part. La suivante donne 362 tokens/s, deux fois de suite.

## Pour les curieux : les détails

- Fichier : `NemoChonk-Nano-95B-A7B-Preview-UD-IQ3_XXS.gguf`, architecture `nemochonk`, 40 couches dont 32 à mémoire et 8 à attention.
- Formats ajoutés : IQ3_XXS, IQ3_S, IQ2_S et MXFP4 ; noyaux du processeur graphique pour les experts en Q2_K et Q3_K.
- Lecture, Mac chargé : 225 à 306 tokens/s sur un texte de 1 900 tokens ; 362 sur 512 tokens au banc, contre 48 et 103 pour les deux premières lectures, poids encore à charger.
- Au-delà de 2 048 positions, la conversation repasse sur le processeur, bien plus lentement : sur 4 096 tokens, 48 tokens/s en lecture et 3 en écriture (un seul essai, Mac chargé).
- Limite de mémoire pour tous les modèles chargés : 81 % de celle du Mac.
- Le texte seulement : les images ne sont pas lues.
- Une question par le service, avec raisonnement (« Le train arrive à 17 h 15. », réponse juste), et un appel d'outil correct (`meteo {"ville":"Lyon"}`). Ce sont deux essais, pas une évaluation.

## La suite

Le lundi 28 décembre, Mistral 5 passe la mesure de la semaine avec tous les autres. C'est elle qui dira s'il mérite la place qu'il prend.

## Explication de la marmotte

Imagine une bibliothèque où travaillent des centaines de spécialistes. Quand tu poses une question, dix seulement se lèvent pour te répondre. La réponse vient assez vite, mais il faut quand même une chaise pour chacun, même pour ceux qui restent assis. Mistral 5 est bâti ainsi : il répond correctement vite, et il prend beaucoup de place.

La place, ici, c'est la mémoire vive de l'ordinateur, celle où il pose ce dont il se sert tout de suite. Quand elle est pleine, il range le reste sur le disque, beaucoup plus lent. C'est comme devoir descendre à la cave à chaque phrase.

On a donc appris deux choses à Gulliver, le programme qui fait parler ces modèles : comment faire travailler ces spécialistes-là, et comment compter les chaises avant de les laisser entrer.

> **Carnet de bord**
>
> - **Résultat** : Mistral 5 Nano répond dans Gulliver, sur le processeur graphique, avec la même perplexité que llama.cpp à 0,0005 près.
> - **Choix** : refuser un modèle qui ne tient pas, plutôt que de décharger l'autre d'office ; le texte seulement.
> - **Difficulté** : un modèle d'essai fabriqué d'après nos propres suppositions, et qui les partageait.
> - **Conseil** : un test fabriqué ne remplace pas le vrai fichier ; l'essayer dès que possible.
