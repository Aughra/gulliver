# Dlib Transformer Extensions sur macOS, épisode 104 : La radio du moteur

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur le GPU **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture sur le GPU **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B). Chiffres repris de l'épisode précédent : cette étape n'a pas touché aux calculs.

Suite de l'épisode 103 : le tableau de bord avait été refait d'après une simple photo. On a depuis retrouvé le logiciel d'où elle venait, Basalt, et surtout son mode d'emploi. Il y avait bien plus à voir que sur la photo.

## Lire la notice avant de recopier la façade

Le mode d'emploi de Basalt décrit une page à cinq onglets : les demandes, les chiffres, les places occupées, le matériel et le journal. On en a repris l'organisation, avec le nom de l'auteur sur la page, et réécrit le code pour un Mac.

Tout n'avait pas de sens ici. Basalt surveille les échanges entre la carte graphique et le reste de l'ordinateur ; sur une puce Apple, les deux partagent la même mémoire, et il n'y a rien à surveiller. Ces cases-là ont disparu. À l'inverse, on croyait la consommation électrique réservée à l'administrateur du Mac. Un essai a montré le contraire : la page affiche les watts de toute la machine.

## Du téléphone à la radio

Dans la première version, chaque page appelait le moteur toutes les secondes pour demander les nouvelles, comme on téléphone à la gare pour connaître l'heure du train. Deux pages ouvertes, deux appels.

La nouvelle version fonctionne comme une radio. Le service parle une fois par seconde, et tout de suite quand quelque chose change ; les pages écoutent. Si personne n'écoute, l'émetteur s'éteint. Il accepte huit auditeurs. Un neuvième est refusé poliment, et sa page revient au téléphone, un appel toutes les cinq secondes.

## Ce que le modèle a vraiment sous les yeux

L'écran « Demandes » montrait la question et la réponse. Il montre maintenant tout ce que le modèle reçoit : les consignes, les notes de mémoire, la liste des outils, puis sa réflexion et sa réponse, qui s'écrit sous les yeux du lecteur.

C'est précieux pour comprendre une réponse étrange, et indiscret pour la même raison. Ces textes restent en mémoire, disparaissent au redémarrage et ne sortent jamais par Internet. À la maison, ils sont lisibles par tous tant que la connexion par mot de passe est suspendue ; la page le dit.

## Un clavier qui visait le vide

Au premier passage des essais automatiques, plusieurs vérifications échouaient, celles des raccourcis du clavier en tête. La page n'y était pour rien : l'essai envoyait ses touches au document entier, alors qu'un vrai clavier vise toujours un élément de la page. On a corrigé l'essai, pas la page.

## La mesure qu'on n'a pas

L'épisode précédent vérifiait qu'une page ouverte ne freine pas le moteur. On a voulu refaire la mesure, et elle est bonne à jeter : tableau fermé, la vitesse allait de 29,7 à 132 jetons par seconde d'un essai à l'autre. Un autre logiciel occupait le Mac au même moment. Autant peser une lettre sur une balance posée dans un camion qui roule. La mesure sera refaite au calme ; d'ici là, on ne prétend rien.

## Pour les curieux : trois adresses

- `GET /gulliver/v1/state/stream` envoie un instantané par seconde, et un à chaque changement, regardé toutes les 100 millisecondes.
- `GET /gulliver/v1/requests/{id}` rend une demande entière, textes coupés à 20 000 octets, images remplacées par leur taille.
- `GET /gulliver/v1/logs/stream` suit le journal ; une page trop lente apprend combien de lignes elle a manquées.
- Le test `test_state_feed` vérifie le refus du neuvième auditeur, le sommeil de l'émetteur et son arrêt.

## La suite

Il manque la plus belle case de Basalt : la carte des experts, ces petits spécialistes dont un modèle ne réveille que quelques-uns à chaque mot. Elle demande de toucher aux calculs du GPU. On ne la gardera que si elle ne coûte ni vitesse ni justesse.

## Explication de la marmotte

Un modèle de langage est un programme qui écrit du texte morceau par morceau. Pendant qu'il travaille, on ne voit que ses mots. Le tableau de bord montre le reste : à quelle vitesse il lit, à quelle vitesse il écrit, combien de mémoire il occupe.

Une page web peut demander des nouvelles sans arrêt, ou laisser la ligne ouverte et attendre qu'on lui en donne. La seconde façon évite de répéter la même question, et la page apprend tout de suite ce qui change. C'est celle qu'emploie désormais Gulliver.

Le modèle ne reçoit pas seulement la question tapée. Le logiciel y ajoute des consignes, par exemple la langue à employer, et parfois des extraits de documents. Lire cet ensemble explique souvent une réponse surprenante. Comme il peut contenir des choses personnelles, il n'est écrit sur aucun disque et reste à la maison.

> **Carnet de bord**
>
> - **Résultat** : cinq onglets, un écran des demandes à quatre vues, et des chiffres envoyés par le service à huit pages au plus.
> - **Choix** : reprendre l'organisation de Basalt en le citant, sans copier son code ni garder les mesures qui n'existent pas sur un Mac.
> - **Difficulté** : mesurer la vitesse sur un Mac qui travaille à autre chose ; l'essai a été écarté, pas arrangé.
> - **Conseil** : lire le mode d'emploi d'un outil avant d'en imiter la photo.
