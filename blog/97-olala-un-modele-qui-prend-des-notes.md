# Dlib Transformer Extensions sur macOS, épisode 97 : Olala, un modèle qui prend des notes

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur le GPU **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture sur le GPU **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B). Chiffres repris de l'épisode précédent. Olala 1.0 mini, calculé sur le processeur seul, écrit à 29 tokens/s, sur un Mac occupé par d'autres programmes.

Suite de l'épisode 96 : après Qwen 4 et ses deux tomes, un modèle bien plus petit, mais bâti autrement. Olala 1.0 mini vient d'OVHcloud, une entreprise française, et le moteur de Gulliver ne savait rien en faire.

## Relire tout, ou prendre des notes

La plupart des modèles de langage relisent. Pour choisir le mot suivant, ils reviennent sur tout ce qui précède, et gardent pour cela une trace de chaque mot. Plus la conversation est longue, plus la pile de traces monte.

Olala fait surtout l'inverse. Sur ses 36 couches de calcul, 29 prennent des notes dans un carnet de taille fixe. À chaque mot, elles corrigent leurs notes, puis passent au suivant. Le carnet n'épaissit jamais : 49 Mo, après dix mots comme après dix mille. Cette famille de méthodes s'appelle Mamba, et Olala emploie sa troisième version.

Un carnet oublie forcément des détails. Les 7 couches restantes gardent donc l'ancienne méthode, la relecture, pour retrouver un mot précis.

## Demander aux auteurs

D'ordinaire, on compare Gulliver à llama.cpp, un autre moteur. Impossible ici : sa prise en charge d'Olala n'est pas terminée. On s'est donc tourné vers le programme publié par les auteurs du modèle. On l'a lu avant de le lancer, puis on a fait calculer le même texte des deux côtés.

La perplexité mesure la surprise d'un modèle devant un vrai texte : plus elle est basse, mieux il devine. Gulliver obtient 14,162, le programme des auteurs 14,056. Les deux désignent le même mot suivant dans 94,7 % des cas.

L'écart n'est pas nul, et on ne sait pas le découper exactement. Gulliver lit un fichier aux nombres arrondis, quatre fois plus léger que le calcul de référence, et arrondit aussi une partie de sa mémoire de travail. Ces arrondis expliquent probablement la différence, mais on ne l'a pas prouvé.

## Un nom de trente mètres

La première réponse était juste. La fiche du modèle, elle, était fausse trois fois.

Le nom, d'abord : au lieu d'« Olala », la page affichait « CODE_FINAL Step220 Rlhf Behavior Step520 Agentic Step180… ». Les auteurs, ou l'outil qui a fabriqué le fichier, y ont laissé le journal de l'entraînement. Passé 60 lettres, Gulliver préfère maintenant le nom du fichier.

Ensuite, la fiche disait que le modèle ne raisonne pas, alors qu'il venait de le faire sous nos yeux. Enfin, elle promettait une conversation de 100 000 tokens. C'est ce qu'écrit le fichier, mais les couches qui relisent ne voient que les 32 768 derniers. Le moteur s'arrêtait déjà à cette limite ; la fiche le dit désormais.

## Pour les curieux : les détails

- Fichier : `Olala-v1.0-mini-7A1B-q6_k.gguf`, 6,3 Go, licence Apache 2.0, 6,8 milliards de paramètres. Ses couches se partagent 256 experts, dont 6 travaillent à chaque token.
- Justesse mesurée sur 510 positions seulement, avec le cache sur 8 bits. C'est peu.
- Essai dans un service à part : question simple, appel d'un outil de météo, puis réponse à partir du résultat de l'outil. Les trois sont correctes. Raisonnement coupé, « 17 fois 6 » reçoit sa réponse en 17 tokens ; au niveau bas, en 171.
- La mise en forme des discussions a été comparée à celle des auteurs sur six conversations : identique, à l'octet près.
- Vitesse : 29 tokens/s à l'écriture et 143 à la lecture dans le service, une fois, sur un Mac chargé. Les mesures propres restent à faire.
- Pas encore vérifié : l'épreuve de 40 questions, et la tenue du modèle sur de longues conversations.

## La suite

Le processeur graphique, qui ne connaît pas encore ces couches à carnet. Et toujours, le lundi 28 décembre, la mesure de la semaine avec Mistral 5.

## Explication de la marmotte

Un modèle de langage écrit en devinant le morceau de mot suivant. Pour bien deviner, il doit se souvenir de ce qui a été dit. La question est de savoir comment.

Imagine que tu suives un long cours. Première méthode : tu enregistres tout, et avant chaque phrase tu réécoutes la bande. Tu ne perds rien, mais la bande s'allonge et la réécoute aussi. Deuxième méthode : tu tiens une seule feuille de notes, que tu gommes et réécris au fil du cours. Elle ne grandit jamais, mais il faut choisir ce qu'on y laisse.

Olala combine les deux. La plus grande partie de ses étapes de calcul tient une feuille de notes, et quelques-unes réécoutent la bande, au cas où un détail aurait été gommé.

Pour savoir si on l'avait bien programmé, on a donné le même texte à notre version et à celle de ses inventeurs. Elles sont presque toujours d'accord. Presque : notre version travaille avec des nombres arrondis, pour prendre moins de place.

> **Carnet de bord**
>
> - **Résultat** : Olala 1.0 mini répond dans Gulliver, sur le processeur, à 29 tokens/s ; perplexité 14,162 contre 14,056 pour le programme de ses auteurs.
> - **Choix** : livrer d'abord sur le processeur, puis passer au processeur graphique, pour avoir un calcul juste auquel comparer le second.
> - **Difficulté** : aucun autre moteur disponible pour servir de juge ; il a fallu employer le code des auteurs.
> - **Conseil** : ne pas croire l'étiquette d'un fichier. Nom, capacités et longueur de conversation étaient tous trois à vérifier.
