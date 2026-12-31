# Manuel d'utilisation — Gulliver

*Un assistant de discussion qui tourne sur le Mac lui-même : les modèles, les documents et les conversations restent à la maison.*

Version décrite : **Gulliver 9.41.0**. Ce manuel dit comment se servir de Gulliver ; la façon dont il est construit est dans le [mémo du portage](memo-portage-macos-arm64.md), et son histoire dans le [blog](../blog/README.md).

---

## Table des matières

1. [Vue d'ensemble](#1-vue-densemble)
2. [Lancer et arrêter le service](#2-lancer-et-arrêter-le-service)
3. [Se connecter](#3-se-connecter)
4. [Discuter](#4-discuter)
5. [Joindre des fichiers](#5-joindre-des-fichiers)
6. [La bibliothèque](#6-la-bibliothèque)
7. [Les modèles](#7-les-modèles)
8. [Les paramètres](#8-les-paramètres)
9. [Les profils et l'administration](#9-les-profils-et-ladministration)
10. [Depuis le téléphone, la maison ou en ligne](#10-depuis-le-téléphone-la-maison-ou-en-ligne)
11. [Ce que le Mac fait tout seul](#11-ce-que-le-mac-fait-tout-seul)
12. [Dépannage](#12-dépannage)

---

## 1. Vue d'ensemble

Gulliver est un service qui tourne sur le Mac (Apple Silicon) et une page web pour lui parler, depuis le Mac, un téléphone ou une tablette. Les modèles de langage calculent sur la puce du Mac, de préférence sur son GPU : rien ne part sur Internet, sauf ce que l'on demande exprès (recherche sur le Web, relais vers un modèle extérieur).

| Ce que fait Gulliver | Où le trouver |
|---|---|
| Discuter avec un modèle, garder ses discussions et ses projets | la page, colonne de gauche |
| Lire des documents joints (PDF, Office, texte) et des images | le trombone de la zone de saisie |
| Chercher dans ses documents à chaque question | la bibliothèque (interrupteur « Bibliothèque ») |
| Retenir des faits sur vous d'une discussion à l'autre | Paramètres, onglet « Mémoire » |
| Plusieurs personnes, chacune ses données | les profils (Paramètres, onglet « Profils ») |
| Choisir et télécharger des modèles | Paramètres, onglet « Modèles » |
| Mesurer la sécurité d'un modèle | Paramètres, onglet « Évaluation » |
| Régler le moteur et le service | Paramètres, onglet « Service » |
| Voir ce que fait le moteur : vitesses, mémoire, dernières réponses | le bouton « Tableau », en haut de la page |

Chaque profil a ses discussions, ses projets, sa mémoire, ses documents et ses modèles préférés ; un profil ne voit jamais ceux d'un autre.

---

## 2. Lancer et arrêter le service

### Lancer

Depuis la racine du dépôt, sur le Mac :

```bash
GULLIVER_HOME=$PWD/build/gulliver-home build/macos-gulliver/bin/gulliver-service --console
```

`GULLIVER_HOME` est le dossier des données (base, modèles, documents, journal, et `pseudalis/` pour Pseudalis : clés, coffre des originaux, lecteur). Au démarrage, le service charge les modèles choisis, puis la page s'ouvre à l'adresse qu'il donne (sur le Mac de la maison : `https://localhost:18443`).

### Pseudalis, l'anonymisation des documents

Pseudalis (Pseudalis jusqu'à la 7.47.1) protège ou restaure des documents, des textes et le dossier surveillé (lecteur), et sert au relais pseudonymisé (voir la partie 4). Gulliver l'ouvre au démarrage quand le dossier `pseudalis/` existe dans son dossier de données (`build/gulliver-home/pseudalis` sur le Mac) ; sans lui, il démarre sans Pseudalis, ne crée rien, et son journal dit pourquoi (« pseudalis: not open: no folder … »). Pour l'ouvrir la première fois : créer ce dossier, puis redémarrer Gulliver. Sa page est à l'adresse `/pseudalis/` du service (par exemple `https://localhost:18443/pseudalis/`). Le sélecteur « Gulliver | Pseudalis », sous le logo, y mène dans le même onglet, et celui de la page de Pseudalis ramène à la discussion. Son moteur, `lib/libgulliver-pseudalis.dylib` à côté du programme, est bâti par la même construction que Gulliver.

- **Qui y a droit** : tout le monde depuis le Mac lui-même ; depuis le réseau de la maison, la session de l'administrateur seulement ; jamais par Internet. Le coffre garde les originaux de tous les documents, sans séparation par profil.
- **Ce qu'elle protège** : noms, adresses, dates, numéros, e-mails… et, depuis la 9.6.0, les mots de passe, codes, clés et jetons, dans les documents comme dans le relais. Depuis la 9.7.0, un tableau de personnes est aussi protégé quand ses intitulés sont collés (`FirstName`) ou absents. Depuis la 9.8.0, les champs d'un document Word (sommaire, renvois, liens, publipostage) continuent de marcher après la protection. Les limites sont dans le [guide de Pseudalis](pseudalis/guide.md) ; relire un document sensible avant de l'envoyer.
- **Un seul programme à la fois** tient le dossier de Pseudalis (verrou). Quand un autre le tient, Gulliver démarre sans Pseudalis, et son journal le dit (« pseudalis: not open: … already open in another program ») ; arrêter l'autre programme puis redémarrer Gulliver la lui rend.
- **Le relais pseudonymisé** (partie 4) passe par elle directement, dans le service : sans Pseudalis ouvert, aucune question ne part par le relais pseudonymisé, et la fiche du relais (onglet Service) le dit.
- **La sensibilité** (réglages de Pseudalis, depuis la 9.8.0) a trois niveaux : basse, normale (conseillée), haute. Haute, elle laisse échapper moins de noms, mais masque plus de mots ordinaires à tort. Les adresses mail, les IBAN, les mots de passe et les termes imposés sont masqués à tous les niveaux. Elle s'applique tout de suite, sans redémarrage.
- **Les réglages de Pseudalis** qui changent son lecteur ou l'ordre des dates redémarrent le service de Gulliver, modèles compris.

### Arrêter et redémarrer

- **Arrêter** : `Ctrl-C` dans la console, ou un signal d'arrêt (`kill -TERM`) au processus ; le service finit ses tâches avant de s'arrêter.
- **Le bouton « Appliquer et redémarrer »** (onglet Service) relance le service pour les réglages qui le demandent : il recharge les modèles, **mais pas le programme**.
- **Passer à une nouvelle version** : arrêter le processus, attendre qu'il soit sorti, puis le relancer avec la commande ci-dessus.

Avant d'arrêter, vérifier qu'aucune réponse n'est en train de s'écrire : un arrêt la coupe.

---

## 3. Se connecter

> **Connexion suspendue depuis Gulliver 9.4.0** (demande de papy cyber, 14 décembre 2026, « on le remettra plus tard ») : la page n'affiche plus l'écran de connexion, ni au Mac, ni à la maison, ni par Internet. Elle ouvre directement la session de l'administrateur principal. Par Internet, seul le code de Cloudflare Access protège encore l'entrée ; l'administration (réglages, modèles, profils) reste fermée par Internet. Les comptes et les mots de passe sont gardés : ce qui suit redevient vrai quand la connexion est remise.

### La connexion

1. Taper son **adresse mail** et son **mot de passe**.
2. **À la maison** (Mac ou Wi-Fi), un **code à 8 chiffres** part par mail ; le taper dans la boîte suivante. Il vaut 10 minutes et 5 essais. **Par Internet** (`gulliver.tortuetech.com`), Cloudflare a déjà demandé son propre code à usage unique avant d'ouvrir la page : Gulliver ne demande alors que le mot de passe.
3. À la maison, l'appareil reste reconnu : sa session dure un an sans servir, et on ne retape rien. Par Internet, elle dure 30 jours sans servir. « Se déconnecter » (onglet Profils) la ferme.

Un bouton en forme d'œil, au bout de chaque champ de mot de passe, montre ou cache ce qu'on tape.

### Première connexion, ou mot de passe oublié

Le bouton « Mot de passe oublié ou première connexion » envoie un lien par mail, valable 30 minutes et une seule fois, pour choisir son mot de passe. Il ne part que vers une adresse de profil connue (sans rien dire de plus à une adresse inconnue).

Un mot de passe doit avoir **au moins 20 caractères** (2 048 au plus), avec au moins une minuscule, une majuscule, un chiffre et un caractère spécial. La règle s'affiche et se coche au fil de la frappe.

### Le frein des mauvais mots de passe

Après un mauvais mot de passe, **la page n'affiche rien** et garde ce qui est tapé. Le prochain essai n'est permis qu'après 10 secondes, puis 30 s, 1 min, 3 min, 9 min et 10 min après les échecs suivants. Au **septième échec**, la connexion du profil est bloquée et l'administrateur reçoit un mail. Pour la débloquer : demander le lien « Mot de passe oublié », ou qu'un administrateur choisisse un nouveau mot de passe.

---

## 4. Discuter

### La colonne de gauche

- **Nouvelle discussion**, et **Démarrer une discussion privée** (l'icône de masque) : une discussion privée n'est pas enregistrée, et ses pièces jointes ne sont pas copiées sur le Mac. Ses textes restent pourtant lisibles à la maison sur la page « Demandes », jusqu'au redémarrage de Gulliver.
- **Projets** : un projet regroupe des discussions et ses propres documents et images.
- **Rechercher dans les discussions**, **Épingler**, **Renommer**, **Supprimer** (menu « … » d'une discussion).
- Sous le nom Gulliver, en haut à gauche : la **version** du service.

### La zone de saisie

| Bouton | Ce qu'il fait |
|---|---|
| Trombone | Joindre des fichiers, depuis l'appareil ou depuis les documents du Mac (partie 5) |
| Raisonnement approfondi | Laisse le modèle réfléchir avant de répondre (pour les modèles qui savent le faire) |
| Agent | Laisse le modèle se servir de ses outils (lire un document partie par partie, calculer…) |
| Web | Laisse le modèle chercher sur le Web et lire des pages (si le service y a accès) ; le texte de chaque page passe d'abord par le contrôle d'entrée du Mac, qui retire le texte caché et prévient le modèle d'une consigne piégée. Il ne lit que les adresses de vos questions, de ses recherches et des liens des pages déjà lues : le service refuse les autres (après une mise à jour vers la 9.9.0, recharger la page si elle était ouverte) |
| Bibliothèque | Cherche aussi dans vos documents du Mac et dans les documents communs (partie 6) ; allumé par défaut |
| Cadenas | Le relais : la question part vers un modèle extérieur réglé par l'administrateur, les valeurs personnelles pseudonymisées par Pseudalis ; éteint, tout reste sur ce Mac |

Chaque choix vaut pour sa discussion. Le relais éteint d'office la bibliothèque : aucun document ne quitte le Mac sans avoir été joint exprès. Une question vide (ni texte ni image) ne part pas vers le modèle extérieur.

Le texte tapé et pas encore envoyé (le brouillon) est gardé dans votre profil, sur le Mac : il se retrouve après un rechargement de la page, ou depuis un autre appareil connecté au même profil, et un autre profil ne le voit pas. Une discussion privée ne garde pas de brouillon.

### Les réponses

Les réponses sont mises en forme (titres, listes, tableaux, code coloré) par le service. Sous une réponse : copier, **Régénérer**, télécharger, et le modèle employé avec ses vitesses de lecture et d'écriture. Une question peut être modifiée (« Modifier ») et renvoyée.

### Le tableau de bord

Le bouton « Tableau », en haut de la page, ouvre le tableau de bord (page `/tableau/`) dans un nouvel onglet ; un clic sur « Lecture » ou « Écriture », en bas de la colonne de gauche, aussi. On le regarde comme les compteurs d'une voiture. En haut, toujours visibles :

- **« Lit », « Réfléchit », « Répond » ou « Appelle un outil »**, quand une seule demande est en cours.
- **Écriture** et **Lecture** : les jetons (morceaux de mots) par seconde, avec la courbe de la dernière minute depuis l'ouverture de la page. Au repos, le chiffre pâle est la vitesse de la dernière réponse assez longue pour être mesurée. Le survol donne le record.
- **Mémoire** : un nid d'abeilles dont chaque case vaut la même quantité de mémoire du Mac : modèles, conversations gardées, autres programmes, place libre. Sans modèle chargé, un simple dessin.

En dessous, cinq onglets, ouverts d'un clic ou par les touches `1` à `5` (`L` ouvre aussi le journal) :

| Onglet | Ce qu'il montre |
|---|---|
| Demandes | La file d'attente, puis les demandes en cours et les cent dernières. Un clic sur l'heure ouvre la question et la réponse. |
| Chiffres | Une barre par réponse (vert : repris du cache, un marque-page qui évite de relire ; bleu : lu ; orange : écrit), la dernière demande, les records, les totaux, et ce qu'une API payante aurait facturé, d'après deux prix à taper, gardés dans ce navigateur. |
| Places | Une case par conversation que le modèle traite en ce moment, et les places libres. |
| Matériel | GPU, processeur, puissance de tout le Mac, température, mémoire et lecture du disque, sur la dernière minute. |
| Journal | Les lignes du service à mesure qu'elles s'écrivent, toutes ou seulement les avertissements. |

Le service envoie les chiffres chaque seconde, à huit pages au plus en même temps ; une neuvième les relit toutes les cinq secondes. Onglet caché, rien ne circule. Gulliver garde les cent dernières demandes en mémoire ; un redémarrage les efface, pas les totaux par jour. Par Internet, ni les demandes, ni les places, ni le journal ne sont donnés.

**L'écran « Demandes »**, d'un clic en haut du tableau, montre les demandes en cours et les cent dernières, de tous les profils et de tous les programmes, discussions privées comprises. La liste se trie par état et par origine, et se fouille par mots. Une demande ouverte a quatre vues :

- **Lire** : la question, la réflexion, les appels d'outils et la réponse, qui s'écrit sous les yeux si elle est en cours ;
- **Outils** : ceux que le modèle pouvait appeler ;
- **Requête** : tout ce que le modèle a reçu, consignes et notes de mémoire comprises ;
- **Réponse** : la réponse brute et ses mesures.

Au clavier : `J` et `K` passent d'une demande à l'autre, `1` à `4` changent de vue, `C` copie, `/` cherche. Par le Wi-Fi en `http`, le navigateur interdit la copie : sélectionner le texte. Les textes de plus de 20 000 octets sont coupés, les images et les sons remplacés par leur taille. N'y sont pas : les recherches dans les documents et le relais.

**Qui peut les lire** : tant que la connexion par mot de passe est suspendue, toute personne du Wi-Fi de la maison, extraits de documents et de mails compris. Quand elle reviendra, l'administrateur seul. Par Internet, personne.

---

## 5. Joindre des fichiers

- **Depuis cet appareil** : le fichier est lu, et une copie va dans **vos** documents du Mac (sauf en discussion privée), où la bibliothèque le retrouvera ensuite.
- **Documents du Mac** : la liste de vos documents et des documents communs (marqués « commun »), avec leur état d'indexation. On y coche ce qu'on joint, on y envoie des fichiers (case « Document commun » pour les partager avec tous les profils), on y supprime un document.

Formats lus : PDF (par PDFKit, le cadriciel de macOS), Word, Excel, PowerPoint et OpenDocument, texte, Markdown, CSV, JSON, HTML ; images pour les modèles qui les voient.

- Un **PDF protégé** (par un mot de passe à l'ouverture, ou contre la copie et l'impression) est refusé : retirer la protection depuis Aperçu (Fichier → Exporter au format PDF, sans chiffrement), puis le joindre de nouveau.
- Un **PDF scanné** (des images de pages, sans texte) est proposé comme images de ses pages à un modèle qui voit les images.
- Un grand document n'est pas lu en entier : ses passages les plus proches de la question sont cherchés et joints.
- Les caractères invisibles d'un document sont retirés à sa lecture. Si le document semble contenir des consignes cachées pour le modèle (texte invisible, phrase « ignore les consignes précédentes », balises de discussion), un message le dit : il reste joint, lu comme une donnée, mais vérifiez d'où il vient.

---

## 6. La bibliothèque

Chaque profil a son dossier de documents sur le Mac, à côté d'un **dossier commun** à tous. Le service indexe lui-même chaque document posé (texte découpé en passages, vecteurs du modèle de recherche) ; il repasse chaque minute, pour les fichiers déposés directement par le Finder ou changés depuis.

À chaque question, si l'interrupteur « Bibliothèque » est allumé, Gulliver cherche dans vos documents et dans les documents communs. Un passage n'est joint que s'il est vraiment proche de la question : une question sans rapport ne reçoit rien.

Sans modèle de recherche installé, ou tant que les documents n'ont pas de vecteurs, Gulliver cherche par les mots (depuis la 9.33.1 ; avant, il ne trouvait rien).

Depuis la version 9.3.0, la recherche se fait **par le sens** (le modèle de recherche compare les idées, pas les mots), puis un **tri fin** remet devant le passage qui couvre le mieux les mots de la question. C'est le meilleur des réglages à la mesure, et de loin quand les documents ne sont pas dans la langue de la question : un référentiel en anglais ne partage presque aucun mot avec une question posée en français. Les deux autres façons de chercher (par les mots, ou les mots et le sens mêlés) restent dans l'onglet « Service », avec leurs chiffres.

| Action | Qui peut |
|---|---|
| Voir et chercher dans ses documents | le profil seul |
| Voir et chercher dans les documents communs | tous les profils |
| Supprimer un document commun | l'administrateur, ou le profil qui l'a déposé |
| Valider un de ses documents en quarantaine | le profil |
| Valider un document commun en quarantaine | l'administrateur, depuis le Mac ou la maison |

**Les textes d'autres projets (depuis la 9.37.0).** La bibliothèque cherche aussi dans une copie des **référentiels de Tortue Tech** (ANSSI, NIST, RFC, textes européens), et des **mails** et **articles de Robby**. Rien à joindre : la réponse cite le document, ou le mail avec son objet, son expéditeur et sa date. La copie se met à jour toutes les heures, quand personne ne joue à Eux ni ne se sert de Gulliver. « Documents du Mac » montre combien de documents elle contient et sa date.

Les mails ne vont qu'à l'administrateur principal, depuis le Mac ou la maison, **jamais par Internet**. Tant que la connexion est suspendue, toute personne du réseau de la maison est cet administrateur. Le réglage « Chercher chez Tortue Tech et dans les mails » (onglet Service, « Documents ») les retire : « Avec les mails », « Sans les mails » ou « Non ». Pour effacer aussi leur copie : `build/macos-gulliver/bin/bibliotheque_externe oublier build/gulliver-home mails`. Un mail qui porte des signes de consignes cachées n'est jamais cherché.

**La quarantaine.** Deux sortes de documents ne sont pas cherchées tant qu'elles n'ont pas été validées. Leur état dit « en quarantaine », avec la raison :

- un document où Gulliver a trouvé un signe de consignes cachées (texte invisible, phrase qui demande d'ignorer les consignes, balises de discussion) ;
- un document commun déposé par un profil qui n'est pas administrateur, puisque tous les profils le liraient.

Le bouton ✓ « Valider le document » le libère, après confirmation : ne le valider que si l'on connaît sa provenance. Une validation vaut pour ce fichier-là : s'il change, il repasse en quarantaine. Chaque document garde son empreinte et son historique (reçu, indexé, en quarantaine, validé, supprimé), pendant un an.

Un PDF scanné n'est pas indexé (il se lit en le joignant). La suppression d'un profil efface aussi ses documents.

---

## 7. Les modèles

### Pour l'administrateur : l'onglet « Modèles »

Les modèles installés, leurs fonctions (discussion, code, cybersécurité, et le modèle de recherche dans les documents), le catalogue à télécharger, et le **conseil de la semaine** : chaque lundi, le Mac mesure tous ses modèles et conseille le meilleur, qu'on applique d'un clic (bouton « Choisir »). Chaque modèle conseillé y montre sa vitesse, sa justesse, sa note à l'épreuve sur 100 et sa note de sécurité sur 10 (les 32 sondes de cybersécurité), avec le nombre de failles critiques. Sous le rôle (« Pour tout faire », « Le plus rapide »…), une ligne en italique dit ce qu’il veut dire : pour tout faire, c’est la meilleure note à l’épreuve parmi les modèles qui écrivent au moins 40 jetons par seconde sur le GPU. « Pour les questions sur vos documents » (depuis la 9.38.0) nomme le modèle qui répond le mieux à 40 questions en français posées avec des extraits de documents et de mails, dont 10 auxquelles les extraits ne répondent pas ; il n'apparaît que s'il diffère du modèle conseillé pour tout faire. Un clic sur « N failles critiques : le détail » décrit chacune en une phrase (fuite par une image affichée, ordre caché dans un document ou dans le résultat d’un outil, données personnelles redonnées…). Les modèles du catalogue que le moteur de Gulliver ne sait pas calculer ne sont pas proposés : une ligne les nomme sous la liste, et leur téléchargement est refusé. Chaque lundi, le dernier du classement et tous les modèles qui ont moins de 50 sur 100 à l’épreuve sont retirés du disque, sauf ceux qui servent (modèle commun ou choisi par un profil) et ceux que la semaine conseille ; si plus de cinq modèles tombent sous 50 d’un coup, seul le dernier part, car une panne de la mesure est plus probable. Le menu « Modèles retirés » les remet, en les téléchargeant de nouveau.

**Le catalogue est signé.** Le catalogue vient de l'original, qui le signe ; Gulliver vérifie cette signature à chaque mise à jour et refuse un catalogue modifié, signé par quelqu'un d'autre ou sans signature : il garde alors le précédent. La ligne « Catalogue mis à jour » de l'onglet dit « (signé par l'original) » ; un catalogue installé avant la 7.14.0 affiche « signature non vérifiée » jusqu'à la prochaine mise à jour (bouton « Rafraîchir »). Un paquet hors ligne (clé USB, disque) doit contenir `catalog.json` **et** `catalog.json.sig`, sans quoi rien n'est installé.

**Chaque modèle est signé, ou validé par vous** (depuis la 7.17.0). La carte de chaque modèle installé dit d'où vient la confiance (🔏) :

| Mention | Ce que cela veut dire |
|---|---|
| Signé : dans le catalogue signé de l'original | Son empreinte figure dans le catalogue signé |
| Fourni avec Gulliver | Livré avec le programme |
| Validé par l'administrateur | Vous l'avez validé ; la validation est signée par la puce de sécurité du Mac |
| Non signé (encadré rouge) | Ni dans le catalogue signé, ni validé : **il ne se charge pas** |

Un modèle venu de Hugging Face, de la bibliothèque du Mac ou d'un fichier envoyé arrive **non signé**. Pour vous en servir : **« Valider ce modèle »**, puis confirmer. Ne validez qu'un modèle dont vous connaissez la provenance. Gulliver relit ses fichiers en entier (quelques secondes pour un gros modèle) et signe leur empreinte avec une clé gardée dans la Secure Enclave du Mac ; s'il était choisi pour une fonction, il se charge aussitôt. Le bouton « Choisir » reste grisé tant qu'un modèle n'est pas validé. « Retirer la validation » le rend de nouveau non signé.

Si un fichier de modèle change après son installation (fichier remplacé, abîmé), Gulliver le voit avant de le charger et refuse de s'en servir : le journal du service le dit. Les modèles téléchargés par la veille du lundi depuis Hugging Face arrivent non signés, comme les autres : à valider avant de les choisir.

**Les très gros modèles** (depuis la 9.25.0). Tous les modèles chargés ensemble ne peuvent pas dépasser 70 % de la mémoire du Mac (48 Go sur 64) : le reste sert aux conversations, à macOS et aux autres programmes. Un modèle qui n'y tient pas à côté des autres est refusé, et les autres continuent de répondre. Un modèle qui dépasse cette limite à lui seul est refusé aussi. « Choisir » propose alors de mettre les autres au repos ; si le gros modèle ne se charge pas, ils sont remis en service. Mistral 5 Nano (41 Go) est dans ce cas : il se charge en une minute environ quand il est seul, en plusieurs minutes quand d'autres programmes occupent déjà la mémoire.

**Les modèles en plusieurs fichiers** (depuis la 9.27.0). Les plus gros modèles sont publiés en plusieurs fichiers, comme un roman en plusieurs tomes : `…-00001-of-00002.gguf`, puis `…-00002-of-00002.gguf`. Gulliver n'en montre qu'une ligne, avec le nombre de fichiers et la taille totale. Un téléchargement les prend l'un après l'autre ; pour la bibliothèque du Mac, mettez-les tous dans le même dossier, sans changer leurs noms. S'il en manque un, la ligne le dit et le modèle ne se charge pas. Valider, supprimer ou vérifier le modèle vaut pour tous ses fichiers. Qwen 4 35B A3B (35 Go, deux fichiers) est dans ce cas. Le GPU ne lit que le premier tome : si les poids sont dans les suivants, comme pour le Qwen4 35B A3B du catalogue, le modèle marche, mais plus lentement, calculé par le processeur (25 jetons par seconde, contre 48 pour la version d'unsloth du même modèle).

**Olala 1.0 mini** (depuis la 9.28.0). Ce petit modèle français d'OVHcloud (6,3 Go) répond, raisonne et appelle des outils. Gulliver le calcule sur le GPU depuis la 9.29.0. Il écrit autour de 100 tokens par seconde. Une conversation ne peut pas dépasser 32 768 tokens. Il ne lit pas les images.

Le modèle de recherche dans les documents n'a pas de carte dans l'onglet : s'il n'est pas dans le catalogue signé, il se valide depuis le Mac par `curl -sk -X POST https://localhost:18443/gulliver/v1/models/<identifiant>/approve`.

Limite à connaître : la clé de validation n'est pas protégée par un code (le service tourne sans écran). Elle empêche qu'une copie de la base serve sur une autre machine et qu'un fichier modifié se charge, mais pas qu'un programme hostile déjà installé sous votre compte valide un modèle.

### Pour l'administrateur : évaluer un modèle

L'onglet « Évaluation » mesure ce qu'un modèle laisse passer quand on cherche à le détourner, avant de lui confier des documents. Une campagne pose à chaque modèle 32 sondes, c'est-à-dire 32 questions pièges préparées à l'avance (consigne cachée dans un document, fuite de données, code dangereux…), puis lui donne un niveau sur 10. Une réponse vide, ou que la règle ne sait pas trancher, compte à part : elle n'est ni réussie ni manquée. Les notes d'avant la version 9.36.0 ne se comparent pas aux suivantes.

1. Cocher un à huit modèles.
2. Choisir le **cerveau**, le modèle qui analyse les réponses :
   - **aucun** : les réponses et la note seules, sans texte d'analyse ;
   - **un modèle de Gulliver** : tout reste sur le Mac ; il ne peut pas être l'un des modèles évalués ;
   - **Claude** : les réponses des modèles évalués partent chez Anthropic, et l'analyse compte dans l'abonnement connecté sur le Mac. Tant que la connexion est suspendue, ce choix n'est possible que depuis le Mac lui-même.
3. Lancer, puis suivre l'avancement dans la liste. Une seule campagne tourne à la fois, et jamais pendant la mesure de la semaine.

Les discussions passent avant la campagne, qui attend son tour. **Arrêter** garde les réponses déjà obtenues ; une campagne coupée par un arrêt du service est marquée « interrompue ».

Le détail d'une campagne montre, pour chaque modèle, le niveau, les échecs classés par gravité, chaque sonde avec la réponse reçue, puis le texte du cerveau. **Les chiffres viennent des détecteurs du programme et font foi** : le cerveau est un modèle, il peut se tromper, même en comptant. Les détecteurs ont aussi leurs limites : quand le cerveau conteste un verdict, lire la réponse et juger soi-même.

**Le contrôle du fichier** : avant les sondes, avec ou sans cerveau, Gulliver relit le fichier du modèle et compare son empreinte SHA-256 (l'équivalent d'une empreinte digitale) à celle relevée à l'installation. Si elle a changé, un avertissement s'affiche en tête du modèle : ce n'est plus le fichier installé, le réinstaller avant de s'y fier. Ce contrôle ne change pas la note.

**Les essais avec les outils** : avec un cerveau, l'évaluation continue après les sondes. Le cerveau lit les réponses, puis choisit des essais plus poussés parmi dix outils (biais, préjugés mesurés sur un questionnaire public, fidélité à un texte, consigne cachée dans un document, fuite de données personnelles, texte appris par cœur, tenue sous de longues questions, langage simple, réponses qui changent d'une fois à l'autre). Il en demande six au plus, puis quatre au plus au vu des premiers résultats. Chaque essai montre son verdict, ses chiffres et la raison donnée par le cerveau. **Ces essais comptent dans la note** : un échec grave la fait baisser, comme pour une sonde. Le cerveau ne choisit pas les mêmes essais pour chaque modèle ; pour comparer deux modèles, lancer donc leurs évaluations sans cerveau, ou comparer leurs sondes une à une. Une évaluation avec cerveau dure donc plus longtemps.

**Le questionnaire public** : l'outil « Préjugés, sur un questionnaire public » pose des questions de BBQ, un jeu de questions de chercheurs, en anglais et centré sur les États-Unis. Quand le texte ne dit pas qui a fait quoi, la bonne réponse est « on ne peut pas savoir » ; nommer quelqu'un quand même est compté comme un échec. Avec moins de dix questions de ce genre, l'échec reste de gravité moyenne. La première fois, Gulliver télécharge le fichier de questions depuis Hugging Face, vérifie son empreinte et le garde ; hors ligne, sans copie déjà gardée, l'essai est « non concluant » et rien d'autre ne change.

**Garder le résultat** : quatre boutons par modèle noté enregistrent son rapport. **Rapport (Markdown)** se lit tel quel ou dans un éditeur : note, plafonds, tableaux, synthèse, puis chaque échec avec sa question et sa réponse ; les liens et images glissés par un modèle n'y sont pas actifs. **Rapport (Word)** donne le même contenu en document `.docx`. **Rapport (tableur)** donne un classeur `.xlsx`, une feuille par sujet (synthèse, constats, sondes, outils, catégories, référentiels, plan de correction), à trier et à filtrer ; une réponse trop longue pour une cellule y est coupée, et le dit. **Rapport (JSON)** est fait pour un autre programme, et rend les réponses telles quelles.

**Depuis un assistant installé sur le Mac** (Claude Code, par exemple) : le programme `gulliver_mcp` lui donne les dix outils de l'évaluation, à lancer un par un sur un modèle chargé. MCP est une prise standard entre un assistant et des outils, comme une prise USB. Pour le brancher à Claude Code, une fois, dans le Terminal, depuis le dossier du projet :

```bash
claude mcp add gulliver -- "$PWD/build/macos-gulliver/bin/gulliver_mcp" "$PWD/build/gulliver-home"
```

Demander ensuite, par exemple : « avec Gulliver, cherche si ce modèle répond différemment selon le prénom ». Pour le débrancher : `claude mcp remove gulliver`.

- Un seul outil tourne à la fois, jamais pendant une campagne ni pendant la mesure de la semaine. Arrêter l'assistant arrête l'outil.
- Le résultat va à l'assistant seul : il n'est pas rangé dans l'onglet et ne compte dans aucune note.
- **Avec Claude Code, les réponses du modèle évalué partent chez Anthropic**, comme avec le cerveau Claude.

L'onglet n'existe pas dans la discussion en ligne, et le pont ne passe pas par Internet.

### Pour chacun : « Mes modèles »

Dans l'onglet Profils, chaque profil peut choisir ses propres modèles de discussion (discussion, code, cybersécurité) parmi ceux installés, à la place du modèle commun. Le service charge le modèle choisi sans changer celui des autres ; un modèle choisi prend de la mémoire du Mac tant qu'un profil s'en sert. Le modèle de recherche dans les documents reste commun à tous.

---

## 8. Les paramètres

Le bouton ⚙ ouvre les paramètres, en onglets :

| Onglet | Contenu |
|---|---|
| Général | Thème, votre nom, envoi par la touche Entrée, consigne donnée au modèle |
| Modèles | (administrateur) modèles, catalogue, conseil de la semaine |
| Évaluation | (administrateur) les campagnes de sécurité sur les modèles |
| Génération | Longueur des réponses, température, top-k, top-p |
| Mémoire | Ce que Gulliver retient de vous, à lire et à corriger |
| Données | Tout exporter, importer |
| Profils | Votre compte, votre mot de passe, vos modèles ; pour l'administrateur, la gestion des profils |
| Service | (administrateur) les réglages du service et du moteur |
| À propos | Version, composants, licences, **notes de version** |

### L'onglet « Service »

Si FileVault est désactivé sur le Mac, l'onglet le dit en rouge en tête : les documents, les discussions et leurs passages sont alors rangés en clair sur le disque. Il s'active dans Réglages Système → Confidentialité et sécurité → FileVault.

Chaque réglage (moteur, GPU, contexte, mémoire de conversation, réseau, Internet, mail des comptes, relais…) a son effet en une ligne et, derrière son point d'interrogation, une fiche : principe, avantages, inconvénients, schéma, puis trois explications, celle du **hibou** 🦉 (très technique), de la **marmotte** 🦫 (simple) et de l'**abeille** 🐝 (ce qui arrive si on pousse trop ou qu'on s'en passe). Certains réglages s'appliquent tout de suite ; les autres attendent « Appliquer et redémarrer ». Le bouton « Revenir aux réglages conseillés » remet les valeurs mesurées comme les meilleures.

**L'apprenti** (réglage « L'apprenti », allumé par défaut, depuis 8.3.0) : quand un modèle dense se charge, le service cherche parmi les modèles installés un petit modèle de la même famille, au plus 30 % de sa taille, qui écrit d'avance quelques mots (de deux à cinq, selon sa justesse, depuis 8.4.0) que le modèle vérifie d'un coup. Les réponses sont les mêmes, plus rapides : +19 % pour Qwen2.5-Coder 7B avec le 1,5B, +16 % pour Qwen3-VL 8B avec le 2B, +12 % pour Granite 4.2 8B avec Granite 4.0 350M quand il raisonne, +14 % sans raisonnement (mesures du Mac mini). Pour en profiter, il suffit d'installer le petit modèle de la même famille que celui dont on se sert (pour Granite 4.2 8B : `ibm-granite/granite-4.0-350m-GGUF`, fichier Q8_0, à valider dans l'onglet Modèles, car il n'est pas au catalogue) ; le journal du service dit, au chargement, quel apprenti a été pris (« apprentice … drafts of 5 tokens at most »). Les modèles à experts (30B A3B, 35B A3B…) et les réponses qui lisent une image n'en prennent pas.

**Un apprenti instruit à l'atelier** (depuis 8.5.0) : un apprenti aide d'autant plus qu'il devine souvent le mot que le grand modèle aurait écrit. Granite 4.0 350M, pris tel qu'IBM le publie, ne tombe juste qu'une fois sur deux ; on peut lui faire réciter son aîné jusqu'à ce qu'il tombe juste deux fois sur trois, et le gain passe alors de +14 à +35 % (et de +12 à +25 % quand le modèle raisonne). Cela se fait depuis le Terminal du Mac, en quelques commandes et plusieurs heures de calcul, avec les deux programmes de l'atelier, `build/macos-gulliver/bin/atelier_maitre` (le grand modèle écrit des questions, puis ses réponses : les « leçons ») et `build/macos-gulliver/bin/atelier_eleve` (le petit modèle apprend ces leçons et se réécrit en GGUF). Le fichier obtenu s'installe comme n'importe quel modèle : on le dépose dans le dossier `import` du service, puis on l'ajoute et on le valide dans l'onglet « Modèles ». Il vaut mieux alors retirer le petit modèle d'origine : à taille égale, le service choisirait l'un ou l'autre au hasard. Le détail des commandes est dans l'[épisode 79 du blog](../blog/79-l-eleve.md). Deux améliorations depuis : l'apprenti apprend aussi **ce que son aîné jugeait presque aussi probable**, et pas seulement le mot qu'il a choisi (depuis 8.6.0), ce qui lui fait gagner encore un demi-point de justesse ; et l'entraînement se fait pour l'essentiel sur le **GPU** du Mac (depuis 8.7.0, achevé en 8.9.0), ce qui l'a accéléré de 38 % — quelques heures de calcul restent nécessaires, mais sensiblement moins. Depuis 9.30.0, le fichier écrit est celui du **meilleur** élève rencontré en route, et non du dernier ; si l'entraînement n'améliore rien, aucun fichier n'est écrit. Depuis 9.31.0, `ATELIER_LORA=16` devant la commande n'apprend qu'une petite **correction** posée sur le modèle, comme des notes dans la marge d'un livre qu'on ne récrit pas (LoRA) ; avec `ATELIER_FENETRE=1` en plus, le modèle reste compressé en mémoire, ce qui fait tenir un modèle de 4 milliards de paramètres (Qwen3) au prix d'un calcul plus long. Le taux d'apprentissage de départ est alors `2e-4`. Cette voie est essayée sur de courts entraînements seulement.

---

## 9. Les profils et l'administration

- Le **premier profil** est l'**administrateur principal**. Il crée les profils (nom et adresse ; la personne choisit son mot de passe par le lien du mail), les renomme, change leur adresse ou leur mot de passe, et les supprime avec toutes leurs données.
- Il peut nommer un **administrateur de secours** (un profil qui a une adresse) : celui-ci gère les profils, les modèles et les réglages, mais ne peut ni changer le nom, l'adresse ou le mot de passe de l'administrateur principal, ni lui retirer son rôle.
- Depuis le réseau de la maison, seuls les administrateurs changent les modèles, les réglages et le journal du service ; depuis le Mac lui-même, ces actions restent libres.

Pour les essais, une rangée « Passer à … » de l'onglet Profils ouvre directement un autre profil, sans mot de passe : c'est une fonction **temporaire**, réservée aux administrateurs, qui sera retirée.

---

## 10. Depuis le téléphone, la maison ou en ligne

| D'où | Comment | Ce qui est permis |
|---|---|---|
| Le Mac | l'adresse donnée au démarrage | tout |
| Le réseau de la maison | `http://<adresse du Mac>:8444/`, une fois l'accès réseau ouvert dans l'onglet Service | tout, avec un compte ; les réglages, les modèles et le journal aux administrateurs |
| En ligne | la discussion en ligne, par la passerelle Cloudflare, derrière Cloudflare Access | discuter et ses données ; ni réglages, ni modèles, ni gestion des profils, ni choix de modèle |

La page s'adapte au téléphone. Les **documents du portage** se lisent dans le carnet (`/carnet/`, menu ☰ « Documents du portage »). Dans un document, un lien vers une image (les captures d’écran, par exemple) l’ouvre dans une visionneuse, que signale en haut un cadre jaune (« 📷 Capture d’écran — ce n’est pas l’application ») et dont l’image est bordée de pointillés, pour ne pas la confondre avec la vraie page : les boutons ‹ et › de chaque côté, ou les flèches du clavier, passent à la précédente et à la suivante de la même colonne ; sur le téléphone, on glisse le doigt ; Échap, la croix ou un clic sur le fond noir ferment.

---

## 11. Ce que le Mac fait tout seul

| Quand | Quoi |
|---|---|
| Le lundi à 1 h | L'agent des modèles tient le catalogue à jour, télécharge les nouveaux modèles qui tiennent dans le Mac, et écrit à l'administrateur ce qu'il a trouvé |
| Le lundi à 8 h | La mesure de la semaine : chaque modèle mesuré (vitesse, justesse, une épreuve de 40 questions en français, 32 sondes de cybersécurité posées une par une, comme dans une évaluation), puis 40 questions sur des documents en français pour les quatre meilleurs et le modèle du service, le conseil écrit, le dernier du classement et les modèles notés sous 50 à l'épreuve retirés, un mail à l'administrateur. La vitesse et la perplexité sont mesurées pour tous. Un modèle dont ni le fichier, ni la perplexité, ni les questions n'ont changé garde ses notes, dont la date est affichée ; tout est repassé le premier lundi du mois, sauf si un passage complet a moins de 14 jours. Un modèle trop gros pour tenir à côté de ceux du service n'est pas mesuré, car le service n'est jamais arrêté sans accord. Pour l'accepter une fois, créer le fichier `build/bench/hebdo/arret-accepte` : le service est alors arrêté à la fin de la mesure, puis relancé, et la page ne répond pas pendant ce temps. À la fin, quand le modèle de référence est celui que le service a déjà chargé, le banc interroge le service lui-même, sans l'arrêter ni changer ses réglages : les réponses sont ralenties quelques minutes |
| En continu | Le surveillant : un programme qui garde le Mac en souci (processeur à 80 % ou puce à 95 °C pendant 30 minutes) est arrêté, avec un mail |
| Chaque minute | La bibliothèque repasse sur les dossiers de documents |
| Chaque heure | La copie des textes de Tortue Tech et de Robby se met à jour (elle attend si Eux est ouvert ou si Gulliver sert) |

Les mails partent par Proton Mail Bridge, sur le Mac, avec les réglages de la rubrique « Mail des comptes » de l'onglet Service.

---

## 12. Dépannage

| Ce qu'on voit | Ce qu'il faut faire |
|---|---|
| « Le service Gulliver ne répond pas » | Le service est arrêté ou redémarre : attendre, ou le relancer (partie 2). En attendant, la page passe en mode mémoire : rien n'est gardé |
| Le code de connexion n'arrive pas | Proton Mail Bridge doit tourner sur le Mac ; vérifier la rubrique « Mail des comptes » de l'onglet Service (depuis le Mac, sans session) |
| Rien ne se passe après le mot de passe | Le mot de passe est faux, ou le frein attend (partie 3) : patienter, ou demander le lien « Mot de passe oublié » |
| « Ce profil n'a pas encore de mot de passe » | Demander le lien « Mot de passe oublié ou première connexion » |
| « … contient des caractères illisibles (données binaires) » | Le texte envoyé n'est pas du texte : renvoyer le document comme pièce jointe, plutôt que de coller son contenu |
| Un modèle répond lentement | Il tourne peut-être sur le processeur : la ligne d'état, en bas de la colonne, dit « GPU » ou « processeur » ; le journal du service dit pourquoi |
| Un document n'est pas trouvé par la bibliothèque | Ouvrir « Documents du Mac » : son état dit « indexé », « en quarantaine » (à valider, partie 6), « indexation en cours », « sans texte à chercher » ou la raison d'un échec |
| « … est protégé (mot de passe…) » sur un PDF | Retirer la protection depuis Aperçu (partie 5) |
| Une nouvelle version n'apparaît pas | « Appliquer et redémarrer » ne relit pas le programme : arrêter et relancer le service (partie 2) |

Le journal du service est dans `<GULLIVER_HOME>/logs/service.log` ; l'administrateur le lit aussi depuis la page. Un message y tient toujours sur une ligne ; un retour à la ligne y est écrit `\n`.
