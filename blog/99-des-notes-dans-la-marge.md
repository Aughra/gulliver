# Dlib Transformer Extensions sur macOS, épisode 99 : Des notes dans la marge

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur le GPU **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture sur le GPU **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B). Chiffres repris de l'épisode précédent : le moteur n'a pas changé.

Suite de l'épisode 98 : Olala calculait enfin juste sur le processeur graphique. On revient à l'atelier, l'endroit où Gulliver adapte un petit modèle à partir des réponses d'un plus grand. On savait lui apprendre des choses. On n'avait pas assez regardé ce qu'il oubliait en échange.

## Réécrire le livre

Affiner un modèle, le « fine-tuning », c'est reprendre un modèle déjà formé et lui faire travailler des leçons choisies. La méthode complète retouche tous ses nombres. C'est comme réécrire un manuel entier pour y ajouter un chapitre : le chapitre y est, mais les autres pages ont bougé aussi.

Notre meilleur élève était né ainsi, d'un modèle de 350 millions de paramètres. Sur les leçons, il était nettement meilleur que l'original. Sur un texte ordinaire, sans rapport avec elles, il était devenu bien plus mauvais.

## Écrire dans la marge

LoRA est une autre méthode, publiée en 2021 par des chercheurs de Microsoft. On ne touche plus au livre. On écrit de courtes notes dans la marge, et le modèle lit la page avec sa note. Les nombres d'origine restent gelés ; seules les notes s'apprennent.

L'atelier sait maintenant le faire. Restait à savoir ce que valent des notes si courtes face à une réécriture complète.

## Presque autant appris, bien moins oublié

Trois modèles ont passé les deux mêmes épreuves : 239 leçons jamais vues, et un texte ordinaire.

| Modèle | Accord avec le maître, sur les leçons | Perplexité sur un texte ordinaire (plus bas est mieux) |
|---|---|---|
| Le modèle de départ | 56,0 % | 24,9 |
| Affiné par des notes (LoRA) | 65,2 % | 28,8 |
| Entièrement réécrit | 66,2 % | 40,3 |

Les notes donnent neuf points d'accord sur les dix que gagne la réécriture. La perplexité, qui mesure la surprise du modèle devant un vrai texte, monte de 4 au lieu de 15.

## Ce que ce tableau ne prouve pas

La comparaison n'est pas équitable, et il faut le dire. Le modèle réécrit avait relu ses leçons deux fois. L'autre, une seule : sa deuxième lecture a été interrompue aux deux tiers environ, parce que le Mac manquait de mémoire. Une partie de l'oubli évité vient peut-être simplement d'un travail plus court. Il faudra refaire l'essai à durée égale pour trancher.

Le modèle à notes oublie, lui aussi. Il oublie moins.

## Pour les curieux : les chiffres

- Modèle : Granite 4.0 350M. LoRA de rang 16 : chaque grande matrice reçoit une correction faite de deux matrices étroites, larges de 16.
- Perte sur les 239 leçons : 2,2987 au départ, 1,4690 avec LoRA (une époque, 285 pas), 1,4014 avec le fine-tuning complet (deux époques).
- Perplexité (`perplexity_runtime`, 20 morceaux de 512 tokens, GPU) : 24,89 ± 1,05 ; 28,75 ± 1,22 ; 40,35 ± 1,93.
- Mémoire, sur 24 pas : 3,5 Go au plus haut avec LoRA, contre 8,5 Go. Durée : 251 s contre 150 s. On échange du temps contre de la place.
- Le modèle écrit par l'atelier est relu par le moteur de Gulliver : même mot suivant 24 fois sur 24.
- La deuxième époque s'est arrêtée au pas 374 sur 570.

## La suite

Un modèle plus grand, de 4 milliards de paramètres, et des leçons sur trois sujets : la cybersécurité, l'IA et la gestion d'une ville. Et, le lundi 28 décembre, la mesure de la semaine, avec Mistral 5.

## Explication de la marmotte

Un modèle de langage est une très longue liste de nombres, réglés pour deviner le mot qui suit. Le fine-tuning reprend ces réglages pour l'améliorer sur un sujet précis. Le souci, c'est que les mêmes nombres servent à tout : en les bougeant pour un sujet, on abîme un peu les autres.

Imagine un livre de cuisine que tu connais bien. Tu veux le spécialiser dans le pain. Première façon : tu réécris toutes les pages. Tu auras de bonnes recettes de pain, et des sauces un peu moins réussies. Deuxième façon : tu laisses le texte et tu ajoutes de petites notes dans la marge.

Ici, les notes ont suffi pour apprendre presque autant, en abîmant moins le reste. L'image a une limite : dans le modèle, les notes comptent à chaque mot, pas seulement quand on parle de pain. C'est pourquoi il a quand même un peu oublié.

> **Carnet de bord**
>
> - **Résultat** : LoRA atteint 65,2 % d'accord avec le maître, contre 66,2 % pour le fine-tuning complet, et la perplexité sur un texte ordinaire monte de 4 points au lieu de 15.
> - **Choix** : garder LoRA pour affiner le modèle de 4 milliards de paramètres ; il oublie moins et demande bien moins de mémoire.
> - **Difficulté** : la deuxième époque a été interrompue, faute de mémoire ; la comparaison n'est donc pas à durée égale.
> - **Conseil** : mesurer aussi ce qu'un modèle perd, sur un texte sans rapport avec les leçons. Le score des leçons seul ne le montre pas.
