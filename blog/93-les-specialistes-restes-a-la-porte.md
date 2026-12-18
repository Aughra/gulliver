# Dlib Transformer Extensions sur macOS, épisode 93 : les spécialistes restés à la porte

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur la puce graphique **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B), valeurs inchangées. Sur Qwen3-Coder-30B : lecture **1 624** et **1 835 tokens/s**, écriture **92** et **76 tokens/s** (questions de 512 et 4 096 tokens).

Suite de l'épisode 92 : après avoir déménagé du travail vers le service, on est revenu au moteur, avec une cible précise, les modèles « à experts ».

## Une équipe et un aiguilleur

Un modèle à experts fonctionne comme une clinique : à l'accueil, un aiguilleur envoie chaque patient vers quelques spécialistes, au lieu de convoquer tout l'hôpital. Qwen3 30B emploie ainsi 8 experts sur 128 pour chaque mot.

Avant d'accélérer quoi que ce soit, on a chronométré. Sur cinq des six modèles essayés, les experts prennent l'essentiel du temps de lecture, de 59 à 94 %. Le sixième, Qwen3-Coder-30B, ne montrait aucun travail de la puce graphique.

## Le contrôle qui vérifiait une pièce absente

La puce graphique ne prend un modèle que s'il passe une liste de contrôles. L'un d'eux demande que la largeur d'un certain bloc de calcul, le bloc « dense », soit un multiple de 256. Qwen3-Coder annonce 5 472 dans son fichier. Refusé.

Or, dans ce modèle, les couches à experts n'ont pas de bloc dense : la valeur est annoncée et jamais employée. C'est refuser un permis à un piéton parce que la voiture qu'il n'a pas est trop large.

La correction tient en deux lignes. Sur une question de 512 tokens, la lecture est passée de **97 à 1 598 tokens/s** et l'écriture de **37 à 91**. La justesse, mesurée par la perplexité (la surprise du modèle devant un texte connu, plus basse est meilleure), donne 12,356 sur la puce graphique, 12,331 sur le processeur et 12,369 chez llama.cpp. Le juge de référence de PyTorch n'a pas été lancé, faute du modèle d'origine sur le Mac.

## Trois moteurs, et une colonne vide

On a ensuite mis Gulliver face à llama.cpp et à MLX, le moteur d'Apple. La première passe a rendu une colonne MLX remplie de tirets, sans un mot d'erreur dans le tableau : le lanceur de MLX cherchait encore l'ancien dossier du projet. Une case vide ne dit pas « je n'ai pas tourné » ; il faut aller lire le journal de la mesure.

| Modèle | Question | Lecture Gulliver | llama.cpp | MLX |
|---|---|---|---|---|
| Qwen3-30B | 512 | 1 670 | 1 952 | 2 109 |
| Qwen3-30B | 4 096 | 1 861 | 1 361 | 2 514 |
| Qwen3-Coder-30B | 512 | 1 624 | 1 898 | non mesuré |
| Qwen3-Coder-30B | 4 096 | 1 835 | 1 313 | non mesuré |
| Gemma 4 26B | 512 | 1 672 | 1 867 | 2 089 |
| Gemma 4 26B | 4 096 | 1 675 | 1 506 | 2 314 |

Le résultat est net : **MLX lit plus vite que Gulliver, de 25 à 38 %**, et écrit plus vite aussi, jusqu'à 65 % sur Gemma 4. Face à llama.cpp, Gulliver perd sur les questions courtes et gagne sur les longues.

Une réserve : MLX utilise ses propres fichiers compressés, et sa justesse n'a pas été mesurée dans cette séance.

## La suite

Avant de réécrire un calcul, on veut savoir s'il est lent. La prochaine étape est une sonde : le même calcul que chez les experts, isolé, comparé à celui qu'Apple fournit.

## Explication de la marmotte

Imagine que le modèle est une grande école avec 128 professeurs. Pour chaque mot, un surveillant en choisit 8, et seuls ceux-là travaillent. Ces professeurs sont appelés des « experts ».

Ton ordinateur a deux ouvriers : le processeur, polyvalent, et la puce graphique, qui fait énormément de calculs simples en même temps. Un des modèles était confié au premier par erreur : une règle de l'entrée refusait la puce graphique à cause d'un chiffre qui ne servait à rien. La règle corrigée, il lit environ seize fois plus vite.

On a ensuite fait la course avec deux autres programmes qui savent faire tourner les mêmes sortes de modèles. L'un d'eux, fabriqué par Apple, reste devant. On le dit comme on l'a mesuré.

> **Carnet de bord**
>
> - **Résultat** : Qwen3-Coder lit à 1 598 tokens/s au lieu de 97 ; MLX garde 25 à 38 % d'avance en lecture.
> - **Choix** : corriger le contrôle plutôt que le fichier du modèle, et sonder avant d'ouvrir un gros chantier.
> - **Difficulté** : une mesure qui échoue en silence, sous la forme d'une colonne de tirets.
> - **Conseil** : quand un modèle est bien plus lent que ses cousins, vérifier d'abord quel ouvrier le fait tourner.
