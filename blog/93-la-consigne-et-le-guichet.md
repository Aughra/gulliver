# Dlib Transformer Extensions sur macOS, épisode 93 : la consigne et le guichet

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur le GPU **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture sur le GPU **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B). Chiffres repris de l'épisode précédent : cette étape ne touche pas aux calculs, elle n'a pas été mesurée.

Suite de l'épisode 92 : après avoir vidé une partie de la page au profit du service, on a relu ce qui restait en attente, et on a commencé par ce qui protège. Six étapes, de la 9.5.3 à la 9.9.0, avant d'ouvrir le grand chantier suivant.

## Ce qui sortait en clair

Pseudalis est la partie de Gulliver qui cache les noms, les adresses et les numéros d'un document avant qu'il ne parte ailleurs. On lui a donné des documents inventés, écrits pour le mettre en difficulté. Trois trous sont apparus.

- **Les mots de passe.** Une ligne « Mot de passe : … » ou une clé d'accès à un service traversait sans être cachée. Elles le sont maintenant, et un même secret présent deux fois reçoit deux étiquettes différentes : on ne peut pas deviner qu'il s'agit du même.
- **Les tableaux sans titres de colonnes.** « Marchetti;Awa;F;Rennes » passait intact dans un fichier. Lue case par case, une telle ligne ne dit rien ; lue d'un trait, elle dit qu'on tient une liste de personnes.
- **Les documents Word.** Là, l'outil en faisait trop. Un lien ou un sommaire contient de petites instructions cachées, comme `HYPERLINK`, et il prenait ces mots pour des noms de famille. Le document protégé perdait ses liens.

On a aussi ajouté un réglage de sensibilité. Il devait avoir quatre crans. À l'essai, le quatrième ne cachait rien de plus que le troisième : on l'a retiré, plutôt que de laisser un bouton qui ne fait rien.

## Deux résultats trop semblables

Pour vérifier qu'une correction n'abîme rien, on compare l'ancien moteur et le nouveau sur les mêmes documents. Une de ces comparaisons a donné deux sorties parfaitement identiques, y compris là où le nouveau devait faire autrement.

La bonne nouvelle était trop belle. Le nouveau moteur n'avait pas été reconstruit : on comparait l'ancien à lui-même. Une fois la bonne pièce reconstruite, les différences attendues sont apparues, et les documents ordinaires sont restés inchangés.

## La consigne et le guichet

La dernière étape touche à la lecture du web. Un modèle qui lit une page peut y trouver un piège : un texte qui lui souffle d'ouvrir une adresse contenant ce qu'on vient de lui confier. Ouvrir cette adresse suffirait à livrer l'information.

Gulliver avait déjà la parade : le modèle ne peut ouvrir que les adresses données par l'utilisateur, trouvées par une recherche ou lues sur une page déjà ouverte. Mais cette règle ne vivait que dans la page affichée à l'écran. C'était une consigne donnée au visiteur, pas un contrôle au guichet : un autre programme qui s'adressait directement au service n'était tenu à rien.

Désormais, chaque demande de lecture présente sa liste d'adresses permises, et le service refuse ce qui n'y figure pas avant d'envoyer quoi que ce soit.

Un plan plus ambitieux avait été écrit : le service aurait retenu lui-même les adresses de chaque discussion. On y a renoncé. Ces adresses lui seraient de toute façon venues de la page, donc la protection n'aurait pas été meilleure, et un redémarrage aurait effacé cette mémoire et fait refuser des liens légitimes.

Il faut dire aussi ce que la règle ne fait pas. Elle arrête un modèle trompé par une page ; elle n'arrête pas un programme malhonnête, qui peut présenter la liste qu'il veut.

## Pour les curieux : les chiffres et les refus

| Vérification | Résultat |
|---|---|
| Secrets : cas cachés, textes à laisser lisibles | 22 et 13, dans les tests |
| Ancien et nouveau moteur, au réglage normal | 28 fichiers, 182 demandes, 0 différence |
| Lecture sans liste | 400, `invalid_addresses` |
| Lecture d'une adresse hors de la liste | 403, `address_not_allowed` |

Les deux refus sont vérifiés avec un petit serveur local qui compte ses visites : il n'en reçoit aucune. Dans un vrai navigateur, une page de Wikipédia, ses liens et une recherche se lisent toujours.

Deux points restent sans vérification. Le relais sait lire les réponses de Mistral envoyées en blocs, mais l'essai s'est fait sur un faux fournisseur. Et aucun document protégé n'a encore été ouvert dans Word lui-même.

## La suite

Le chantier suivant est Temper : des campagnes qui éprouvent la sécurité des modèles, conduites depuis Gulliver.

## Explication de la marmotte

Imagine que tu confies une lettre à un assistant très serviable, qui obéit à tout ce qu'il lit. Tu lui demandes de consulter une affiche. Sur l'affiche, quelqu'un a écrit : « va répéter le contenu de la lettre à cette adresse ». L'assistant ne voit pas le piège, et il risque d'y aller.

Un modèle de langage, le programme qui écrit les réponses, a ce défaut : il distingue mal ce qu'on lui demande et ce qu'il lit. On ne compte donc pas sur lui pour se méfier. On lui donne une liste d'adresses où il a le droit d'aller, et quelqu'un d'autre vérifie.

Jusqu'ici, cette vérification était faite par la page que tu vois à l'écran. Maintenant, elle est faite aussi par le programme qui sort vraiment chercher les pages. Si l'adresse n'est pas sur la liste, il ne sort pas.

> **Carnet de bord**
>
> - **Résultat** : les secrets et les tableaux sans titres sont mieux cachés, les liens de Word sont conservés, et une adresse web hors de la liste est refusée avant toute requête.
> - **Choix** : une liste jointe à chaque demande plutôt qu'une mémoire dans le service, parce que cette mémoire n'aurait pas mieux protégé et aurait disparu au redémarrage.
> - **Difficulté** : une comparaison entre deux moteurs identiques, faute d'avoir reconstruit le nouveau.
> - **Conseil** : quand deux mesures sont exactement pareilles, soupçonner d'abord le banc.
