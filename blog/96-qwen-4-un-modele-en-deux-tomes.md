# Dlib Transformer Extensions sur macOS, épisode 96 : Qwen 4, un modèle en deux tomes

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur le GPU **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture sur le GPU **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B). Chiffres repris de l'épisode précédent. Qwen 4 35B A3B, lui, a écrit une réponse de 195 tokens à 36 tokens/s, sur un Mac occupé par d'autres programmes.

Suite de l'épisode 95 : Mistral 5 attend sa mesure du lundi. Un autre modèle patientait dans un dossier d'essai, Qwen 4 35B A3B. Le moteur savait déjà le calculer. Le service, celui dont on se sert tous les jours, ne savait pas l'installer.

## Un roman en deux tomes

La raison est toute simple : Qwen 4 est publié en deux fichiers, de 23,7 et 11,5 Go. Tout le service était bâti sur une idée jamais écrite, un modèle égale un fichier. L'installation, la vérification, la suppression, la page : chacun comptait jusqu'à un.

On pouvait recoller les deux tomes. C'était le plus court à programmer, et on l'a écarté : il aurait fallu réécrire 35 Go sur le disque, et perdre au passage les empreintes publiées par Hugging Face, ces longues signatures qui prouvent qu'un fichier est bien celui de l'auteur. Un livre rerelié à la maison n'a plus le cachet de l'éditeur.

Les tomes restent donc séparés, et c'est le service qui a appris à compter. Sur la page, il n'y a qu'une ligne, avec le nombre de fichiers et la taille totale. Derrière, chaque tome a son empreinte, contrôlée avant le chargement. S'il en manque un, le modèle est signalé et n'est pas proposé. Si l'on supprime le modèle, tous ses tomes partent.

## Un répertoire de 160 millions de lignes

Que contient ce second tome ? Presque uniquement un répertoire. Qwen 4 y garde une ligne de 128 nombres pour des suites de deux ou trois mots, 160 millions de lignes en tout.

Un répertoire téléphonique ne s'apprend pas par cœur : on l'ouvre à la bonne page. Gulliver fait de même. Le répertoire reste sur le disque, et seules les lignes utiles sont lues. Sur 35 Go de fichiers, il n'y en a que 23,7 à garder en mémoire. Ces lectures n'usent pas le disque : ce sont les écritures qui l'usent.

## L'étiquette fausse

Les tests sur de petits modèles fabriqués passaient tous. Puis on a installé le vrai, et la page a annoncé un format que presque aucun de ses calculs n'emploie, IQ4_NL.

Pour nommer le format d'un modèle, le service regardait lequel pesait le plus lourd. Or le répertoire est, à lui seul, plus lourd que n'importe quel autre groupe de poids, et il a son format à lui. C'est comme décrire un camion de déménagement d'après l'annuaire posé sur le siège.

L'erreur n'était pas que d'affichage. Ce même nom sert à prévoir si un modèle tournera sur le processeur graphique, et la prévision aurait répondu non, à tort. Le répertoire ne compte plus dans le choix du nom, et la page annonce maintenant Q5_K. Le nombre de paramètres, lui, semblait louche aussi : 56,4 milliards, pour un modèle qui en affiche 35 dans son nom. On a refait l'addition, et il est exact : 35,9 milliards de poids qui calculent, et 20,5 milliards dans le répertoire.

## La première réponse

L'essai s'est fait dans un service à part, pour ne pas toucher à celui de la maison. On a posé une question : « En deux phrases, explique à un enfant pourquoi le ciel est bleu. » La réponse est arrivée en français, juste, après un temps de raisonnement.

| Étape | Relevé |
|---|---|
| Installation des deux fichiers | 31 s |
| Validation par l'administrateur | 26 s |
| Chargement | 7 s |
| Écriture | 36 tokens/s |
| Mémoire occupée | 26 Go |

Une seule question, posée une seule fois : cela prouve que la chaîne fonctionne de bout en bout, pas que le modèle est bon.

## Pour les curieux : les détails

- Fichiers : `Qwen4-35B-A3B-UD-Q4_K_M-00001-of-00002.gguf` et `…-00002-of-00002.gguf`.
- L'installation est rapide parce qu'elle copie sans réécrire : macOS partage les mêmes données entre l'original et la copie. D'un disque à l'autre, il faudrait compter la vraie copie.
- Justesse, perplexité sur 4 passages de 512 tokens : 7,8450 sur le processeur graphique avec Gulliver ; avec llama.cpp, 7,8450 sur le processeur et 7,8832 sur le processeur graphique. Que deux chiffres tombent pareils à quatre décimales est un hasard heureux : sur le processeur, Gulliver donne 7,8629.
- Vitesse face à llama.cpp, relevée sur un Mac chargé et sans alternance, donc indicative : écriture de 27,8 à 34,1 ms par token contre 34,1 ; lecture d'environ 620 tokens/s contre 727. En lecture, llama.cpp semble devant.
- Pas encore vérifié : le téléchargement des deux fichiers depuis le vrai Hugging Face (il n'a été testé que contre un faux serveur), et le modèle face à l'épreuve de 40 questions.
- Le texte seulement : les images ne sont pas lues.

## La suite

Une mesure propre de Qwen 4 contre llama.cpp, Mac au calme et en alternance. Et le lundi 28 décembre, la mesure de la semaine, où Mistral 5 passe pour la première fois avec tous les autres.

## Explication de la marmotte

Un modèle de langage, c'est un programme qui écrit en devinant, morceau de mot après morceau de mot, ce qui vient ensuite. Pour cela il s'appuie sur des milliards de nombres, rangés dans un très gros fichier. Celui dont on parle ici est si gros que ses auteurs l'ont coupé en deux.

Imagine une bibliothèque où chaque fiche dit « un titre, un livre ». Le jour où arrive un roman en deux tomes, rien ne va plus : on prête le premier sans le second, on en range un et on perd l'autre. Il a fallu corriger les fiches. Désormais une fiche peut porter plusieurs volumes, et l'on vérifie qu'ils sont tous là avant de prêter.

Le second tome a une particularité. C'est surtout un répertoire, qu'on consulte à la bonne ligne au lieu de le retenir en entier. L'ordinateur le laisse donc sur son disque, et garde sa mémoire rapide, plus petite, pour le premier tome, dont il se sert sans arrêt.

> **Carnet de bord**
>
> - **Résultat** : Qwen 4, publié en deux fichiers, s'installe et répond dans Gulliver comme un modèle ordinaire, avec 26 Go de mémoire occupée.
> - **Choix** : garder les fichiers séparés plutôt que de les recoller, pour ne pas réécrire 35 Go et conserver les empreintes de l'auteur.
> - **Difficulté** : une étiquette fausse, que seuls le vrai modèle et son répertoire géant pouvaient révéler.
> - **Conseil** : quand un chiffre surprend, refaire l'addition avant de corriger ; ici, l'un des deux était faux, l'autre était juste.
