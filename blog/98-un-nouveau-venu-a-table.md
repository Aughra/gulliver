# Dlib Transformer Extensions sur macOS, épisode 98 : un nouveau venu à table

> **Repère de vitesse** (Mac mini M5 Pro, Muse Glimmer 1.5, un essai) : écriture sur le GPU environ **19 tokens/s**, lecture environ **100 tokens/s** sur un prompt de 400 tokens.

Suite de la série : après le moteur, un modèle. Meta venait de publier Muse Glimmer 1.5, 30 milliards de paramètres, et la question était simple : Gulliver sait-il le lire ?

## Une recette inconnue

La réponse était non. Un fichier de modèle contient les ingrédients (les nombres appris), pas la recette. La recette, c'est au moteur de la connaître. Celle-ci avait des variantes à elle : un petit volet à la sortie de l'attention, qui laisse passer plus ou moins de ce qu'elle a trouvé, et une façon de repérer la place des mots qui ne sert qu'à trois couches sur quatre.

Pour vérifier qu'on a suivi la recette, on fait goûter à un autre cuisinier : llama.cpp, un moteur indépendant. Sur le même texte, la note de justesse (la perplexité, où le plus petit est le mieux) donne 6,583 chez Gulliver et 6,588 chez lui.

## La façon de parler

Lire les nombres ne suffit pas : chaque modèle attend qu'on lui présente la conversation d'une certaine manière. Celui-ci écrit, en tête de chaque message, à qui il parle : à lui-même quand il réfléchit, à la personne, ou à un outil. À l'essai, avec un outil météo, il l'a appelé « get_weather.get_weather », le nom en double, parce que la liste des destinataires était présentée sous la forme « get_weather quelque chose ». Le service retire maintenant le doublon, et la réponse arrive : « À Lyon, il fait 12 °C et il pleut. » (la météo était inventée pour l'essai).

## Ce qui reste boiteux

La lecture est lente. Au chargement, le moteur essaie toujours un calcul rapide en demi-précision (avec moins de chiffres après la virgule) et le compare au calcul de référence. Ici les deux ne concordaient pas, et il est resté sur le calcul complet. La cause n'a pas été cherchée.

## Pour les curieux : les chiffres

```
perplexity_runtime … texte.txt 512 2 q8 metal
[1] 5.8207   [2] 6.5831     (llama.cpp : 5.8190 puis 6.5884)
```

Quatre autres modèles (Gemma 4 E4B, Qwen 3.5 4B, Phi-4-mini, Granite 4.2 3B) donnent exactement la même perplexité avant et après le changement. Le code a été écrit avant son plan, ce que la règle du projet interdit ; le plan a été consigné ensuite, et c'est dit comme tel.

## La suite

Comprendre ce que la demi-précision refuse, pour rendre à ce modèle sa vitesse de lecture.

## Explication de la marmotte

Imagine qu'un modèle soit un gros sac de nombres. Tout seul, le sac ne fait rien : il faut un programme qui sache dans quel ordre les multiplier entre eux pour deviner le mot suivant. Gulliver connaissait plusieurs ordres, mais pas celui de ce nouveau modèle. On le lui a appris.

Pour être sûr de ne pas s'être trompé, on a donné le même texte à un autre programme qui connaît déjà cet ordre, et on a comparé leurs notes. Elles sont presque identiques.

Il a aussi fallu apprendre sa politesse : comment on lui parle, et comment il demande qu'on aille chercher un renseignement à sa place, par exemple la météo.

Il écrit à une vitesse correcte, mais il lit lentement. On sait où ça coince, pas encore pourquoi.

> **Carnet de bord**
>
> - **Résultat** : Muse Glimmer 1.5 discute dans Gulliver ; perplexité 6,583 contre 6,588 pour llama.cpp.
> - **Choix** : texte seul, sans les images, pour avoir d'abord un modèle juste.
> - **Difficulté** : un réglage du nouveau modèle, placé dans le bloc d'un autre, faisait planter le programme de mesure.
> - **Conseil** : après un changement dans du code partagé, remesurer des modèles qui marchaient déjà.
