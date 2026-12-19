# Dlib Transformer Extensions sur macOS, épisode 99 : la photo-finish

> **Repère de vitesse** (Mac mini M5 Pro, Muse Glimmer 1.5, sur le GPU) : écriture environ **17 tokens/s**, lecture de 512 tokens environ **412 tokens/s**.

Suite de l'épisode 98 : le nouveau modèle tournait, mais lisait lentement, et la cause n'avait pas été cherchée.

## Le contrôleur à l'entrée

À chaque chargement, le moteur fait passer un petit examen au calcul rapide. La puce graphique (le GPU) et le processeur lisent le même texte, puis on compare. La puce essaie d'abord la demi-précision, des nombres écrits avec moins de chiffres, comme un prix arrondi au centime plutôt qu'au millième. Si elle échoue, on repasse en précision complète, plus lente.

Ce modèle échouait. On pouvait croire à un débordement, des nombres trop grands pour la petite écriture. C'était l'hypothèse de départ, et elle était fausse.

## Cinq dix-millièmes

Les écarts avec le processeur étaient minuscules, du même ordre en demi-précision qu'en précision complète. Un seul critère refusait : les deux calculs devaient désigner le même mot suivant. Or le processeur notait le premier mot 15,2468 et le second 15,2463. Deux coureurs sur la ligne en même temps : le moindre arrondi les échange. La précision complète passait parce qu'elle les avait, par chance, rangés dans le même ordre.

Le contrôle accepte maintenant un autre premier mot quand le processeur le plaçait à égalité (0,01 d'écart au plus). Les autres limites restent les mêmes.

## Pour les curieux : les mesures

```
bench_runtime … 18 512 16 1 q8 metal, en alternance
avant : 104, 114, 118, 116, 120, 81 tokens/s
après : 411, 122, 410, 421, 412, 421 tokens/s
```

La mesure « après » à 122 n'est pas expliquée. La perplexité, note de justesse où le plus petit est le mieux, vaut 6,587 (llama.cpp : 6,588).

## La suite

Les images, que ce modèle sait regarder et que Gulliver ne lit pas encore pour lui.

## Explication de la marmotte

Imagine qu'on vérifie un élève rapide en comparant ses réponses à celles d'un élève lent et appliqué. La question est : quel mot vient ensuite ?

Ici, deux mots convenaient presque autant l'un que l'autre. L'élève appliqué penchait à peine pour le premier, l'élève rapide à peine pour le second. Le correcteur a compté cela comme une faute, et a renvoyé l'élève rapide.

On a appris au correcteur à reconnaître une égalité. Il refuse toujours les vraies erreurs.

> **Carnet de bord**
>
> - **Résultat** : lecture passée d'environ 116 à 412 tokens/s, soit 3,5 fois plus vite.
> - **Choix** : tolérer l'égalité pour tous les modèles, sans réglage propre à celui-ci.
> - **Difficulté** : le message du journal disait « mot différent », sans dire de combien ; il a fallu afficher les notes.
> - **Conseil** : quand un contrôle refuse, regarder les nombres avant de soupçonner le calcul.
