# Dlib Transformer Extensions sur macOS, épisode 102 : La copie ramassée trop tôt

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur le GPU **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture sur le GPU **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B). Chiffres repris de l'épisode précédent : le moteur n'a pas changé.

Suite de l'épisode 101 : la bibliothèque d'à côté était reliée. Restait à savoir quel modèle répond le mieux quand on lui met des documents sous les yeux. On a donc écrit une épreuve de plus. Elle a surtout appris quelque chose sur l'examinateur.

## Une épreuve à livre ouvert

Chaque semaine, le Mac fait passer 40 questions de français à tous ses modèles, de mémoire. La nouvelle épreuve se passe à livre ouvert : chaque question arrive avec quelques extraits, tirés d'un guide de la CNIL ou de mails inventés, et la réponse s'y trouve. Ou ne s'y trouve pas : dans ce cas, le modèle doit dire « introuvable ». Inventer une réponse est pire que n'en donner aucune.

## De 40 à 100, sans rien apprendre

Un modèle de 35 milliards de paramètres a obtenu 40 sur 100. Repassé, le même modèle, avec les mêmes questions, a obtenu 100.

Un élève ne passe pas de 40 à 100 entre deux sonneries. On a relu les copies au lieu des notes : beaucoup s'arrêtaient au milieu d'un raisonnement. Le modèle ne s'était pas trompé, on lui avait retiré sa feuille.

Pour aller vite, le banc pose toutes les questions en même temps. Les modèles qui réfléchissent longuement remplissent alors la mémoire, et le moteur interrompt des réponses pour ne pas mettre le Mac en difficulté. C'est l'explication la plus probable ; aucun message conservé ne la prouve. Ce qui est certain, c'est que ces copies étaient inachevées et qu'on les comptait fausses.

Le banc repose maintenant les questions interrompues par groupes de quatre, puis une par une. S'il en reste, le modèle n'a pas de note du tout.

## Refaire passer tout le monde

Si une épreuve était touchée, l'autre pouvait l'être aussi. On a donc repassé l'épreuve ordinaire à tous les modèles qui tiennent en mémoire à côté du service, soit 47 modèles déjà notés.

Quarante-cinq notes sont restées identiques. Deux ont changé : LFM2.5 24B passe de 78 à 98, Qwen3.6 27B de 98 à 100. Le modèle conseillé pour tout faire reste le même.

La même relecture a trouvé deux autres injustices. Deux modèles que Gulliver ne sait pas ouvrir avaient reçu zéro, comme s'ils avaient tout raté : un élève absent n'est pas un mauvais élève. Et un modèle noté 2 sur 100 était conseillé comme « le plus rapide ». Il l'était, en effet, à répondre n'importe quoi. Il faut maintenant au moins 50 pour ce titre.

## Trop facile

Une fois la correction faite, neuf modèles sur onze avaient tout juste. Une épreuve que presque tout le monde réussit ne classe personne. On a ajouté dix questions plus dures : un délai qui dépend de la durée d'un congé, une remise qui fait perdre la livraison gratuite.

| Modèle | Note sur 100 | Réponses inventées |
|---|---|---|
| Gemma 4 26B, Gemma 4 12B, Qwen3.6 35B, Riemann 27B | 100 | 0 sur 10 |
| LFM2.5 24B, Qwen3-VL 8B Thinking, SWE-at-Scale, Qwen3.5 4B | 98 | 0 sur 10 |
| Realtime1 Mini Thinker | 98 | 1 sur 10 |
| Marlin 4B | 95 | 0 sur 10 |
| Granite 4.2 8B | 90 | 0 sur 10 |

Le modèle du service, Realtime1, a inventé une fois : on demandait le prix d'une assurance, absent des extraits, et il a donné le montant d'une facture voisine. Il reste le meilleur choix général, plus rapide (59,5 tokens/s contre 43,8) que Gemma 4 26B, conseillé désormais pour les documents. Les écarts sont minces : une question vaut deux points et demi.

## Pour les curieux : ce que dit le banc

- Une réponse achevée porte la raison de sa fin (`finish_reason`). Une réponse sans cette mention est tenue pour interrompue.
- Sortie du banc pour Riemann 27B : `reposées : 18 réponses interrompues, par 4`, puis `epreuve: 100 40/40`.
- Sans réponse complète à toutes les questions : `réponses interrompues par le moteur, pas de note`, et le programme se termine en erreur.
- D'une semaine à l'autre, 59 notes sur 59 étaient identiques. Une note est donc gardée tant que le modèle, les questions et le code qui note n'ont pas changé ; tout est repassé une fois par mois.

## La suite

Reste à comprendre pourquoi un modèle du catalogue, livré en trois morceaux recollés, ne s'ouvre pas dans Gulliver, alors qu'une autre version, laissée en deux fichiers, marche. Puis les leçons du modèle de 4 milliards de paramètres.

## Explication de la marmotte

Pour comparer des modèles d'intelligence artificielle, on leur pose les mêmes questions et on compte les bonnes réponses. Cela paraît simple. Mais la note dépend aussi de la façon dont l'examen se déroule.

Imagine une salle où tous les élèves écrivent sur une seule grande table. S'ils étalent trop de brouillons, la place manque, et le surveillant ramasse des copies à moitié écrites. En les corrigeant comme les autres, on conclut que l'élève ne savait pas, alors qu'il n'avait pas fini.

Ici, la table est la mémoire de l'ordinateur, et les brouillons sont les raisonnements que certains modèles écrivent avant de répondre. La solution tient en deux règles : si une copie est inachevée, on repose la question avec moins de monde autour de la table ; et si elle reste inachevée, on ne met pas de note.

> **Carnet de bord**
>
> - **Résultat** : deux notes corrigées sur 47, et une épreuve sur documents de 40 questions, passée chaque semaine par les meilleurs modèles.
> - **Choix** : pas de note plutôt qu'une note fausse, parce que les modèles sous 50 sont désormais retirés d'office.
> - **Difficulté** : une réponse coupée ressemble à une réponse fausse tant qu'on ne lit que la note.
> - **Conseil** : devant une note surprenante, relire la copie avant de juger l'élève.
