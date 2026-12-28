# Dlib Transformer Extensions sur macOS, épisode 101 : La bibliothèque d'à côté

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur le GPU **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture sur le GPU **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B). Chiffres repris de l'épisode précédent : le moteur n'a pas changé.

Suite de l'épisode 100 : le juge avait tort, et on l'a corrigé. Cette étape part d'une question toute simple, posée devant la page de Gulliver : « il prend quelle bibliothèque, avec ça ? » Réponse : aucune. Le bouton existait, les rayons étaient vides.

## Deux bibliothèques pleines, une vide

Sur le même Mac vivent deux autres projets. Tortue Tech range 1 248 documents de cybersécurité : guides de l'ANSSI, normes du NIST, règlements européens. Robby, l'assistant du courrier, range 2 683 mails et 51 articles. Chacun a son catalogue, et sait retrouver un passage d'après le sens d'une question.

La demande était de tout relier, mails compris.

## Le même livre, deux cotes différentes

L'idée la plus économique était de lire directement leurs catalogues. Elle ne marche pas.

Un catalogue de ce genre donne à chaque passage une position, comme un point sur une carte : deux textes qui parlent de la même chose sont voisins. Mais chaque modèle dessine sa propre carte. Tortue Tech emploie un autre modèle que Gulliver : ses positions n'ont aucun sens sur notre carte.

Robby emploie un modèle proche du nôtre. On a cru ses positions réutilisables telles quelles, et on l'a même annoncé. Vérification faite, elles ne ressemblaient aux nôtres qu'à 92 à 98 %. On a tout recalculé.

Gulliver fait donc sa propre copie, soit 142 591 passages. Il les classe à raison d'une trentaine par seconde, s'arrête dès que quelqu'un s'en sert ou que le jeu Eux est ouvert, puis ne reprend chaque heure que ce qui a changé.

## La tarte aux pommes

Avant de déclarer que cela marchait, on a posé des questions qui n'avaient rien à faire là. Dont celle-ci : quelle est la recette de la tarte aux pommes ? Gulliver a joint neuf extraits de mails.

Aucun ne parlait de tarte. Mais dans une foule de milliers de personnes, on trouve toujours quelqu'un qui ressemble un peu à celui qu'on cherche. Le seuil de ressemblance, réglé à l'origine pour quelques documents, était trop bas pour une telle foule.

On a donc mesuré, avec 14 questions sans rapport et 12 questions de cybersécurité.

| Source | Sans rapport, le plus ressemblant | Cybersécurité, le plus ressemblant |
|---|---|---|
| Référentiels de Tortue Tech | 0,36 à 0,54 | 0,71 à 0,79 |
| Mails | 0,38 à 0,59 | 0,52 à 0,75 |

Pour les référentiels, il y a un vrai fossé entre les deux groupes : le seuil passe de 0,50 à 0,55. Pour les mails, les deux groupes se chevauchent : aucun seuil n'est parfait. On a choisi 0,60, qui préfère se taire plutôt que d'apporter un mail au hasard.

Le même essai, refait après réglage : plus aucun extrait pour la tarte. Tout n'est pas réglé pour autant. Sur dix mails cherchés par leur objet exact, six reviennent, beaucoup d'objets étant répétés d'un mail à l'autre. Et la question « quels sont les délais de notification de NIS 2 ? » ramène surtout l'ancienne directive de 2016, celle que NIS 2 a remplacée. Posée plus longuement, elle ramène les bons textes, l'ancien toujours mêlé aux nouveaux. La machine voit que les textes se ressemblent ; elle ne sait pas que l'un a remplacé l'autre.

## Qui a le droit d'ouvrir le courrier

Des normes publiques et des mails ne se rangent pas sur la même étagère. Les mails ne sont cherchés que pour l'administrateur principal, et jamais quand la question arrive par Internet. Un réglage permet de garder les référentiels sans les mails.

Il reste une faiblesse, dite avant de commencer : la page s'ouvre aujourd'hui sans mot de passe sur le réseau de la maison. Quiconque s'y trouve peut donc interroger le courrier. C'est un choix fait en le sachant, pas une protection.

## Pour les curieux : les chiffres

- Passages : 126 129 pour Tortue Tech, 16 341 pour les mails, 121 pour les articles.
- La recherche compare la question à tous les passages, sans raccourci : environ 20 millisecondes par question, second tri compris, et 0,7 seconde pour la première, le temps de charger la carte en mémoire.
- Les positions sont gardées sur 8 bits par nombre au lieu de 32.
- La clé donnée à Gulliver ne permet que de lire une seule collection de Tortue Tech. Vérifié : lecture acceptée, autre collection refusée, écriture refusée.
- Les seuils s'appliquent source par source : 40 passages au plus au-dessus de 0,55 pour les référentiels et pour les articles, 20 au plus au-dessus de 0,60 pour les mails.
- Vingt-six questions, c'est peu : ces seuils sont un premier réglage, pas une loi.

## La suite

Les leçons du modèle de 4 milliards de paramètres reprennent : il reste 380 réponses tirées de documents à écrire, puis les décisions du maire de la ville d'Eux.

## Explication de la marmotte

Un ordinateur peut transformer un texte en position sur une carte. Deux textes qui parlent du même sujet se retrouvent proches, même s'ils n'emploient pas les mêmes mots. Pour répondre à une question, on place la question sur la carte, et on regarde quels textes sont autour.

Imagine deux villes qui dessinent chacune leur plan, avec leurs propres cases. « B4 » désigne la gare sur l'un et la piscine sur l'autre. Les deux plans sont justes, mais on ne peut pas prendre une case de l'un pour se repérer sur l'autre. C'est pour cela qu'il a fallu replacer tous les textes sur notre plan.

Reste à décider ce que « proche » veut dire. Trop large, et on ramène n'importe quoi. Trop étroit, et on rate la bonne page. On a choisi la distance en posant exprès des questions absurdes, pour voir à partir d'où la machine se trompait.

> **Carnet de bord**
>
> - **Résultat** : 142 591 passages cherchés d'un clic, en environ 20 millisecondes, et une recette de tarte qui ne ramène plus rien.
> - **Choix** : une copie propre à Gulliver plutôt qu'une lecture directe, parce que les positions des autres catalogues ne se comparent pas aux nôtres ; et jamais de mail par Internet.
> - **Difficulté** : un seuil hérité de quelques documents, trop bas pour plus de cent mille passages.
> - **Conseil** : essayer aussi les questions auxquelles la réponse attendue est « rien ».
