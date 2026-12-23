# Dlib Transformer Extensions sur macOS, épisode 98 : Le troisième noyau

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur le GPU **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture sur le GPU **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B). Chiffres repris de l'épisode précédent. Olala 1.0 mini écrit maintenant à 100 tokens/s au moins sur le GPU, contre 39 au mieux sur le processeur, sur un Mac occupé.

Suite de l'épisode 97 : Olala, le modèle qui prend des notes, répondait juste mais ne travaillait que sur le processeur. On l'a porté sur le processeur graphique, le GPU. Les premières réponses étaient bonnes, et le calcul était faux.

## Tout va bien sur les textes courts

Le GPU d'un Mac fait avancer des milliers de petits calculs de front. Il lui faut des programmes à lui, qu'on appelle des noyaux. On en a écrit neuf pour les couches à carnet et les experts d'Olala.

Sur des textes de 512 tokens, le GPU et le processeur tombaient presque d'accord, et les réponses étaient correctes. On aurait pu s'arrêter là. Sur 4 096 tokens, la perplexité, qui mesure la surprise du modèle devant un vrai texte, passait de 8,796 sur le processeur à 9,004 sur le GPU. Le GPU devinait un peu moins bien, et seulement quand le texte s'allongeait.

## Trois mauvaises pistes

On a d'abord soupçonné la demi-précision, ces nombres courts que le GPU emploie pour aller vite. Le soupçon était raisonnable : elle avait déjà débordé deux fois pendant ce chantier. Ce n'était pas elle. On a ensuite accusé les angles des couches à carnet, puis le noyau qui calcule l'attention par carreaux. Toujours pas.

Il a fallu cesser de deviner. On a fait écrire aux deux calculs leur résultat après chaque couche, puis on les a comparés. L'écart naissait à la première couche d'attention, celle qui relit le texte.

## Une consigne donnée à deux ateliers sur trois

Olala demande une précaution rare : quand une note d'attention devient trop forte, il faut l'adoucir, comme un limiteur de volume empêche une enceinte de saturer. On avait posé ce plafond dans le noyau des petits pas, puis dans celui des carreaux.

Gulliver a un troisième noyau d'attention, réservé aux accélérateurs de la puce M5. C'est lui que ce Mac emploie pour les longs passages. On l'avait oublié.

Une ligne a suffi. Sur 4 096 tokens, le GPU donne maintenant 8,793, contre 8,796 pour le processeur.

## Le garde qui laissait passer

Au chargement d'un modèle, Gulliver compare de lui-même le GPU et le processeur sur un court essai. Ce contrôle avait vu un écart de 5,65 % et l'avait accepté : pour les modèles à experts, il tolère jusqu'à 25 %. Après la correction, l'écart tombe à 0,05 %.

La tolérance n'a pas encore été resserrée. Il faudra d'abord vérifier ce que donnent les autres modèles à experts. En attendant, un test compare le troisième noyau à un calcul de référence, plafond compris. Pour s'assurer qu'il sert à quelque chose, on a remis le défaut exprès : le test échoue.

## Pour les curieux : les chiffres

| Texte | Processeur | GPU |
|---|---|---|
| 4 blocs de 512 tokens | 16,736 | 16,704 |
| 2 blocs de 2 048 tokens | 9,853 | 9,862 |
| 1 bloc de 4 096 tokens | 8,796 | 8,793 |

- Le programme des auteurs, sur les mêmes blocs de 512 : 16,627. Le GPU de Gulliver désigne le même mot suivant dans 94,8 % des cas, sur 1 020 positions.
- Le plafond : `cap * tanh(score / cap)`. Il manquait dans `attention_nax`.
- Avec le défaut remis, deux contrôles échouent, à 0,14 et 0,13 d'écart. Sans lui, l'écart le plus grand est de 0,00008.
- Deux modèles de contrôle, Qwen3-4B et Qwen3.5-4B, donnent la même perplexité qu'avant.
- Vitesse, trois tours alternés, 512 tokens lus et 96 écrits : lecture 1 371 à 1 408 tokens/s sur le GPU contre 88 à 165 sur le processeur, écriture 100 à 107 contre 14 à 39. D'autres programmes occupaient le processeur : ses chiffres sont pénalisés. En opposant la pire mesure du GPU à la meilleure du processeur, il reste un facteur 8 en lecture et 2,5 en écriture.
- Pas encore vérifié : l'épreuve de 40 questions, et la tenue du modèle sur de longues conversations.

## La suite

Le lundi 28 décembre, la mesure de la semaine, avec Mistral 5.

## Explication de la marmotte

Un ordinateur a deux endroits pour calculer. Le processeur fait peu de choses à la fois, mais il sait tout faire. Le processeur graphique en fait des milliers en même temps, à condition qu'on lui écrive des recettes exprès.

Imagine un restaurant avec trois cuisines : une pour les petites commandes, une pour les grandes, et une troisième, toute neuve, pour les grandes aussi, mais plus vite. Tu ajoutes une consigne à une recette : « ne jamais dépasser cette quantité de sel ». Tu la donnes aux deux premières cuisines et tu oublies la troisième.

Les petites commandes sont parfaites. Les grandes partent de la cuisine neuve, un peu trop salées. Pas assez pour qu'un client renvoie l'assiette, mais assez pour qu'une balance le voie. C'est ce qui est arrivé ici : les réponses paraissaient bonnes, et seule une mesure sur un long texte a montré le défaut.

> **Carnet de bord**
>
> - **Résultat** : Olala 1.0 mini calcule sur le GPU ; à 4 096 tokens, perplexité 8,793 contre 8,796 sur le processeur.
> - **Choix** : corriger et ajouter un test avant de livrer, plutôt que de se contenter des bonnes réponses sur des textes courts.
> - **Difficulté** : le défaut ne se voyait ni dans les réponses, ni sur 512 tokens, et le contrôle au chargement l'avait admis.
> - **Conseil** : quand un même calcul existe en plusieurs versions, les compter avant d'en changer une. Et comparer étape par étape plutôt que d'enchaîner les hypothèses.
