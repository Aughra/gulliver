# Dlib Transformer Extensions sur macOS, épisode 103 : Des compteurs sous le capot

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur le GPU **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture sur le GPU **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B). Chiffres repris de l'épisode précédent : cette étape n'a pas touché aux calculs.

Suite de l'épisode 102 : les notes étaient redevenues justes. Cette étape est partie d'une photo d'écran vue sur un forum, celle d'un tableau de bord qui montrait un modèle de langage au travail. On a voulu le même pour Gulliver.

## Un moteur pour une autre voiture

Le logiciel de la photo s'appelle Basalt. Il est écrit pour une seule famille de cartes graphiques, les NVIDIA RTX 50, et un Mac n'en a pas. Autant vouloir poser le tableau de bord d'un camion dans une citadine : les fils ne correspondent pas. On a gardé l'idée et refait la page.

La photo montrait aussi un nid d'abeilles : les morceaux du modèle rangés dans la mémoire de la carte graphique, ou à défaut dans celle du processeur. Sur une puce Apple, les deux ne font qu'une. Ce dessin n'aurait rien eu à dire ; une case « Mémoire » a pris sa place.

## Presque tout était déjà là

Gulliver mesurait déjà ses vitesses, sa mémoire et ses totaux par jour. Il manquait une chose : le souvenir de chaque réponse, une par une. Le service en garde désormais cent, comme un ticket de caisse qui donnerait le nombre d'articles et l'heure, mais ni leur nom ni celui du client. Par Internet, même ce ticket est refusé.

Le plan prévoyait d'y mettre aussi les recherches dans les documents. En écrivant le code, on a vu le défaut : relire une bibliothèque en déclenche des milliers, et les réponses auraient été chassées de la liste. Elles restent dans les totaux.

## Le chiffre qui s'éteignait mal

Le premier essai affichait 8,2 jetons par seconde pour un modèle qui venait d'en écrire 162. La mesure en direct porte sur les cinq dernières secondes : quand le moteur s'arrête, elle glisse vers zéro, et la page gardait la dernière valeur de la glissade. C'est la vitesse d'une voiture relevée juste avant l'arrêt au feu. Au repos, la page montre maintenant la vitesse de la dernière réponse assez longue pour être mesurée.

## Un compteur qui ne freine pas

Une page qui interroge le moteur chaque seconde pourrait le ralentir. On a mesuré l'écriture page fermée, puis page ouverte, en alternance : sur les trois premières paires, 160,7 jetons par seconde contre 161,7. La différence est dans le bruit. À la quatrième paire, la vitesse a baissé avec la page fermée comme avec la page ouverte, sans qu'on en ait cherché la cause.

## Pour les curieux : ce que dit la route

- `GET /gulliver/v1/requests` rend `started_at`, `best` et `requests`, cent réponses au plus, de la plus récente à la plus ancienne.
- Un scénario pose une question par l'interface, puis vérifie que la liste donne exactement les nombres de sa réponse.
- Avec l'en-tête de la passerelle d'Internet, la même route répond 403.
- Les meilleures vitesses ignorent les lectures de moins de 64 jetons et les réponses de moins de 8.

## La suite

Restent la lecture de Realtime1, plus lente que celle de llama.cpp, et les leçons du modèle de 4 milliards de paramètres.

## Explication de la marmotte

Un modèle de langage travaille en deux temps. Il lit d'abord la question et les documents, puis il écrit sa réponse petit bout par petit bout. Ces bouts, des morceaux de mots, s'appellent des jetons. Lire va beaucoup plus vite qu'écrire, et chaque temps a donc son compteur.

Quand une discussion se prolonge, le modèle a déjà lu le début. Il garde cette lecture en réserve, dans ce qu'on appelle un cache, et ne lit que la suite. Sur la page, c'est la partie verte des barres.

Un compteur utile ne doit ni gêner la machine ni trahir ceux qui s'en servent. On a donc vérifié que la page ouverte ne ralentit pas les réponses, et on n'a gardé que des nombres : combien, quand, à quelle vitesse. Jamais ce qui a été demandé, ni par qui.

> **Carnet de bord**
>
> - **Résultat** : une page qui montre les vitesses, la mémoire et les cent dernières réponses, sans ralentissement mesurable.
> - **Choix** : cent réponses en mémoire plutôt qu'une table sur le disque, parce que les totaux par jour y sont déjà.
> - **Difficulté** : une moyenne glissante donne un chiffre faux dès que le travail s'arrête.
> - **Conseil** : regarder la page dessinée, pas seulement les tests ; ils étaient tous verts avec le mauvais chiffre.
