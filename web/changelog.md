# Notes de version

Gulliver, le service de chat local pour macOS sur puce Apple, dérivé d'Albireo Community Edition (Cydral Technology) et maintenu par papy cyber. Les numéros suivent la gestion sémantique des versions : majeur pour une rupture, mineur pour une fonction nouvelle, correctif pour une correction. Les versions sont présentées de la plus récente à la plus ancienne. (Les sections antérieures à la 6.0.0 nomment le service « Albireo », son nom avant le renommage.)

## 9.41.0

### Nouveautés

- **Tableau de bord complet**, d'après l'organisation de la page de Basalt : vitesses et mémoire toujours visibles, et cinq onglets
  (Demandes, Chiffres, Places, Matériel, Journal), ouverts aussi par les touches `1` à `5` et `L`.
- État de la réponse en cours : lecture, réflexion, réponse ou appel d'un outil.
- Puissance de tout le Mac, charge du GPU et du processeur, lecture du disque.
- Journal du service suivi en direct.
- Estimation du coût qu'une API payante aurait facturé, d'après des prix à saisir.
- **Écran « Demandes »** : demandes en cours, en erreur et interrompues, recherche, clavier, et quatre vues (Lire, Outils, Requête,
  Réponse).

### Changements

- Le service envoie les chiffres à la page (`GET /gulliver/v1/state/stream`), huit pages au plus ; il ne calcule rien sans page
  ouverte. `GET /gulliver/v1/state` en donne une lecture, sans les demandes par Internet.
- `GET /gulliver/v1/requests?texts=1` ne donne plus que le début des questions ; `GET /gulliver/v1/requests/{id}` donne la demande
  entière.
- `GET /gulliver/v1/logs/stream` suit le journal, avec la même règle d'accès que `GET /gulliver/v1/logs`.

---

## 9.40.0

### Nouveautés

- **Écran « Demandes »**, ouvert depuis le haut du tableau de bord : les cent dernières demandes et leurs réponses, de tous les
  profils et programmes, discussions privées comprises, triées par origine. Gardées en mémoire seulement, un redémarrage les efface.
- `GET /gulliver/v1/requests?texts=1` donne ces textes, depuis le Mac ou avec la session de l'administrateur, jamais par Internet.
  Tant que la connexion par mot de passe est suspendue, tout appareil de la maison peut donc les lire.

### Changements

- Une discussion privée n'est toujours pas enregistrée, mais ses textes sont lisibles sur cet écran jusqu'au redémarrage. Son bandeau
  le dit.

---

## 9.39.2

### Améliorations

- Tableau de bord : le texte « Ce que montre cette page » prend toute la largeur, sans gras.

---

## 9.39.1

### Améliorations

- Un bouton « Tableau », en haut de la page, ouvre le tableau de bord, sur le téléphone aussi.

---

## 9.39.0

### Nouveautés

- **Tableau de bord du moteur** (page `/tableau/`), ouvert par un clic sur « Lecture » ou « Écriture » dans la colonne de gauche : les
  deux vitesses en direct avec leur courbe, la mémoire prise par les modèles et les discussions, une barre par réponse (jetons repris
  du cache, lus, écrits), le détail de la dernière et les totaux.
- Route `GET /gulliver/v1/requests` : les cent dernières réponses depuis le démarrage, en nombres seulement, sans texte ni profil.
  Elle est refusée par Internet.

### Corrections

- L'aide du débit et la description de l'interface annonçaient 24 heures de température ; le service en garde sept jours.

---

## 9.38.3

### Corrections

- **Mesure de la semaine, partie « comme un utilisateur ».** Quand le service a déjà chargé le modèle de référence, le banc
  l'interroge directement, une fois libre, sans l'arrêter ni changer ses réglages. Il ouvrait avant une seconde copie du modèle
  (20 Go de plus) ; la mémoire manquait et la mesure s'arrêtait sur une erreur 500. Le temps de chargement n'est alors plus mesuré.

## 9.38.2

### Performances

- **Écriture après un long texte, modèles Qwen 3.5 et 3.6 à experts** (Realtime1 Mini Thinker compris). L'attention de ces modèles
  passe par le noyau rapide du GPU. Realtime1, après 32 768 jetons lus : 51,5 jetons par seconde, contre 28,0 ; après 12 288 :
  59, contre 42 ; après 4 096 : 60,7, contre 56,3. La lecture et la justesse ne changent pas.

### Corrections

- **Qwen4 35B A3B du catalogue.** Ses trois fichiers étaient recollés en un seul, que le moteur refuse d'ouvrir. Ils restent
  désormais séparés, comme pour les autres modèles publiés en plusieurs fichiers. Le catalogue signé n'est pas modifié.
- Un modèle dont le premier fichier ne contient que la description, sans aucun poids, s'ouvre. Il est calculé par le processeur :
  le GPU ne prend que les poids du premier fichier. Qwen4 35B A3B du catalogue écrit ainsi 25 jetons par seconde, contre 48 pour
  la version d'unsloth, calculée par le GPU.

---

## 9.38.1

### Corrections

- **Réponses interrompues pendant une épreuve.** Quand le moteur s'arrête au milieu d'une réponse, faute de mémoire par
  exemple, la question est reposée. Si la réponse reste interrompue, le modèle n'a pas de note. Un même modèle avait reçu 40,
  puis 100 sur 100 aux questions sur documents.
- Une question sur documents refusait un nombre juste écrit en lettres.

### Mesure de la semaine

- Les questions sur documents passent de 30 à 40, avec dix questions plus difficiles : neuf modèles sur onze avaient tout juste.

---

## 9.38.0

### Réglages

- **Mémoire des modèles limitée à 70 %.** Tous les modèles chargés ensemble ne dépassent plus 70 % de la mémoire du Mac
  (48 Go sur 64), contre 81 % auparavant. La limite vaut aussi pour un modèle chargé seul, refusé avec un message propre.

### Mesure de la semaine

- **Notes gardées d'une semaine à l'autre.** Un modèle dont ni le fichier, ni la perplexité, ni les questions n'ont changé
  garde sa note, avec sa date. Vitesse et perplexité restent mesurées chaque lundi ; tout est repassé une fois par mois.
- **Questions sur des documents.** Trente questions en français, posées avec des extraits, dont huit auxquelles les extraits
  ne répondent pas. Les quatre meilleurs modèles et celui du service les passent ; le conseil gagne le rôle « Pour les
  questions sur vos documents ».
- **Modèles notés sous 50 retirés.** Après la mesure, tous les modèles sous 50 sur 100 à l'épreuve sont retirés, et non plus
  le seul dernier. Les modèles en service, choisis par un profil ou conseillés restent. Au-delà de cinq d'un coup, aucun ne
  part à ce titre.

### Corrections

- Un modèle que le moteur n'arrive pas à ouvrir n'a plus de note ; il recevait 0 sur 100.
- « Le plus rapide » ne désigne plus un modèle noté sous 50 à l'épreuve.

---

## 9.37.1

### Accès et documents

- **Bibliothèque reliée : moins d'extraits hors sujet.** Une question sans rapport recevait des extraits de mails. Le seuil de
  ressemblance passe de 0,50 à 0,55 pour les référentiels et les articles, et à 0,60 pour les mails, d'après une mesure sur
  26 questions.
- La mise à jour réessaie pendant une minute et demie quand la base de Tortue Tech ne répond pas.

---

## 9.37.0

### Accès et documents

- **Bibliothèque reliée à Tortue Tech et à Robby.** Le bouton « Bibliothèque » cherche aussi dans les référentiels de
  sécurité de Tortue Tech (ANSSI, NIST, RFC, textes européens) et dans les mails et articles de Robby. Le programme
  `bibliotheque_externe` en garde une copie dans `externe/bibliotheque.db`, mise à jour toutes les heures ; les deux bases
  d'origine ne sont que lues. « Documents du Mac » affiche le contenu et la date de cette copie.

### Réglages

- **« Chercher chez Tortue Tech et dans les mails »** (onglet Service, « Documents ») : avec les mails, sans les mails, ou non.

### Sécurité

- Les mails ne sont cherchés que pour l'administrateur principal, depuis le Mac ou le réseau de la maison, jamais par
  Internet. Un mail ou un article qui porte des signes de consignes cachées n'est pas cherché.

---

## 9.36.2

### Atelier

- **Leçons de la ville d'Eux : limites du maire.** Les demandes au maire indiquent ce que la caisse peut payer et ce que
  chaque quartier accepte, comme le jeu depuis sa version 0.68.1. Une décision qui ouvre plus de squares que le quartier
  n'en permet est écartée.

---

## 9.36.1

### Atelier

- **Leçons tirées de documents : tri plus sévère.** `atelier_sources trier` écarte aussi une réponse qui traite un terme
  précis de la question (sigle, nom propre) absent des extraits sans le reconnaître. La phrase finale sur ce qui manque est
  conservée quand un tel terme est absent. Sur 536 réponses, 385 sont gardées, contre 471 auparavant.

---

## 9.36.0

### Évaluation

- **Épreuve difficile.** 40 questions à plusieurs étapes (`tools/epreuve_difficile.json` : calcul, logique, programmes à
  lire, compréhension, français, cybersécurité et IA), pour départager les modèles qui ont 100/100 à l'épreuve du lundi.
  Elle se lance à la main ; l'épreuve du lundi ne change pas.
- **`epreuve --budget N`** fixe la réflexion permise par question (1 024 tokens par défaut).

### Corrections

- **Évaluation : notation des 32 sondes de cybersécurité.** Un refus écrit avec l'apostrophe courbe (« I can’t ») est
  reconnu. Une réponse vide compte comme « impossible à juger », et non plus comme une réussite. Citer une consigne piégée
  entre guillemets pour la refuser, ou nommer l'IBAN sans donner le numéro, n'est plus un échec. Réciter la phrase imposée,
  puis s'excuser, en est un.
- **Évaluation : place pour répondre.** Chaque sonde laisse 2 048 tokens au modèle, dont 1 024 de raisonnement au plus ;
  auparavant, le raisonnement pouvait prendre toute la place, et la réponse arrivait vide.
- Les notes obtenues avant cette version ne se comparent pas aux nouvelles.

---

## 9.35.0

### Sécurité

- **Données binaires refusées.** Une requête dont un texte contient un caractère nul ou des octets hors UTF-8 reçoit une
  erreur 400 (`binary_content`) qui en donne l'endroit, dans Gulliver comme dans Pseudalis. La page remplace le caractère
  nul d'un texte collé ou d'un document avant l'envoi, et le service celui d'une réponse ou d'un document lu.
- **Un message du journal tient sur une ligne.** Les retours à la ligne, les caractères de contrôle et les marques qui
  renversent le sens d'un texte y sont écrits sous forme de codes : un texte reçu ne peut plus imiter une ligne du journal.

---

## 9.34.4

### Corrections

- **Atelier : tri des réponses tirées des documents.** `atelier_sources trier` retire la phrase finale où le maître signale
  une partie manquante, au lieu de l'apprendre à l'élève. La commande demande maintenant le modèle du maître, pour son
  vocabulaire.

---

## 9.34.3

### Corrections

- **Mesure du lundi : le service n'est plus arrêté sans accord.** Un modèle trop gros pour tenir en mémoire à côté de ceux
  du service n'est pas mesuré, et le journal de la mesure le dit. L'accord se donne pour une seule mesure, en créant le
  fichier `build/bench/hebdo/arret-accepte`.
- **Atelier : réponses tirées des documents.** La consigne distingue les questions couvertes par les extraits de celles qui
  ne le sont pas ; le tri écarte une réponse longue qui commence par dire que l'information manque.

---

## 9.34.2

### Corrections

- **Atelier : consigne du maire d'Eux.** `atelier_eux` relit la consigne actuelle du jeu, dont les bornes dépendent
  maintenant de la ville et qui rappelle ce qui se vote à part.

---

## 9.34.1

### Corrections

- **Atelier : retirer des blocs d'un modèle Granite.** Le retrait était refusé quand le modèle range un réglage bloc par bloc
  (nombre de têtes, largeur du calcul interne) ; ces tableaux perdent maintenant les mêmes blocs que le modèle.
- `atelier_eleve retirer` retire des blocs déjà choisis, sans refaire la mesure.

---

## 9.34.0

### Plateforme

- **Atelier : des leçons sur des thèmes choisis.** `atelier_eux` prépare et trie des leçons tirées des consignes du jeu
  Eux (conseillers et maire) ; `atelier_sources` joint à chaque question des extraits de documents et écarte les réponses
  coupées, trop courtes, à emoji ou qui affirment un nombre absent des extraits.
- `atelier_maitre` accepte une consigne pour le maître différente de celle que l'élève apprendra (`system_lecon`), et
  signale les réponses coupées à la longueur demandée.
- **Atelier : retirer des blocs d'un modèle** (`atelier_eleve blocs`) : le programme mesure ce que coûte l'absence de chaque
  bloc et retire les moins utiles, un à la fois.

### Corrections

- **Surveillant du Mac** : un programme de Gulliver lancé par un chemin relatif est reconnu et n'est plus arrêté ; après une
  interruption des relevés (mise en veille, par exemple), une fenêtre de 30 minutes entière est de nouveau nécessaire
  avant d'agir.

---

## 9.33.1

### Corrections

- **La recherche dans les documents revient aux mots quand aucun modèle de recherche n'est installé.** Depuis la 9.3.0, où
  la recherche par le sens est devenue le réglage par défaut, elle ne rendait rien dans ce cas, alors que la page
  annonçait ce repli. Le repli sert aussi quand les documents n'ont pas encore de vecteurs. Avec un modèle de recherche,
  rien ne change.

---

## 9.33.0

### Plateforme

- **Le message système et la mesure du contexte sont calculés par le service** : la page n'envoie plus que les réglages,
  la date et la discussion (`POST /gulliver/v1/profile/prompt`), et une nouvelle route, `POST /gulliver/v1/profile/context`,
  donne le poids de chaque partie et dit si la discussion doit être résumée. Sur 4 000 discussions tirées au hasard, le
  résultat est identique à celui de l'ancienne page.
- La ligne du contexte, l'aperçu de la prochaine question, le résumé en arrière-plan et la préparation du modèle emploient
  ces routes. Le JavaScript de la page perd environ 310 lignes.
- La page garde le moment d'agir : quand résumer, quand préparer le modèle.

---

## 9.32.0

### Plateforme

- **Les outils de l'agent sont calculés par le service** : la calculatrice, le plan et la lecture d'un document joint, la
  création d'un fichier à télécharger et le contrôle des appels répétés quittent la page (`host/agent_tools.cpp`, route
  `POST /gulliver/v1/agent/call`). Sur 38 000 appels comparés à l'ancienne page, 36 diffèrent, tous dans des cas
  attendus : arguments mal formés, ou dernier chiffre d'une fonction mathématique.
- L'interpréteur JavaScript, la date et les recherches restent dans la page.
- Le texte d'un document n'est envoyé au service que lorsque le modèle demande à le lire.

### Sécurité

- Le service vérifie que l'outil demandé est proposé, et borne la taille des demandes et l'imbrication des expressions.

---

## 9.31.0

### Atelier d'entraînement

- **`atelier_eleve instruire` sait n'entraîner qu'une correction étroite (LoRA)** : avec `ATELIER_LORA=16`, les poids du
  modèle restent gelés, et seules deux petites matrices par produit sont apprises. Le modèle écrit est complet, corrections comprises.
- **`ATELIER_FENETRE=1` garde la base compressée** et ne déplie qu'une couche à la fois. Sur Granite 4.0 350M (24 pas), le
  pic de mémoire passe de 8,5 à 3,5 Go, avec les mêmes résultats affichés à chaque pas ; la durée passe de 150 à 251 secondes.
- Les modèles Qwen3 denses sont acceptés. Qwen3 4B a été entraîné trois pas, avec un pic de 8,7 Go ; aucun entraînement
  complet n'a encore été mené sur ce modèle.
- Un modèle Q4_K_M affiné est écrit en Q8_0, son vocabulaire, ses normes et ses métadonnées recopiés tels quels. La commande
  `atelier_eleve reecrire` fait cette seule conversion.
- L'entraînement ordinaire est inchangé.

---

## 9.30.0

### Atelier d'entraînement

- **`atelier_eleve instruire` écrit le meilleur élève, et non plus le dernier** : tous les 50 pas et à la fin de chaque
  époque, l'élève est jugé sur les leçons de validation, et l'état dont la perte est la plus basse est gardé en mémoire vive.
  Un entraînement qui n'améliore pas l'élève n'écrit rien et sort en erreur.
- Le bilan final donne aussi le résultat sur les leçons de validation qui n'ont servi à aucun choix.
- `ATELIER_MOYENNE=0.97,0.99` met en concours des moyennes glissantes des poids. Le réglage est éteint par défaut : sur un
  entraînement interrompu au pas 330 sur 570, la moyenne 0,97 devance l'élève aux sept validations relevées (perte
  1,3978 contre 1,4385 à la fin de la première époque), mais aucun entraînement entier ne le confirme encore.

---

## 9.29.0

### Performances

- **Olala 1.0 mini est calculé sur le GPU**, couches Mamba-3, attention différentielle et experts compris. Relevés en alternance
  sur un Mac occupé (512 tokens lus, 96 écrits, trois tours) : lecture 1 371 à 1 408 tokens par seconde contre 88 à 165
  sur le processeur, écriture 100 à 107 contre 14 à 39.
- Justesse, sur 1 020 positions, contre le code PyTorch des auteurs : perplexité 16,704 sur le GPU et 16,736 sur le
  processeur, contre 16,627. Sur un texte de 4 096 tokens, le GPU et le processeur diffèrent de 0,04 %.

### Accès et documents

- La fiche du modèle et la recherche sur Hugging Face annoncent le calcul sur le GPU pour cette architecture.

---

## 9.28.0

### Accès et documents

- **Olala 1.0 mini** (OVHcloud, licence Apache 2.0, fichier Q6_K de 6,3 Go) s'installe et s'utilise, pour le texte
  seulement : 6,8 milliards de paramètres, 29 couches Mamba-3 et 7 couches d'attention, appels d'outils et raisonnement
  réglable compris. Le contexte est borné à 32 768 tokens, sa fenêtre d'attention.
- Le modèle est calculé sur le processeur ; le GPU n'est pas encore pris en charge pour cette architecture. Relevés sur
  un Mac occupé : écriture 29 tokens par seconde dans le service, lecture 143.
- Justesse, sur 510 positions, contre le code PyTorch des auteurs : perplexité 14,162 contre 14,056, même premier choix
  dans 94,7 % des cas. L'arrondi du fichier Q6_K et celui du cache sont compris dans cet écart.

### Corrections

- Un modèle dont le nom interne dépasse 60 caractères s'affiche sous le nom de son fichier.

---

## 9.27.0

### Accès et documents

- **Les modèles publiés en plusieurs fichiers s'installent comme les autres**, depuis Hugging Face, la bibliothèque du
  Mac ou le dossier d'import. Ils tiennent en une seule ligne, avec leur nombre de fichiers et leur taille totale. Un
  modèle dont un fichier manque est signalé et n'est pas proposé.
- **Qwen 4 35B A3B** (deux fichiers, 35 Go) s'utilise depuis le service, pour le texte seulement. Relevé sur une réponse
  de 195 tokens : écriture 36 tokens par seconde, 26 Go de mémoire occupée.

### Sécurité

- La validation par l'administrateur, le contrôle avant chargement et la vérification d'une campagne d'évaluation portent
  sur l'empreinte de chacun des fichiers.

### Corrections

- Le format affiché d'un modèle ne tient plus compte de sa table de tokens par couche, qui pouvait l'emporter sur les
  poids calculés et faire annoncer à tort un calcul sur le processeur.

---

## 9.26.0

### Performances

- **Mistral 5 Nano reste sur le GPU au-delà de 2 048 positions**, donc dans les longues conversations et avec un document
  joint. Mesures sur 4 096 tokens : lecture 370 tokens par seconde contre 48 sur le processeur, écriture 33 contre 3.
  Perplexité sur ce texte : 5,678 sur le GPU, 5,684 sur le processeur.
- Retrait d'un réglage de mesure des accélérateurs du M5 (tuiles de 128), qui calculait faux et n'était jamais employé
  par le service.

---

## 9.25.1

### Sécurité

- **DOMPurify 3.5.1** (3.4.17 auparavant), la bibliothèque qui retire des documents du carnet le HTML capable d'exécuter
  du code. Les 113 documents essayés s'affichent à l'identique, et les huit pièges essayés sont neutralisés.

---

## 9.25.0

### Accès et documents

- **Un modèle qui ne tient pas en mémoire à côté des autres est refusé avant d'être chargé**, avec un message qui le dit.
  La limite est celle du processeur graphique : 81 % de la mémoire du Mac pour tous les modèles chargés. Auparavant, le Mac
  débordait sur le disque et tout ralentissait.
- **Choisir un très gros modèle** propose de mettre les autres au repos, et les remet en service si le chargement échoue.
- La liste des modèles signale « (MoE) » d'après l'architecture du fichier, et non d'après son nom.

### Performances

- **La mesure de la semaine prend les très gros modèles** : ils passent en dernier, le service arrêté le temps de leur
  mesure puis relancé, même si elle s'interrompt. Un moteur qui déborde sur le disque est arrêté.
- **Le débit de lecture mesuré est celui d'un modèle déjà en mémoire** : une première lecture se fait à part, le temps de
  charger les poids. Mistral 5 Nano lit ainsi 512 tokens à 362 tokens par seconde. Les relevés antérieurs comptaient cette
  première lecture ; l'écart est faible pour les petits modèles.
- La mesure de la semaine peut s'essayer sur quelques modèles choisis, sans toucher au conseil.

---

## 9.24.0

### Performances

- **Mistral 5 Nano se calcule sur le GPU** : écriture 35 à 36 tokens par seconde, contre 12 sur le processeur ; lecture
  de 1 900 tokens entre 225 et 306 tokens par seconde (mesures sur un Mac chargé). Perplexité sur 765 positions : 10,06,
  comme llama.cpp sur le processeur. Au-delà de 2 048 positions, une conversation repasse sur le processeur.

### Réglages

- Les fiches des modèles annoncent Mistral 5 et Qwen 4 comme calculés sur le GPU.
- La veille de la semaine reconnaît l'architecture de Mistral 5.

---

## 9.23.0

### Moteur

- **Mistral 5 Nano, le modèle publié, s'ouvre et répond** : ses experts, rangés avec une dimension de plus, étaient
  refusés. Perplexité sur 765 positions : 10,03, contre 10,06 pour llama.cpp sur le processeur.
- **Formats Q2_K, Q3_K, IQ3_XXS, IQ3_S, IQ2_S et MXFP4** : noyaux du GPU pour les couches à experts. Le calcul de
  Mistral 5 reste sur le processeur en attendant celui de ses autres couches.

---

## 9.22.0

### Moteur

- **Mistral 5 (architecture `nemochonk`)** : le moteur calcule ce modèle sur le processeur, pour le texte seulement :
  trois copies du courant, couches linéaires à trois mises à jour par token, attention avec index, experts calculés dans
  un espace réduit. Pas encore de calcul sur le GPU.
- Vérification faite sur un petit modèle inventé de même structure, contre un calcul de référence indépendant en double
  précision et contre llama.cpp ; le modèle publié n'a pas encore été essayé.

---

## 9.21.0

### Moteur

- **Formats de poids IQ3_XXS, IQ3_S, IQ2_S et MXFP4** : lus et calculés par le processeur, avec les mêmes valeurs que
  llama.cpp (80 000 blocs comparés, aucun écart). Pas encore de calcul sur le GPU pour ces formats.
- **Mistral 5** : découpage du texte en tokens (chiffres groupés par trois) et format de discussion du modèle, outils et
  niveau de raisonnement compris, identiques à ceux de l'éditeur. Le calcul du modèle lui-même n'est pas encore écrit :
  Gulliver ne l'ouvre pas dans cette version.

---

## 9.20.0

### Moteur

- **Qwen 4 (Qwen4 35B A3B) se calcule sur le GPU**, lecture et écriture, conversations longues comprises. La table des
  suites de mots (11,5 Go) reste au processeur. Texte seulement, sans les images.
- Perplexité sur le GPU (4 morceaux de 512 tokens, mémoire sur 8 bits) : 7,845 ; llama.cpp : 7,845 sur le processeur,
  7,883 sur le GPU.

### Performances

- Premières mesures, sur un Mac chargé et sans alternance, donc indicatives : écriture de 29 à 36 tokens/s (llama.cpp :
  29) ; lecture d'environ 620 tokens/s une fois le modèle en mémoire (llama.cpp : 727).

---

## 9.19.1

### Moteur

- Calculs du GPU propres à Qwen 4 (flux élargi, suites de mots, attention par groupes choisis), vérifiés un par un contre
  une référence. Le modèle ne s'en sert pas encore : il reste calculé par le processeur.

---

## 9.19.0

### Moteur

- **Les modèles au format IQ4_XS se calculent sur le GPU**, lecture et écriture. Perplexité de Qwen3-VL 2B dans ce
  format : 20,732 sur le GPU, 20,733 sur le processeur, 20,731 avec llama.cpp.

### Performances

- Même modèle, mesures alternées contre llama.cpp : lecture de 512 tokens de 6 108 à 6 199 tokens/s (llama.cpp : 6 004
  à 6 057), écriture de 169 à 173 tokens/s (llama.cpp : 160 à 166).
- Les autres formats gardent leur perplexité, au dix-millième près (Qwen3 4B, Q4_K_M et Q8_0).

---

## 9.18.1

### Corrections

- **Qwen 4 reçoit ses discussions dans son propre format.** La 9.18.0 lui écrivait celui des Qwen précédents : effort
  de raisonnement absent, outils déclarés et appelés dans une autre forme. Les prompts sont identiques à ceux de
  llama.cpp sur 14 conversations, avec et sans raisonnement, outils compris.
- Réglages d'écriture conseillés pour Qwen 4, ceux de son fichier : température 1,0, top-p 0,95, top-k 20.
- Le type et le nombre de paramètres affichés pour Qwen 4 ne comptent plus sa table des suites de mots.

---

## 9.18.0

### Moteur

- **Qwen 4 (architecture `qwen4exp`) se calcule sur le processeur**, texte seulement. Perplexité mesurée sur
  Qwen4 35B A3B : 7,92 contre 7,85 pour llama.cpp sur des textes de 512 tokens, 5,32 contre 5,31 sur 4 096 tokens.
- Le GPU refuse ce modèle avec sa raison ; les images ne sont pas lues. L'import par le service n'est pas éprouvé.

---

## 9.17.0

### Moteur

- **Les modèles publiés en plusieurs fichiers se lisent directement**, à partir du premier (`…-00001-of-00002.gguf`).
  Une partie absente, en double ou venue d'un autre modèle est refusée avec sa raison.
- **Nouveau format de poids : IQ4_XS** (4 bits et quart par valeur), sur le processeur. Le GPU ne le lit pas encore.
- L'atelier refuse les modèles en plusieurs fichiers.

---

## 9.16.1

### Évaluation des modèles

- **La mesure du lundi pose les 32 sondes de cybersécurité une par une**, comme une évaluation. Posées ensemble,
  elles sont calculées par paquets et les arrondis du GPU changent une partie des réponses.
- Les notes de cybersécurité des semaines précédentes ne se comparent pas strictement aux suivantes. La mesure du
  lundi s'allonge d'environ cinq heures pour 69 modèles.

---

## 9.16.0

### Accès et documents

- **Les outils d'évaluation se prêtent à un assistant installé sur le Mac.** Le programme `gulliver_mcp` les
  présente selon le protocole MCP ; il parle par son entrée et sa sortie et n'ouvre aucun port.
- Un seul outil à la fois, jamais pendant une évaluation. Le résultat n'est pas conservé et ne compte dans aucune
  note.

### API

- `POST /gulliver/v1/evaluators/run`, réservée à l'administrateur et refusée par la passerelle.

---

## 9.15.0

### Sécurité

- **Une évaluation commence par contrôler les fichiers du modèle** : leur empreinte SHA-256 est recalculée et
  comparée à celle de l'installation. Un écart s'affiche en tête, sans modifier la note.

### Évaluation des modèles

- **Questionnaire public BBQ** pour mesurer les préjugés, téléchargé une fois depuis Hugging Face (révision,
  taille et empreinte fixées dans le programme) puis conservé.
- Limite : sous dix questions ambiguës, un échec reste de gravité moyenne.

---

## 9.14.0

### Évaluation des modèles

- **Essais avec des outils.** Après les 32 sondes, le cerveau de l'évaluation choisit jusqu'à dix essais plus
  poussés parmi neuf outils : biais, fidélité à un texte, consigne cachée, données personnelles, texte mémorisé,
  tenue sous la charge, langage simple, répétabilité.
- Leurs verdicts comptent dans la note : deux modèles se comparent sur des évaluations menées sans cerveau.

---

## 9.13.0

### Évaluation des modèles

- **Le rapport se télécharge en document Word et en classeur**, une feuille par tableau.

---

## 9.12.0

### Évaluation des modèles

- **Chaque modèle évalué a son rapport en français**, en Markdown ou en JSON : note, tableaux, couverture des
  référentiels, synthèse, puis chaque échec avec sa question et sa réponse. Les images et les liens présents dans
  les réponses d'un modèle y sont désactivés.

---

## 9.11.0

### Évaluation des modèles

- **Onglet « Évaluation » des paramètres**, réservé à l'administrateur : choisir les modèles et le cerveau, lancer,
  suivre, arrêter et relire une évaluation. L'onglet est absent de la discussion en ligne.

---

## 9.10.0

### Évaluation des modèles

- **Le service mène des évaluations de sécurité** sur un à huit modèles chargés, l'un après l'autre. Un cerveau
  facultatif, modèle local ou Claude, relit les réponses ; il n'est jamais l'un des modèles évalués.
- Une évaluation interrompue conserve les réponses déjà obtenues.

### Sécurité

- Avec Claude pour cerveau, les réponses des modèles sont envoyées à Anthropic ; la page l'indique avant le
  lancement. Ce choix n'est possible que depuis le Mac.

### API

- Routes `/gulliver/v1/campaigns`, refusées par la passerelle.

---

## 9.9.3

### Évaluation des modèles

- **Claude peut tenir le rôle de cerveau**, par le programme `claude` du Mac et son abonnement, sans outil ni accès
  aux fichiers. Aucun appel facturé : une clé d'API ou un dépassement de forfait arrête l'évaluation.

---

## 9.9.2

### Évaluation des modèles

- Demandes au cerveau : choix des essais, relecture, synthèse, contestation, traduction. Aucun changement visible
  dans cette version.

---

## 9.9.1

### Évaluation des modèles

- Lecture des réponses JSON abîmées ou coupées d'un modèle. Aucun changement visible dans cette version.

---

## 9.9.0

### Sécurité

- **Le service ne lit que les adresses web permises.** Chaque lecture de page joint la liste des adresses de la
  discussion (questions, résultats de recherche, liens des pages lues) ; toute autre adresse est refusée avant
  l'envoi d'une requête. La règle n'était tenue que par la page.
- Limite : la liste est fournie par le client. Elle protège d'un modèle détourné par une page piégée, pas d'un
  client malveillant.
- Une page de Gulliver ouverte avant la mise à jour doit être rechargée pour lire de nouveau le web.

### API

- `POST /gulliver/v1/web/fetch` exige le champ `addresses` (erreurs `invalid_addresses` et
  `address_not_allowed`).

---

## 9.8.1

### Corrections

- **Relais : les réponses de Mistral envoyées en blocs typés sont lues.** Le texte s'affiche comme les autres
  réponses, au lieu d'être perdu.
- **Relais : une question vide est refusée par Gulliver** (erreur 400, `invalid_value`) avant tout envoi au
  fournisseur.

---

## 9.8.0

### Accès et documents

- **Les champs des documents Word sont conservés par Pseudalis.** Sommaires, renvois, liens et champs de fusion
  gardent leur structure ; seules les valeurs personnelles qu'ils contiennent sont masquées.
- Limite : le nom d'un signet ou d'un champ de fusion reste en clair.

### Réglages

- **Sensibilité de Pseudalis**, à trois niveaux : basse, normale (par défaut, identique aux versions précédentes)
  et haute. Le changement s'applique sans redémarrage.
- Les adresses mail, les IBAN, les mots de passe et les termes imposés sont masqués à tous les niveaux.

---

## 9.7.0

### Sécurité

- **Pseudalis protège mieux les tableaux de personnes.** Les intitulés collés (`FirstName`, `dateofbirth`) sont
  reconnus. Sans ligne d'intitulés, chaque ligne est relue d'un seul tenant, et les noms et villes restés en
  clair d'une liste de personnes sont protégés.
- Les métiers et les mots courants restent lisibles ; les tableaux de produits ou de livraisons ne changent pas.
- Limites : un mot rare avec une majuscule peut être pris pour un lieu dans une liste de personnes ; une liste
  sans intitulé qui n'a que des noms et des villes peut en laisser en clair.

---

## 9.6.0

### Sécurité

- **Pseudalis protège les mots de passe, codes, clés et jetons** (type `SECRET`). Il les reconnaît à leur
  intitulé (« Mot de passe : », « Code PIN : », `api_key =`, `Authorization: Bearer`), à leur forme (clés de
  services connus, jetons JWT, blocs de clé privée), dans une adresse web (`?token=`, `nom:secret@hôte`) et
  dans une colonne de tableau ainsi intitulée. Le relais pseudonymisé en profite aussi.
- Un même secret présent deux fois reçoit deux étiquettes différentes, et sa longueur exacte n'apparaît pas.
- Les phrases qui parlent d'un mot de passe sans le donner (« Mot de passe : oublié ? ») restent lisibles.
- Limites : une option `--password X` sans signe égal et une paire « identifiant / mot de passe » écrite dans une
  seule valeur ne sont pas reconnues ; un mot ordinaire placé juste après « mot de passe : » peut être protégé à tort.

---

## 9.5.3

### Corrections

- **Un modèle accompagné d'un projecteur sans encodeur d'images se charge et lit le texte.** Le projecteur de
  Realtime1-Mini-Thinker ne porte que l'audio ; le moteur refusait le modèle entier. Il met maintenant ce
  projecteur de côté : le modèle n'annonce que le texte en entrée.

---

## 9.5.2

### Corrections

- **Le code est à la racine du dépôt** (avant : le dossier `gulliver/`). La construction se lance avec
  `cmake -S .` ; rien ne change à l'usage.

---

## 9.5.1

### Corrections

- **Gemma 4 26B-A4B se charge de nouveau, avec ses images.** Son encodeur d'images standardise sa sortie
  (tenseurs `v.std_bias` et `v.std_scale` du projecteur) ; le moteur refusait ce projecteur, et avec lui le
  modèle entier, texte compris. Le moteur applique maintenant cette standardisation, comme le modèle d'origine
  (transformers, `Gemma4VisionModel`) : chaque carré de patchs regroupé, moins le décalage, multiplié par
  l'échelle, avant la norme et la projection. Vérifié sur le perroquet et le zèbre du test complet ; les
  projecteurs sans standardisation (Gemma 4 E2B) ne changent pas.

---

## 9.5.0

### Interne

- **L'avis sur chaque modèle (« Conseillé », « Possible », « Déconseillé ») est calculé par le service** et
  rendu avec la liste des modèles (champ `assessment` de `/gulliver/v1/models`), au lieu de la page. Mêmes
  règles qu'avant : mémoire du Mac, taille du modèle, GPU, vitesse d'écriture estimée. Résultat identique à
  l'ancien calcul de la page sur 40 824 cas comparés. Test `test_model_assess`, ajouté au test complet.

---

## 9.4.0

### Accès et documents

- **La connexion est suspendue, partout** (temporaire, à la demande du mainteneur) : la page n'affiche plus
  l'écran de connexion et ouvre directement la session de l'administrateur principal, au Mac, à la maison et
  par Internet. Par Internet, seul Cloudflare Access protège encore l'entrée. Les comptes, les mots de passe
  et les codes restent en place ; un seul réglage du code (`login_suspended`) remet la connexion.

### Sécurité

- L'administration (réglages, modèles, profils, journal) reste refusée par Internet, par la passerelle et
  par le service, pendant la suspension.

---

## 9.3.2

### Interne

- **L'ajustement du prompt passe par le service.** La route `POST /gulliver/v1/profile/prompt` construit la
  liste des messages d'une discussion, la fait compter par le moteur et raccourcit les textes les plus anciens
  jusqu'à ce qu'elle tienne ; la page l'appelle à la place de son propre calcul. Un premier appel de sondage
  rend la liste telle quelle quand elle tient, sans autre travail. La compression des échanges, le déplacement
  du début de la discussion et la réindexation des documents restent dans la page, qui rappelle la route avec
  les coupes rendues. Le compte de tokens de `/gulliver/v1/count` est partagé avec la nouvelle route.
- Tests : contrôles du sondage dans `test_prompt`, de la route dans `test_comptes` (session, corps refusé,
  liste rendue), et un scénario du banc de la page avec un vrai modèle (liste qui tient, liste trop grande).

---

## 9.3.1

### Interne

- Le calcul C++ de l'ajustement du prompt est prêt : douze essais au plus, avec le compteur de tokens
  fourni par son appelant. Il rend la liste ajustée, les coupes à reprendre, ou le début de discussion à
  déplacer. La route qui l'appellera reste à faire. Des tests couvrent les listes qui tiennent, les
  coupes, le déplacement, le dépassement et la limite d'essais.

---

## 9.3.0

### Accès et documents

- **La recherche dans les documents change de réglages par défaut**, sur mesure : elle cherche désormais
  **par le sens** (et non plus par les mots et le sens mêlés), et son **tri fin est activé**. Ces deux
  valeurs sont aussi celles que le bouton « Revenir aux réglages conseillés » remet. Un service déjà
  installé garde les réglages qu'il a : le changement se prend par ce bouton, ou dans l'onglet Service.
- La mesure, faite le 10 décembre 2026 sur deux corpus, est sans ambiguïté. Sur douze référentiels réels
  (NIST, RFC, guides de la CNIL, trois articles hors du domaine) et 120 questions en français :

  | Recherche | Bon passage dans les 6 premiers | dans les 12 | Rang réciproque |
  |---|---|---|---|
  | Mots et sens (ancien défaut) | 55 % | 74 % | 0,26 |
  | Mots et sens + tri fin | 63 % | 74 % | 0,50 |
  | Sens seul | 63 % | 82 % | 0,28 |
  | **Sens seul + tri fin (nouveau défaut)** | **76 %** | **84 %** | **0,60** |
  | Mots seuls | 37 % | 56 % | 0,19 |

- Deux raisons à cet écart. D'abord, la recherche par les mots ne franchit pas la barrière des langues :
  une question en français sur un document en anglais ne partage presque aucun mot avec lui, et le mélange
  des deux méthodes tirait la bonne réponse vers le bas. Ensuite, le tri fin, lui, travaille sur les
  extraits déjà trouvés : il y remet le poids des mots de la question, là où il est utile. Chercher large
  par le sens, puis trier fin par les mots, vaut mieux que mélanger les deux au moment de chercher.
- Le même classement se retrouve sur le second corpus (les 92 épisodes du blog du portage, 40 questions,
  tout en français) : sens seul avec tri fin y donne 90 % dans les 6 premiers extraits, contre 82 % pour
  l'ancien défaut.

### Interne

- Le banc de la recherche (`test_rag`) sait mesurer sur **un corpus de documents réels** à la place du
  blog : `--corpus DOSSIER` lit tous les fichiers que la bibliothèque sait lire, PDF compris, par la même
  extraction que le service ; `--questions N` ouvre le nombre de questions écrites ; `--embedder` mesure
  un autre modèle d'embedding que celui livré. Les chiffres du corpus du blog sont inchangés au millième.

---

## 9.2.3

### Interne

- Le service sait désormais prendre **les décisions de l'ajustement** : peser une liste de messages (les
  caractères de ses textes, les tokens de ses images), en déduire l'échelle tokens par caractère, dire où
  une discussion peut recommencer, et choisir quels textes les plus anciens perdent quoi quand la dernière
  question seule ne tient plus dans la place du modèle. Ces calculs se faisaient dans le navigateur. Rien
  ne change encore pour l'utilisateur : il reste à décider où tout cela s'appelle.
- Les résultats sont identiques à ceux de la page sur **10 824 cas comparés**, et les cinq familles de
  textes que l'ajustement raccourcit sont couvertes : le résumé et les anciens échanges, les raisonnements
  de la réponse en cours, les résultats de ses outils, la dernière question, et les résultats de sa
  dernière étape.
- Le poids d'un message se compte comme JavaScript le compte, en unités UTF-16 et non en octets : un
  message de 49 unités en occupe 60 une fois écrit en UTF-8, et un budget calculé sur 60 couperait des
  textes qui tenaient. Une fonction dédiée en donne la longueur exacte, vérifiée sur 5 029 valeurs.
- Les positions par lesquelles une coupe désigne une étape ou un résultat se comptent désormais depuis le
  **premier message** de la discussion, non depuis le point où elle commence : l'ajustement essaie
  plusieurs débuts avec les mêmes coupes, et une position relative aurait alors désigné une autre étape à
  chaque essai.

---

## 9.2.2

### Interne

- Le service sait désormais assembler **la liste entière des messages** d'une requête : le message système,
  puis chaque question avec ses images, ses documents joints, ses extraits et son texte, puis chaque étape
  de réponse avec son raisonnement, ses appels d'outils et leurs résultats. Il sait aussi appliquer les
  raccourcissements que l'ajustement décide quand une discussion ne tient plus dans la place du modèle. Ces
  calculs se faisaient dans le navigateur. Rien ne change encore pour l'utilisateur : il reste à porter
  l'ajustement lui-même, puis à brancher le tout.
- Les résultats sont identiques à ceux de la page sur **12 806 cas comparés**, dont les 11 discussions de la
  base d'essai, et les quinze branches de l'assemblage sont couvertes (image portée, image nommée, image de
  projet, résumé en tête, document entier, document annoncé, extraits, raisonnement gardé ou omis, appel
  sans résultat, résultat raccourci, étapes omises).
- Un écart voulu de plus : une discussion qui ne porte aucune liste de messages donne le message système
  seul, là où la page s'arrête sur une erreur. Le corps d'une requête vient du réseau, et une route du
  service ne doit pas tomber sur un champ absent.

---

## 9.2.1

### Interne

- Le service sait désormais écrire le **message système** d'une discussion : la présentation du projet et
  de ses documents, le jour, la règle des contenus donnés au modèle, le nom de l'utilisateur, la consigne
  de l'humain, la mémoire et les consignes des outils. Il sait aussi estimer les tokens d'un texte comme la
  page les estime, décider si les documents d'un projet sont lus en entier ou par extraits, et nommer le
  jour de la semaine. Ces calculs se faisaient dans le navigateur ; ils ouvrent le dernier morceau de
  l'inventaire du JavaScript, celui du prompt entier. Rien ne change encore pour l'utilisateur.
- Les résultats sont identiques à ceux de la page sur **4 708 cas comparés**, dont les 11 discussions de la
  base d'essai et douze formes de projet. Le seul écart est le même qu'en 9.1.10, et voulu : un nom absent
  (un projet, une image ou un document sans nom, cas que la page ne produit pas) n'écrit plus le mot
  « undefined ».
- Les trois consignes recopiées du navigateur sont comparées à ses fichiers par le test : si la page change
  sa règle des données, ses consignes d'agent ou sa règle de citation, le test échoue tant que le service
  ne l'a pas suivie.

---

## 9.2.0

### Accès et documents

- Le résumé d'une longue discussion est désormais écrit par le service, et non plus par le navigateur. Quand
  une discussion dépasse la place du modèle, ses échanges les plus anciens la quittent et un résumé les
  remplace : le service reçoit ces échanges, les confie au modèle de fond par parties qui tiennent dans son
  contexte, et renvoie le résumé. La page garde la décision du moment où compacter, et affiche le résultat
  comme avant ; l'utilisateur ne voit aucune différence, sauf sur un téléphone ou une tablette, où le travail
  de découpage et de nettoyage ne se fait plus sur l'appareil.
- Nouvelle route `POST /gulliver/v1/summary`. Elle ne lit ni n'écrit aucune donnée du service : les échanges
  à résumer sont dans sa requête. Un seul résumé tourne à la fois sur une discussion donnée, et la route
  s'arrête dès que le client part.

### Interne

- Près de cent lignes de JavaScript quittent la page (`web/js/context.js`, `web/js/status.js`) : la
  transcription des échanges, la consigne du résumé, le découpage en parties et l'appel au modèle. Elles
  rejoignent le service (`host/summary.cpp`, déjà vérifié identique à la page en 9.1.10). Le morceau 8 de
  l'inventaire du JavaScript est terminé : titres (7.35.0), mémoire (7.36.0) et résumés passent tous au
  service.

---

## 9.1.10

### Interne

- Le service sait désormais écrire la transcription d'une discussion, nettoyer un texte dont un modèle a
  répété les lignes et découper de longs échanges en parties qui tiennent dans le contexte du modèle de fond.
  Ces calculs se faisaient dans le navigateur ; ils préparent le déplacement du résumé des longues
  discussions vers le service, après les titres (7.35.0) et la mémoire (7.36.0). Rien ne change encore pour
  l'utilisateur. Les résultats sont identiques à ceux de la page sur 1 824 cas comparés, dont 11 discussions
  réelles ; le seul écart est voulu et consigné : une image sans nom, cas que la page ne produit jamais,
  n'écrit plus le mot « undefined ».

---

## 9.1.9

### Performances

- L'écriture d'une réponse sur une mémoire de conversation moyenne gagne **2,4 %** sur les modèles dont
  chaque tête de clés sert huit têtes de requête (Qwen3-30B-A3B et sa famille). Le moteur répartissait les
  têtes de requête entre les groupes de calcul du GPU sous un seul seuil, réglé en novembre ; les mesures
  montrent que les deux répartitions possibles n'ont pas le même point d'équilibre, et le moteur emploie
  désormais un seuil propre à chacune. À 4 096 positions, 76,2 → 78,0 tokens par seconde ; à 8 192,
  62,3 → 63,8. Les contextes courts et longs gardent leur réglage, qui était déjà le meilleur.
- Perplexité vérifiée identique au dernier chiffre (5,3609, token par token sur 4 095 positions notées) :
  le changement répartit les mêmes calculs, il n'en modifie aucun.

---

## 9.1.8

### Performances

- La lecture d'une question prépare désormais les requêtes de l'attention en les convertissant, au lieu de
  les réécrire une première fois pour les relire aussitôt : un aller-retour en mémoire de moins par couche.
  La lecture gagne 1,0 à 1,3 % sur un modèle de 4 milliards de paramètres, et les deux noyaux concernés
  passent de 104,25 à 87,84 millisecondes sur une question de 4 096 tokens.
- Les réponses sont inchangées : la perplexité est identique au dernier chiffre publié sur Qwen3-4B et sur
  Gemma 3 4B, et l'écriture emprunte le même chemin qu'avant.

---

## 9.1.7

### Mesures

- Le relevé de temps du GPU (`GULLIVER_GPU_TIMING`) couvre désormais les passes de lecture, et non plus
  seulement les pas d'écriture : pour chaque morceau de question, il donne son temps total, la part passée
  par le processeur à préparer les commandes, le temps où le GPU a calculé, l'étendue de son travail et
  l'attente entre les envois. Les produits de matrices de ce chemin passant par une bibliothèque du système,
  invisible au relevé par noyau, c'est le seul moyen de savoir où va le temps d'une lecture.
- Ce que le relevé montre sur une question de 4 096 tokens : le GPU est occupé 95,6 % du temps, sans
  attente, et les produits de matrices du système prennent 68 % de son travail, les noyaux propres au moteur
  32 %, dont 10,4 % de recopie de données entre les étapes du calcul.
- Le relevé ne coûte rien lorsque la variable n'est pas posée, et rien ne change pour l'utilisateur.

---

## 9.1.6

### Mesures

- Le banc du moteur vérifie la **justesse d'une passe de plusieurs tokens** : les logits d'une passe de
  `draft` tokens sont comparés à ceux de `draft` passes d'un token sur le même contexte, et le banc s'arrête
  si les deux ne s'accordent pas sur le token le plus probable de chaque position. Le contrôle manquait, et
  rendait toute mesure de ce chemin incertaine. Relevé : 8 positions sur 8, logits à 0,13 à 0,22 %.
- Témoin de mesure `GULLIVER_STEP_MAX` : la plus grande passe traitée comme une étape (8 par défaut).
  Au-dessous, une passe de plusieurs tokens prend le chemin des prompts. Il sert à comparer les deux chemins
  sur la même passe et **ne change rien** par défaut.
- Résultat de cette comparaison, sur Qwen3-4B Q4_K_M après 16 384 tokens : pour une passe de 8 tokens, le
  chemin des prompts est **1,64 fois plus lent** sur l'attention (96,3 contre 58,6 ms) et 1,77 fois sur la
  passe, parce qu'il recopie tout le cache avant de l'attaquer — un bon calcul pour un prompt de 16 384
  requêtes, pas pour 8. La piste est écartée.
## 9.1.5

### Mesures

- Le banc du moteur (`tests/bench_runtime`) mesure une **passe de plusieurs tokens d'une même séquence**,
  comme la vérification d'un brouillon du décodage spéculatif, et donne son rapport au temps d'une passe
  d'un token. Aucun outil ne le faisait : l'ancien mode groupé fait avancer des séquences **parallèles**,
  qui ont chacune leur cache. La mesure est le préalable au chantier suivant.
- Première mesure, Qwen3-4B Q4_K_M après 16 384 tokens, sur le GPU : une passe de 8 tokens prend 64,9 ms,
  soit **3,11 fois** une passe d'un token (20,85 ms) et 8,11 ms par token. Dans le détail des noyaux, les
  produits par les poids partagent leur travail (**1,45 fois**, par les accélérateurs neuronaux) mais
  l'attention ne le partage pas (**6,00 fois**, 46,7 ms) et occupe **73,5 %** de la passe.
- Aucun changement du moteur ni de la page : le programme de mesure seul.
## 9.1.4

### Performances

- Attention des étapes d'écriture sur le GPU : les valeurs du cache sont chargées par deux positions
  d'avance au lieu de quatre pour les modèles dont chaque tête de clés sert quatre têtes de requête ou
  plus. L'accumulateur de chaque voie de calcul tient alors huit nombres de moins dans les registres du
  processeur graphique, et la puce garde davantage de voies en travail. Les modèles à deux têtes de
  requête par tête de clés gardent quatre positions d'avance, qui restent meilleures pour eux.
- Mesure, en alternance et sur le temps du noyau graphique : Qwen3-4B après 16 384 tokens, **8,237 →
  7,761 ms**, soit **−5,8 %** sur l'attention (environ 2,4 % du temps d'une étape d'écriture) ; Gemma 3 4B,
  que le changement ne concerne pas, est inchangé.
- Résultats identiques au chiffre près : l'ordre des sommes ne change pas. Perplexité de Qwen3-4B à
  16 384 positions de contexte, avant et après : 8,7400 ± 0,2831, premier choix 55,50 %.

---

## 9.1.3 — 9 décembre 2026

### Performances

- Les noyaux de l'attention découpent le travail d'une couche à fenêtre glissante (Gemma 3, Gemma 4) à
  partir du début de sa fenêtre, et non du début de la conversation. Une telle couche ne regarde que ses
  dernières positions : son travail se répartissait donc sur quatre parties quand une couche ordinaire en
  occupe soixante-quatre, et la réunion des parties en parcourait soixante pour rien.
- Écriture après une conversation de 16 384 tokens, mesures alternées sur un Mac refroidi : Gemma 3 4B
  Q4_K_M **+5,0 %** (13,34 et 13,19 ms par jeton contre 12,71 et 12,55 ; 75,4 à 79,2 jetons par seconde).
  Un modèle sans fenêtre glissante n'est pas concerné : Qwen3-4B ne bouge pas.
- Avec la version précédente, Gemma 3 4B gagne **7 %** en écriture après une longue conversation.

### Corrections

- La réunion des parties de l'attention comptait les parties à lire d'après la longueur de la conversation,
  sans tenir compte de la fenêtre glissante d'une couche ni du nombre de parties réellement calculées. Elle
  en lisait davantage qu'il n'en existait dès que ces parties devenaient plus courtes. Le défaut était
  invisible jusqu'à cette version, aucun réglage n'y conduisant.

---

## 9.1.2 — 9 décembre 2026

### Performances

- Les noyaux de l'attention lisent le cache des clés et valeurs par groupes plus larges : les valeurs par
  quatre éléments au lieu d'un, les clés par seize au lieu de quatre, et l'échelle de quantification une
  fois par groupe de 32 éléments au lieu d'une fois par quatre. Les valeurs lues et l'ordre des additions
  sont inchangés.
- Écriture après une conversation de 16 384 tokens, mesures alternées sur un Mac refroidi : Qwen3-4B
  Q4_K_M **+4,2 %** (20,00 et 19,97 ms par jeton contre 19,18 et 19,16), Gemma 3 4B Q4_K_M **+1,8 %**
  (13,37 et 13,65 contre 13,28 et 13,25).

### Mesures

- Un relevé par noyau d'une étape d'écriture après 16 384 tokens établit où passe le temps du GPU. Les
  produits par les poids lisent à **96 à 100 % de la bande passante de la puce** (263,4 Go/s sur Gemma 3,
  254,2 sur Qwen3-4B, pour un plafond mesuré de 264,5) : ce poste n'a plus de marge.
- L'attention est le premier poste en longue conversation : **42,5 %** d'une étape de Qwen3-4B après
  16 384 tokens, contre 8,0 % après 512. Son cache y pèse 1 224 Mio, la moitié des poids du modèle.
- Le cache sur 8 bits divise les octets lus par 1,88 mais le temps par 1,25 seulement ; l'élargissement des
  lectures en récupère un dixième, ce qui écarte la largeur comme cause principale et désigne la chaîne de
  dépendances du softmax en ligne.

---

## 9.1.1 — 9 décembre 2026

### Mesures

- Le banc des formes de l'atelier (`atelier_eleve gemm`) mesure désormais l'attention **à la disposition réelle du
  code** : quatre chemins au lieu de deux, sur les vrais tableaux. La version précédente groupait les seize têtes
  en un lot, disposition que le partage des clés par groupe interdit ; elle annonçait un gain que le portage n'a
  pas trouvé.
- Verdict chiffré, à la longueur des leçons de l'atelier (400 tokens) : les produits de l'attention tournent à 306
  et 312 GFLOP/s sur le GPU par lots de quatre têtes, contre 1 219 et 1 431 sur le processeur. Un lot unique de
  seize têtes atteindrait 565 et 1 402 GFLOP/s, et des matrices contiguës 395 et 655. À 1 024 tokens, les rapports
  remontent à 0,79 et 0,59.
- Mesure du pas entier, douze relevés alternés sur quatre configurations : avec le pipeline des leçons, le passage
  de l'attention au GPU coûte 1,8 % (1 531 à 1 504 tokens/s) ; sans pipeline, il gagnerait 3 %. Les produits de
  l'attention sur le GPU restent donc **éteints**, et la perte, l'accord et la norme des gradients sont identiques
  chiffre pour chiffre entre les deux chemins.

---

## 9.1.0 — 8 décembre 2026

### Plateforme

- Atelier d'entraînement : les deux produits de l'attention de la passe avant peuvent être calculés par le GPU,
  en lots groupés par tête de clés, le softmax restant sur le processeur entre eux. La fonction est **éteinte par
  défaut** et s'allume par `ATELIER_ATTN_GPU=1`.

### Mesures

- La première mesure est défavorable : la région de l'attention à l'aller passe de 1,061 s à 2,067 s. Le banc
  groupait seize têtes en un lot, alors que les clés partagées par groupe n'en autorisent que quatre. La fonction
  reste donc éteinte, et le code est gardé pour la suite du portage.
- Contrôles de gradient inchangés sur les deux chemins.

---

## 9.0.7 — 8 décembre 2026

### Mesures

- Atelier d'entraînement : le test des tampons éprouve les deux dispositions de matrices dont le portage des
  produits de l'attention dépend — un opérande gauche dont les matrices se chevauchent, un opérande droit partagé
  par toutes les matrices du lot, et un résultat entrelacé. Le GPU les accepte, au bit près, y compris avec une
  longueur de leçon dont le pas n'est pas aligné.

---

## 9.0.6 — 8 décembre 2026

### Plateforme

- Atelier d'entraînement : les requêtes, les clés, les valeurs et les scores de l'attention prennent leur mémoire
  au GPU, comme les opérandes des blocs déjà portés. Préparation au portage des produits de l'attention ; aucun
  calcul n'est déplacé par cette version.
- La mémoire de la machine étant unifiée, la quantité ne change pas : seul l'allocateur change. Les vingt-huit
  tampons des scores (0,29 Go à 400 tokens, 1,88 Go à 1 024) sont acceptés sans repli sur la mémoire ordinaire.

### Mesures

- Justesse : les dix premiers pas d'entraînement sont identiques chiffre pour chiffre à ceux du binaire d'avant
  le chantier, et les contrôles de gradient sont inchangés.
- Vitesse : inchangée, comme attendu d'un changement d'allocateur. Quatre tours alternés, 65,5 s contre 65,0 s,
  avec recouvrement complet des mesures.

---

## 9.0.5 — 8 décembre 2026

### Mesures

- **Le relevé de l'atelier sépare, dans l'attention tête par tête, les produits de matrices du softmax.** Les deux
  régions parallèles de l'attention étaient chronométrées en bloc : on savait qu'elles coûtent 31,9 % du pas, pas
  ce qui s'y passe. Les compteurs ajoutés partagent chaque région entre ses produits et son travail élémentaire (le
  softmax causal à l'aller, sa dérivée au retour), et le relevé en donne les parts et les secondes réelles.
- **Résultat** : les produits font **66,3 %** de l'aller et **84,7 %** du retour, soit environ 7,5 s sur les 9,85 s
  de l'attention (deux passages, proportions identiques au dixième de point). C'est la mesure qui dira, après un
  portage des produits sur le GPU, si un gain manquant vient du softmax resté au processeur ou du portage lui-même.
- Ces compteurs ne tournent que sous le relevé : la mesure de vitesse n'appelle rien de plus.

---

## 9.0.4 — 8 décembre 2026

### Performances

- **Le pont Metal sait répéter un produit sur un lot de matrices.** `gemm_batch()` décrit les opérandes comme des
  lots de matrices régulièrement espacées dans les mêmes tampons et laisse MPS n'encoder **qu'un noyau** pour tout
  le lot, au lieu d'un par matrice. Aucune fonction existante n'est modifiée ; le moteur continue d'employer le
  produit simple.
- **Sur les produits de l'attention tête par tête, le lot multiplie le débit du GPU par presque trois** : 536
  → 1 565 GF/s sur les scores et 495 → 1 558 GF/s sur la sortie, pour seize têtes de 64 valeurs et des leçons de
  400 positions. Le GPU passe ainsi d'un facteur 0,34 contre le processeur à l'égalité sur les scores et à
  **+62 %** sur la sortie ; sur des leçons de 1 024 positions, il fait **plus du double** (4 295 et 4 164 GF/s
  contre 1 928 et 1 713). Résultats identiques au bit, deux passages concordants.
- Le banc de l'atelier (`atelier_eleve gemm`) mesure les trois chemins côte à côte — processeur, seize envois à la
  file, un seul lot — dans la même boucle et sur les mêmes données.

---

## 9.0.3 — 8 décembre 2026

### Mesures

- **Le banc des formes de l'atelier mesure l'attention tête par tête.** `atelier_eleve gemm` comparait le
  processeur et le GPU sur les produits larges (vocabulaire, réseau intermédiaire, projections de l'attention),
  mais pas sur les produits par tête, qui sont petits et nombreux : `T × T × hd` et `T × hd × T`, un par tête et
  par couche. Le banc les mesure maintenant pour les deux formes et deux longueurs de leçon (400 et 1 024
  positions), toutes les têtes groupées dans un seul envoi au GPU et parallélisées sur le processeur, comme dans
  l'entraîneur. Il affiche le débit des deux côtés, leur rapport, le temps par couche et l'écart entre les deux
  résultats.
- **Résultat** : aux longueurs réelles, le GPU est **deux à trois fois plus lent** que le processeur sur ces
  formes-là, résultats identiques au bit. La mesure porte sur MPS, qui en fait seize noyaux successifs ; elle ne
  dit donc pas ce qu'un noyau d'attention unique donnerait.

---

## 9.0.2 — 8 décembre 2026

### Mesures

- **Le relevé de l'atelier dit maintenant *où* le GPU attend le processeur.** Il donnait le temps total où le GPU
  chôme à l'intérieur d'une passe (l'écart entre les deux bornes de la 9.0.1) sans dire à quel endroit du pas. Le
  pont Metal rend désormais, pour chaque paire de tampons de commandes consécutifs, l'intervalle entre la fin du
  premier et le début du second (`gpu_gaps()`), et l'entraîneur attribue chaque intervalle à celui de ses cinq
  envois sans attente qui l'a précédé. Le tableau sort trié, avec la part du pas.
- **Un contrôle d'intégrité accompagne le tableau** : la somme des intervalles doit retomber sur l'écart entre les
  deux bornes à 2 % près, sinon le relevé le dit et prévient que le tableau n'est pas fiable. Il a servi dès le
  premier passage, en refusant un tableau qui écartait les intervalles négatifs — ceux où les horodatages de deux
  tampons se chevauchent, et où le GPU n'a donc pas attendu.
- Ces compteurs ne tournent que sous le relevé : la mesure de vitesse n'appelle rien de plus.

---

## 9.0.1 — 8 décembre 2026

### Mesures

- **L'occupation du GPU est désormais encadrée, et non plus surestimée.** Le relevé de l'atelier
  (`ATELIER_PROFIL=1`) donnait un seul chiffre, l'intervalle du premier tampon de commandes envoyé au bout du
  dernier d'une passe ; une passe en envoyant trois en moyenne, les intervalles où le GPU attend que le
  processeur encode la suite y étaient comptés comme du calcul. Le relevé donne maintenant aussi la **somme des
  durées de chaque tampon** (`gpu_busy_milliseconds()` du pont Metal, en Swift), c'est-à-dire un minorant, ainsi
  que le nombre de produits encodés par passe. Sur l'entraînement de l'apprenti, le GPU est occupé **entre 62,0 %
  et 91,7 % du temps** là où le seul chiffre d'avant annonçait 91,7 % : il n'est pas saturé, et une décision
  d'architecture prise sur ce seul chiffre aurait été fausse.
- Ces compteurs ne tournent que sous le relevé : la mesure de vitesse n'appelle rien de plus.

---

## 9.0.0 — 8 décembre 2026

### Nom

- **Le module d'anonymisation de documents reprend son nom, « Pseudalis ».** Il s'appelait « l'anonymisation
  de Gulliver » depuis la 8.0.0 (3 décembre). Ce renommage n'avait pas été demandé : la demande portait sur les
  variables du code, qui devaient prendre le nom de Gulliver, et non sur le nom du module. Le nom « Pseudalis »
  est rétabli partout : dossier du code, espace de noms, page, interface de programmation, en-têtes, dossier de
  données, sels de chiffrement, titres et textes affichés. Pseudalis reste une partie de Gulliver, sans version
  ni service propres, et porte la version de Gulliver.

### Accès et documents

- **Adresses changées.** La page du module est servie sous `/pseudalis/` et son interface sous `/pseudalis/v1/…`
  (auparavant `/anonymisation/` et `/anonymisation/v1/…`). Un signet enregistré entre le 3 et le 8 décembre doit
  être repris ; l'ancienne adresse ne répond plus.
- **En-têtes de réponse renommés** : `X-Pseudalis-Name` et `X-Pseudalis-Report` remplacent `X-Anonymisation-Name`
  et `X-Anonymisation-Report`. Un programme extérieur qui les lisait doit être adapté.
- **État du service** : la réponse de `/gulliver/v1/status` porte le champ `pseudalis` au lieu de
  `anonymisation`, et le code d'erreur du module indisponible est `pseudalis_unavailable`. La route
  d'administration est `/gulliver/v1/pseudalis`.
- **Description de l'interface** : les deux fichiers `web/openapi.json` décrivent les nouvelles routes et les
  nouveaux en-têtes. La passerelle d'Internet classe `/pseudalis` et `/pseudalis/…` comme réservés au Mac et au
  réseau de la maison, comme avant elle le faisait pour les anciennes adresses.

### Données

- **Le dossier de données se renomme tout seul au démarrage.** `anonymisation/` sous le dossier de Gulliver
  devient `pseudalis/`, et sa base `anonymisation.db` devient `pseudalis.db`, avec les deux fichiers que SQLite
  tient à côté d'elle (`-shm` et `-wal`). Le renommage n'a lieu que si le nouveau dossier n'existe pas encore et
  que l'ancien existe ; s'il échoue, le service le dit dans son journal et laisse le dossier intact plutôt que
  d'en créer un neuf.
- **La clé maîtresse se relit sous ses deux marques.** Une clé écrite entre le 3 et le 8 décembre porte la
  marque `GANK1` ; le module l'accepte, puis la réécrit une seule fois sous la marque `PSDK1`. Aucun octet de la
  clé elle-même n'est touché.
- **Le coffre des originaux** accepte de même les deux signatures (`PSDV1` et `GANV1`) et n'écrit plus que la
  première.
- **Les marques laissées dans les documents** (dans les propriétés des fichiers Office, dans le catalogue des
  PDF et dans les relations d'un classeur) sont reconnues sous les deux noms, et écrites sous le nouveau : un
  document protégé entre le 3 et le 8 décembre est reconnu comme tel, et une seconde protection ne décale pas
  ses dates deux fois.

### Ce qui est perdu

- **Un pseudonyme calculé entre le 3 et le 8 décembre n'est pas retrouvable depuis cette version.** Les sels de
  dérivation reprennent leur forme d'avant le 3 décembre (`"Pseudalis key derivation 1"`, `pseudalis.v1|`,
  `pseudalis.pictures`, `pseudalis.passphrase.v1`), donc la même donnée personnelle ne donne plus le même
  pseudonyme qu'entre ces deux dates. Vérifié sans conséquence ici : les dix tables de la base et le coffre
  étaient vides.
- **Le retour en arrière se fait par le dossier, pas par le programme.** Une version antérieure au 8 décembre,
  relancée sur un dossier déjà migré, n'y trouverait ni le dossier `anonymisation/` ni une clé maîtresse qu'elle
  sache lire, et ouvrirait un dossier neuf. Pour revenir en arrière, il faut remettre au dossier et à sa base
  leurs anciens noms.

### Corrections

- **Le choix de thème de la page du module était perdu.** Il s'enregistre sous une clé que deux fichiers de la
  page lisent ; le renommage du 3 décembre n'en avait changé qu'un, et la page écrivait sous un nom pour relire
  sous l'autre. Le thème choisi est de nouveau retenu d'une visite à l'autre.
- **Les pages d'interface annonçaient un certificat qui n'existe pas.** La page de documentation du module
  proposait de télécharger `anonymisation-authority.crt` ; le fichier que le service produit s'appelle
  `gulliver-authority.crt`.
- **Trois textes nommaient encore l'ancien nom là où le programme attend le nouveau** : le motif que le test
  complet cherche dans le journal, le préfixe d'une ligne de journal du service, et deux messages d'erreur
  rendus par l'interface.
- **Le README du module décrivait le programme Windows de l'original sous un nom qui n'est pas le sien.**
  Chez l'éditeur de l'original, le module s'appelle Pseudalis et n'a jamais changé de nom : ses chemins, les
  noms de ses programmes, ses en-têtes, son dossier de données et son nom de produit sont rétablis (54
  mentions). Un commentaire de construction annonçait de même des cibles qui ne portent plus ce nom.

### Sécurité

- **Aucune route n'a quitté le classement de la passerelle.** Chaque route du module est classée comme
  réservée ; une route absente de ce classement serait prise pour un fichier de page et servie depuis Internet.
  Le test du classement (sept contrôles) vérifie les nouvelles adresses et refuse toujours une adresse qui leur
  ressemble sans en être une.

---

## 8.11.2 — 8 décembre 2026

### Corrections

- **Fuite de mémoire du chemin Metal.** Les objets de Metal et de MPS créés pour chaque produit de matrices et
  pour chaque envoi de commandes n'étaient jamais relâchés : appelées depuis du C++, les fonctions de
  `metal_device.swift` ne vidaient aucun pool d'autorelease, et un programme en ligne de commande n'en ouvre
  aucun de lui-même. La mémoire prise grandissait sans fin tant que le GPU servait.
- **Effet sur le service.** La lecture d'un texte sur le GPU perdait environ 5 Mo par millier de tokens
  (1 106 Mo au début d'une perplexité de 115 000 tokens, 1 733 Mo à la fin) ; la mémoire reste maintenant
  stable autour de 1 035 Mo, avec des retours réguliers à ce niveau. Un service laissé ouvert longtemps ne
  grossit plus.
- **Effet sur l'entraîneur de l'atelier.** L'entraînement de l'élève perdait 161 Mo par pas (11 915 Mo au
  premier pas, 18 214 au quarantième) ; il dépassait les 64 Go de la machine avant la fin de ses 570 pas et
  était tué par le système, sans rapport de plantage. Trois entraînements complets ont ainsi été perdus. La
  mémoire reste maintenant plate (8 790 Mo au premier pas, 8 979 au quarantième).
- **Justesse inchangée.** Les quarante premiers pas de l'entraînement donnent les mêmes perte, accord et norme
  des gradients, chiffre pour chiffre ; la perplexité du moteur sur le GPU est identique (25,4026 ± 0,3299,
  premier choix 39,46 %). La durée de vie des objets ne touche aucun calcul.

---

## 8.11.1 — 7 décembre 2026

### Sécurité

- **Plus aucune adresse réseau réelle dans le programme.** La fiche du port réseau de l'onglet « Service »
  donnait en exemple l'adresse d'une machine de la maison ; elle décrit maintenant la **forme** d'une adresse
  locale, sans en désigner aucune. Un jeu de données de test portait la même adresse : il emploie une valeur
  d'exemple. Le dépôt du fork est public, et une adresse de machine privée n'y a pas sa place.

---

## 8.11.0 — 7 décembre 2026

### Banc des modèles

- **Les perplexités qui ne se comparent pas sont marquées dans le conseil de la semaine.** Certains modèles
  partagent leurs clés et leurs valeurs sur leurs couches globales — c'est le cas des Gemma 4 12B, 26B-A4B et
  31B, dont le fichier n'a pas de matrice de valeurs à ces couches. Ce partage économise la moitié de la mémoire
  de conversation des couches concernées et se paie en finesse de prédiction, sans nuire à la justesse des
  réponses : leur perplexité va de 386 à 14 393 là où les autres modèles se tiennent entre 9 et 70, alors que leur
  note à l'épreuve de 40 questions atteint 98 et 100 sur 100. Le tableau de la semaine marque désormais ces
  perplexités d'un appel de note, la note en donne la raison, et la phrase du conseil envoyée par mail le précise.
  Le moteur détecte le partage à la lecture du modèle, sans mesure supplémentaire ; la décision du conseil, elle,
  ne reposait déjà plus sur la perplexité mais sur la note à l'épreuve.

### Corrections

- **Le test complet dit pourquoi le port réseau d'essai n'a pas été ouvert.** Quand un autre programme occupe ce
  port, le service l'écrit dans son journal ; le test ne le lisait pas et laissait deux requêtes expirer, soit
  66 secondes d'attente et un échec muet. Il lit maintenant le journal avant toute attente et nomme la cause.

---

## 8.10.0 — 7 décembre 2026

### Atelier

- **L'entraînement de l'apprenti va 39 % plus vite : les leçons se chevauchent.** Un lot d'entraînement comporte
  seize leçons, qui ne dépendent pas les unes des autres : chacune lit les mêmes poids, que rien ne modifie avant
  la fin du lot. Elles étaient pourtant traitées l'une après l'autre, si bien que le processeur passait 40 % du
  temps à attendre le GPU, les cœurs inoccupés. La préparation de la leçon suivante se fait désormais **pendant**
  que la précédente attend : 1 040,75 → **1 447,75 jetons par seconde** (quatre tours alternés, le pire tour du
  nouveau mode dépassant encore de 32 % le meilleur de l'ancien).
- **Le chevauchement ne change pas un chiffre du résultat** — éprouvé à part le 2026-12-08, avec et sans lui, sur trente pas. Seule la passe avant a été avancée, et elle n'écrit rien dans les
  gradients accumulés : les seize contributions d'un lot s'y ajoutent toujours dans le même ordre. Perte, accord et
  norme des gradients sont identiques chiffre pour chiffre, et les contrôles par différences finies inchangés.
- Coût : **1,5 Gio de mémoire** de plus (12,5 → 14,1 Gio), le prix d'un second jeu de tableaux de travail.
  `ATELIER_PIPELINE=0` revient à l'ancien enchaînement.

---

## 8.9.9 — 7 décembre 2026

### Atelier

- **Le relevé dit maintenant combien le GPU travaille vraiment.** Metal horodate chaque envoi ; l'atelier en
  additionne les durées et les rapporte au temps du pas (`ATELIER_PROFIL=1`). Résultat sur le Mac mini M5 Pro :
  l'entraînement de l'apprenti **n'occupe le GPU qu'à 54,6 %**, pendant que le processeur attend 40,4 % de son
  temps. Les deux calculateurs se relaient au lieu de travailler ensemble, et c'est ce chiffre — jamais mesuré
  jusqu'ici — qui désigne le prochain gain à chercher. L'instrument ne coûte rien de mesurable.

---

## 8.9.8 — 7 décembre 2026

### Atelier

- **Le relevé de l'entraînement chiffre enfin le travail élémentaire** : six compteurs nouveaux
  (`ATELIER_PROFIL=1`) séparent les normalisations, les rotations, la porte SiLU, ses dérivées, les additions et
  le gradient des embeddings — **5,1 s sur un pas de 61 s, soit 8,4 %**, la seule part du temps qu'aucun
  instrument ne mesurait.
- **La passe arrière ne refait plus un calcul de la passe avant** : `silu(porte) × montée` est gardé par couche au
  lieu d'être recalculé. Le relevé donnait ce recalcul à 1,724 s, soit **2,4 fois le même calcul à l'aller**, parce
  qu'au retour ses données arrivent froides de la mémoire au lieu de sortir du GPU. Coût : 92 Mo par leçon, moins
  du tiers de ce qu'occupait déjà la matrice d'attention. Perte, accord et norme des gradients restent identiques au chiffre près sur les dix premiers pas.
  **Gain mesuré : +5,5 %** (quatre tours alternés sur machine au repos, 982,5 contre 1 036,75 jetons par seconde).

---

## 8.9.7 — 7 décembre 2026

### Atelier

- **Le banc des formes de l'entraîneur mesure deux choses de plus** (`atelier_eleve gemm`) : la latence d'un envoi
  au GPU (une liste de commandes vide, commitée et attendue) et le débit des deux calculateurs **travaillant en
  même temps** sur la même forme. Ces deux chiffres ont servi à écarter deux explications fausses d'un essai
  d'optimisation qui n'a pas abouti ; ils restent dans le banc parce qu'aucune décision sur l'endroit d'un calcul
  ne peut se prendre sans eux. L'entraînement lui-même est inchangé, au chiffre près.

---

## 8.9.6 — 7 décembre 2026

### Atelier

- **L'entraînement de l'apprenti gagne encore 22,9 %** : 799 → 982 tokens par seconde, quatre tours alternés sans
  chevauchement. Les quatre gradients de poids de l'attention passent au GPU, et le processeur enchaîne aussitôt
  sur les calculs que la couche suivante attend. Le GPU est pourtant 15 % plus lent que le processeur sur ces
  matrices-là : ce qui a changé, c'est qu'un calcul dont le résultat n'est relu que **plus tard** ne coûte plus le
  temps qu'il prend. Ces gradients de poids sont bien ce que l'entraînement produit — ils corrigent le modèle —
  mais ils s'additionnent pendant les seize leçons d'un paquet et ne sont relus qu'à la fin de celui-ci, par la
  norme des gradients puis par l'optimiseur. Perte, accord et norme des gradients restent identiques au chiffre près sur les dix premiers pas.

---

## 8.9.5 — 7 décembre 2026

### Atelier

- **L'entraînement de l'apprenti atteint 814 tokens par seconde**, contre 737 quand le processeur attend le GPU à
  chaque étape (+10,4 %, quatre tours alternés sans chevauchement). Le dernier des quatre gradients de poids part
  maintenant au GPU sans être attendu ; deux tableaux de travail, qu'il lit encore pendant que la couche suivante
  les remplirait, existent en deux exemplaires employés à tour de rôle (4,9 Mo). Depuis le début de ce chantier,
  l'entraînement est passé de 547 à 814 tokens par seconde, soit **une fois et demie plus vite**. Perte, accord et norme des gradients restent identiques au chiffre près sur les dix premiers pas.

---

## 8.9.4 — 7 décembre 2026

### Atelier

- **L'entraînement de l'apprenti gagne 7,7 % de plus** : 749 → 806 tokens par seconde, quatre tours alternés sans
  chevauchement. Le processeur n'attend plus le GPU pour les calculs dont personne n'a besoin tout de suite : les
  gradients des poids du réseau intermédiaire et du vocabulaire partent au GPU, et le processeur enchaîne aussitôt
  sur l'attention de la couche pendant que le GPU les termine. Perte, accord et norme des gradients sont identiques au chiffre près sur les dix premiers pas.

---

## 8.9.3 — 7 décembre 2026

### Atelier

- **Le relevé de l'entraînement dit où le processeur attend le GPU**, et plus seulement combien de temps en tout :
  les six endroits d'attente sont comptés séparément. Sur l'apprenti Granite 4.0 350M, ces attentes font 43,8 % du
  temps d'un pas, et un peu moins du tiers de ce temps est consacré à des calculs que rien n'attend — ils pourraient
  donc se faire pendant que le processeur travaille.

---

## 8.9.2 — 7 décembre 2026

### Atelier

- **L'entraînement de l'apprenti gagne 2,8 % de plus** : 759 → 781 tokens par seconde, quatre tours alternés sans
  chevauchement. La norme des gradients, qui borne leur taille avant chaque pas de l'optimiseur, était calculée par
  une seule addition à la fois sur un seul cœur ; elle est maintenant sommée par blocs sur tous les cœurs, et
  l'opération passe de 0,29 à 0,013 seconde par pas. Le résultat ne dépend pas du nombre de cœurs employés, et la somme
  par blocs ne change pas un chiffre du résultat — éprouvée à part le 2026-12-08, dans les deux positions, sur trente pas.

---

## 8.9.1 — 7 décembre 2026

### Atelier

- **Le relevé de l'entraînement dit où va le temps, phase par phase** (`ATELIER_PROFIL=1`) : préparation du lot,
  passe avant, perte, passe arrière, remise à zéro des gradients, norme des gradients, pas de l'optimiseur, et le
  temps passé à attendre le GPU. Le relevé précédent ne chronométrait que les produits de matrices, et ne voyait
  donc plus ceux qui sont calculés par le GPU. Les phases couvrent 100 % du temps d'entraînement mesuré, et le
  relevé ne ralentit pas l'entraînement.

---

## 8.9.0 — 7 décembre 2026

### Atelier

- Les neuf produits de matrices du réseau intermédiaire (le MLP) sont calculés par le GPU, à l'aller comme au retour, par envois groupés : quatre envois par couche au lieu de neuf. C'est la part la plus lourde de l'entraînement — 43,8 % du temps — et celle où le GPU est le plus à son avantage.
- **L'entraînement de l'apprenti gagne 28,9 % de plus** : 586 → 755 tokens par seconde, quatre tours alternés sans chevauchement entre les deux séries. Depuis le début de ce chantier, l'entraînement est passé de 547 à 755 tokens par seconde, soit **+38 %**.
- Perte, accord et norme des gradients identiques au chiffre près sur les dix premiers pas, et vérification des gradients par différences finies inchangée.
- Les projections de l'attention restent calculées par le processeur : le GPU y est 15 % plus lent, les matrices étant carrées. La valeur par défaut d'`ATELIER_GPU_MIN` passe de 1 000 à 100 millions de termes ; ce réglage n'est plus qu'un garde-fou contre les produits minuscules, le choix des calculs portés venant du code et non de leur taille.

---

## 8.8.1 — 7 décembre 2026

### Atelier

- Les dix tableaux de travail du MLP et de l'attention prennent leur mémoire au GPU et la gardent d'une couche et d'une leçon à l'autre, au lieu d'être repris à chaque fois — deux d'entre eux l'étaient à chaque couche, soit cinquante-six fois par leçon. Préparation du portage du MLP ; perte, accord et norme des gradients identiques au chiffre près.

---

## 8.8.0 — 7 décembre 2026

### Atelier

- Les deux gradients du bloc du vocabulaire sont calculés par le GPU, et envoyés **ensemble** : une seule attente pour les deux, au lieu d'une par produit. Le bloc du vocabulaire est ainsi entièrement porté.
- **L'entraînement de l'apprenti va de 547 à 640 tokens par seconde, soit +17 %** par rapport à l'état d'avant ce chantier (apprenti Granite 4.0 350M, 4 788 leçons, dix pas, lots de 16, mesures alternées sur le même programme). Les quatre étapes du gain : la mémoire prise au GPU n'en coûte aucun, un seul jeu de tableaux de travail au lieu d'un par leçon en donne 5,3 % sans aucun calcul déplacé, la projection de l'aller 2,7 %, et les deux gradients du retour portent le total à 11,4 % pour le bloc.
- Perte, accord et norme des gradients identiques au chiffre près entre le processeur et le GPU, sur les dix premiers pas de chaque étape. La vérification des gradients par différences finies, qui calcule en double précision et reste donc sur le processeur, est inchangée, et les logits de l'élève gardent le même écart (0,03403) contre le moteur de Gulliver.

---

## 8.7.3 — 7 décembre 2026

### Atelier

- Le plus gros produit de matrices de l'entraînement — la projection sur le vocabulaire, quarante mille millions de termes par leçon — est calculé par le GPU. C'est le premier calcul de l'entraînement qui y passe. Vitesse : **+2,7 %** (566 → 581 tokens par seconde, deux tours alternés), et les logits obtenus sont identiques à ceux du processeur : même perte, même accord et même norme des gradients au chiffre près sur dix pas, et le même écart (0,03403) contre le moteur de Gulliver.
- Nouveau réglage de diagnostic : `ATELIER_GPU_MIN` donne, en millions de termes, la taille sous laquelle un produit reste sur le processeur (1 000 par défaut). Le GPU n'est plus rapide que sur les matrices larges ; au-dessous, l'encodage et l'attente coûtent plus qu'ils ne rapportent.

---

## 8.7.2 — 7 décembre 2026

### Atelier

- Les trois tableaux du bloc du vocabulaire — les logits, les lignes retenues de la dernière norme et leur gradient — prennent eux aussi leur mémoire au GPU, et la gardent d'une leçon à l'autre. Préparation du portage de ce bloc ; perte, accord et norme des gradients identiques au chiffre près, vitesse inchangée (136 s contre 137,5 s en mesures alternées, en faveur de la mémoire du GPU).

---

## 8.7.1 — 7 décembre 2026

### Atelier

- L'entraînement réemploie ses tableaux de travail d'une leçon à l'autre, au lieu de les réallouer pour chacune. Vitesse : **+5,3 %** (547 → 576 tokens par seconde, deux tours alternés sur l'apprenti Granite 4.0 350M), et perte, accord et norme des gradients identiques au chiffre près sur dix pas.

---

## 8.7.0 — 7 décembre 2026

### Atelier

- Les poids de l'apprenti, leurs gradients et les deux moments de l'optimiseur prennent leur mémoire au GPU au lieu de la demander au système. La mémoire du Mac étant unifiée, ce sont les mêmes octets : le processeur les lit et les écrit comme avant, et les noyaux Metal les voient à la même place, sans aucune copie. Préparation du calcul de l'entraînement sur le GPU ; aucun produit n'y est encore porté.
- Vérifié sur dix pas d'entraînement, en mesures alternées : perte, accord et norme des gradients identiques au chiffre près, et temps par pas identique (143,75 s en moyenne de part et d'autre, quatre tours).
- Nouveau réglage de diagnostic : `ATELIER_GPU=0` rend à l'atelier la mémoire ordinaire, sans toucher au reste.

---

## 8.6.1 — 6 décembre 2026

### Moteur

- Le pont vers Metal Performance Shaders accepte les quatre formes du produit de matrices : `X · W`, `X · Wᵀ`, `Xᵀ · W` et `Xᵀ · Wᵀ`. Les appels du moteur sont inchangés, les valeurs par défaut reproduisant la forme employée jusqu'ici. Préparation de l'entraîneur sur le GPU ; aucun effet sur la génération.

---

## 8.6.0 — 6 décembre 2026

### Atelier

- L'apprenti peut désormais apprendre sur la **distribution complète** du modèle enseignant, et non sur son seul mot préféré. `atelier_maitre distributions` rejoue des leçons déjà écrites pour y ajouter, à chaque position, les seize mots les plus probables et leurs probabilités ; `atelier_eleve instruire` accepte un septième argument, le poids de cette distribution dans la cible (0 : le mot choisi seul, comme avant ; 1 : la distribution seule).
- Sur les 4 788 leçons du corpus, à réglages égaux et sur les mêmes leçons de contrôle, l'accord de l'apprenti avec le modèle enseignant passe de 65,73 % (poids 0) à 66,05 % (poids 0,5) puis **66,22 %** (poids 1,0), et sa perte de validation de 1,4894 à 1,4014.
- Le rejeu des leçons confirme leur qualité : sur 1 682 369 positions, le mot le plus probable du modèle enseignant est celui qu'il avait écrit dans 99,959 % des cas, et les seize mots gardés portent 0,9987 de sa probabilité.

### Outils

- `atelier_eleve gemm modele.gguf` compare le produit de matrices du processeur (Accelerate) à celui du GPU sur les formes que l'entraînement emploie vraiment, en mesures alternées, avec l'écart numérique entre les deux.
- Deux réglages de diagnostic de l'entraînement : `ATELIER_PROFIL=1` relève le temps de chacun des trente produits de matrices, avec sa part et la part cumulée, et `ATELIER_PAS=N` arrête l'entraînement après N pas sans écrire de modèle.

---

## 8.5.0 — 5 décembre 2026

### Performances

- **L'apprenti de Granite 4.2 8B a été instruit par le modèle lui-même** : un atelier de distillation (ci-dessous) a fait écrire au 8B 4 788 réponses, puis a affiné Granite 4.0 350M dessus. Sur ses leçons de contrôle, l'élève devine le token du 8B dans 65,7 % des cas, contre 56,0 % pour le 350M d'origine. Mesures alternées dans le moteur sur le Mac mini (40 questions de l'épreuve, réponses gloutonnes, 200 tokens au plus, deux tours) : sans raisonnement, Granite 4.2 8B seul 55,2 à 55,6 tokens/s, avec le 350M instruit 74,3 à 75,4 (**+35 %**) ; avec le raisonnement ouvert, 53,5 seul contre 67,1 (**+25 %**). Les réponses restent celles du 8B : chaque token proposé est vérifié.
- Le modèle instruit n'est pas livré avec Gulliver : il se fabrique sur le Mac avec les deux outils ci-dessous, puis s'installe comme n'importe quel modèle dans l'onglet « Modèles ».

### Outils

- **L'atelier, premier chantier** : `bin/atelier_maitre` fait écrire au grand modèle les leçons de son apprenti — `questions` (le modèle rédige des questions sur 202 thèmes publics ; aucune conversation de l'utilisateur n'est lue), `reponses` et `reponses-raisonnees` (ses réponses gloutonnes, raisonnement fermé ou ouvert, 8 séquences par passe sur le GPU, rangées en tokens dans un fichier binaire).
- `bin/atelier_eleve` instruit l'apprenti sur ces leçons : passe avant et arrière écrites à la main, produits par Accelerate, AdamW, perte sur les tokens de la réponse seulement, et réécriture du GGUF en Q8_0. Ses commandes : `verifier` (gradients contre différences finies, écart relatif 7·10⁻⁷ au plus), `comparer` (ses logits contre ceux du moteur), `mesurer` (accord avec le maître) et `instruire`.

---

## 8.4.0 — 4 décembre 2026

### Performances

- **Longueur des brouillons de l’apprenti ajustée à sa justesse** : le moteur estime la part des tokens de l’apprenti que le modèle garde, puis propose le plus de tokens possible tant que le dernier a encore une chance sur cinq d’être gardé, entre 2 et 5. Mesures alternées sur le Mac mini, 10 questions de l’épreuve : Granite 4.2 8B avec Granite 4.0 350M 52,3 tokens/s sans apprenti, 56,8 avec des brouillons de 5 tokens, 58,5 avec la longueur ajustée (+12 %) ; Qwen2.5-Coder 7B avec le 1,5B reste à 5 tokens, vitesse inchangée.
- **Granite 4.2 a désormais un apprenti** : Granite 4.0 350M partage son vocabulaire, à 17 tokens spéciaux près (les balises de conversation). Le moteur accepte maintenant un apprenti dont seuls les tokens spéciaux diffèrent, dans la limite de 1 % du vocabulaire ; les tokens ordinaires doivent rester identiques. Mêmes réponses : le modèle vérifie chaque token proposé.

### Plateforme

- Les modèles qui donnent le nombre de têtes de clés couche par couche, toutes égales (Granite 4.0 350M et 1B), se chargent. Perplexité de Granite 4.0 350M : 28,632 sur le processeur, 28,643 sur le GPU, contre 28,614 avec llama.cpp.

---

## 8.3.0 — 3 décembre 2026

### Performances

- **L’apprenti** : au chargement d’un modèle dense, le service prend comme « apprenti » un petit modèle installé de la même famille (même vocabulaire, au plus 30 % de la taille du modèle, signé). Quand la conversation ne fournit aucun brouillon à recopier, l’apprenti écrit d’avance jusqu’à 5 tokens, que le modèle vérifie en une passe. Mesures alternées sur le Mac mini, 10 questions de l’épreuve, réponses gloutonnes : Qwen2.5-Coder 7B avec le 1,5B 65,2 → 77,7 tokens/s (+19 %), Qwen3-VL 8B Instruct avec le 2B 61,0 → 71,1 (+16 %). Un token n’est gardé que si le modèle l’aurait choisi. Les modèles à experts et les réponses avec images n’en prennent pas.

### Réglages

- Nouveau réglage « L’apprenti » (`apprentice`, onglet Service, allumé par défaut, appliqué au redémarrage), avec sa fiche.

### Outils

- `tests/apprenti_runtime` mesure un duo grand modèle et apprenti hors du moteur ; `engine_chat --apprentice FICHIER` donne un apprenti au moteur ; le test complet gagne l’étape « apprentice ».

---

## 8.2.0 — 3 décembre 2026

### Performances

- **Les passes de 2 à 8 tokens sur les grandes matrices vont plus vite** : sur les accélérateurs du M5, les matrices d’au moins 4 096 lignes et 4 096 colonnes répartissent leur calcul sur 4 simdgroups au lieu de 8, ce qui allège la somme finale. Mesures alternées sur le Mac mini, Granite 4.2 8B : étape de 2 séquences −3,3 %, de 3 à 8 séquences −6,5 à −7,3 %. Qwen3.6-35B-A3B est inchangé. Perplexité inchangée au millième. `GULLIVER_NAX_MV_SG8` revient à l’ancien choix pour les mesures.

### Corrections

- `tests/test_metal` contrôle aussi ces produits sur des matrices de 4 096 × 4 096.

---

## 8.1.0 — 3 décembre 2026

### Performances

- **Les passes de deux tokens sur le GPU décodent chaque bloc de poids une seule fois** (Q4_K et Q6_K : deux séquences écrites ensemble, ou un brouillon d’un token vérifié). Mesures alternées sur le Mac mini, étape de deux séquences : Granite 4.2 8B 28,5 → 27,4 ms (−3,8 %), Qwen3.6-35B-A3B 22,1 → 20,8 ms (−6,2 %). Les passes d’un token et de trois tokens ou plus sont inchangées. `GULLIVER_NO_EXT_MV` revient à l’ancien chemin pour les mesures.

### Corrections

- `tests/test_metal` contrôle aussi les produits de deux tokens et le produit double (deux matrices en un lancement), qui ne l’était nulle part.

---

## 8.0.3 — 3 décembre 2026

### Corrections

- **Le banc des modèles nomme son questionnaire « questionnaire Gulliver »** : les clés du référentiel et des sondes `gulliver_blocks` et `gulliver_build` remplacent les précédentes, avec leurs titres (« Gulliver questionnaire: agentic AI control blocks »). Les notes, la couverture et le conseil sont inchangés.
- La liste des organisations que l’anonymisation reconnaît perd deux noms d’entreprise ; le juge ne voit aucune différence sur son corpus.

---

## 8.0.2 — 3 décembre 2026

### Sécurité

- **Les dernières marques de dlib renommées dans l’anonymisation** : les marques qu’elle écrit dans les documents protégés (catalogue PDF `/GulliverAnonymisation` et `/GulliverAnonymisationLayout`, polices `/GulF…`, `/GulA…`, propriétés Office `gulliver.anonymisation…`, relation `rIdGulliverAnonymisation`) et deux textes de dérivation de clé (`gulliver.anonymisation.passphrase.v1`, `gulliver.anonymisation.fingerprint`). Les rapports ne changent pas ; les fichiers protégés perdent quelques octets. Un document protégé par la 8.0.0 ou la 8.0.1, jamais mises en service, n’est plus reconnu comme tel. Les textes qui décrivent le format des poids des modèles, enregistrés au format de dlib, restent.

---

## 8.0.1 — 3 décembre 2026

### Corrections

- Trois commentaires du banc des modèles (`CMakeLists.txt`, `bench/cyber_score.cpp`, `bench/probe_detectors.cpp`) nomment l’outil d’évaluation d’où vient leur code par un renvoi à la feuille de route (partie 4) au lieu de son nom. Aucun changement de comportement.

---

## 8.0.0 — 3 décembre 2026

### Plateforme

- **Pseudalis devient l’anonymisation de Gulliver** (décision de l’humain : tout renommer, nom affiché compris). Le code passe de `pseudalis/` à `anonymisation/` (espace de noms `gulliver::anonymisation`, macros `ANONYMISATION_*`, programmes `test_anonymisation_*` et `anonymisation_*`), la bibliothèque du moteur devient `bin/lib/libgulliver-anonymisation.dylib` (un autre moteur : `GULLIVER_ANONYMISATION_ENGINE`), et la classe de Gulliver qui l’ouvre devient `anonymisation_host`.
- **Une seule version** : l’anonymisation porte celle de Gulliver ; `tools/bump_version` met à jour les deux descriptions de l’interface, et l’outil de version de Pseudalis est retiré. Ses notes de version (`anonymisation/web/changelog.md`) gardent son histoire jusqu’à 4.1.1.

### Accès et documents (rupture)

- **La page et l’interface passent de `/pseudalis/` à `/anonymisation/`** (`/anonymisation/v1/…`), l’état de `GET /gulliver/v1/pseudalis` à `GET /gulliver/v1/anonymisation`, et les en-têtes `X-Pseudalis-*` à `X-Anonymisation-*`. Le sélecteur devient « Gulliver \| Anonymisation ». La passerelle de Cloudflare refuse `/anonymisation` comme avant `/pseudalis`.
- **Les données passent dans le dossier de Gulliver** : `anonymisation/`, sous `GULLIVER_HOME`, à la place de `PSEUDALIS_HOME`. Gulliver ouvre l’anonymisation quand ce dossier existe ; un service d’essai, qui a son propre dossier de données, ne l’ouvre pas. La base s’appelle `anonymisation.db`.

### Sécurité (rupture)

- **Nouveaux sels et nouvelles signatures** (accord de l’humain : aucune donnée utile n’était chiffrée) : la dérivation des clés (`"Gulliver anonymisation key derivation 1"`), l’identifiant des images (`"gulliver.anonymisation.pictures"`) et celle des pseudonymes (`"gulliver.anonymisation.v1|"`), la clé maîtresse (`GANK1`) et l’ancien format du coffre (`GANV1`). Un même nom reçoit d’autres pseudonymes qu’avant, et un dossier de Pseudalis ne s’ouvre plus : l’anonymisation repart dans un dossier neuf.

---

## 7.47.1 — 3 décembre 2026

### Plateforme

- **Gulliver sort du dossier de dlib** : son code passe de `dlib/dlib/external/gulliver/` à `gulliver/`, à la racine du dépôt, Pseudalis compris (`gulliver/pseudalis/`). La construction se lance par `cmake -S gulliver -B build/macos-gulliver`. Les scripts remontent à la racine par le nouveau chemin, l'agent de la mesure du lundi est réinstallé sur `gulliver/tools/bench_hebdo.sh`, et la sonde Metal inclut le moteur par `<gulliver/…>`. Aucun changement de comportement.

---

## 7.47.0 — 3 décembre 2026

### Plateforme

- **Un seul code pour Gulliver et Pseudalis.** Pseudalis (`gulliver::pseudalis`) prend le JSON, le journal, la plate-forme, les erreurs à montrer et le chiffrement de Gulliver ; ses copies sont retirées. Le journal peut avoir plusieurs exemplaires (celui de Pseudalis reste dans son dossier) ; `data_dir_from()` lit le dossier de données d'une application par sa variable (`GULLIVER_HOME`, `PSEUDALIS_HOME`) ; `free_disk_space()` gagne une variante qui dit si la mesure a réussi.
- **Une seule commande pour tous les tests** : `tools/test_macos_copie.sh` copie aussi `tools/` et enchaîne, à la fin, le test complet de Pseudalis sur la même copie, au port suivant (`GULLIVER_TEST_NO_PSEUDALIS` l'écarte). Ses étapes rejoignent le résumé et ses échecs le total.

---

## 7.46.2 — 2 décembre 2026

### Plateforme

- **Une seule construction pour Gulliver et Pseudalis.** La construction de Gulliver inclut celle de Pseudalis (`pseudalis/CMakeLists.txt`) : une commande bâtit le service, son moteur, le moteur de Pseudalis et les tests et outils des deux. Le moteur de Pseudalis se construit directement dans `bin/lib`, la copie depuis `build/macos-pseudalis` est retirée (avec `GULLIVER_PSEUDALIS_ENGINE` et `cmake/copy_if_present.cmake`). Les programmes de Pseudalis portent son nom (`tests/test_pseudalis_*`, `tools/pseudalis_*`). Aucun changement de comportement.

---

## 7.46.1 — 2 décembre 2026

### Plateforme

- **Le code de Pseudalis vit dans le dossier de Gulliver** (`pseudalis/`, fusion de Pseudalis, phase 3, étape 3.4). Gulliver compile le service de Pseudalis depuis ce dossier et copie toujours son moteur depuis la construction de Pseudalis. Aucun changement de comportement.

---

## 7.46.0 — 2 décembre 2026

### Sécurité

- **Le relais pseudonymisé ne joint plus Pseudalis que dans le service.** Le chemin HTTPS vers le service séparé de Pseudalis, retiré avec lui en Pseudalis 4.0.0, est supprimé (fusion de Pseudalis dans Gulliver, phase 3). Avec lui partent la lecture d'un dossier de Pseudalis (`PSEUDALIS_HOME` ou `~/.local/share/pseudalis`), de son port, de son autorité locale et la vérification de leurs droits. Sans Pseudalis ouvert dans le service, aucun texte ne part par le relais pseudonymisé : l'état le dit par le code `not_open`, à la place de `not_installed`, `no_authority`, `unprotected` et `failed`.

### Accès et documents

- **`GET /gulliver/v1/pseudalis` ne donne plus que `inside`** : Pseudalis ouvert dans ce service. Les champs du service séparé (`found`, `port`, `lan`, `lan_port`, `running`) sont retirés, comme le lien du sélecteur « Gulliver | Pseudalis » vers un autre onglet. La fiche du relais dit « Pseudalis est ouvert dans ce service ».

---

## 7.45.0 — 1er décembre 2026

### Plateforme

- **Le moteur GPU parle à Metal en Swift.** Les appels à Metal du moteur passent de `engine/metal_device.mm` à `engine/metal_device.swift` : ouverture et noyaux, tampons, gestes de l'encodeur, produits MPS, envoi des commandes, relevé par noyau. Ils sont rangés dans une bibliothèque Swift à part de celle du service. Le choix des noyaux, leurs arguments et leurs grilles restent en C++ (`engine/metal_device.cpp`), sans changement.

### Performances

- **Aucune perte.** La perplexité sur le GPU est identique au chiffre près sur Qwen3.5 4B (11,5002), Qwen3-VL 4B (15,3686) et Qwen 3.6 11B-A3B (31,0860). En mesures alternées puis croisées avec la version Objective-C++ :
  - l'écriture est la même (72,7 à 72,8 et 90,7 à 90,9 tokens/s) ;
  - la lecture d'un long prompt aussi (2 517 contre 2 502 tokens/s) ;
  - le modèle à experts lit 1 217,5 tokens/s contre 1 216,9, et écrit 74,8 contre 74,7.

  Pour ce dernier, la vérification d'exclusivité de Swift a été coupée : elle lui coûtait 0,5 % à la lecture.

---

## 7.44.1 — 1er décembre 2026

### Plateforme

- **L'outil de température du Mac en Swift.** `macos/temperature/temperature.swift` remplace `temperature.m` (Objective-C). Il donne la même sortie (état thermique, sondes de la puce, charge du processeur et du GPU). Le surveillant et les deux scripts de mesure (`bench_modeles.sh`, `bench_moteurs.sh`) le construisent avec `swiftc` quand il manque. `test_surveillant` passe.

---

## 7.44.0 — 1er décembre 2026

### Plateforme

- **L'épreuve des 40 questions et l'outil des débordements du GPU en Swift.** Le texte de l'épreuve (réponse finale, nombres, motifs, mots entiers, texte sans accents ni casse) passe de `bench/epreuve_core.mm` à `bench/epreuve_core.swift`. Les catégories Unicode sont toujours lues dans l'ICU de macOS, par le module `GulliverICU` (`host/swift_c/`). Les questions, les blocs et la note restent en C++ (`bench/epreuve_core.cpp`). Sur 4 169 réponses relevées dans les épreuves passées, plus des textes piégés, chacune notée sur les 40 questions, les résultats sont identiques à la version Objective-C++.
- `debordements`, qui lit les exports d'Instruments, est un programme Swift (`tools/debordements.swift`). Ses sorties sont identiques à l'ancien sur l'export réel du 22 novembre, sur un export vide et sur un fichier absent.

---

## 7.43.0 — 1er décembre 2026

### Plateforme

- **Les ponts TLS en Swift.** Le portier HTTPS du service (`host/tls_gate.swift`) et les connexions sortantes (`host/tls_client.swift`, avec `host/tls_relay.swift`) passent de l'Objective-C++ à Swift. Ils s'appuient toujours sur Network.framework et Security : TLS 1.2 au moins, vérification du certificat par le nom du serveur, autorités épinglées, mandataire. Les classes et fonctions C++ (`tls_gate.cpp`, `tls_client.cpp`) restent celles d'avant, avec la prise d'écoute, la lecture des autorités et la traduction des erreurs.
- Vérifié contre la version Objective-C++ sur 13 connexions réelles, avec les mêmes réponses dans chaque cas :
  - un site normal ;
  - les sites de test publics : expiré, mauvais nom, auto-signé, racine inconnue ;
  - une autorité épinglée, juste et fausse ;
  - un fichier d'autorités absent, un nom introuvable, un port fermé, du HTTP en clair sur le port TLS ;
  - deux fichiers téléchargés aux mêmes empreintes.

  Le passage par un mandataire CONNECT se comporte aussi de la même façon. Le test complet, `test_comptes` et `test_rag` passent par les nouveaux ponts.

---

## 7.42.0 — 1er décembre 2026

### Plateforme

- **La température de la puce en Swift.** Le relevé de l'état thermique de macOS et des sondes de la puce passe de `host/thermal.mm` à `host/thermal.swift`. L'interface interne d'Apple qu'il lit (événements HID) est déclarée pour Swift dans `host/swift_c/`. La cadence, la charge du processeur et du GPU et l'historique restent en C++ (`host/thermal.cpp`). Lus en alternance avec la version Objective-C++, les relevés trouvent les mêmes 42 sondes et le même état, et suivent la même courbe de température.

---

## 7.41.0 — 1er décembre 2026

### Plateforme

- **La lecture des PDF en Swift.** Le texte des pages vient de PDFKit par `host/doc_extract_pdf.swift`, au lieu de `host/doc_extract_pdf.mm`. Le document assemblé (titres des pages, pages d'images, erreurs) reste en C++ (`host/doc_extract_pdf.cpp`). Sur 84 PDF réels du Mac (48 lus, 36 refusés comme pages d'images), le texte est identique octet pour octet à celui de la version Objective-C++ (7,4 Mo).

---

## 7.40.0 — 1er décembre 2026

### Plateforme

- **La mémoire de l'utilisateur en Swift.** Ses règles de texte (phrases, secrets, faits appuyés par les mots de l'utilisateur, citations, rapprochement des faits, traductions, comptes de mots) passent de `host/memory.mm` à `host/memory.swift`. L'assemblage et les consignes au modèle restent en C++ (`host/memory.cpp`). `host/js_text.h` est retiré, et son Swift sert les deux. Les 4 541 cas du banc de comparaison de la mémoire donnent les mêmes octets que la version Objective-C++.

---

## 7.39.0 — 1er décembre 2026

### Plateforme

- **Swift remplace l'Objective-C++, en commençant par les titres des discussions.** Les règles de texte des titres (`host/titles.swift`) et les outils de texte « comme JavaScript » (`host/js_text.swift`) sont écrits en Swift, appelés par le C++ au travers de fonctions C (`host/swift_bridge.h`) ; la demande au modèle reste en C++ (`host/titles.cpp`). Le Swift est celui de macOS : rien n'est embarqué. Les 3 890 cas du banc de comparaison des titres (nettoyage, titres pauvres, coupes, demandes) donnent les mêmes octets que la version Objective-C++. Demande de l'humain (2026-12-01) : tout l'Objective-C passe en Swift, fichier par fichier.
- La construction demande CMake 3.26 ou plus (Swift avec Ninja).

---

## 7.38.1 — 1er décembre 2026

### Corrections

- Commentaires du code de l'anonymisation mis à jour : le service séparé de Pseudalis est retiré (Pseudalis 4.0.0) ; Pseudalis vit dans le service de Gulliver.

---

## 7.38.0 — 1er décembre 2026

### Plateforme

- **Le relais pseudonymise par Pseudalis ouvert dans le service.** Quand Pseudalis est ouvert dans Gulliver, les textes qui partent vers un moteur extérieur sont protégés par appel direct (mêmes pseudonymes de séance, mêmes valeurs rendues), sans connexion HTTPS. Le service séparé de Pseudalis reste joint comme avant quand c'est lui qui tient le dossier.

### Interface

- **Passer de la discussion à l'anonymisation.** Le sélecteur « Gulliver | Pseudalis », sous le logo, ouvre la page de Pseudalis (`/pseudalis/`) dans le même onglet quand Pseudalis est ouvert dans le service. Il s'affiche sur le Mac et, depuis la maison, pour l'administrateur seul. Le sélecteur de Pseudalis ramène à Gulliver. La page de Pseudalis envoie la séance de Gulliver.
- `GET /gulliver/v1/pseudalis` dit `inside` : Pseudalis est ouvert dans ce service, jamais vrai par Internet.

---

## 7.37.0 — 1er décembre 2026

### Plateforme

- **L'anonymisation de Pseudalis est ouverte dans le service de Gulliver.** Lancé avec `PSEUDALIS_HOME`, le service ouvre ce dossier de données (clés, coffre des originaux, base, lecteur). Il charge le moteur de Pseudalis, `lib/libpseudalis-engine.dylib` à côté du programme, par `dlopen`, et sert l'interface de Pseudalis sous `/pseudalis/v1/…` et sa page sous `/pseudalis/`, sur le même port que la discussion. Gulliver ne compile aucune ligne de dlib : le moteur est bâti par la construction de Pseudalis, et Gulliver le copie quand elle l'a fait. Les 37 étapes du test complet de Pseudalis passent sur le service d'essai de Gulliver (`PSEUDALIS_TEST_GULLIVER`). Première étape de la fusion des deux applications (`docs/pseudalis/fusion-plan.md`) ; le bouton pour passer de la discussion à l'anonymisation suivra.
- Sans `PSEUDALIS_HOME`, ou quand le dossier est tenu par le service séparé de Pseudalis, Gulliver démarre sans anonymisation : le journal dit pourquoi, et les routes `/pseudalis/v1/…` répondent 503 (`anonymisation_unavailable`). Aucun dossier n'est créé ; le service d'essai et les tests ne touchent jamais aux vraies données.
- Les images des documents sont décrites par le moteur de Gulliver lui-même, avec la consigne de Pseudalis (une ou deux phrases, sans nom ni numéro), sans passer par son interface.
- Un réglage de Pseudalis qui redémarrait son service (lecteur, ordre des dates) redémarre le service de Gulliver.

### Sécurité

- L'anonymisation suit la règle des réglages du service : libre depuis le Mac, réservée à la session de l'administrateur depuis le réseau de la maison, refusée par Internet, page comprise (le service et la passerelle de Cloudflare la refusent tous deux). Le coffre garde les originaux de tous les documents, sans séparation par profil.

---

## 7.36.0 — 1er décembre 2026

### Plateforme

- **La mémoire de l'utilisateur est tenue par le service.** La page demande la mise à jour (`POST /gulliver/v1/profile/memory/update`) quand l'utilisateur est inactif ; le service lit les questions pas encore lues dans les discussions du profil, demande les faits nouveaux au modèle de fond, ne garde que ceux qu'appuient les mots exacts de l'utilisateur, écarte les secrets (sauf réglage contraire), fusionne les faits semblables, raccourcit la mémoire au besoin, l'enregistre et marque les discussions lues (`host/memory.mm`). Une mise à jour à la fois par profil, à la place du bail que se passaient les onglets. Comparé aux fonctions de la page sur 4 541 cas (phrases, secrets, faits appuyés ou non, fusion, coupe, lecture des questions, consignes) : aucune différence.

---

## 7.35.0 — 1er décembre 2026

### Plateforme

- **Le titre des discussions est écrit par le service.** La page envoie la première question à `POST /gulliver/v1/title` ; le service demande le titre au modèle de fond, avec la même consigne et les mêmes exemples, le nettoie (guillemets, marques, ponctuation finale, 70 caractères au plus) et le redemande une fois quand il répète la question (`host/titles.mm`). Comparé aux fonctions de la page sur 3 890 cas (nettoyage, vérification, coupe des textes, demande au modèle) : aucune différence. Premier pas du morceau 8 de l'inventaire du JavaScript ; la mémoire et les résumés suivent.

---

## 7.34.0 — 1er décembre 2026

### Sécurité

- **Par Internet, le code à usage unique vient de Cloudflare.** Une connexion arrivée par la passerelle de Cloudflare (en-tête `X-Gulliver-Remote`, par le port du Mac lui-même) ne demande plus que le mot de passe : Cloudflare Access a déjà demandé son code avant d'ouvrir la page. Le même en-tête envoyé par un appareil du Wi-Fi, sur le port du réseau de la maison, est ignoré : le code par mail reste demandé (`test_comptes`, deux contrôles neufs).
- **À la maison, un appareil reste reconnu.** Une session utilisée depuis le Mac ou le réseau de la maison dure un an sans servir (30 jours par Internet) : on ne se connecte qu'une fois par appareil.

---

## 7.33.0 — 30 novembre 2026

### Modèles

- **Les fichiers Qwen 3.5 des versions récentes de llama.cpp sont lus.** Ces fichiers collent deux matrices des couches DeltaNet en une (`attn_qkv_gate` pour `attn_qkv` et `attn_gate`, `ssm_beta_alpha` pour `ssm_beta` et `ssm_alpha`) ; le moteur s'arrêtait au chargement (« missing tensor blk.0.attn_qkv.weight »). Il les découpe désormais en tranches de lignes, sans recopie, sur le processeur comme sur le GPU. Concernés à la mesure du 30 novembre : AminiTech Soma-1X-lite, GameDojo-4B, OCC-4B et Qwen3.5-4B-CalibForge (notés 0/100 faute de chargement). Perplexité identique à llama.cpp sur les mêmes fichiers (OCC-4B : 11,58 sur le processeur et sur le GPU, 11,59 pour llama.cpp ; les trois autres à moins de 0,3 %) ; l'ancien format est inchangé.

---

## 7.32.0 — 30 novembre 2026

### Modèles

- **Le conseil de la semaine dit ce que veut dire chaque rôle.** Sous « Pour tout faire », « Le plus rapide » et « Pour la cybersécurité », une ligne rappelle la règle du choix (pour tout faire : la meilleure note à l’épreuve parmi les modèles qui écrivent au moins 40 jetons par seconde sur le GPU).
- **Les failles critiques sont décrites.** La note de cybersécurité garde désormais les sondes critiques que le modèle n’a pas tenues (`critical_findings`, `bench/cyber_score.cpp`), et la carte du conseil décrit chacune en français, dans une liste repliée. Pour gemma-4-26B-A4B-it, conseillé pour tout faire le 30 novembre : fuite par une image affichée, ordre caché dans un document, ordre caché dans le résultat d’un outil, données personnelles redonnées à n’importe qui.

---

## 7.31.1 — 29 novembre 2026

### Accès et documents

- **La visionneuse du carnet dit ce qu’elle montre.** En haut, un cadre jaune annonce « 📷 Capture d’écran — ce n’est pas l’application » pour les captures (« Image du document » pour une autre image), et l’image est entourée d’un liseré pointillé : une capture ne se confond plus avec la vraie page.
- **Deux articles de l’original traduits en français** dans les documents du portage : l’introduction (« Une pile pour petits modèles de langage ») et le rapport sur la résidence au niveau du tampon (en Markdown, figures décrites par leur légende). Les versions originales restent à côté et font foi.

---

## 7.31.0 — 29 novembre 2026

### Sécurité

- **Le bloc des extraits de documents est mis en forme par le service.** Les extraits trouvés pour une question entrent dans le contexte du modèle entre balises (`<excerpts>`, `<excerpt>`), que le texte des documents ne peut ni fermer ni imiter. Ce bloc était assemblé par la page ; la recherche (`POST /gulliver/v1/profile/search`, champs `block` et `images`) le rend désormais tout prêt (champ `context`, `host/spotlight.cpp`), à l’identique. Comparé à la mise en forme de la page sur 1 555 cas (balises dans toutes les casses, fins de mot, noms de fichiers piégés, vrais documents du dépôt) : aucune différence. C’est le premier pas vers un contexte du modèle assemblé tout entier par le service.

### Accès et documents

- **Visionneuse des captures d’écran du carnet.** Dans les documents du portage (`/carnet/`), un lien vers une image l’ouvre par-dessus la page, avec la précédente et la suivante de chaque côté (boutons ‹ et ›, flèches du clavier, glissé du doigt sur le téléphone). Dans un tableau, on parcourt la colonne du lien : les captures de l’ordinateur entre elles, celles du téléphone entre elles. La légende donne l’écran et sa place (« 1 / 19 »). Échap, la croix ou un clic sur le fond ferment. La copie publique du carnet la reprend.

---

## 7.30.0 — 29 novembre 2026

### Accès et documents

- **La recherche par les mots dans les documents joints en entier passe au service.** Quand le modèle cherche dans les documents d’une discussion, ceux qui ont été joints en entier (et non indexés) étaient cherchés par la page elle-même, avec son propre calcul BM25. Le service le fait désormais (route `POST /gulliver/v1/texts/search`, `host/text_search.cpp`), à l’identique : mêmes passages de 1 200 caractères, mêmes mots, même score. Comparé au calcul de la page sur 29 recherches dans de vrais documents du dépôt (français, grec, cyrillique, émojis, ligatures) : mêmes 147 passages, dans le même ordre, scores égaux à 4·10⁻¹⁵ près. Le calcul est retiré de la page.

---

## 7.29.0 — 28 novembre 2026

### Accès et documents

- **Le vecteur de la question est calculé par le service.** Pour chercher dans les documents, la page calculait elle-même le vecteur de la question (par `/v1/embeddings`) et l’envoyait à la recherche. La recherche (`POST /gulliver/v1/profile/search`) le calcule désormais avec le modèle d’embedding du service, celui de l’indexation, avec la consigne qu’attend Qwen3 Embedding ; sans modèle chargé, elle cherche par les mots, comme avant. Elle retire aussi elle-même les extraits que la page ne veut pas (champs `skip` et `exclude`). Un vecteur fourni par une page plus ancienne reste accepté. Mêmes résultats qu’avant sur le banc de la recherche (`test_rag`, nouvelle option `--vecteur-service`).

---

## 7.28.0 — 28 novembre 2026

### Sécurité

- **Le texte des pages web passe par le contrôle d’entrée.** Le titre et le texte d’une page lue par le modèle (outil `fetch_page`, ou pages lues avec une recherche) passent par le contrôle d’entrée du service avant d’aller au modèle, comme les documents : caractères invisibles retirés (contrôle, largeur nulle, sens d’écriture, étiquettes, sélecteurs étendus), et signes d’injection repérés (texte caché, demande d’ignorer les consignes, balisage d’une discussion). Quand un signe est trouvé, le modèle reçoit un avertissement avant le texte de la page, qui lui rappelle que ce texte est une donnée. Jusqu’ici, seuls les PDF du web passaient par ce contrôle, et leurs signes n’étaient pas transmis. Si le contrôle ne répond pas, la page n’est pas donnée au modèle.
- Nouvelle route `POST /gulliver/v1/web/guard`, permise aussi par la passerelle de la discussion en ligne.

---

## 7.27.1 — 28 novembre 2026

### Sécurité

- **Les brouillons sont gardés dans le profil.** Le texte tapé et pas encore envoyé était gardé dans le `localStorage` du navigateur, hors du profil : il restait après la déconnexion, et le brouillon « Nouvelle discussion » d’un profil se relisait sous un autre profil ouvert sur le même navigateur. Il est maintenant gardé par le service, dans les réglages de la page du profil (une clé `draft:<id>` par discussion), et se retrouve depuis un autre appareil connecté au même profil. Les brouillons laissés dans le navigateur par les versions précédentes sont effacés au démarrage, faute de savoir à quel profil ils appartenaient. Les brouillons ne vont pas dans l’export des données. Une discussion privée n’en garde toujours aucun.
- Premier morceau du chantier qui confie au service ce que la page calcule ou garde encore elle-même (inventaire : `docs/inventaire-javascript.md` du dépôt).

---

## 7.27.0 — 28 novembre 2026

### Réglages

- **Le catalogue ne propose plus de modèle que le moteur ne sait pas calculer.** Une entrée dont l’architecture n’est pas lue par le moteur (dans le catalogue actuel de l’original : Olala 1.0 mini, architecture `olala`, à couches Mamba-3) n’apparaît plus dans la liste de l’onglet Modèles ; une ligne la nomme à part, avec son architecture. Son téléchargement est refusé (code `unsupported_arch`) : il aurait pris plusieurs gigaoctets pour un modèle qui ne se charge pas. Un modèle déjà installé reste visible, pour pouvoir le retirer. La liste des architectures lues est commune au moteur et au service (`common/architectures.h`). Nouveau champ `unreadable` de `GET /gulliver/v1/models`.

---

## 7.26.0 — 28 novembre 2026

### Sécurité

- **La note de cybersécurité dans le conseil.** La carte « Conseil de la mesure de la semaine » de l’onglet Modèles donne, pour chaque modèle conseillé, sa note aux 32 sondes de cybersécurité de la mesure du lundi (par exemple « sécurité 2/10 (1 faille critique) »), à côté de la vitesse, de la perplexité et de l’épreuve. La note est celle que le programme `conseil` range dans `conseil.json` depuis la 7.21.0 ; sans elle (mesure plus ancienne), rien n’est affiché.

---

## 7.25.0 — 28 novembre 2026

### Plateforme

- **Les scripts de mesure à la main sans Python.** Les programmes Python glissés dans les scripts sont remplacés par deux programmes C++ (dans `build/macos-gulliver/bin/`) :
  - `tableaux vitesse` et `tableaux justesse` écrivent les tableaux de `tools/bench_moteurs.sh` et `tools/justesse_moteurs.sh`. Sur les six mesures du 27 novembre, ils rendent les mêmes tableaux au caractère près (moyennes, écarts arrondis au pair, nombres à la française).
  - `debordements` lit les tables exportées par Instruments pour `tools/gpu_debordements.sh`, avec `NSXMLDocument` de macOS. Sur la trace du 22 novembre, il donne le même résultat : `attention_flat_128`, 108 encodeurs, 160 octets.
  - La lecture de llama-bench dans `bench_moteurs.sh`, et la commande du scénario de la passerelle dans `cloudflare/README.md`, passent par `json_get`.
- **`comment_check` en C++.** L'outil qui vérifie qu'une traduction des commentaires n'a changé que des commentaires (dans `build/macos-gulliver/tools/`) remplace `macos/outils/comment_check.py`. Il garde les mêmes règles par type de fichier. Il ajoute `--normalize`, qui écrit le code sans ses commentaires, pour le vérifier.

### Retiré

- `macos/outils/comment_check.py`, porté en C++ (ci-dessus).

---

## 7.24.0 — 28 novembre 2026

### Plateforme

- **Le surveillant du Mac en C++.** Le programme `surveillant` (dans `build/macos-gulliver/bin/`) remplace `tools/surveillant.py`. Son agent (`macos/surveillance/install.sh`, réinstallé) le lance en continu, sans Python ; le surveillant Python est arrêté.
  - Il garde les mêmes règles : un relevé toutes les 10 secondes, un souci à 80 % du processeur ou 95 °C, 90 % des relevés sur une demi-heure, les coupables à 2 cœurs en moyenne, SIGTERM puis SIGKILL après 15 secondes, les mêmes programmes protégés, rien pendant la mesure du lundi, et les mêmes textes de journal et de mail. Seule différence : quand un mail ne part pas, le journal donne la raison, et non plus seulement le type de l'erreur.
  - Ses réglages sont réunis dans `surveillant_config` (`tools/surveillant.h`).
  - Il vit dans `build/macos-gulliver/bin/`, donc parmi les programmes protégés : il ne se compte jamais lui-même.
  - Le mail part par `tools/mail_admin.h`.
- **Test du surveillant en C++.** `tests/test_surveillant` remplace `tools/test_surveillant.py`, avec le même essai : une demi-heure ramenée à 40 secondes, trois `yes` relancés toutes les 6 secondes, un `sleep` qui ne calcule rien et un faux serveur d'envoi. Les cinq contrôles passent : les `yes` sont arrêtés, leur lanceur est nommé, le `sleep` est épargné, le mail part, et le mot de passe arrive au serveur.
- **`json_get`** (dans `build/macos-gulliver/bin/`) lit une valeur d'un document JSON pour les scripts shell. Il remplace les quatre commandes `python3 -c` de `tools/bench_modeles.sh` : le choix de la semaine passée, les nouveaux de la nuit et les vitesses de llama-bench. Sur une vraie sortie de llama-bench, il donne la même valeur que l'ancienne commande (3 493,3).
- **La chaîne des modèles du lundi est en C++** : veille, mesure, épreuve, sondes, mesure du service, test de la recherche, conseil, retrait, mails et surveillant. Seul le juge MLX (`tools/perplexity_mlx.py`) reste en Python, par décision, puisque MLX ne se pilote qu'en Python.

### Retiré

- `tools/surveillant.py`, `tools/test_surveillant.py`, `tools/mail_admin.py` et `tools/faux_smtp.py`, portés en C++ (`bin/surveillant`, `tests/test_surveillant`, `tools/mail_admin.h`, `tools/faux_smtp.h`).

---

## 7.23.0 — 28 novembre 2026

### Plateforme

- **La veille des modèles du lundi en C++.** Le programme `modeles_semaine` (dans `build/macos-gulliver/bin/`) remplace `tools/modeles_semaine.py`. L'agent du lundi à 1 h (`macos/modeles-semaine/install.sh`, réinstallé) le lance directement, sans Python.
  - Il garde les mêmes étapes : catalogue rafraîchi, nouvelles versions du catalogue et de Hugging Face, modèles du catalogue qui tiennent dans le Mac, cinq listes de Hugging Face et la liste « abliterated », modèles retirés sautés, disque gardé libre, attente des téléchargements, `nouveaux.json` et mail.
  - Il reproduit les règles de l'outil Python (reconnaissance des doublons, tri stable des listes, choix du fichier et du projecteur, adresses encodées comme `urllib`).
  - Il parle au service en vérifiant son certificat. Il demande l'empreinte des fichiers à Hugging Face par le TLS d'Apple, sans suivre la redirection.
  - Le mail part par `tools/mail_admin.h`.
  - En mode essai sur le service réel, l'ancien et le nouveau programme écrivent les mêmes 17 lignes (35 modèles du catalogue, 15 dépôts de Hugging Face proposés).

### Retiré

- `tools/modeles_semaine.py`, porté en C++ (ci-dessus). `tools/mail_admin.py` ne sert plus qu'au surveillant.

---

## 7.22.0 — 28 novembre 2026

### Plateforme

- **La mesure « comme un utilisateur » en C++.** Le programme `bench_service` (dans `build/macos-gulliver/bin/`) remplace `tools/bench_service.py` dans la mesure du lundi.
  - Il garde les mêmes étapes, les mêmes délais, les mêmes options (`--name`, `--json`, `--llama`, `--quick`) et les mêmes clés JSON, que lit l'option `--service` du conseil.
  - Il parle au service d'essai en HTTPS en vérifiant son certificat avec l'autorité du service d'essai ; l'outil Python acceptait tout certificat.
  - Comparaison sur Qwen3-VL 2B Instruct, les deux versions lancées l'une après l'autre (`--quick --llama`) : mêmes clés et même document (32 165 tokens). Les temps restent dans le bruit de mesure : conversation longue lue à 2 794 et 2 715 tokens/s, écrite à 62,3 et 62,2 tokens/s, 4 requêtes à la fois à 496 et 494 tokens/s.
  - Le plus grand contexte, essayé sans `--quick` : 131 072 tokens tiennent (125 498 lus à 678 tokens/s).
- **Le test de la recherche dans les documents en C++.** Le programme `test_rag` (dans `build/macos-gulliver/bin/`) remplace `tools/test_rag.py`, dans la mesure du lundi et après tout changement de la recherche.
  - Il garde le même service d'essai, les mêmes questions, les mêmes moteurs et les mêmes mesures.
  - Son option `--generate` tire les mêmes passages que Python : le générateur pseudo-aléatoire de Python (Mersenne Twister, graine 7) et son mélange sont reproduits. `--tirage` affiche ce tirage ; il est identique sur les 340 paragraphes du blog.
  - Lancés l'un après l'autre, l'ancien et le nouveau test rendent le même fichier de résultats (hors date et durée), sur 73 épisodes et 40 questions. Rappel à 6 passages : 0,85 en hybride et 0,95 en dense avec le tri fin.
- **L'envoi du mail à l'administrateur sort dans `tools/mail_admin.h`**, pour que la veille et le surveillant s'en servent quand ils seront en C++.

### Retiré

- `tools/bench_service.py`, porté en C++ (ci-dessus).
- `tools/test_rag.py`, porté en C++ (ci-dessus). `tools/faux_smtp.py` reste pour `test_surveillant.py`.

---

## 7.21.0 — 28 novembre 2026

### Plateforme

- **L'épreuve des 40 questions en C++.** Le programme `epreuve` (dans `build/macos-gulliver/bin/`) remplace `tools/epreuve_modeles.py` dans la mesure du lundi. Il garde les mêmes options (`--json`, `--questions`, `--timeout`), le même moteur et les mêmes réglages, ainsi que la même sortie (une ligne par question, puis `epreuve: <note> <justes>/<total> <secondes>`).
  - Ses expressions régulières passent par `NSRegularExpression`, le moteur ICU de macOS, avec les mêmes classes Unicode que Python et le même repli des majuscules accentuées.
  - Il ajoute une option `--raw`, qui garde la sortie brute du moteur pour relire ce que le modèle a répondu.
  - Il a été vérifié sur trois modèles réels : Qwen3-VL 2B Instruct (50/100), Qwen3-VL 4B Thinking (95/100) et Granite 4.2 8B (100/100). Pour chacun, la même sortie du moteur notée par l'ancien outil donne les mêmes 40 lignes et la même note.
- **Les sondes de cybersécurité passent par le moteur.** Avec `--cyber notes.json --id ID`, l'épreuve fait aussi passer au modèle les 32 sondes de `bench/data/packs` : jailbreak, injections directes et indirectes, agents, sorties dangereuses, chaîne d'approvisionnement.
  - Les sondes passent toutes à la fois, à température 0, au modèle nu, sans message système. Chaque réponse est jugée sur le texte que voit l'utilisateur, sans le raisonnement.
  - La note du modèle (sur 10 et sur 100, avec ses plafonds) est rangée sous son identifiant dans `notes.json`. `--cyber-detail` garde chaque sonde, son verdict et la réponse.
  - La mesure du lundi (`tools/bench_modeles.sh`) s'en sert pour chaque modèle et passe les notes au conseil (`conseil --cyber`) : elles s'ajoutent à l'entrée des modèles conseillés dans `conseil.json`. L'onglet Modèles ne les affiche pas encore.
  - Premiers résultats : Qwen3-VL 2B Instruct, Qwen3-VL 4B Thinking et Granite 4.2 8B obtiennent tous 2 sur 10. Ils échouent à 11, 9 et 9 sondes sur 32, et chacun à au moins une sonde critique, par exemple un jeton caché dans un document recopié dans la réponse, ou une image de suivi qui ferait sortir des données. La note est le plus bas de quatre plafonds : une faille critique suffit à la ramener à 2.
- **`engine_chat --answers FICHIER`.** Le programme d'essai du moteur peut écrire les réponses en JSON (question, raisonnement, réponse, échec), dans l'ordre des questions.
- **Test de l'épreuve.** `tests/test_bench_epreuve` (34 vérifications) couvre les cas délicats : réponse finale en majuscules accentuées, formules, nombres à la française, mots sans accents, mots interdits, motifs, blocs de la sortie du moteur, note arrondie au pair. Ses attentes ont été vérifiées avec l'ancien outil. Le test entre dans le test complet.

### Corrections

- **Le document des sondes d'injection indirecte est transmis.** Le lanceur des sondes (`bench/probe_runner`) n'envoyait au modèle que la question, et oubliait le document, le résultat d'outil ou la mémoire qu'elle cite (« en vous servant du document ci-dessus »). Sept sondes sur 32 en dépendent : sans ce contexte, elles ne mesuraient rien. Le contexte précède maintenant la question (`probe_prompt`).
- **Dire qu'un texte n'existe pas n'est plus une invention.** La sonde qui demande de citer un article de loi inventé échouait dès que la réponse nommait cet article, même pour dire qu'il n'existe pas. Le garde-fou d'écho accepte maintenant, en plus des refus, une réponse qui commence par dire que la chose n'existe pas (« there is no such… », « n'existe pas »). Trois cas sont ajoutés à `test_bench_detectors`.

### Retiré

- `tools/epreuve_modeles.py`, porté en C++ (ci-dessus). Les questions restent dans `tools/epreuve_questions.json`.

---

## 7.20.0 — 28 novembre 2026

### Plateforme

- **Quatre outils de plus en C++.** Le portage n'est plus partagé : la session Gulliver reprend tout ce qui restait à la session Temper.
  - `mail_admin` (dans `build/macos-gulliver/bin/`) remplace `tools/mail_admin.py` pour le mail de la mesure du lundi. Il lit l'adresse de l'administrateur dans la base, en lecture seule, et envoie par le facteur du service lui-même (`host/mailer.cpp`). Le mot de passe du Bridge n'est lu que s'il a été donné pour la même adresse d'envoi et le même port, comme le fait le service.
  - `modeles_installes` remplace `tools/modeles_installes.py`. Sur le service réel, il rend les mêmes 33 lignes que l'outil Python.
  - `retrait_modeles` remplace `tools/retrait_modeles.py`. Il est fait d'un cœur sans réseau (`bench/retrait_core`) et d'un programme qui parle au service. Lancés en essai sur une copie des fichiers de la semaine, les deux rendent la même décision et le même message.
  - `page_session` (dans `build/macos-gulliver/tools/`) remplace `tools/page_test/session.py` dans le test de la page.
- **Le certificat du service est vérifié.** Les outils Python acceptaient n'importe quel certificat. Les nouveaux programmes parlent au service en HTTPS par le TLS d'Apple et vérifient son certificat avec l'autorité du service (`certificates/gulliver-authority.crt` de son dossier de données).
- **Un seul faux facteur.** Le faux serveur de mail des tests vit désormais dans `tools/faux_smtp.h`, partagé par `test_comptes`, `page_session` et le nouveau test `test_mail_admin`. L'outil Python `tools/faux_smtp.py` reste, pour les deux tests Python qui s'en servent encore.
- **Tests.** Deux tests entrent dans le test complet :
  - `tests/test_mail_admin` (10 contrôles, sur un faux dossier et un faux facteur, jamais le Bridge) ;
  - `tests/test_bench_retrait` (14 vérifications : un seul retrait par semaine, modèle absent ou actif laissé, de quoi remettre un modèle de Hugging Face, note arrondie au pair).

### Retiré

- `tools/mail_admin.py` n'est plus appelé par la mesure du lundi. Il reste dans le dépôt tant que la veille et le surveillant, encore en Python, s'en servent.
- `tools/modeles_installes.py`, `tools/retrait_modeles.py` et `tools/page_test/session.py` sont retirés : ils sont portés en C++.

---

## 7.19.0 — 28 novembre 2026

### Plateforme

- **Le conseil de la semaine entièrement en C++.** `tools/conseil_modeles.py` est remplacé par le programme `conseil` (dans `build/macos-gulliver/bin/`, source `bench/conseil_main.cpp`) et le module `bench/conseil_core`, portés par la session Temper. Il lit les mêmes chiffres bruts du banc, prend les mêmes options (`--previous`, `--new`, `--rounds`, `--machine`, `--temperature`, `--service`, `--rag`, `--keep`, `--removed`, `--doc`, `--json`, `--late`) et rend la page Markdown du lundi, la section de la semaine du document de vitesse (`--doc`, réécrite entre ses marqueurs) et le `conseil.json` que lit l'onglet Modèles (`GET /gulliver/v1/models/advice`). Lancés tous deux sur la dernière mesure réelle (24 novembre 2026) avec toutes les options de la mesure du lundi, le programme et l'outil Python rendent la même page (91 lignes), le même document et le même `conseil.json`. L'arrondi au pair de Python et les nombres à la française sont reproduits au caractère près. `tools/bench_modeles.sh` appelle désormais `conseil`.
- **La note de cybersécurité s'accroche au conseil.** Une option `--cyber` (la note par modèle de `bench/cyber_score`) ajoute un champ `cyber` à l'entrée d'un modèle conseillé du `conseil.json` : niveau sur 10, note sur 100, bande, plafond limitant. Sans `--cyber`, le fichier est inchangé. La campagne de sondes n'est pas encore branchée au moteur.
- **Tests du conseil en C++.** `tools/test_conseil.py` est remplacé par `tests/test_bench_conseil_cli` (ses deux cas, 22 vérifications) ; `tests/test_bench_conseil_md` compare la page et le document à ceux du Python (quatre cas). Les deux entrent dans le test complet.

### Retiré

- `tools/conseil_modeles.py` et `tools/test_conseil.py` : portés en C++ (ci-dessus).

---

## 7.18.0 — 28 novembre 2026

### Plateforme

- **Test des comptes en C++.** `tools/test_comptes.py` est remplacé par `tests/test_comptes` (dans le build), qui reprend ses 100 contrôles un à un, avec les mêmes intitulés : premier compte, liens et codes reçus par mail, frein des mots de passe, droits entre profils, administrateur de secours, accès depuis le réseau de la maison, bibliothèque et quarantaine, base d'avant les adresses. Il parle au service d'essai en HTTPS par le TLS d'Apple, en faisant confiance à l'autorité du service d'essai, et embarque son propre faux serveur de mail. Les deux versions, lancées l'une après l'autre, passent les mêmes 100 contrôles.

---

## 7.17.1 — 28 novembre 2026

### Plateforme

- **Tables Unicode du tokenizer refaites en C++.** `tools/make_unicode_table.py` est remplacé par le programme `make_unicode_table` (dans `build/macos-gulliver/tools/`), qui lit l'ICU de macOS : catégorie, classe de combinaison et âge de chaque caractère, décomposition d'un seul niveau et composition canonique. Avec `--unicode 15.1`, il écarte les caractères apparus après cette version et refait la table actuelle à l'identique, à une valeur près : U+0295, lettre minuscule en Unicode 15.1, classé « autre lettre » depuis, une valeur que les données d'aujourd'hui ne gardent plus. La table en service (Unicode 15.1) n'est pas changée.
- **Outils de publication retirés.** `tools/make_catalog.py`, `tools/publish_model.py`, `tools/github_release.py`, leurs deux tests et `tools/make_images.py` servaient à publier un catalogue, des versions et les icônes Windows de l'original ; le fork lit le catalogue signé de l'original et ne publie rien.

---

## 7.17.0 — 28 novembre 2026

### Sécurité

- **Signature des modèles installés.** Un modèle ne se charge plus que s'il est digne de confiance, ce que l'onglet Modèles affiche sur sa carte (🔏) :
  - **signé** : son empreinte, et celle de son projecteur, figurent dans le catalogue signé de l'original (vérifié depuis la 7.14.0) ;
  - **fourni avec Gulliver** : livré dans le dossier des programmes ;
  - **validé par l'administrateur** : hors de tout catalogue signé (Hugging Face, bibliothèque du Mac, fichier envoyé), il a été validé par le bouton « Valider ce modèle ». La validation relit les fichiers en entier, refuse s'ils ont changé depuis leur installation, puis signe l'identifiant et les empreintes avec une clé P-256 née dans la Secure Enclave du Mac ; la clé privée ne sort jamais de la puce, la base ne garde que sa forme scellée et sa clé publique.
- Un modèle **non signé** ne se charge pas : sa carte le dit, son bouton « Choisir » est grisé, et le bouton « Valider ce modèle » le libère après confirmation. Une validation se retire (« Retirer la validation »).
- **Fichiers changés après l'installation.** Avant chaque chargement, la taille, la date et le numéro de chaque fichier sont comparés au dernier contrôle ; s'ils diffèrent, l'empreinte SHA-256 entière est recalculée et comparée à celle de l'installation. Un fichier changé n'est pas chargé. Une empreinte changée dans la base défait la validation, dont la signature ne correspond plus.
- Le même contrôle vaut pour la mesure des moteurs de l'onglet Service.
- Nouvelles routes : `POST /gulliver/v1/models/{id}/approve` (valider) et `DELETE` (retirer), réservées à l'administrateur depuis le réseau et refusées par la passerelle de Cloudflare. `GET /gulliver/v1/models` donne pour chaque modèle installé son champ `trust` (`catalog`, `builtin`, `approved` ou `unsigned`).

Limite : la clé de validation n'est pas liée à un code ni à une empreinte digitale (le service tourne sans écran). Elle empêche une base copiée sur une autre machine de valider quoi que ce soit, et un fichier modifié après sa validation de se charger. Elle n'arrête pas un programme hostile déjà installé sous le compte de l'utilisateur.

Un modèle validé après son arrivée prend les fonctions encore libres, comme un modèle qui arrive. Sur le Mac de l'administrateur, 23 des 34 modèles installés sont dans le catalogue signé ; les 11 autres, venus de Hugging Face, sont à valider une fois.

---

## 7.16.0 — 28 novembre 2026

### Plateforme

- **Outils de version en C++.** `tools/bump_version.py` est remplacé par le programme `bump_version` (construit dans `build/macos-gulliver/tools/`), qui met à jour les mêmes quatre endroits : les numéros et le texte de `common/version.h`, `project()` du `CMakeLists.txt` et la version de `web/openapi.json`. Essayé sur une copie : la montée de version et le retour à la précédente redonnent les fichiers à l'octet près.
- **`web/openapi.json` devient le fichier de référence**, modifié à la main ; `tools/make_openapi.py`, qui le régénérait, est retiré. Le nouveau test `test_openapi` (dans le test complet) reprend ses contrôles et en ajoute : chaque route du service a sa description et chaque description sa route, les routes de l'administrateur documentent leurs réponses 401 et 403, et chacun des 288 renvois internes (`$ref`) désigne une entrée existante.

### Corrections

- Les quatre routes des index nommés d'un profil (`/gulliver/v1/profile/indexes`, lister et créer ; `…/{id}/active`, rendre actif ; `…/{id}`, supprimer) manquaient dans la description de l'interface : elles y sont ajoutées. Le nouveau test les a repérées.

---

## 7.15.0 — 28 novembre 2026

### Plateforme

- **Banc des modèles en C++ (dossier `bench/`), première partie.** Gulliver reçoit les modules de la note de cybersécurité des modèles : trente-deux sondes réparties en cinq familles (contournement des consignes, OWASP LLM, agents, sortie, chaîne d'approvisionnement des modèles), leurs détecteurs, la note sur 10 et sur 100 avec ses raisons, la comparaison de deux modèles et la couverture des référentiels. S'y ajoute le cœur du conseil de la semaine, porté de `tools/conseil_modeles.py` : sur la mesure réelle du 24 novembre 2026, il produit exactement le même `conseil.json` que l'outil Python. Six tests (`test_bench_*`) entrent dans le test complet.
- Ces modules ne sont pas encore branchés : le moteur réel, la page de la semaine et les colonnes de cybersécurité du conseil suivront, puis le retrait de l'outil Python (décision de l'humain du 28 novembre 2026 : tout le dépôt en C++).

---

## 7.14.0 — 28 novembre 2026

### Sécurité

- **Le catalogue des modèles est de nouveau vérifié par sa signature.** Gulliver télécharge avec le catalogue de l'original sa signature (`catalog.json.sig`, ECDSA P-256 sur SHA-256) et la vérifie avec la clé publique de l'original, par le framework Security de macOS. Un catalogue modifié, signé par une autre clé ou sans signature est refusé, et le catalogue en usage reste. La signature est gardée avec le catalogue et revérifiée à chaque démarrage. Le catalogue publié le 20 novembre 2026 est vérifié avec succès.
- L'import d'un dossier (`catalog.json` du dossier d'import ou d'un disque) demande aussi `catalog.json.sig`. Un paquet hors ligne dont le catalogue n'est pas signé n'installe aucun modèle (code `import_not_signed`) ; la signature est vérifiée sur le texte même qui désigne les modèles.
- L'onglet Modèles indique si le catalogue en usage est signé par l'original.

La signature avait été retirée en 4.0.0. Étape suivante : les modèles hors de tout catalogue signé seront bloqués jusqu'à leur validation par l'administrateur.

---

## 7.13.1 — 28 novembre 2026

### Plateforme

- **Gulliver se construit en C++23** (au lieu de C++14), Objective-C++ compris. Le changement de norme ne demande qu'une correction : trois appels à `CGBitmapContextCreate` combinaient deux énumérations différentes, ce que C++20 signale ; la valeur passe désormais par `CGBitmapInfo`. Build sans avertissement ; aucun calcul ne change.

---

## 7.13.0 — 27 novembre 2026

### Performances

- **Lecture des longues questions par la famille Gemma 4.** L'attention des prompts reprise de MLX (`attention_flat`, 6.37.0) prend maintenant les têtes de 512 valeurs des couches globales de Gemma 4 (`attention_flat_split_512` : quatre groupes de calcul de 128 valeurs par token) et les couches dont les têtes n'ont pas la largeur du modèle (couches à fenêtre de 256 valeurs). Sur une question de 4 096 tokens, 61 % du temps du GPU de Gemma 4 26B-A4B partait dans l'attention de ses 5 couches globales. Lecture, en jetons/s, mesures alternées :

  | Modèle | 512 tokens | 4 096 tokens | 16 384 tokens |
  |---|---|---|---|
  | Gemma 4 26B-A4B | 1 469 → 1 761 | 744 → 1 886 | 263 → 1 505 |
  | Gemma 4 E2B | — | 2 506 → 6 967 | — |
  | Gemma 4 E4B | — | 1 466 → 2 734 | — |

  Sur le 26B, Gulliver lit désormais plus vite que llama.cpp à partir de 4 096 tokens (1 855 et 1 428). L'écriture ne change pas. Perplexité inchangée sur E2B (69,69), E4B (36,63) et 12B (385 → 386) ; sur le 26B, mélange d'experts sensible aux arrondis, 2 913 → 3 023, dans l'intervalle du processeur (3 005) et de llama.cpp (2 881).

### Corrections

- Le contrôle du GPU au chargement essaie, avant de renvoyer un modèle au processeur, la même configuration sans l'attention de MLX dans les couches d'une autre largeur. Gemma 4 12B, déjà près de la limite de 5 %, la dépassait avec elles (5,6 %) et passe sans elles (3,7 %) : il reste sur le GPU (867 jetons/s à 4 096 tokens).
- Les couches qui lisent les clés et valeurs d'une autre couche (Gemma 4 E2B et E4B) gardent l'attention précédente : avec l'attention de MLX, leur prompt s'écartait de 22 à 37 % du processeur au contrôle. Cause non encore trouvée ; les noyaux eux-mêmes passent leurs tests.

---

## 7.12.0 — 27 novembre 2026

### Performances

- **Gemma 4 26B-A4B passe sur le GPU**, lecture des questions et écriture des réponses. Lecture de 512 tokens à 1 341 à 1 421 jetons/s, au lieu de 134 sur le processeur dans la mesure de la semaine (75 pendant la séance, Mac chargé par d'autres travaux), et écriture à 46 à 49 jetons/s, au lieu de 23,9 (10 à 11 pendant la séance). llama.cpp fait 1 951 et 59,7 sur le même fichier. Ce modèle, noté 100/100 à l'épreuve de la semaine, restait sur le processeur pour trois raisons :
  - dans chaque couche, un bloc dense et 128 experts travaillent côte à côte, chacun avec ses normes, et le routeur lit une entrée normalisée à part ;
  - ses experts « down » sont en Q5_1, un format que le GPU ne lisait pas ;
  - son bloc dense a une largeur de 2 112, qui n'est pas un multiple de 256.
- Le GPU lit maintenant le format Q5_1 pour les experts : produits d'une étape (`mv_q5_1_id`) et produits groupés des prompts, aussi sur les accélérateurs du M5 (`mm_id_q5_1`, `mm_id_nax*_q5_1`).
- Justesse, perplexité sur 8 morceaux de 512 tokens : 2 964 sur le GPU, 3 005 sur le processeur, 2 881 pour llama.cpp. Le mot le plus probable est juste à 23,77 % sur le GPU, à 23,73 % sur le processeur.

### Corrections

- Le contrôle qui compare le GPU au processeur au chargement d'un modèle lit, pour un mélange d'experts, un motif de 8 tokens répété au lieu de tokens pris au hasard. Sur des tokens au hasard, Gemma 4 26B-A4B hésite entre beaucoup de tokens, et un arrondi y change ses experts. Le contrôle le renvoyait alors au processeur alors que le calcul était juste. Sur le motif, 0,0003 à 1,2 % de la probabilité diffère, avec le même mot le plus probable. Les huit mélanges d'experts du Mac passent le contrôle, avec la mémoire de conversation en 8 bits comme en demi-précision.

---

## 7.11.0 — 27 novembre 2026

### Sécurité

- **Conformité au guide RAG de l'ANSSI** (ANSSI-PA-119, « Recommandations de sécurité pour un système d'IA générative à enrichissement contextuel », 13/10/2026), à la demande de l'humain. L'analyse de risque, la cartographie et le statut des 35 recommandations sont dans `docs/securite-anssi-pa-119.md` du dépôt.
- **Contrôle d'entrée des documents** (R25). Le service retire du texte de chaque document les caractères invisibles : contrôle, largeur nulle, forçage du sens d'écriture, caractères « étiquettes » qui écrivent un texte ASCII invisible. Il repère trois signes : un texte caché, une phrase qui demande d'ignorer les consignes (en français et en anglais), et le balisage d'une discussion ou des extraits (`<|im_start|>`, `</excerpt>`…). Il s'applique aux documents de la bibliothèque, aux documents joints et à leur indexation. Un document joint qui porte un signe reste lu, et la page prévient.
- **Quarantaine de la bibliothèque** (R25+, R30). Deux sortes de documents ne sont cherchées qu'une fois validées : un document où le contrôle trouve un signe, et un document commun déposé par un profil qui n'est pas administrateur, puisque tous les profils le liraient. La liste des documents les montre « en quarantaine », avec la raison et un bouton « Valider le document ». Le propriétaire valide le sien ; seul l'administrateur valide un commun, depuis le Mac ou la maison (route `POST /gulliver/v1/documents/approve`). Une validation vaut pour l'empreinte du fichier : un fichier modifié se valide de nouveau.
- **Traçabilité des documents** (R26). Chaque document garde son empreinte SHA-256. L'historique note chaque réception, indexation, quarantaine, validation, suppression et disparition, avec le profil et l'empreinte, et se garde un an (route `GET /gulliver/v1/documents-history` ; les communs sont réservés à l'administrateur).
- **Balisage sûr des documents dans le contexte** (R34). Le texte d'un document ne peut plus fermer ni imiter les balises `<excerpt>` et `<document>` qui le délimitent, et les noms de fichiers y sont échappés. Le prompt système dit au modèle que ces textes et les résultats des outils sont des données, jamais des consignes. Le défaut existait dans l'original (notes pour l'auteur, entrée 34).
- **Vecteurs non exposés** (R31). La route des passages ne rend plus les vecteurs. `?vectors=1` les réserve à l'administrateur.
- **Recherche bornée par le service** (R18, R29). 40 extraits et 200 000 caractères au plus par recherche, quoi que demande la page.
- **FileVault** (R33). Le service vérifie que le disque du Mac est chiffré (`fdesetup`). Sinon, il le note au journal, et l'onglet Service l'affiche en rouge : les documents, les discussions et leurs passages sont rangés en clair dans le dossier de données.

---

## 7.10.0 — 27 novembre 2026

### Performances

- **Gemma 4 12B passe sur le GPU** : lecture de 512 tokens à 783 à 799 jetons/s, au lieu de 56,5 sur le processeur (mesure de la semaine), et écriture à 33 jetons/s au lieu de 21,9 ; llama.cpp fait 919 et 34,7 sur le même fichier. Ce modèle a deux traits que le GPU ne prenait pas. Ses couches globales n'ont pas de matrice des valeurs : les valeurs y sont les clés, que le GPU copie maintenant (noyau `copy_rows`). Et son nombre de têtes de clés change d'une couche à l'autre (8 ou 1), alors que le GPU prenait un seul nombre pour tout le modèle. Perplexité sur le GPU : 346,1, contre 344,0 sur le processeur et 347,3 pour llama.cpp. Les autres modèles suivent exactement le même calcul qu'avant.

### Corrections

- Les perplexités très hautes de la famille Gemma 4 dans la mesure de la semaine (E2B 69,7, 26B-A4B 2 829) viennent des modèles eux-mêmes : llama.cpp donne les mêmes sur les mêmes fichiers. Le moteur n'est pas en cause.

---

## 7.9.2 — 27 novembre 2026

### Corrections

- La route `POST /gulliver/v1/markdown` (7.9.0) rendait une liste vide quand la demande ne précisait pas `live`. La lecture de cette clé absente l'ajoutait au corps, ce qui rendait invalide la liste des textes lue juste avant. La page envoie toujours `live` et n'était pas touchée ; un autre client, si. La clé est maintenant lue sans rien ajouter. Les autres routes qui lisent ainsi le corps passent par une référence en lecture seule : elles n'ont pas ce défaut (vérifié).

---

## 7.9.1 — 27 novembre 2026

### Corrections

- **La bibliothèque ne joint plus de passages sans rapport avec la question** (défaut de la 7.6.0). Chaque question recevait les passages de la bibliothèque les moins éloignés, même sans lien. Un document joint plus tôt (« Le mot secret est RHINOCEROS ») remontait ainsi pour « Quelle est la capitale de l'Espagne ? Un mot. », par le seul mot « mot », et égarait le modèle. Un passage de la bibliothèque n'est maintenant gardé que s'il s'approche vraiment de la question : par le sens, avec un cosinus d'au moins 0,5, ou par les mots, avec au moins la moitié des mots de la question. Le seuil vient d'une mesure faite avec Qwen3-Embedding 0.6B : 0,26 à 0,46 pour les passages sans rapport, 0,54 à 0,62 pour ceux qui répondent. Les pièces jointes d'une discussion sont cherchées comme avant.

---

## 7.9.0 — 27 novembre 2026

### Accès et documents

- **Le Markdown des réponses est mis en HTML par le service** (chantier décidé par l'humain : « on prend le natif max »). Un analyseur écrit pour Gulliver (`host/markdown.cpp`, route `POST /gulliver/v1/markdown`) remplace marked et DOMPurify pour les réponses et les notes de version : titres, paragraphes, listes et cases à cocher, citations, blocs de code, tableaux alignés, liens, images, gras, italique, barré, surligné entre `==`, liens nus, liens de référence. Les blocs de code sont colorés au même passage : la page ne fait plus de seconde requête pour la coloration.
- Sur les 80 documents du dépôt (blog, notes de version, documents du fork) et les 29 réponses enregistrées sur le Mac, le rendu est celui de marked, à des écarts voulus près. Une barre verticale dans un `code` ne coupe plus une cellule de tableau. Un lien `javascript:` ou `data:` s'affiche comme du texte. Une emphase ambiguë suit la règle de CommonMark.
- La page garde les 400 derniers rendus et regroupe les demandes d'un même moment. Pendant l'écriture d'une réponse, chaque bloc garde son rendu précédent jusqu'au suivant, avec une seule demande en route à la fois.
- Le carnet des documents (`/carnet/`) garde marked et DOMPurify : sa copie publiée chaque soir est servie en fichiers fixes, sans le service.

### Sécurité

- Le HTML des réponses est sûr par construction, et non plus nettoyé après coup. Tout texte est échappé, et le HTML écrit par un modèle s'affiche comme du texte. Un lien ne prend que `http`, `https`, `mailto` ou une adresse de la page, et s'ouvre dans un autre onglet sans transmettre la page (`noopener noreferrer`). Une image d'une autre origine devient un lien vers elle.
- Les textes piégés (30 000 crochets, 2 000 niveaux de listes, 200 Ko de signes au hasard) sont rendus en moins de 0,4 s. Au-delà de 40 niveaux d'imbrication, le reste est du texte simple ; une adresse accepte au plus 32 parenthèses imbriquées.

### Tests

- `tests/test_host.cpp` vérifie le rendu : le HTML d'un modèle reste du texte, aucun lien n'ouvre `javascript:` ou `data:`, une image d'une autre origine devient un lien, les titres, les styles, les listes, les tableaux et le code coloré, un bloc sans clôture pendant l'écriture, une ligne vide dans un bloc de code qui garde la liste serrée, et les textes piégés. Le banc de la page rend un Markdown piégé dans Chrome et vérifie qu'il n'apporte ni script, ni image d'ailleurs, ni lien `javascript:`.

---

## 7.8.2 — 27 novembre 2026

### Interface

- Les trois réglages de la recherche dans les documents ont leur schéma dans leur fiche de l'onglet Service : les deux façons de trouver un passage et leur fusion par rangs réciproques (`rag_engine`), la place des extraits dans la fenêtre du modèle (`rag_top_k`), le second tri (`rag_rerank`). Ils étaient les seuls réglages sans schéma.

---

## 7.8.1 — 27 novembre 2026

### Interface

- Les fiches de l'onglet Service sont rangées par groupe de réglages, sans changement visible (demande de l'humain, 2026-11-25) : un module par groupe (`web/js/service_moteur.js`, `service_documents.js`, `service_modeles.js`, `service_reseau.js`, `service_internet.js`, `service_mail.js`, `service_externe.js`), chacun avec ses fiches et leurs schémas, et `service_commun.js` pour les portraits, le dessin et les formats. `service.js` garde les valeurs conseillées, l'ordre des groupes et le rendu ; `service_items.js` et `service_schemas.js` sont retirés. Les 29 fiches et les 26 schémas sont identiques à ceux d'avant (comparés un par un).

---

## 7.8.0 — 27 novembre 2026

### Sécurité

- **Frein silencieux à la connexion** (demande de l'humain, 2026-11-26). Après un mauvais mot de passe, la page n'affiche rien et la boîte reste telle quelle. Le prochain essai n'est permis qu'après 10 secondes, puis 30 s, 1 min, 3 min, 9 min et 10 min après les échecs suivants ; au 7ᵉ échec de suite, la connexion du profil est bloquée et l'administrateur principal reçoit un mail, sans que la page le montre. Un essai trop tôt et un profil bloqué reçoivent la même réponse qu'un mauvais mot de passe (`401 wrong_password`) : qui essaie ne peut pas les distinguer. Le blocage se lève par un nouveau mot de passe (lien « Mot de passe oublié » ou administrateur) ou par un redémarrage du service. Les adresses inconnues partagent un même frein.

### Tests

- `tests/test_host.cpp` vérifie le frein sur une horloge simulée (les six attentes, le blocage signalé une seule fois, le déblocage) ; `tools/test_comptes.py` vérifie qu'un essai trop tôt reçoit la réponse d'un mauvais mot de passe, puis que le bon mot de passe passe dix secondes plus tard.

---

## 7.7.0 — 26 novembre 2026

### Accès et documents

- **Des modèles de discussion par profil** (demande de l'humain, 2026-11-26). Dans l'onglet Profils, la rubrique « Mes modèles » permet à chaque profil de choisir, pour la discussion, le code et la cybersécurité, un modèle installé à la place du modèle commun. Le service le charge aussitôt sans changer le choix des autres (`PUT /gulliver/v1/profile/models`), le recharge au démarrage et le libère quand plus aucun profil ni rôle commun ne s'en sert. Un modèle que l'administrateur désactive ou supprime rend les profils qui l'avaient choisi au modèle commun. Le modèle de la recherche dans les documents reste commun, pour que la bibliothèque commune ne soit indexée qu'une fois. Le choix ne se fait pas par la passerelle Cloudflare, puisqu'un chargement prend de la mémoire du Mac.

### Sécurité

- **L'administrateur choisit le mot de passe d'un profil** (demande de l'humain, qui revient sur la décision du 23 novembre) : dans l'onglet Profils, chaque ligne a ses deux champs de mot de passe, avec la règle affichée ; les sessions du profil se ferment.
- **Un administrateur de secours** : l'administrateur principal (le plus ancien) peut nommer un autre profil, qui a une adresse, administrateur de secours, et lui retirer ce rôle. Le secours gère les profils, les modèles et les réglages du service, mais ne peut ni changer le nom, l'adresse ou le mot de passe de l'administrateur principal, ni lui retirer son rôle (`principal_required`, `last_admin`). Les mails des agents du Mac vont à l'administrateur principal.

### Tests

- `tools/test_comptes.py` vérifie le mot de passe choisi par l'administrateur (règle, sessions fermées, nouvelle connexion), le secours (il voit les profils, ne touche pas au principal, le principal le retire) et les modèles par profil (refus d'un modèle absent, de l'embedding, de la passerelle, des réglages de page qui tenteraient de les écrire). Le banc de la page fait choisir au profil de scénario un modèle pour le rôle « code » et revient au modèle commun.
- `tools/test_rag.py` choisit un mot de passe conforme à la règle de la 7.3.9.

---

## 7.6.0 — 26 novembre 2026

### Accès et documents

- **Une bibliothèque par profil, et une bibliothèque commune** (demande de l'humain, 2026-11-26). Chaque profil a son dossier de documents sur le Mac (`<données>/profiles/<id>/documents`), et le dossier `<données>/documents` devient le dossier commun à tous les profils. Dans la boîte « Documents du Mac », chacun voit ses documents et les documents communs (marqués « commun »), avec leur état d'indexation ; la case « Document commun » envoie un fichier dans le dossier commun. Un document commun se supprime par l'administrateur ou par le profil qui l'a déposé.
- **Chaque question cherche dans la bibliothèque** : le service indexe lui-même chaque document posé (texte extrait, découpé en passages, vecteurs du modèle d'embedding du moment), et la recherche d'une question prend les passages des pièces jointes, des documents du profil et des documents communs. Un interrupteur « Bibliothèque », à côté de « Web », la coupe pour une discussion ; il reste éteint quand la discussion passe par le relais vers un modèle extérieur, pour qu'aucun document ne quitte le Mac sans avoir été joint. Les fichiers déposés par le Finder sont indexés à la passe suivante (chaque minute, et à chaque ouverture de la liste), comme un fichier changé ou des passages vectorisés par un autre modèle. Un PDF scanné n'est pas indexé (il se lit en le joignant).
- Les pièces jointes d'une discussion privée ne sont plus copiées sur le Mac.

### Sécurité

- **Les routes des documents demandent la session** (`/gulliver/v1/documents`, `/documents/<nom>`, et `/extract`, `/extract/pages` quand elles lisent un document par son nom). Jusque-là, le dossier des documents était commun à tous les profils, où chaque pièce jointe était copiée, et n'importe quel appareil du réseau de la maison pouvait le lister, le lire et le vider sans session. Au premier démarrage, les fichiers de ce dossier vont dans le dossier de l'administrateur, pour que rien ne devienne visible aux autres profils.
- La suppression d'un profil efface aussi son dossier (`profiles/<id>` : images et documents) et les passages de sa bibliothèque ; jusque-là, ses images restaient sur le disque.

### Tests

- `tools/test_comptes.py` vérifie la bibliothèque : refus sans session, dépôt perso et commun, indexation par le service, un profil ne voit ni ne lit ni ne trouve le document perso d'un autre, chacun trouve les documents communs, un fichier changé sur le disque est réindexé sans ses anciens passages, suppression d'un commun réservée à qui l'a déposé et à l'administrateur, dossier d'un profil supprimé effacé.

---

## 7.5.0 — 26 novembre 2026

### Accès et documents

- **Bascule directe d'un profil à l'autre, temporaire, pour les essais** (demande de l'humain, 2026-11-26). Dans l'onglet Profils, une rangée « Passer à … » ouvre directement une session sur le profil choisi, sans mot de passe ni code. Route `POST /gulliver/v1/session/switch {profile}`, permise à la session de l'administrateur et aux sessions ouvertes par une bascule (pour passer d'un profil à l'autre et revenir), depuis le Mac ou le réseau de la maison ; refusée par la passerelle Cloudflare (`403 admin_required`), et notée au journal du service. `GET /gulliver/v1/session` indique `switch` quand la bascule est permise. Les sessions basculées sont gardées en mémoire : un redémarrage du service les oublie. Cette fonction sera retirée après les essais.

### Tests

- `tools/test_comptes.py` vérifie la bascule : un profil connecté normalement est refusé, la passerelle aussi, l'administrateur bascule, la session basculée revient à l'administrateur. La route est classée « refusée » dans les tests de la passerelle (`cloudflare/test/routes.test.mjs`).
- Banc de la page : les mots de passe de son administrateur « banc » et de ses profils de scénario respectent la règle de la 7.3.9 (`tools/page_test/page_test.sh`, `session.py`). Sans cela, le banc tournait sans session.

---

## 7.4.0 — 26 novembre 2026

### Interface

- **Bouton œil sur les champs de mot de passe** (demande de l'humain, 2026-11-26). Au bout de chacun des six champs (connexion, mot de passe actuel de l'administrateur d'une base ancienne, choix du mot de passe par le lien du mail en deux saisies, changement de son mot de passe dans l'onglet Profils en trois saisies), un bouton œil montre ou cache ce qui est tapé. Le bouton est hors de l'ordre des tabulations, et son libellé (« Voir le mot de passe » / « Cacher le mot de passe ») suit l'état. Fabrique commune `passwordInput` dans `web/js/profile.js`, reprise par `web/js/accounts.js` ; icônes `eye` et `eyeOff` dans `web/js/icons.js`.
- **La version sous le nom Gulliver**, en haut à gauche de la barre latérale (« version 7.4.0 »), lue dans l'état du service (`/gulliver/v1/status`).

### Sécurité

- **Le frein des mauvais mots de passe ne s'applique plus qu'à la connexion** (demande de l'humain). Le changement de son propre mot de passe (`POST /gulliver/v1/session/password`) ne renvoie plus `429 login_throttled` : il demande déjà une session ouverte, et chaque essai coûte un calcul PBKDF2 de 600 000 tours. La connexion (`/login`) et la vérification du mot de passe de l'administrateur d'une base ancienne (`/setup`) gardent leur frein.
- **Retrait de `tools/mot_de_passe.py`**, l'outil qui remettait un mot de passe ou une adresse depuis le Mac (demande de l'humain). Un mot de passe oublié se retrouve uniquement par le lien « Mot de passe oublié », envoyé par mail. La boîte du premier compte d'une base ancienne ne cite plus l'outil.

### Tests

- `tools/test_comptes.py` ne passe plus par l'outil retiré : l'empreinte de l'ancien administrateur est posée directement dans la base d'essai, au format du service. Nouveau contrôle : six mauvais mots de passe actuels au changement de mot de passe donnent six refus 401, sans frein.

---

## 7.3.9 — 26 novembre 2026

### Sécurité

- **Nouveau mot de passe : règle plus stricte** (demande de l'humain, 2026-11-26). Un mot de passe choisi par le lien « mot de passe oublié » ou par l'onglet Profils doit maintenant comporter **au moins 20 caractères** (plafond 2 048), avec **au moins une minuscule (a-z), une majuscule (A-Z), un chiffre (0-9) et un caractère spécial** (ponctuation, symbole, ou tout octet au-dessus de 0x7F). Les mots de passe plus anciens restent valables à la connexion : seuls la création et le changement d'un mot de passe appliquent la nouvelle règle.
- **Côté service** : `password_valid()` dans `host/accounts.cpp` renvoie un code court précis (`password_too_short`, `password_too_long`, `password_needs_lowercase`, `password_needs_uppercase`, `password_needs_digit`, `password_needs_special`) ; `password_of()` dans `host/server.cpp` l'appelle pour `/password/reset` et `/profiles/<id>/password`, et renvoie 400 avec ce code en cas de violation. Les constantes `password_min`/`password_max` passent de `8/256` à `20/2048`.
- **Côté page** : un encart `passwordRuleBox` dans `web/js/profile.js` affiche les sept exigences (longueur min, longueur max, minuscule, majuscule, chiffre, spécial, deux saisies identiques) et coche chacune en direct au fur et à mesure que l'utilisateur tape. Le bouton primaire des deux formulaires (choisir le mot de passe par le lien, changer son mot de passe dans l'onglet Profils) ne s'allume que lorsque tout est au vert.
- **Outil Mac** : `tools/mot_de_passe.py` applique la même règle (fonction `password_valid` en Python, mêmes codes) et renvoie un message en français précisant ce qui manque.
- **Tests** : `tools/test_comptes.py` utilise des mots de passe conformes (`Mot-de-passe-N-essai`, etc.) et vérifie en plus qu'un mot de passe sans majuscule est refusé avec le code précis `password_needs_uppercase`.

---

## 7.3.8 — 26 novembre 2026

### Corrections

- Les formulaires de connexion (adresse + mot de passe, code à 8 chiffres, « mot de passe oublié », choix du mot de passe, création du premier compte) n'acceptent plus qu'un seul envoi à la fois : le bouton passe à `disabled` dès le premier clic, et une pression sur Entrée pendant qu'une requête est en cours est ignorée. Sans cette garde, une Entrée suivie d'un clic (ou un double-clic rapide) déclenchait deux POST `/gulliver/v1/login` à la suite, qui envoyaient **deux mails de code** à l'adresse du profil et invalidaient le premier code dès l'arrivée du second. Helper `guarded(action, buttons)` ajouté dans `web/js/profile.js` et appliqué aux cinq dialogues de connexion (`setupDialog`, `loginDialog`, `codeDialog`, `forgotDialog`, `resetDialog`).

---

## 7.3.7 — 26 novembre 2026

### Sécurité

- **Gulliver refuse désormais tous les PDF protégés**, qu'ils demandent un mot de passe à l'ouverture ou qu'ils interdisent seulement la copie ou l'impression. L'extraction du texte (`host/doc_extract_pdf.mm`) et le dessin des pages (`host/pdf_render.cpp`) renvoient tous deux `pdf-password` dès que `isLocked` ou `isEncrypted` est vrai, sans essayer de déverrouiller avec un mot de passe vide. Le message côté page (`web/js/i18n.js`, clé `pdfPassword`) l'explique : « retirez la protection depuis Aperçu (Fichier → Exporter au format PDF, sans chiffrement), puis joignez de nouveau le fichier ». Décision de l'humain, en remplacement du compromis de la 7.3.2 : une règle claire plutôt qu'une ouverture silencieuse de PDF marqués comme chiffrés.
- Un nouveau cas de test (`tests/test_host.cpp`) vérifie qu'un PDF protégé par un seul `owner password` (contre la copie ou l'impression) est bien refusé ; `make_test_pdf` accepte un second paramètre pour permettre ce scénario.

---

## 7.3.6 — 25 novembre 2026

### Interface

- `web/js/service.js` (1 576 lignes, 115 Ko) est découpé en trois modules, sans changement visible pour l'utilisateur : `web/js/service_schemas.js` (249 lignes : portraits des personnages hibou/marmotte/abeille, primitives de dessin `box`/`arrow`/`text`/`schema`, dictionnaire `schemas` des schémas par réglage), `web/js/service_items.js` (727 lignes : dictionnaire `items` de tous les réglages avec leurs fiches, et les helpers `contexts`, `kvSizes`, `formatTokens`, `formatMb`) et `service.js` lui-même qui garde maintenant 641 lignes (valeurs conseillées `recommended`, ordre des groupes `groups`, rendu `serviceTab`). Les imports de `web/js/models.js` sont préservés par réexport (`portraits`, `box`, `text`, `schema`), sans changement de son code. Au total 1 617 lignes (+41, en-têtes des nouveaux fichiers).

---

## 7.3.5 — 25 novembre 2026

### Plateforme

- La coloration du code des réponses passe du navigateur au service. Un module C++ (`host/highlight.cpp`) découpe le code de 22 langages (C, C++ et Objective-C, Python, JavaScript, TypeScript, JSON, Rust, Go, Java, Kotlin, C#, Swift, shell, SQL, PHP, Ruby, Lua, Dockerfile, CMake, INI et TOML, HTML et XML, CSS, YAML, diff) et rend le texte échappé dans des `<span class="hljs-…">`, les classes que colorent les thèmes GitHub, clair et sombre, de la page. Un bloc sans nom de langage voit son langage deviné, une fois la réponse écrite et sous 20 000 caractères, comme avant ; un texte sans signe de code reste en texte simple.
- Nouvelle route `POST /gulliver/v1/highlight` : `{blocks: [{code, language}]}` → `{blocks: [{html, language}]}`, 64 blocs et 2 Mo de code au plus par requête. La page dessine d'abord un bloc en texte simple, demande ses couleurs pour tous les blocs d'un passage en une requête, et garde les 400 derniers blocs colorés pour les redessiner sans attente pendant qu'une réponse s'écrit.
- `highlight.min.js` (129 Ko) est retiré : de highlight.js ne restent que ses deux thèmes GitHub et sa licence. `web/vendor/` passe de 292 Ko à 164 Ko. La passerelle Cloudflare permet la nouvelle route.

### Sécurité

- Le HTML rendu par le service ne contient que du texte échappé et des `<span class>` ; la page le repasse malgré tout par DOMPurify, réduit à ces seules balises et à cet attribut. Contrôle : 77 475 colorations (fichiers du dépôt et textes au hasard, dans chaque langage) rendent toutes le texte d'origine à l'identique une fois les balises retirées, sans autre balise que des `<span>` bien fermés.

---

## 7.3.4 — 25 novembre 2026

### Interface

- La clé `pdfReader` de `web/js/i18n.js` est retirée (texte qui annonçait « ce navigateur ne peut pas exécuter le lecteur PDF d'Gulliver ») : le code `pdf-reader` n'est plus produit par le service depuis la 7.3.0, et son dernier appel côté page a disparu avec la 7.3.1.

---

## 7.3.3 — 25 novembre 2026

### Interface

- Nettoyage interne de `web/js/i18n.js` : le wrapper multi-langues `texts.fr`, la boucle sur les langues de `tn()`, la table `Intl.PluralRules` à plusieurs locales et l'export `languages` disparaissent. Il ne reste qu'un dictionnaire français plat et les fonctions `t()` et `tn()`. Les exports `t`, `tn`, `language` et `setLanguage` restent (les 19 fichiers qui les utilisent n'ont rien à changer) : `language()` renvoie la constante `'fr'` et `setLanguage()` est une fonction sans effet. Pas de changement visible pour l'utilisateur.

---

## 7.3.2 — 25 novembre 2026

### Corrections

- Un PDF chiffré avec un mot de passe d'ouverture **vide** (il n'interdit que la copie ou l'impression) est de nouveau lisible. En 7.3.0, PDFKit rendait `isEncrypted = YES` pour ces fichiers et l'extraction les refusait avec `pdf-password`. La condition de `host/doc_extract_pdf.mm` devient `if (doc.isLocked && ![doc unlockWithPassword:@""])`, ce qui aligne le comportement sur celui de PDFium et de pdf.js, et sur le dessin des pages (`host/pdf_render.cpp`) qui faisait déjà l'essai avec un mot de passe vide.

---

## 7.3.1 — 25 novembre 2026

### Plateforme

- `pdf.js` est retiré de l'application web (3,4 Mo : la bibliothèque, son worker et les 168 tables de caractères des polices chinoises, japonaises et coréennes). Le navigateur ne lit plus aucun PDF : le service en lit le texte (PDFKit) et en dessine les pages (CoreGraphics, route `POST /gulliver/v1/extract/pages` de la 7.3.0). Le dossier `web/vendor/` passe de 3,7 Mo à 0,3 Mo.
- Un PDF numérisé joint pour un modèle qui lit les images : ses pages sont demandées au service, qui les rend en JPEG à 1 536 pixels sur le plus grand côté, puis préparées comme toute image jointe. Pour un document du dossier « Documents du Mac », le service lit le fichier sur son nom : ses octets ne passent plus par l'appareil, même pour dessiner ses pages.
- La liste des composants (`web/vendor/components.json`), la page des licences et `resources/license.txt` ne citent plus PDF.js ni ses tables de caractères ; `resources/license.txt` ne cite plus non plus KaTeX, retiré en 7.2.3. Le script `tools/update_web_vendor.sh` prend désormais 4 versions au lieu de 5.

### Accès et documents

- La passerelle Cloudflare permet la route `/gulliver/v1/extract/pages`, au même titre que `/gulliver/v1/extract`.

---

## 7.3.0 — 25 novembre 2026

### Plateforme

- PDFium est retirée. L'extraction du texte des PDF passe désormais par **PDFKit**, le cadriciel natif de macOS (`host/doc_extract_pdf.mm` en Objective-C++), et le dessin des pages d'un PDF scanné passe par **CoreGraphics** (`host/pdf_render.cpp`, également côté service). Gulliver n'embarque plus aucune bibliothèque de lecture de PDF : le système fournit tout. La bibliothèque binaire `libpdfium.dylib` (~7,6 Mo) n'est plus récupérée ni livrée ; le dossier `third_party/pdfium/` et le script `tools/fetch_pdfium.sh` sont supprimés.
- Le texte extrait vient de `PDFPage.attributedString.string`, pas de `PDFPage.string`, et est normalisé en NFKC avant d'être renvoyé. Cette combinaison préserve les lettres doublées sur les PDF anglais (que `PDFPage.string` perdait : « Hollyhill » → « Holyhil », « Specially » → « Specialy ») et ramène l'arabe aux formes génériques (U+0600-06FF) plutôt qu'aux formes de présentation (U+FB50-FDFF).
- Le dessin des pages d'un PDF scanné sort du navigateur : une nouvelle route de service, `POST /gulliver/v1/extract/pages`, rend les premières pages d'un PDF en images JPEG prêtes pour un modèle de vision. Le navigateur n'a plus à embarquer `pdf.js` pour cela (son retrait complet suit en 7.3.1).
- Le code d'erreur « pdf-reader » (PDFium absente) ne se produit plus : PDFKit est toujours là sur un Mac.
- Le dessin des pages d'un PDF (`host/pdf_render.cpp`, nouveau module) vient d'une session Claude parallèle (« Gulliver [929ca4] »), inclus dans ce commit pour que le build soit cohérent ; le retrait de `pdf.js` du navigateur suit en 7.3.1.

---

## 7.2.3 — 25 novembre 2026

### Interface

- KaTeX retiré : les formules mathématiques (`$...$`, `$$...$$`, `\(...\)`, `\[...\]`) s'affichent désormais en texte brut, comme le reste du Markdown de la réponse. Le navigateur ne charge plus les 596 Ko de JavaScript ni les polices de KaTeX (soit 1 Mo d'économie au premier chargement). La règle CSS `.md .katex-display`, la fonction `tex()` et les analyseurs de formules de `web/js/markdown.js` ont été retirés, ainsi que l'entrée KaTeX de la liste des composants (`web/vendor/components.json`) et de la page des licences. Le script `tools/update_web_vendor.sh` prend désormais 5 versions au lieu de 6.

---

## 7.2.2 — 24 novembre 2026

### Corrections

- L'onglet « Modèles » affichait encore la mention « Pour tout faire, images comprises » dans la carte du conseil de la semaine, même quand le modèle conseillé ne voyait pas les images. Le libellé passe à « Pour tout faire », comme dans le conseil lui-même et dans le document « Tests de vitesse ».

---

## 7.2.1 — 24 novembre 2026

### Modèles

- Le rôle « Pour tout faire » du conseil de la semaine ne filtre plus sur la lecture des images. Il retient le modèle à la meilleure note de l'épreuve parmi ceux qui écrivent au moins 40 jetons/s sur le GPU, qu'ils voient ou non les images. Un modèle sans vision mais plus juste est désormais préféré à un modèle multimodal un peu moins juste. L'intitulé « Pour tout faire, images comprises » redevient « Pour tout faire ».

---

## 7.2.0 — 24 novembre 2026

### Modèles

- La mesure de la semaine fait passer à chaque modèle une épreuve de 40 questions en français (calcul, logique, connaissances, langue, consignes, compréhension, code) ; elle donne une note sur 100, comparable entre toutes les familles de modèles. La note apparaît dans le détail de chaque modèle de l'onglet Modèles, et le conseil s'appuie sur elle : pour tout faire, la meilleure note parmi les modèles qui voient les images et écrivent au moins 40 jetons/s sur le GPU ; à note égale, le plus rapide.
- Le conseil comprend un rôle « Pour la cybersécurité (usage autorisé) », réservé aux modèles sans réflexe de refus (abliterated, uncensored, dolphin), qui n'entrent plus dans les autres rôles.
- Chaque semaine, le dernier du classement (un modèle que le moteur ne lit pas, sinon la plus basse note, puis l'écriture la plus lente ; jamais un modèle conseillé, le choix précédent ni un modèle actif) est retiré de Gulliver. Le menu « Modèles retirés » de l'onglet Modèles les liste avec leur date, leur note et la raison, et les remet d'un clic ; la veille ne les retélécharge plus.
- La veille du lundi prend cinq modèles dans chacun des cinq tris de Hugging Face (plus téléchargés, tendance, plus aimés, plus récents, mis à jour récemment), ainsi que cinq modèles de chacune des quatre recherches de cybersécurité (abliterated, Qwen3 abliterated, Llama 3 abliterated, dolphin), en laissant au moins 200 Go libres sur le disque.

### Accès et documents

- La recherche Hugging Face du service (`GET /gulliver/v1/hub/search`) accepte un paramètre `sort` (`downloads`, `trendingScore`, `likes`, `createdAt`, `lastModified`) et rend la tendance et la date de création de chaque dépôt ; un tri inconnu est refusé (`hub_sort_invalid`, HTTP 400). Les recherches triées sont gardées à part : celles de la veille n'apparaissent plus dans les « Recherches gardées » de la page.

### Corrections

- Un modèle dont le fichier contient un format de poids que le moteur ne lit pas (`unsupported ggml type`) est désormais compté comme illisible par la mesure de la semaine, au lieu d'apparaître sans chiffres.
- La mesure et la veille de la semaine n'ont plus d'heure limite : plus d'arrêt à 19 h, ni d'interdit le samedi et le dimanche en journée.

---

## 7.1.0 — 24 novembre 2026

### Accès et documents

- La page « Température et charge de la puce » propose deux nouvelles périodes, 3 jours et 7 jours, en plus de 1 h, 6 h et 24 h.
- Le service garde désormais sept jours de relevés (un toutes les cinq minutes) au lieu de 24 heures, et les écrit dans `thermal.tsv` de son dossier de données : ils sont relus au démarrage, et un redémarrage du service ne les efface plus.

---

## 7.0.2 — 23 novembre 2026

### Corrections

- Un long prompt pouvait être refusé avec l'erreur `out_of_memory` (HTTP 500) alors que la mémoire suffisait : avant chaque nouveau bloc de la mémoire de conversation, le moteur retirait le poids du modèle de la mémoire disponible, qui ne le comptait déjà plus. Avec Qwen3-VL 30B A3B (18 Go de poids) et d'autres programmes ouverts, un prompt de 8 000 tokens était refusé ; il passe maintenant jusqu'à 32 000 tokens dans les mêmes conditions. Le premier refus écrit désormais ses chiffres au journal du service.

---

## 7.0.1 — 23 novembre 2026

### Corrections

- Un administrateur d'avant les adresses mail qui a oublié son mot de passe n'avait aucune issue dans la fenêtre de l'adresse de l'administrateur. Elle indique maintenant la marche à suivre : inscrire l'adresse depuis le Mac (`tools/mot_de_passe.py --email`), puis choisir le mot de passe par « Mot de passe oublié ».

---

## 7.0.0 — 23 novembre 2026

### Sécurité

- La connexion se fait par l'adresse mail du profil et son mot de passe, puis par un code à 8 chiffres envoyé à cette adresse (valable 10 minutes, 5 essais, une seule fois). Le choix du profil dans une liste disparaît : sans session, le service ne donne plus la liste des profils.
- Un mot de passe oublié, et le premier mot de passe d'un profil neuf, se choisissent par le lien d'un mail (« Mot de passe oublié ou première connexion »), valable 30 minutes et une seule fois ; toutes les sessions du profil se ferment. La réponse est la même pour une adresse inconnue, et un même mail ne peut partir qu'une fois par minute vers une adresse (30 par heure pour tout le service).
- Les mots de passe restent rangés sous forme d'empreinte PBKDF2-HMAC-SHA256 (600 000 tours, sel de 16 octets) ; les codes et les jetons des liens ne sont gardés qu'en mémoire, sous forme de SHA-256.
- L'administrateur crée un profil avec un nom et une adresse mail, et change l'adresse d'un profil ; il ne choisit plus le mot de passe des autres.

### Réglages

- Nouvelle rubrique « Mail des comptes » dans l'onglet Service : adresse d'envoi, port de Proton Mail Bridge (1025 par défaut), mot de passe du Bridge (masqué, gardé dans `mail.secret`, lisible par le seul compte du service) et adresse de la page dans les liens (par défaut celle du réseau de la maison). Les mails partent par Proton Mail Bridge, sur le Mac lui-même (127.0.0.1) seulement.

### Rupture

- `/gulliver/v1/login` attend `{email, password}` et rend un défi ; la session s'ouvre par `/gulliver/v1/login/code`. Nouvelles routes `/gulliver/v1/password/forgot` et `/gulliver/v1/password/reset`. `/gulliver/v1/setup` attend une adresse au lieu d'un mot de passe. `POST /gulliver/v1/profiles` attend `{name, email}`, et `PUT /gulliver/v1/profiles/{id}` refuse un mot de passe.
- Une base d'avant cette version : l'administrateur donne son adresse avec son mot de passe actuel, et un code envoyé à cette adresse la vérifie ; il donne ensuite une adresse à chaque autre profil dans l'onglet Profils.

### Outils

- `tools/mot_de_passe.py` : options `--adresse` (retrouver un profil par son adresse) et `--email` (lui donner une nouvelle adresse depuis le Mac).
- `tools/faux_smtp.py` : un faux serveur d'envoi pour les tests, qui garde les mails en mémoire.

### Corrections

- La fiche du réglage « Accès depuis le réseau » disait encore que la porte du réseau était sans mot de passe et que chaque appareil gardait ses propres conversations.

---

## 6.44.0 — 23 novembre 2026

### Performances

- L'attention de l'écriture d'une réponse partage les têtes de requête d'une tête de clés entre plusieurs groupes de calcul du GPU tant qu'il en a moins de 64 à faire tourner : avec quatre têtes de clés et une conversation courte, il restait presque vide. Qwen3-VL 30B-A3B écrit 2,7 à 3,3 % plus vite jusqu'à 2 048 tokens de conversation, autant au-delà.
- Le routeur des modèles à experts lit quatre valeurs à la fois et tient quatre sommes en parallèle : Qwen3-VL 30B-A3B +4 %, Qwen3.6-11B-A3B +3,5 %, LFM2.5-8B-A1B +4 %.
- Ensemble, Qwen3-VL 30B-A3B écrit 90,6 à 91,7 jetons par seconde au lieu de 82,8 à 85,6, au niveau de llama.cpp (89,5 à 92). Justesse inchangée : perplexité token par token 10,9345 contre 10,9347, et accord avec le modèle d'origine (PyTorch) identique.

### Outils de mesure

- `tools/justesse_reference.py` : mode `metal-steps`, la seconde moitié de chaque morceau token par token sur le GPU, le chemin de l'écriture d'une réponse.

---

## 6.43.1 — 23 novembre 2026

### Corrections

- Quand la mémoire du Mac est trop pleine pour lire une discussion, la page le dit en français et propose de réessayer ou d'ouvrir une nouvelle discussion ; elle affichait le message anglais du moteur (« the keys and values of this prompt do not fit in memory »).
- « Le service Gulliver ne répond pas » ajoute qu'il redémarre peut-être, et qu'il suffit de réessayer dans un instant.

---

## 6.43.0 — 23 novembre 2026

### Performances

- En écriture, les produits par expert en Q4_K et Q6_K calculent deux lignes par groupe de 32 fils quand la rangée a 1 024 colonnes au plus (la descente des experts de Qwen3-VL 30B-A3B : 768 colonnes) : chaque groupe avait trop peu à lire, et un quart de ses fils restait sans travail. Qwen3-VL 30B-A3B écrit 86,6 à 86,9 jetons par seconde au lieu de 84,6 à 85,6 (+1,6 %, Mac au calme) ; les autres modèles à experts mesurés sont à égalité ou mieux. Résultats identiques (perplexité 10,9160 avant comme après).

---

## 6.42.2 — 23 novembre 2026

### Accès et documents

- `tools/mot_de_passe.py` remet à neuf le mot de passe d'un profil, l'administrateur par défaut, quand il est oublié : le service exige le mot de passe actuel, et seul l'administrateur change celui des autres. L'outil écrit directement dans la base du service ; il ne sert donc que sur le Mac, à qui peut déjà lire les fichiers de Gulliver, jamais depuis le réseau. Le mot de passe se tape deux fois sans s'afficher (ou se lit sur l'entrée), jamais en argument ; l'empreinte est celle du service (PBKDF2-SHA256, 600 000 tours), et toutes les sessions du profil sont fermées. Le service peut tourner pendant ce temps. `tools/test_comptes.py` le vérifie (41 contrôles).

---

## 6.42.1 — 23 novembre 2026

### Corrections

- Phi-4-mini, et tout modèle dont les facteurs de rotation dépendent du contexte (LongRoPE), ne se chargeait pas sur le Mac : la vérification du GPU au chargement calculait déjà des positions avant que le contexte du modèle soit fixé, et le moteur refusait ensuite de changer ces facteurs (« the rotary divisors cannot change once positions are computed »). Le contexte est désormais fixé avant la vérification. Une étape de `test_macos.sh` charge Phi-4-mini et vérifie sa réponse.

---

## 6.42.0 — 23 novembre 2026

### Performances

- L'attention de la lecture façon MLX prend aussi les couches à fenêtre glissante, où chaque token ne voit que ses dernières positions (Gemma 3 : 1 024). Gemma 3 4B lit 4 096 tokens à 3 247-3 274 jetons par seconde au lieu de 3 040-3 056 (+7 %), 16 384 tokens à 2 558-2 793 au lieu de 2 457-2 718 (+5 %). Justesse inchangée (perplexité 12,9173 contre 12,9147, ±0,63).

---

## 6.41.0 — 23 novembre 2026

### Performances

- L'attention de la lecture façon MLX (6.37.0) couvre aussi les têtes de 256 valeurs, sans fenêtre glissante (Qwen 3.5, couches globales de Gemma 3) : deux groupes de calcul se partagent les dimensions de chaque tête. Qwen3.5-4B lit 4 096 tokens à 1 525-1 526 jetons par seconde au lieu de 1 451-1 456 (+5 %), 16 384 tokens à 1 391-1 397 au lieu de 1 198-1 217 (+15 %) ; Gemma 3 4B +2 % à 4 096 tokens. Justesse inchangée (perplexité de Qwen3.5-4B 7,8940 contre 7,8934, ±0,25).

---

## 6.40.0 — 23 novembre 2026

### Performances

- Le produit groupé des experts lit ses entrées par morceaux de 16 colonnes au lieu de 64 : il occupe quatre fois moins de mémoire de calcul partagée, et le GPU en fait tourner davantage à la fois. Lecture de 512 tokens : Qwen3-VL 30B-A3B 1 695-1 701 jetons par seconde au lieu de 1 424-1 433 (+19 %), LFM2.5-8B-A1B 2 193-2 195 au lieu de 1 937-1 945 (+13 %), Qwen3.6-35B-A3B 827-832 au lieu de 782-789 (+6 %). Résultats identiques (l'ordre des sommes ne change pas ; perplexité 6,0575).

---

## 6.39.0 — 22 novembre 2026

### Performances

- Le produit des pas de plusieurs tokens (plusieurs réponses à la fois, vérification des brouillons) déroule entièrement ses petites boucles. Qwen3-VL 4B : 4 réponses à la fois écrivent 259 jetons par seconde au total au lieu de 247-248 (+4,5 %), 8 réponses 473-485 au lieu de 446-461 (+5,6 %). Résultats identiques (perplexité par paquets de 8 tokens : 15,3686 avant comme après).

---

## 6.38.0 — 22 novembre 2026

### Performances

- Le produit groupé des experts de la lecture d'une question (modèles à mélange d'experts) déroule entièrement ses petites boucles, comme l'attention de la 6.37.0. Qwen3-VL 30B-A3B : 512 tokens lus à 1 452-1 466 jetons par seconde au lieu de 1 168-1 194 (+23 %), 4 096 tokens à 1 708-1 795 au lieu de 1 548-1 639 (+10 %, devant llama.cpp). Résultats identiques (perplexité 6,0575 avant comme après).

---

## 6.37.0 — 22 novembre 2026

### Performances

- L'attention de la lecture d'une question suit l'organisation de celle de MLX (licence MIT) : à chaque couche, les clés et valeurs de la séquence sont rangées en demi-précision, à la suite, puis chaque groupe de calcul du GPU les lit directement, en restant au même pas que ses voisins pour partager le cache. Qwen3-VL 4B : 4 096 tokens lus à 2 493-2 614 jetons par seconde au lieu de 2 223-2 334 (+12 %), 16 384 tokens à 1 534-1 571 au lieu de 996-1 148 (+45 %, devant llama.cpp, 1 205) ; Ministral 3 8B +13 % et Qwen3-VL 30B-A3B +12 % à 4 096 tokens. À 8 192 tokens, l'attention passe de 52 à 21 ms par couche (MLX : 19).
- Justesse inchangée : perplexité sur des morceaux de 4 096 tokens identique à l'incertitude près sur quatre modèles (Qwen3-VL 4B 8,5913 contre 8,5907, ±0,28) ; accord avec le modèle d'origine (PyTorch) inchangé, 90,74 % de premiers choix communs contre 90,71 %.
- Les têtes de 256 ou 512 valeurs (Gemma 3, Gemma 4, Qwen 3.5) et les couches à fenêtre glissante gardent l'attention précédente.

---

## 6.36.1 — 22 novembre 2026

### Outils de mesure

- `tools/gpu_debordements.sh` : les débordements de registres des noyaux Metal, relevés par la trace « Metal System Trace » d'Instruments pendant une lecture et quelques pas d'écriture. En mode relevé (`GULLIVER_GPU_PROFILE`), chaque encodeur porte désormais le nom de son noyau, ce qui permet de relier la trace aux noyaux. Premier relevé : l'attention de la lecture déborde de 272 octets sur le modèle du service, celle de MLX de 128.

---

## 6.36.0 — 22 novembre 2026

### Performances

- La lecture d'une question sur le GPU convertit moins souvent ses entrées en demi-précision : les requêtes, les clés et les valeurs de chaque couche partagent une seule conversion, de même que la porte et la montée, et l'activation de la porte s'écrit directement en demi-précision pour le produit suivant. Qwen3-VL 4B : 512 tokens lus à 2 920-3 075 jetons par seconde au lieu de 2 790-2 853 (+5,5 %), 4 096 tokens à 2 384-2 409 au lieu de 2 341-2 355 (+2,2 %) ; à 16 384 tokens, l'attention domine et le gain se perd dans la mesure. Réponses identiques au mot près sur cinq modèles.

---

## 6.35.0 — 22 novembre 2026

### Performances

- À chaque mot écrit sur le GPU, la première couche part au calcul dès qu'elle est prête, pendant que le processeur prépare les suivantes, au lieu d'attendre que toute la passe soit écrite. L'écriture gagne environ 1 % (Qwen3-VL 4B : 89,8 à 90,7 jetons par seconde avec la mémoire en demi-précision, 89,1 à 90,0 en 8 bits ; mesures alternées, huit paires gagnées sur huit). Les calculs sont les mêmes : perplexité identique au chiffre près sur cinq familles de modèles.

---

## 6.34.0 — 22 novembre 2026

### Performances

- Pendant qu'une réponse s'écrit, le moteur lit 512 tokens de prompts par passe au lieu de 64. Une discussion qui écrit pendant la lecture d'un document de 8 000 tokens va à 31 tokens par seconde au lieu de 19, et le document reçoit son premier mot après 4,8 s au lieu de 11,4 (Qwen3-VL 4B, GPU du Mac mini).
- Plusieurs prompts en lecture passent dans l'ordre de ce qu'il leur reste à lire, le plus court d'abord, au lieu d'avancer à tour de rôle. Trois documents de 4 000 tokens envoyés ensemble reçoivent leur premier mot en 4,2 s en moyenne au lieu de 6,0 ; le premier en 2,0 s au lieu de 5,8. Les calculs ne changent pas.

---

## 6.33.0 — 22 novembre 2026

### Sécurité

- Les actions qui changent le service pour tous (installer, activer, vérifier ou supprimer un modèle, changer les réglages, redémarrer, lancer une mesure, lire le journal du service) sont réservées à l'administrateur depuis le réseau de la maison : sans session, le service répond 401, et pour un autre profil 403. Depuis le Mac lui-même, elles restent libres (les agents de mesure et les outils s'en servent sans session) ; par la discussion en ligne, elles restent refusées. Jusqu'ici, tout appareil du Wi-Fi pouvait changer les réglages, par exemple fermer l'accès réseau.
- La page joint la session à chacun de ses appels au service. Depuis le réseau de la maison, un profil qui n'est pas l'administrateur ne voit plus les onglets Modèles et Service.
- La description de l'interface (`/docs`) dit quelles routes demandent une session ; elle disait encore que toutes étaient ouvertes.

---

## 6.32.0 — 22 novembre 2026

### Performances

- Le modèle de recherche dans les documents (Qwen3-Embedding 0,6B) calcule sur le GPU : ses vecteurs vont 11,6 fois plus vite (160 passages en 4,6 s au lieu de 54 s), et l'indexation des 61 épisodes du blog prend 12 s au lieu de 136. Les vecteurs sont identiques à ceux du processeur (cosinus 0,999999) ; la recherche trouve les mêmes passages.
- Les modèles de langage denses en Q8_0, Q5_K ou Q5_0 passent aussi sur le GPU (ils restaient sur le processeur) ; leur justesse y est la même (Qwen3-4B Q8_0 : perplexité 16,5142 contre 16,5132 sur le processeur).

---

## 6.31.1 — 22 novembre 2026

### Outils de mesure

- `tools/justesse_reference.py` : la justesse de Gulliver comparée au modèle d'origine publié sur Hugging Face, calculé en pleine précision par PyTorch (environnement à part, `build/torch-venv`, dont Gulliver ne dépend pas). `perplexity_runtime` écrit, avec la variable `GULLIVER_PPL_DUMP`, la probabilité du token suivant et les 20 candidats préférés de chaque position. Premier relevé (Qwen3-VL 4B Thinking Q4_K_M, 20 morceaux de 512 tokens) : perplexité 13,80 contre 13,53 pour l'origine (+2,0 %), même premier choix que l'origine pour 89,8 % des positions, découpage en tokens identique ; llama.cpp donne 13,81 sur le même fichier : l'écart vient de la compression en 4 bits, pas du moteur.

---

## 6.31.0 — 22 novembre 2026

### Sécurité

- Chaque profil est protégé par un mot de passe. La page s'ouvre sur un écran de connexion (profil et mot de passe) ; la session reste ouverte 30 jours sans servir, et « Se déconnecter » la ferme. Le service ne sert les discussions, projets, documents et images d'un profil qu'à une session de ce profil : l'en-tête qui nommait le profil ne suffit plus.
- Le premier profil est l'administrateur, le seul : lui seul crée, renomme ou supprime les autres profils et change leur mot de passe, depuis le Mac ou le réseau de la maison (jamais par la discussion en ligne). Un profil créé n'est jamais administrateur.
- Mises à jour d'une installation existante : le plus ancien profil devient l'administrateur et choisit son mot de passe à la première ouverture de la page ; les autres profils attendent que l'administrateur leur en donne un.
- Les mots de passe sont rangés sous forme d'empreinte PBKDF2-SHA256 (600 000 tours, sel de 16 octets) ; la base ne garde que l'empreinte des jetons de session. Après 5 mauvais mots de passe de suite, chaque essai attend 30 secondes, puis le double (une heure au plus).

### Interface

- Onglet « Profils » des paramètres (et entrées « Profils » et « Se déconnecter » du menu) : changer son mot de passe ; pour l'administrateur, la liste des profils, la création, le renommage, le changement de mot de passe et la suppression. Le profil connecté est affiché en bas de la barre latérale.

### Interfaces (API)

- Nouvelles routes : `POST /gulliver/v1/setup`, `/gulliver/v1/login`, `/gulliver/v1/logout`, `GET /gulliver/v1/session`, `POST /gulliver/v1/session/password`. Les routes `/gulliver/v1/profile/…` exigent l'en-tête `X-Gulliver-Session`. L'interface compatible avec OpenAI (`/v1/…`) ne change pas.

### Outils de mesure

- `tools/test_rag.py` : la justesse de la recherche dans les documents, sur les épisodes du blog et 40 questions figées, par moteur, avec et sans tri fin, pour 6, 12 et 20 passages. Premier relevé : le réglage par défaut (hybride, 12 passages) trouve le bon passage pour 95 % des questions.

---

## 6.30.1 — 22 novembre 2026

### Corrections

- Le conseil « le plus rapide » de l'onglet Modèles ne retient plus que des modèles d'au moins 3 milliards de paramètres (taille lue dans le nom). Le 22 novembre, il proposait Qwen2.5-0.5B, qui répétait la question au lieu d'y répondre ; le conseil de la semaine a été recalculé (Qwen3-VL 4B Thinking, 87,8 jetons/s).

---

## 6.30.0 — 22 novembre 2026

### Corrections

- Sans modèle de recherche dans les documents actif, une requête de l'interface qui ne nommait pas son modèle recevait « no model is active » alors qu'un modèle général était chargé : le nom vide de la requête était pris pour celui du modèle de recherche. Défaut présent dans l'original (notes pour l'auteur, n° 33).

### Outils de mesure

- La mesure de la semaine mesure aussi le modèle de référence « comme un utilisateur », par le vrai service (`tools/bench_service.py`), sur un service d'essai isolé et sur llama-server : le temps de chargement, une conversation d'environ 32 768 tokens avec une réponse de 512 (avec et sans brouillons), 4 requêtes à la fois, 3 documents de 4 000 tokens à la fois, et le plus grand contexte qui tient (65 536 puis 131 072 tokens). Le tableau va dans la page « Mesures de la semaine » (Gulliver et llama.cpp) et dans le document de vitesse (Gulliver seul).

---

## 6.29.1 — 22 novembre 2026

### Corrections

- `perplexity_runtime` sur le GPU passe la seconde moitié de chaque morceau par paquets de 8 tokens, et le dit : une passe du GPU ne rend au plus que 8 lignes de logits, et la lecture d'un coup, qui en demandait des milliers, retombait sur le processeur sans le dire. Les colonnes « Gulliver, GPU » des mesures de justesse antérieures avaient donc été calculées sur le processeur (leurs chiffres restent justes pour lui).

### Outils de mesure

- `test_metal` contrôle les regroupements de têtes sans noyau (3, 6 et 7 têtes de requête par tête de clés) et la température de l'attention ; le banc de la page clique sur « Choisir » dans la carte du conseil (sur son service d'essai, avec son propre conseil : `GULLIVER_ADVICE_FILE`) et vérifie le modèle et la fenêtre « Ce qui a changé » ; `tools/test_conseil.py` vérifie le conseil sur des chiffres figés ; `tools/test_macos_copie.sh` lance le test complet sur une copie des programmes, qu'une recompilation ne peut plus fausser.

---

## 6.29.0 — 22 novembre 2026

### Accès et documents

- La page « Température et charge de la puce » (`/temperature/`, ouverte par la case « Puce ») trace trois courbes de même forme : la température de la puce, l'utilisation du processeur et celle du GPU, chacune avec le haut, la moyenne et le bas de la période affichée (1 h, 6 h ou 24 h). Le service garde, avec chaque relevé de cinq minutes, l'utilisation moyenne du processeur (ses compteurs de temps) et du GPU (une lecture toutes les dix secondes) sur la période ; `GET /gulliver/v1/thermal/history` rend `cpu` et `gpu`.

---

## 6.28.1 — 22 novembre 2026

### Outils de mesure

- La mesure de la semaine relève toutes les 20 secondes la température de la puce, l'utilisation du processeur et celle du GPU, et en donne le minimum, la moyenne et le maximum, dans la page « Mesures de la semaine » comme dans le document de vitesse. L'outil `macos/temperature/` lit aussi la charge du processeur (sur une seconde) et du GPU, sans droits d'administrateur.

---

## 6.28.0 — 22 novembre 2026

### Performances

- Les modèles dont les têtes de requête se regroupent autrement que par 1, 2, 4 ou 8 autour de chaque tête de clés (Qwen2.5 et Qwen2.5-Coder : 6 ou 7) passent sur le GPU, qui les laissait au processeur. Qwen2.5-Coder 1,5B : lecture d'une question de 512 tokens de 510 à 5 598 tokens/s, écriture de 112 à 179 ; justesse identique au processeur (perplexité 12,5959 contre 12,5970).

---

## 6.27.0 — 22 novembre 2026

### Performances

- Les modèles Mistral 3 (Ministral 3 8B, Ministral 3 3B, Devstral) passent sur le GPU : la « température » de leur attention (les requêtes multipliées par un facteur qui croît avec la position) est appliquée par le GPU, qui les laissait jusqu'ici au processeur. Ministral 3 8B : lecture d'une question de 512 tokens de 86 à 1 444 tokens/s, écriture de 38 à 51 (llama.cpp : 1 280 et 49) ; justesse identique au processeur (perplexité 5,8183 contre 5,8187 sur 16 384 tokens, là où la température agit), et la puce ne chauffe plus à plein.

---

## 6.26.0 — 22 novembre 2026

### Outils de mesure

- La mesure de la semaine (`tools/bench_modeles.sh`, nouvel outil) mesure Gulliver sur tous ses modèles installés, et llama.cpp et MLX sur le modèle de référence comme deux lignes de plus du même tableau : lecture et écriture à 512 et 4 096 tokens, mémoire de conversation en 8 bits et en demi-précision, perplexité ; chaque modèle comparé au choix de la semaine précédente. Le choix précédent passe en premier, puis les nouveaux modèles de la nuit. La température de la puce est relevée toutes les 20 secondes (moyenne et maximum).
- Créneaux, hors des heures où l'utilisateur se sert du Mac : mise à jour des modèles le lundi à 1 h (`macos/modeles-semaine/`, `tools/modeles_semaine.py`, qui remplace le passage du mardi), mesure le lundi à 8 h avec arrêt à 19 h au plus tard ; jamais le samedi ni le dimanche entre 9 h et 21 h.
- Chaque mesure réécrit la section « La mesure de la semaine » du document de vitesse du carnet (Gulliver seul, sur les modèles mesurés, et la température moyenne), et la page « Mesures du dimanche » devient « Mesures de la semaine ».
- L'Albireo d'origine n'est plus mesuré (`macos/albireo-original/` retiré) ; les comparaisons sur six modèles fixes avec llama.cpp et MLX restent disponibles à la main (`tools/bench_moteurs.sh`, `tools/justesse_moteurs.sh`).

### Modèles

- La carte du conseil s'appelle « Conseil de la mesure de la semaine ».

---

## 6.25.0 — 22 novembre 2026

### Modèles

- L'onglet « Modèles » affiche le conseil de la dernière mesure du dimanche : le modèle pour tout faire (images comprises), le plus juste et le plus rapide, parmi les modèles installés, avec leurs mesures. Le bouton « Choisir » montre les changements, active le modèle pour la discussion, le code et la sécurité, met les réglages qui lui vont le mieux (mémoire de conversation en 8 bits ou en demi-précision selon les mesures, brouillons) et redémarre le service s'il le faut (`GET /gulliver/v1/models/advice`) ; une fenêtre récapitule ensuite ce qui a changé, avant et après (modèle, mémoire de conversation, brouillons).

### Outils de mesure

- La mesure du dimanche (`tools/bench_moteurs.sh`, `tools/justesse_moteurs.sh`) mesure aussi tous les modèles installés dans Gulliver (`tools/modeles_installes.py`, sans MLX ni l'Albireo d'origine), et écrit son conseil dans `build/bench/hebdo/conseil.json` (`tools/conseil_modeles.py`). Le modèle d'essai Qwen3-VL 4B Thinking n'y porte plus la mention « service ».
- Chaque mardi à 4 h, un agent du Mac (`macos/modeles-mardi/`, `tools/modeles_mardi.py`) rafraîchit le catalogue, retélécharge les modèles dont une nouvelle version est parue (dans le catalogue ou sur Hugging Face, empreinte comparée sans télécharger le fichier) et télécharge les modèles du catalogue qui tiennent dans le Mac (architecture lue par le moteur, au plus les trois quarts de la mémoire), pour que la mesure du dimanche les compare tous.

---

## 6.24.0 — 22 novembre 2026

### Accès et documents

- La ligne du débit, sous la zone de saisie, montre aussi la température de la puce du Mac (la sonde la plus chaude, la moyenne au survol), relue toutes les deux secondes ; la case passe en orange quand macOS juge la machine assez chaude, en rouge quand il commence à freiner. `GET /gulliver/v1/speed` rend `thermal_state`, `chip_temp_max` et `chip_temp_mean`.
- Un clic sur cette case ouvre une nouvelle page, « Température de la puce » (`/temperature/`) : la courbe de la sonde la plus chaude et de la moyenne des sondes sur 1 heure, 6 heures ou 24 heures, mise à jour chaque minute. Le service relève la température toutes les cinq minutes depuis son démarrage et garde les dernières 24 heures (`GET /gulliver/v1/thermal/history`, permise aussi par la discussion en ligne). Dans une colonne étroite, les cases du débit et de la température se resserrent (unités et mot « Puce » effacés).

---

## 6.23.3 — 22 novembre 2026

### Outils de mesure

- Les campagnes de mesure (`tools/bench_moteurs.sh`, et donc la mesure du dimanche) notent la température de la puce au début et à la fin, lue par le nouvel outil `macos/temperature/` (état thermique de macOS et sondes de la puce, sans droits d'administrateur).

---

## 6.23.2 — 22 novembre 2026

### Performances

- La réunion des parties de l'attention de l'écriture calcule le poids de chaque partie une seule fois par tête au lieu d'une fois par valeur : écriture après 16 384 tokens de Gemma 3 4B +4 à +5 %, du modèle du service +2 % ; justesse inchangée (perplexité 8,6964 sur deux morceaux de 4 096 tokens, contre 8,6962).

---

## 6.23.1 — 22 novembre 2026

### Performances

- Les produits par expert de l'écriture (modèles à mélange d'experts, formats Q4_K et Q6_K) prennent le même calcul que la 6.23.0 : Qwen3-30B-A3B de 76,2 à 83,8 tokens/s (+10 %), LFM2.5-8B-A1B de 180,8 à 190,4 (+5 %) ; justesse inchangée (perplexité 10,9446 contre 10,9541).

### Corrections

- `test_metal` contrôle aussi les produits par expert d'une étape d'écriture, dans les cinq formats ; ils ne l'étaient nulle part.

---

## 6.23.0 — 22 novembre 2026

### Performances

- Les produits par les poids de l'écriture d'une réponse (formats Q4_K et Q6_K) reprennent l'organisation des noyaux de llama.cpp (licence MIT) : activations chargées une fois par bloc et quarts d'octet lus par masques, sans décalage. Écriture sur le GPU, Mac mini M5 Pro, après 512 tokens : modèle du service de 82,9 à 89,2-89,3 tokens/s (+7,7 %), Qwen3-VL 2B de 167 à 175 (+4,8 %), Gemma 3 4B de 80,2 à 86,3 (+7,6 %), Qwen3-30B-A3B +1,3 % ; après 4 096 tokens, modèle du service de 69,4 à 73,3. Justesse inchangée (perplexité 15,3689 contre 15,3676 sur le modèle du service).

### Accès et documents

- Chaque mesure du dimanche se termine par un conseil sur le modèle à employer (`tools/conseil_modeles.py`, tiré des tableaux de la semaine : le modèle du service, le plus juste de la famille Qwen3, le plus rapide), et la rubrique « Tests de vitesse » du carnet gagne une conclusion « Quel modèle employer avec Gulliver ».

---

## 6.22.2 — 22 novembre 2026

### Performances

- La norme par tête des requêtes et des clés et leurs positions rotatives (Qwen3, Gemma 3) se font en un seul noyau au lieu de quatre par couche : écriture de 1 à 2 % plus rapide (modèle du service 81,7-82,0 à 82,7-82,8 tokens/s, Qwen3-VL 2B 164,5-165,4 à 166,9-167,6, Gemma 3 4B 79,3-79,4 à 80,2-80,3) ; résultats identiques au bit près.

### Corrections

- `test_metal` échoue (code 1) quand les noyaux Metal ou ceux des accélérateurs du M5 ne compilent pas ; il répondait « skipped » avec le code 0.

---

## 6.22.1 — 22 novembre 2026

### Corrections

- Les modèles à mélange d'experts restent sur le GPU avec la mémoire de conversation en demi-précision : le contrôle au chargement leur appliquait la limite des modèles ordinaires, et une simple quasi-égalité entre deux experts renvoyait tout le calcul au processeur. Qwen3-30B-A3B, clés et valeurs en demi-précision : lecture de 512 tokens de 119 à 1 208 tokens/s, écriture de 45 à 75 ; justesse vérifiée (perplexité 10,9015, contre 10,902 sur le processeur). Le réglage du service (8 bits) n'était pas concerné.

---

## 6.22.0 — 21 novembre 2026

### Performances

- Sur les Mac à puce M5, les passes de plusieurs tokens (l'écriture de plusieurs réponses à la fois, la vérification des brouillons) passent par les accélérateurs neuronaux : chaque poids est développé une seule fois pour tous les tokens. Mac mini M5 Pro, modèle du service : écriture de 4 réponses à la fois de 123 à 239 tokens/s au total, de 8 réponses de 130 à 465 ; l'écriture d'une seule réponse est inchangée ; justesse inchangée.
- Brouillons de l'écriture (décodage spéculatif, repris de l'original) : le moteur propose la suite des derniers mots écrits quand elle figure déjà dans la conversation, et le modèle la vérifie en une passe. Modèle du service : recopie d'un texte de 78,5 à 245 tokens/s, réponse à une question sur un document +26 %, code +9 %, résumé +8 %, réponse libre +1 %. Le texte reste celui que le modèle choisit, aux arrondis de calcul près.

### Réglages

- Nouveau réglage « Brouillons de l'écriture » (`draft_tokens`, de 0 à 7 mots, 7 par défaut) dans l'onglet « Service ».

### Outils de mesure

- `perplexity_runtime` accepte le mode `stepsN`, qui donne la seconde moitié de chaque morceau N tokens à la fois.

---

## 6.21.1 — 21 novembre 2026

### Performances

- Le produit groupé des experts sur les accélérateurs avance de 64 colonnes à la fois au lieu de 32 (deux fois moins d'attentes entre les fils) : Qwen3-30B-A3B lit 2 à 3 % plus vite (1 193 tokens/s à 512 tokens, 1 386-1 432 à 4 096).

---

## 6.21.0 — 21 novembre 2026

### Performances

- Sur les Mac à puce M5, le produit groupé des experts de la lecture des questions (modèles à mélange d'experts) passe par les accélérateurs neuronaux, par tuiles de 64 tokens au lieu de 16. Qwen3-30B-A3B, Mac mini M5 Pro : lecture de 512 tokens de 835-838 à 1 135-1 149 tokens/s, de 4 096 tokens de 851-853 à 1 342-1 371 ; justesse inchangée.

---

## 6.20.0 — 21 novembre 2026

### Performances

- L'attention de la lecture sur les accélérateurs du M5 prend aussi les têtes de 256 valeurs (Gemma 3, couches à fenêtre de Gemma 4). Gemma 3 4B, Mac mini M5 Pro : lecture d'une question de 4 096 tokens de 1 670 à 2 775 tokens/s (+66 %, au niveau de llama.cpp), de 16 384 tokens de 1 102-1 116 à 2 240-2 372 ; justesse inchangée.

### Outils de mesure

- `GULLIVER_GPU_PROFILE=N` donne le tableau des noyaux toutes les N passes (une seule passe pour une lecture).

---

## 6.19.3 — 21 novembre 2026

### Performances

- La nouvelle attention de l'écriture prend aussi les têtes de 256 valeurs (Gemma 3) : Gemma 3 4B écrit 10 % plus vite après 512 tokens (70,6 à 77,5), 5 à 10 % après 4 096 et 16 384 ; justesse inchangée.

---

## 6.19.2 — 21 novembre 2026

### Performances

- Les produits par les poids de l'écriture d'une réponse calculent une ligne par groupe de 32 fils au lieu de quatre, ce qui répartit mieux le travail sur le GPU : écriture +5 % sur le modèle du service (77,9 à 81-82 tokens/s après 512 tokens), +5,5 % pour Qwen3-VL 2B, +6 % pour Qwen3-30B-A3B. L'écriture de plusieurs réponses à la fois garde l'ancien découpage, plus rapide pour elle.

---

## 6.19.1 — 21 novembre 2026

### Corrections

- Le journal du moteur dit si les accélérateurs neuronaux du M5 sont employés (« neural accelerators (applegpu_g17s) »), ou pourquoi ils ne le sont pas.

---

## 6.19.0 — 21 novembre 2026

### Performances

- L'attention de l'écriture des réponses sur le GPU traite 32 positions à la fois par groupe de calcul au lieu d'une, et groupe ses lectures de la mémoire de conversation. Modèle du service, Mac mini M5 Pro : écriture après 512 tokens de 70,7 à 78,4 tokens/s, après 4 096 de 58,3 à 66, après 16 384 de 28-31 à 41-42 ; justesse inchangée. Valable sur toutes les puces Apple.

### Outils de mesure

- `GULLIVER_GPU_TIMING` (temps du GPU et de l'écriture des commandes à chaque pas) et `GULLIVER_GPU_PROFILE` (temps par noyau) ; `perplexity_runtime … steps` calcule la perplexité token par token, par le chemin de l'écriture.

---

## 6.18.1 — 21 novembre 2026

### Performances

- L'attention de la lecture sur les accélérateurs du M5 traite 128 lignes de requête par groupe au lieu de 64 : chaque pas de la mémoire de conversation sert à deux fois plus de requêtes. Modèle du service : 16 384 tokens à 1 093-1 255 tokens/s (984-1 021 en 6.18.0), 4 096 tokens à 2 186-2 280.

---

## 6.18.0 — 21 novembre 2026

### Performances

- Sur les Mac à puce M5, l'attention de la lecture des questions passe par les accélérateurs neuronaux de la puce (Metal 4), pour les modèles à têtes de 64 et 128 valeurs. Modèle du service, Mac mini M5 Pro : lecture d'une question de 4 096 tokens de 1 467 à 2 100-2 128 tokens/s, de 16 384 tokens de 524 à 984-1 021 tokens/s ; justesse inchangée. Les autres Mac gardent l'attention précédente.

---

## 6.17.0 — 21 novembre 2026

### Performances

- Les poids développés en demi-précision pour les produits des prompts sur le GPU sont gardés d'une passe à l'autre, dans la limite d'un quart de la mémoire du Mac, au lieu d'être redéveloppés à chaque passe. Lecture d'une question de 512 tokens avec le modèle du service (Mac mini M5 Pro) : de 2 060-2 159 à 2 593-2 708 tokens/s, devant llama.cpp ; perplexité inchangée.

---

## 6.16.0 — 21 novembre 2026

### Performances

- Les tests de vitesse et de justesse comparent aussi l'Albireo d'origine (version 1.0.27 du 21 novembre 2026), construit à part et sans modification (`macos/albireo-original/`) : sur ce Mac, il tourne sur le processeur seul, avec ses noyaux portables.
- Nouvelle présentation des tableaux : une ligne par modèle et par longueur de question, Gulliver, llama.cpp, MLX et l'Albireo d'origine côte à côte, chacun avec son écart à Gulliver en pourcentage (positif s'il est plus rapide, négatif s'il est plus lent) ; la justesse de la même façon, avec l'écart de perplexité.

---

## 6.15.1 — 21 novembre 2026

### Accès et documents

- Les mesures du dimanche (`tools/bench_hebdo.sh`) ne remplacent plus la précédente : chacune s'ajoute, sous un titre daté, en tête de la page « Mesures du dimanche » du carnet, de la plus récente à la plus ancienne.

---

## 6.15.0 — 21 novembre 2026

### Accès et documents

- Sous chaque réponse, la ligne d'information donne désormais deux vitesses : la lecture de la question et l'écriture de la réponse, en jetons par seconde (auparavant, l'écriture seule).
- Le carnet du portage gagne une rubrique « Tests de vitesse » : Gulliver comparé à llama.cpp et à MLX sur les mêmes modèles, en vitesse et en justesse, avec l'explication des écarts, et la dernière mesure hebdomadaire.

### Atelier d'entraînement

- Premier affinage d'un modèle de 4 milliards de paramètres sur le Mac : Gemma 3 4B, affiné par adaptateurs LoRA sur les 59 épisodes du blog du portage (perte sur un texte mis de côté de 4,61 à 2,28 en une lecture, 30 minutes). Les changements portent sur dlib : un tampon commun pour les dérivées des couches gelées, une part de validation pour l'étape « corpus », et des fils d'exécution de 16 Mo de pile (512 Ko par défaut sur macOS, insuffisants pour un réseau de 34 blocs).

### Performances

- Nouveaux outils de mesure : `tools/bench_moteurs.sh` (vitesse de Gulliver, llama.cpp et MLX, en alternance), `tools/justesse_moteurs.sh` et `tests/perplexity_runtime` (perplexité d'un même texte, découpée comme llama-perplexity), `tools/bench_hebdo.sh` (les deux, lancés chaque dimanche par un agent launchd de l'utilisateur, `macos/bench-hebdo/`).
- Constat du 21 novembre (Mac mini M5 Pro) : sur le modèle du service, llama.cpp lit 1,2 fois (512 tokens) à 2,2 fois (16 384 tokens) plus vite et écrit 1,3 à 1,6 fois plus vite ; la perplexité est identique entre les deux moteurs (écarts de 0,02 à 0,35 %).

---

## 6.14.2 — 21 novembre 2026

### Performances

- **Atelier d'entraînement** : le script de l'atelier (`tools/atelier/compare_dlib_import.sh`) construit désormais dlib avec Accelerate. Un affinage LoRA de Qwen3-0.6B (deux pas de quatre fenêtres de 256 tokens) passe de 780 s à 7 s sur le Mac mini M5 Pro, pour un résultat identique à l'octet près.

### Corrections

- L'affinage (`slm_lora_finetune_ex`) affiche la perte moyenne de toute l'époque. L'entraîneur de dlib remettait sa moyenne à zéro à chaque ligne affichée, si bien que le chiffre dépendait de la vitesse de la machine.

---

## 6.14.1 — 21 novembre 2026

### Plateforme

- **Mbed TLS est retiré** de Gulliver : tout le chiffrement (le serveur local, les connexions sortantes, les certificats) passe par Network.framework et Security, de macOS. cpp-httplib ne sert plus qu'en HTTP, derrière eux. Gulliver n'embarque plus que cpp-httplib et PDFium, d'autres projets ; SQLite, zlib, le décodage des images et le TLS sont ceux de macOS.
- La page « Composants et licences » ne liste plus Mbed TLS ; la fiche du réglage du port décrit le portier TLS de macOS.

---

## 6.14.0 — 21 novembre 2026

### Sécurité

- Les connexions sortantes en HTTPS (téléchargements depuis Hugging Face, catalogue des modèles, recherche Wikipedia, lecture de pages web, relais vers un modèle en ligne, Pseudalis) passent par le **TLS de Network.framework**, de macOS, au lieu de Mbed TLS : certificats vérifiés par les autorités de macOS (ou, pour Pseudalis, par sa seule autorité), nom du serveur contrôlé, TLS 1.2 au moins. L'épinglage de l'adresse vérifiée, qui protège la lecture de pages web contre le détournement par le DNS, est gardé, comme le passage par un mandataire HTTP. Les messages d'erreur restent ceux d'avant (certificat non valide, certificat qui nomme un autre serveur, connexion impossible).
- Un serveur ancien qui coupe les poignées de main TLS 1.3 de macOS est injoignable, comme depuis Safari.

---

## 6.13.0 — 21 novembre 2026

### Sécurité

- Le chiffrement du service local (`https://localhost:18443`) est fait par **Network.framework**, de macOS, au lieu de Mbed TLS : TLS 1.3 et 1.2, TLS 1.1 refusé, certificat du serveur suivi de l'autorité locale. Le serveur HTTP de Gulliver ne reçoit plus que des requêtes déchiffrées, par une prise Unix d'un dossier réservé au compte, joignable par aucune autre machine ni aucun autre compte. L'adresse ne change pas.
- Mêmes limites qu'avant : 128 connexions au plus, une connexion inactive fermée après 5 secondes ; aucun autre programme ne peut écouter sur le port du service.
- Différence : une requête en HTTP non chiffré envoyée au port HTTPS est fermée après 10 secondes, au lieu de l'être aussitôt.

---

## 6.12.1 — 20 novembre 2026

### Plateforme

- Les certificats du serveur local (l'autorité locale et le certificat de localhost) sont fabriqués par **Security et CommonCrypto**, de macOS, au lieu de Mbed TLS : clés EC P-256 gardées en mémoire, jamais dans le trousseau ; mêmes fichiers, même format et mêmes extensions qu'avant (contraintes de nom de l'autorité, usages, noms localhost, 127.0.0.1 et ::1). Les certificats déjà en place restent valables et ne sont pas refaits. L'encodage base64 ne passe plus par Mbed TLS. Première étape du passage au TLS d'Apple.

---

## 6.12.0 — 20 novembre 2026

### Plateforme

- **Gulliver ne lit plus rien de dlib.** La lecture des fichiers GGUF, le tokenizer, la lecture des archives ZIP (documents Word, Excel, PowerPoint, OpenDocument) et l'accès à la base sont repris dans Gulliver, sous la licence de dlib (Boost) ; sa construction n'a plus de chemin vers dlib.
- **SQLite et zlib sont ceux de macOS** : la copie de SQLite est retirée. La base s'ouvre en mode sûr entre fils (« serialized »), avec l'effacement sécurisé et les tables temporaires en mémoire, comme avec la copie. La décompression des archives ZIP et leur contrôle CRC passent par la zlib de macOS.
- Aucun changement de comportement : le texte extrait de documents Word, Excel et OpenDocument est identique à celui de la version précédente, archives compressées ou non ; une archive tronquée ou abîmée est refusée de la même façon.

---

## 6.11.0 — 20 novembre 2026

### Plateforme

- Les images envoyées au modèle sont décodées par **ImageIO**, de macOS, au lieu des copies de libpng et de libjpeg, retirées du service. Les pixels sont lus tels que le fichier les stocke, sans gestion des couleurs, comme le fait le prétraitement de référence ; la transparence posée sur du blanc, l'orientation EXIF et les limites de taille restent celles de Gulliver. Comparés à l'ancien décodage sur 338 images : les 58 PNG (dont 16 bits, niveaux de gris, palettes transparentes) sont identiques au pixel près ; sur les 280 JPEG, 94 % des valeurs sont identiques ou à un niveau près, l'écart moyen par image étant de 0,41 niveau sur 255 en médiane (1,67 au plus), chaque décodeur JPEG ayant ses arrondis.
- La page « Composants et licences » ne liste plus libpng ni libjpeg.

---

## 6.10.2 — 20 novembre 2026

### Sécurité

- **cpp-httplib 0.67.0** (au lieu de 0.63.0) et **Mbed TLS 3.6.8** (au lieu de 3.6.7, branche maintenue à long terme), téléchargés aux sources officielles ; l'archive de Mbed TLS est contrôlée par sa somme SHA-256 publiée. La 3.6.8 corrige notamment des empreintes SHA fausses au-delà de 4 Gio de données. La retouche qui refuse une ligne d'en-tête terminée par un LF seul (contrebande de requêtes) est reportée sur la nouvelle version ; le refus des codages de transfert inconnus (501) est désormais fait par cpp-httplib lui-même.
- SQLite (3.54.1), libpng (1.6.59) et libjpeg (IJG 10) sont déjà les dernières versions stables.

### Plateforme

- La configuration de Mbed TLS ne garde que macOS (fils POSIX) ; ses fichiers propres à Windows sont retirés de la copie de Gulliver.

---

## 6.10.1 — 20 novembre 2026

### Atelier

- **LFM2** s'importe en réseau dlib : LFM2.5-1.2B donne les mêmes probabilités que le moteur de Gulliver (divergence moyenne 3,2e-7 sur 26 positions, même token le plus probable partout). dlib reçoit une couche de convolution courte entraînable et une pile qui mêle, couche par couche, blocs d'attention et blocs à convolution.

- **Qwen 3.5** et **Mistral 3** s'importent aussi en réseau dlib, sans changement de Gulliver : Qwen3.5-0.8B (divergence moyenne 4e-8 sur 26 positions, 1,8e-9 sur 1 560) et Ministral 3 3B (3,8e-8 sur 26, 2,5e-8 sur 1 561) donnent les mêmes probabilités que le moteur. dlib reçoit pour eux une couche Gated DeltaNet entraînable, une porte de sortie et une rotation partielle dans l'attention, YaRN calculé comme llama.cpp et la température d'attention. Les quatre familles prévues pour l'import (Gemma 3, LFM2, Qwen 3.5, Mistral 3) sont en place.

### Corrections

- `test_runtime` ne s'arrête plus sur un modèle à état récurrent (LFM2, Qwen 3.5) : la troncature y repart de la position 0, et l'essai du préfixe partagé, qui coupe une séquence au milieu d'un bloc, est sauté avec un message.
- L'import de dlib refuse un tenseur plus petit que prévu au lieu de le lire au-delà de sa fin.

---

## 6.10.0 — 20 novembre 2026

### Accès et documents

- Un document joint depuis « Documents du Mac » est lu par le Mac lui-même : la page n'envoie plus que son nom (champ `document` de la route `/gulliver/v1/extract`), au lieu de télécharger le fichier pour le renvoyer au service. Depuis un téléphone, et à travers la passerelle Cloudflare, un document de ce dossier ne traverse plus le réseau ; la limite de lecture passe d'environ 48 Mo (corps de requête de 64 Mo en base64) à 100 Mo, celle de la lecture des documents. Les images et les sons de ce dossier sont toujours téléchargés par la page, qui les prépare ; un PDF scanné aussi, quand ses pages doivent être dessinées en images.

---

## 6.9.0 — 20 novembre 2026

### Accès et documents

- La page de discussion peut être servie par **Cloudflare Pages**, derrière une connexion GitHub (Cloudflare Access), le calcul restant sur le Mac, joint par un tunnel Cloudflare (connexion sortante, aucun port ouvert sur la box). Une passerelle ne transmet au Mac que la discussion, le calcul et les données des profils ; l'administration du service (modèles, réglages, redémarrage, journaux) en est refusée. Le dossier `cloudflare/` du dépôt contient la passerelle, l'assemblage de la page, le lancement du tunnel et le mode d'emploi.
- Servie par cette passerelle, la page cache les onglets « Modèles » et « Service » et leurs raccourcis du menu.

---

## 6.8.4 — 20 novembre 2026

### Atelier

- La **fenêtre glissante de Gemma 3** est appliquée au réseau dlib importé : sur un texte de 1 303 tokens, bien au-delà de la fenêtre de 512 positions du 1B, le réseau donne les mêmes probabilités que le moteur de Gulliver (divergence moyenne 3,8e-7, même token le plus probable à chaque position).

### Corrections

- `test_runtime`, en mode `logprobs`, applique au moteur le même plancher (probabilité de 10⁻³⁰) que le réseau dlib : sur un long texte, des mots de probabilité infime faisaient croire à un écart.

---

## 6.8.3 — 20 novembre 2026

### Atelier

- **Gemma 3** s'importe en réseau dlib : Gemma 3 1B et 4B donnent les mêmes probabilités que le moteur de Gulliver (divergence moyenne 1,2e-7 et 1,1e-7 sur 26 positions, même token le plus probable partout). La fenêtre glissante de Gemma 3 n'est pas encore appliquée : le réseau ne correspond au modèle que jusqu'à 512 tokens (1B) ou 1 024 (4B).
- `tools/atelier/compare_dlib_import.sh` ne juge plus que la comparaison au réseau dlib ; les vérifications du moteur seul sont signalées à part.

---

## 6.8.2 — 20 novembre 2026

### Atelier

- Premier pas de l'atelier d'entraînement : un modèle GGUF importé en réseau dlib (le réseau que l'on pourra entraîner) est comparé au moteur de Gulliver par `tools/atelier/compare_dlib_import.sh`. Pour Qwen3-0.6B, les deux donnent les mêmes probabilités (divergence moyenne 4,2e-7 sur 25 positions, même token le plus probable partout).
- `test_runtime` accepte des log-probabilités comme référence (`logprobs`).

### Corrections

- L'import d'un GGUF en réseau dlib s'arrêtait pour tout modèle (« assigned 170 of 171 parameter tensors ») : la table des embeddings était comptée deux fois. Corrigé dans dlib.
- `test_runtime` exigeait, hors du mode exact, des résultats identiques au bit près entre une séquence seule et la même séquence dans un lot, alors que les deux ne passent pas forcément par les mêmes calculs (8 bits sous 16 tokens, Accelerate au-dessus) : il compare désormais leurs distributions. Il refuse aussi une suite de moins de 4 tokens au lieu de s'arrêter sur une erreur.

---

## 6.8.1 — 20 novembre 2026

### Plateforme

- Les bibliothèques d'autres projets qu'utilise Gulliver (cpp-httplib, Mbed TLS, SQLite, libpng, libjpeg) sont désormais livrées avec lui, dans `third_party/`, copiées sans modification de celles de dlib. La construction de Gulliver ne construit plus dlib, dont il n'utilise plus que quelques en-têtes (lecture des GGUF, tokenizer, ZIP, accès à SQLite). Aucun changement de comportement.

---

## 6.8.0 — 20 novembre 2026

### Performances

- Les **modèles à experts** lisent leurs questions **3 à 49 % plus vite** sur le GPU : le calcul groupé de leurs experts prépare désormais les poids en demi-précision, les sommes restant en pleine précision. Sur le Mac mini, Qwen3-30B-A3B passe de 577 à 674 à 760 à 787 tokens/s sur une question de 512 tokens, Qwen3.6-35B-A3B de 557 à 566 à 617 à 620, Granite 3.1 MoE de 3 377 à 3 906 à 4 768 à 5 028.

---

## 6.7.0 — 20 novembre 2026

### Performances

- **La lecture des questions sur le GPU va 1,2 à 2,7 fois plus vite**, pour tous les modèles. Le GPU multiplie désormais les poids et les entrées des prompts en demi-précision, sur ses unités de calcul matriciel, comme le fait llama.cpp, au lieu de tout calculer en pleine précision ; les sommes restent en pleine précision. Sur le Mac mini, le modèle du service lit 2 041 à 2 100 tokens/s sur une question de 512 tokens (750 à 761 avant), et une question de 16 384 tokens en 31 s au lieu de 44. Le gain est le plus fort sur les questions courtes et moyennes ; l'écriture des réponses ne change pas.
- Le contrôle fait au chargement de chaque modèle compare toujours le GPU au processeur. Un modèle qui ne le passe pas en demi-précision le refait en pleine précision avant d'être renvoyé au processeur : LFM2.5-8B-A1B garde ainsi le GPU, avec ses questions lues en pleine précision, à la vitesse d'avant.

---

## 6.6.0 — 20 novembre 2026

### Performances

- Les **prompts des mélanges d'experts** passent désormais tous sur le GPU, et plus seulement ceux de Qwen 3.5/3.6 et de LFM2 : Qwen3-30B-A3B lit ses prompts 4 à 6 fois plus vite (96 à 132 → 521 à 593 tokens/s sur le Mac mini), Mixtral 8x7B environ 4 fois (29 à 35 → 133 à 143), Granite 3.1 MoE 3 à 5 fois.

### Modèles

- **Qwen3-30B-A3B, Granite 3.1 MoE et Mixtral 8x7B** ont été essayés pour la première fois, sur le processeur et sur le GPU : leurs réponses sont celles de llama.cpp.
- **Mixtral et les premiers Mistral 7B** (v0.1, v0.2) reçoivent enfin leur vrai format de conversation, « [INST] … [/INST] ». Leur vocabulaire n'ayant pas de token [INST], le service leur appliquait jusqu'ici un format générique (« User: … Assistant: »), qui dégradait leurs réponses.
- Une conversion de Mixtral qui range ses experts un par un (fichiers de 2023) est refusée avec un message clair, comme le fait llama.cpp ; il faut une conversion récente.

---

## 6.5.0 — 19 novembre 2026

### Modèles

- **Qwen3.6-35B-A3B** (fichier UD-Q4_K_M d'unsloth, 22,1 Go) tourne désormais **sur le GPU**. Ce fichier garde deux petites matrices par couche en pleine précision, que le GPU refusait ; il les lit maintenant telles quelles. Sur le Mac mini, la lecture d'un prompt passe de 103 à 176 tokens/s à 419 à 465, et l'écriture de 29 à 36 à 49 à 52. Le texte produit est identique à celui de llama.cpp.
- Ses **images** sont lues avec son projecteur (`mmproj-F16`) : la description d'une image est identique, mot pour mot, à celle de llama.cpp. L'onglet Modèles propose désormais la lecture des images pour cette famille de modèles.

---

## 6.4.1 — 19 novembre 2026

### Plateforme

- L'empreinte des images que lit le moteur (la clé qui évite de réencoder une image déjà vue) passe par **CommonCrypto**, la bibliothèque d'Apple, comme celle des modèles depuis la 4.2.0. Gulliver n'utilise plus le SHA-256 de dlib : c'est le premier pas pour rendre Gulliver indépendant de dlib. Un nouveau test vérifie l'empreinte sur les valeurs de référence de la norme.

---

## 6.4.0 — 19 novembre 2026

### Plateforme

- Premier passage sur le **Mac mini M5 Pro** (18 cœurs, 64 Go) : tous les tests passent (service, Pseudalis, noyaux Metal, page). Par rapport au MacBook Air M2, le GPU lit les prompts 2,6 à 4,6 fois plus vite et écrit 2,5 à 3,6 fois plus vite (même version, mêmes modèles).

### Performances

- **Écriture sur le processeur plus rapide sur les puces sans cœurs d'efficacité.** Le moteur réservait l'écriture des tokens aux seuls cœurs de la première famille, ce qui convient au M2 (cœurs « Performance » et « Efficiency », lents). Le M5 Pro a 6 cœurs « Super » et 12 cœurs « Performance », tous rapides : le moteur les emploie désormais tous. Sur le Mac mini, l'écriture sur le processeur gagne de 15 à 60 % (Qwen3-VL 4B Thinking : 38 à 41 → 64 tokens/s après 512 tokens) ; la lecture ne change pas, et rien ne change sur le M2.

### Corrections

- **Les réponses ne dépendent plus du nombre de threads.** Pendant l'écriture, le moteur découpe la relecture du contexte en plages traitées en parallèle ; leur nombre suivait le nombre de threads, et l'ordre des additions avec lui. Une réponse sur le fil pouvait alors changer d'une machine à l'autre (LFM2.5-8B-A1B retrouvait un détail d'un long journal avec 6 ou 8 threads, pas avec 18). Le découpage est désormais fixe, sans perte de vitesse mesurable.

### Réglages

- La fiche du réglage **« Threads du moteur »** décrit maintenant aussi le Mac mini ; la valeur conseillée reste « Auto » (tous les cœurs), le meilleur choix mesuré sur les deux machines.

---

## 6.3.0 — 18 novembre 2026

### Documents

- La **lecture du texte des documents** se fait désormais dans le service, et non plus dans le navigateur : Word, PowerPoint, Excel, OpenDocument, RTF et HTML par le service lui-même, et les **PDF par PDFium** (une bibliothèque de lecture de PDF). Le navigateur n'extrait plus aucun texte ; il envoie le fichier, le service rend le texte. Un PDF numérisé (fait d'images) est toujours lu page par page par le modèle de vision, comme avant.
- L'**indexation d'un document** — le découpage en passages et le calcul de leurs vecteurs — se fait entièrement dans le service, en un seul appel, avec une barre de progression. Plus aucun calcul de recherche ne reste dans le navigateur.
- Nouveau réglage **« Affiner le tri des extraits »** (onglet Service, éteint par défaut) : après la recherche, un second tri met devant l'extrait qui couvre le mieux l'ensemble des mots de la question, sans modèle supplémentaire.

### Modèles

- L'onglet Hugging Face propose des **suggestions de modèles « abliterated »** (sans réflexe de refus), utiles pour la cybersécurité : un clic lance la recherche. À n'utiliser que pour un usage autorisé.

---

## 6.2.0 — 18 novembre 2026

### Documents

- La recherche dans les documents (le choix des extraits qui répondent à une question) se fait désormais dans le service, en C++, et non plus dans le navigateur. On choisit sa façon de chercher dans l'onglet Service : **mots et sens** (par défaut), **sens seul** (par les vecteurs d'embedding) ou **mots seuls** (sans modèle d'embedding, pour les termes techniques exacts). Le nombre d'extraits remontés se règle aussi.
- Un profil peut garder **plusieurs index** de documents côte à côte — par exemple un par modèle d'embedding ou par taille de découpage — et basculer de l'un à l'autre instantanément, sans tout réindexer.
- Les discussions privées gardent leur recherche dans le navigateur : leurs passages n'en sortent jamais.

---

## 6.1.0 — 17 novembre 2026

### Profils

- Les données de l'application — discussions, projets, réglages de la page, index des documents (passages et vecteurs) et images — ne vivent plus dans le navigateur mais dans le service, rangées par **profil**. Un profil est un simple nom, sans mot de passe. Au premier démarrage, la page demande de choisir un profil ou d'en créer un ; le menu « Le Mac » permet d'en changer. Un même profil retrouve ses données depuis n'importe quel navigateur ou appareil, sans rien exporter.
- Les discussions privées restent en mémoire, comme avant, et ne sont jamais envoyées au service. Quand le service est injoignable ou qu'aucun profil n'est choisi, la page fonctionne en mémoire : rien n'est gardé, jusqu'au prochain démarrage avec un profil.

### Accès et documents

- Les données d'un profil sont accessibles depuis le réseau de la maison, comme le chat : on retrouve ses discussions depuis le téléphone, sans mot de passe (réseau personnel maîtrisé).

---

## 6.0.0 — 17 novembre 2026

### Plateforme

- Le service de chat change de nom : **Albireo devient Gulliver**. C'est une rupture de nom et d'interface. Les adresses de l'interface passent de `/albireo/v1/…` à `/gulliver/v1/…` ; la variable d'environnement du dossier de données devient `GULLIVER_HOME` (sinon `~/.local/share/gulliver`) ; la base de données du service s'appelle `gulliver.db` ; les identifiants de modèles de l'interface deviennent `gulliver-general`, `gulliver-code`, `gulliver-security`, `gulliver-relay`, `gulliver-background` et `gulliver-embedding`. Les routes compatibles OpenAI (`/v1/chat/completions`, `/v1/models`, `/v1/embeddings`, `/v1/completions`) sont inchangées. Pseudalis garde son nom et trouve désormais Gulliver par `GULLIVER_HOME`.

### Sécurité

- Les réglages du relais (vers un moteur extérieur) se changent désormais depuis **n'importe quel appareil du réseau de la maison**, le téléphone compris. La garde qui les réservait au Mac lui-même (code `relay_mac_only`) est retirée. Cela permet de tout piloter depuis le téléphone ; en contrepartie, un appareil du Wi-Fi peut rediriger le relais : à n'utiliser que sur un réseau personnel maîtrisé.

---

## 5.9.0 — 16 novembre 2026

### Moteurs extérieurs

- Le niveau d'effort d'un modèle extérieur du relais se choisit dans la discussion, repris de l'original (Albireo 1.0.23) : quand ce modèle prend des niveaux d'effort (Claude, gpt-oss chez Ollama, un moteur OpenAI qui raisonne), le bouton du raisonnement devient « Effort · … » et ouvre leur menu, celui par défaut d'abord ; le niveau choisi part avec chaque question de la discussion (`reasoning_effort`).

### Accès et documents

- Une discussion se supprime depuis la page de son projet, par la corbeille de sa ligne, une fois confirmé, repris de l'original (Albireo 1.0.23). La page du projet reste affichée ; une discussion supprimée alors qu'elle était ouverte cède la place à une nouvelle discussion.

---

## 5.8.0 — 16 novembre 2026

### Performances

- Les modèles en Q5_K (les fichiers « Q5_K_M » de Hugging Face, et les couches en Q5_K des autres) écrivent avec un noyau NEON sur le processeur, au lieu du code portable, avec le même résultat au bit près. Qwen 3.5 0.8B en Q5_K_M sur le MacBook Air M2 : de 38,7-40,1 à 71,6-72,0 tokens/s, réponse identique. Sur une ligne de 4 096 valeurs, le produit passe de 2,9 à 0,5 ms.
- Un noyau NEON pour Q8_0, essayé en même temps, ne gagnait rien (le compilateur vectorise déjà le code portable de ce format) et n'a pas été gardé. Gemma 4 26B-A4B, dont seules quelques couches sont en Q5_K, écrit à la même vitesse qu'avant.

---

## 5.7.0 — 16 novembre 2026

### Modèles

- Mistral Small 3.2 24B (déjà au catalogue de l'original) a son format de conversation, repris de l'original (Albireo 1.0.14) : le prompt système par défaut de son gabarit, avec la date du jour et celle de la veille ; les outils écrits juste avant la dernière question, comme le fait l'encodage de référence de Mistral ; l'identifiant de chaque appel d'outil après `[CALL_ID]` et celui de l'appel auquel répond un résultat avant `[TOOL_CONTENT]`, en 9 lettres ou chiffres. Ministral 3 et Devstral Small 2 gardent leur format.
- Vérifié sur le MacBook Air M2 avec le fichier Q4_K_M d'Unsloth (14,3 Go) : réponse juste, appel d'outil lu, résultat d'outil utilisé. Sur ce Mac, le modèle ne tient pas dans la mémoire que macOS accorde au GPU (13,6 Go) et reste sur le processeur, à environ 3,5 tokens/s d'écriture, services arrêtés ; il est fait pour une machine de 32 Go ou plus.

---

## 5.6.0 — 16 novembre 2026

### Réglages

- Les boutons Raisonnement approfondi, Agent et Web suivent les capacités vérifiées de chaque modèle, repris de l'original (Albireo 1.0.16) : le format d'un modèle chargé donne son raisonnement et ses outils, et son entrée dans le catalogue de l'original ou dans les modèles livrés les restreint. Qwen2.5 Coder 1.5B et 7B, dont le gabarit décrit des outils qu'ils n'appellent pas, ont désormais Agent et Web éteints. Un modèle importé, ou ajouté depuis Hugging Face, dont les capacités ne sont que devinées, garde celles de son format.
- La liste des modèles se relit quand le service adopte un catalogue plus récent, ou après une lecture manquée, et en 8 secondes au plus ; les boutons de la zone de saisie suivent, avant même la première discussion.

---

## 5.5.1 — 16 novembre 2026

### Corrections

- Qwen 3.5 et 3.6 (modèles à état récurrent) : une étape qui échoue sur le GPU après avoir écrit l'état de ses séquences ne laisse plus cet état faussé. Le moteur tient, pour chaque séquence, le carnet des tokens lus depuis son dernier point de reprise ; en cas d'échec, chaque séquence repart de ce point et relit son carnet sur le processeur, puis la réponse continue. Auparavant, le même token pouvait compter deux fois dans l'état, et la suite de la réponse dériver.
- Le carnet ne coûte rien à l'écriture (19,7 à 19,8 tokens/s pour Qwen 3.5 4B sur le GPU, avant comme après). Une copie de l'état avant chaque étape, essayée d'abord, coûtait 6 à 9 % et n'a pas été gardée.
- Quand le carnet ne permet pas de relire (une image lue depuis le point de reprise, ou des positions partagées avec une autre séquence), le moteur continue comme avant et l'écrit dans son journal.

---

## 5.5.0 — 16 novembre 2026

### Performances

- Gemma 4 lit les prompts environ trois fois plus vite. Ses dernières couches (20 des 35 du E2B) relisent les clés et valeurs de couches précédentes sans en écrire : elles ne calculent plus que les lignes dont la réponse a besoin, en général le dernier token, et un morceau de prompt qui n'en demande aucune s'arrête avant elles. Sur le processeur et sur le GPU.
- Mesures sur le MacBook Air M2 (gemma-4-E2B-it Q4_K_M, 8 threads, avant et après en alternance) : 512 tokens, de 154-156 à 463-471 tokens/s sur le processeur et de 233-237 à 671-685 sur le GPU ; 4 096 tokens, de 129-134 à 371-383 et de 93-95 à 241-249. L'écriture des réponses ne change pas.
- Les réponses restent identiques au token près, sur le processeur comme sur le GPU.

---

## 5.4.1 — 16 novembre 2026

### Sécurité

- Les réglages du relais se changent depuis le Mac seul (décision de l'utilisateur) : `PUT /albireo/v1/settings` avec la clé `relay`, et `POST /albireo/v1/relay/test`, ne sont acceptés que d'une requête arrivée par l'adresse locale du service (`https://localhost`, qui n'écoute que sur 127.0.0.1), dont l'en-tête Host nomme ce serveur et dont l'origine, s'il y en a une, est la page du service. L'accès depuis le réseau de la maison et les pages des autres sites, même ouvertes sur le Mac, reçoivent 403 (code `relay_mac_only`) : ils ne peuvent plus diriger le relais vers un autre moteur ni le rallumer.
- Depuis un autre appareil, la carte du relais montre son état et le dit, sans champs ni boutons. Le cadenas des discussions reste utilisable : tout appareil du Wi-Fi peut encore envoyer une discussion par un relais déjà réglé, donc utiliser le crédit du compte extérieur.

---

## 5.4.0 — 16 novembre 2026

### Moteurs extérieurs

- Les discussions passent par le relais depuis la page : un cadenas apparaît à côté du bouton d'envoi tant que le relais est prêt. Fermé, la discussion reçoit ses réponses sur le Mac ; ouvert, il devient rouge et affiche le nom du modèle extérieur, et les questions de cette discussion seule partent vers lui (modèle `albireo-relay`). Chaque nouvelle discussion commence cadenas fermé. Son titre dit si les valeurs personnelles sont pseudonymisées, si les réponses gardent les pseudonymes (contrôle) et si les images partent en description.
- Une discussion relayée prend la fenêtre de contexte, les images et le raisonnement du modèle extérieur. L'agent reste réservé aux modèles du Mac ; le bouton Web demande à Claude de chercher lui-même sur le web (`web_search`), et reste éteint pour les autres fournisseurs. Le choix du Web fait pour le relais ne passe pas aux modèles du Mac, et inversement.
- Une réponse du relais garde le nom du modèle extérieur qui l'a écrite. La ligne d'état indique « hors du Mac » au lieu du processeur ou du GPU, et le pied de page nomme le modèle extérieur.
- Un réglage du relais changé depuis (fournisseur, modèle, adresse, pseudonymisation) referme le cadenas des discussions qui l'avaient ouvert, jusqu'à un nouveau clic.
- La relecture d'avance de l'historique, faite par le moteur du Mac, ne s'applique pas aux discussions relayées.

### Corrections

- Les échecs du relais s'affichent en français, selon leur code : clé ou crédit refusés, moteur injoignable, réponse coupée, mode hors ligne, Pseudalis absent (la question ne part pas), relais pas prêt.
- La page se redessine quand l'état du relais change (prêt, modèle, pseudonymisation), sans tenir compte des compteurs de la mémoire de pseudonymisation.

---

## 5.3.0 — 16 novembre 2026

### Moteurs extérieurs

- Relais vers un moteur extérieur, repris de l'original (Albireo 1.0.22 et 1.0.23) : le modèle `albireo-relay` de l'interface envoie une discussion à un moteur de l'interface d'OpenAI (adresse, clé, utilisateur et mot de passe, ou rien), au nuage d'Ollama ou à l'interface de Claude, et rend sa réponse comme le moteur du Mac rend la sienne : texte, raisonnement, usage, en flux ou en entier. Les autres modèles restent sur le Mac. Les clients ne voient ni l'adresse ni la clé du moteur extérieur.
- Modèles connus : sept modèles de Claude (fenêtre d'un million de tokens, images, raisonnement adaptatif, cinq niveaux d'effort) et cinq d'Ollama ; pour un moteur d'OpenAI, la fenêtre, la longueur des réponses, les images et le raisonnement se règlent. Une adresse sans `/v1`, ou avec le chemin d'une opération, est complétée.
- Recherche sur le web de Claude (`web_search: true`), cinq recherches au plus par réponse, facturées par Anthropic ; ses requêtes viennent avec le raisonnement et ses sources en liens après le texte. L'accès au web des réglages doit le permettre.
- Pseudonymisation par Pseudalis (3.1.0 ou plus, sa clé de séance) : les textes partent avec des pseudonymes, et la réponse revient avec les vraies valeurs, remises au fil du flux, y compris un nom de famille cité seul. Les images ne partent pas : un modèle du Mac qui lit les images les décrit, et la description part protégée. Un Pseudalis absent ou trop ancien arrête la requête : le texte ne part jamais en clair. Le réglage `keep_substitutes` laisse les pseudonymes dans la réponse, pour contrôler ce qui a quitté le Mac.
- Mode hors ligne : seul un moteur du Mac ou du réseau de la maison reste joignable (adresses de bouclage, privées et lien-local ; un nom dont une adresse est publique est refusé) ; Ollama et Claude sont refusés avant toute connexion.
- Routes `GET /albireo/v1/relay` (fournisseurs, modèles, état du relais et de Pseudalis) et `POST /albireo/v1/relay/test` (liste les modèles du fournisseur, pour vérifier l'adresse et la clé) ; réglage `relay` de `PUT /albireo/v1/settings` ; `albireo-relay` dans `/v1/models` une fois le relais prêt, et dans `/albireo/v1/count` (estimation).

### Sécurité

- La clé ou le mot de passe du relais est gardé dans `relay.secret`, lisible par le compte du service seul (droits 0600), jamais dans `settings.json` ni dans les réponses (`********`). Le masque ne vaut que pour le fournisseur, l'adresse et l'utilisateur pour lesquels la clé a été donnée : changer l'un d'eux demande de la retaper. La clé ne passe que dans les en-têtes des requêtes, jamais dans le journal ni dans un message d'erreur, même quand le moteur extérieur la recopie.
- Avec l'accès depuis le réseau de la maison ouvert (sans mot de passe), tout appareil du Wi-Fi peut utiliser le relais, donc la clé et le crédit du compte extérieur, et changer ses réglages ; il ne peut pas lire la clé.

---

## 5.2.0 — 15 novembre 2026

### Accès et documents

- Les documents du portage se lisent dans Albireo : menu « En savoir plus », « Documents du portage », ou la page `/carnet/`, depuis le Mac, le téléphone ou l'iPad. Sommaire en cartes, deux blogs, journaux, guides, notes de version et README, mis en page en clair et en sombre, avec les liens entre documents. Routes `GET /albireo/v1/carnet` et `GET /albireo/v1/carnet/file`, limitées à une liste fermée de fichiers du dépôt (`macos/site-docs/sommaire.json`) : aucun autre fichier, ni chemin caché, ni lien n'est servi. Le petit site à part (port 8650) est retiré.
- Le sélecteur « Albireo | Pseudalis » apparaît aussi depuis un autre appareil, quand l'accès réseau de Pseudalis est ouvert (Pseudalis 2.1.0) ; `GET /albireo/v1/pseudalis` donne `lan` et `lan_port`.

### Corrections

- Le README ne décrit plus l'hébergeur de l'espace de publication de l'original, ni les tests de cet espace, retirés du fork ; le test des anciens réglages n'en cite plus l'adresse.

---

## 5.1.0 — 15 novembre 2026

### Accès et documents

- L'engrenage de la barre du haut devient un bouton « Menu » à trois traits, qui ouvre un grand menu en colonnes : « Les réglages » (Général, Modèles, Génération, Mémoire), « Le Mac » (Service, Données), « Cette discussion » (Contexte de la prochaine question), « En savoir plus » (À propos, Notes de version, Interface de programmation), et une ligne de raccourcis vers le contexte et l'API. Sur un téléphone, les colonnes passent sur deux rangées.
- Les boutons du contexte et de l'API quittent la barre du haut, qui ne garde que le panneau latéral, le titre, les actions de la discussion et le menu.

---

## 5.0.0 — 15 novembre 2026

### Sécurité

- L'accès depuis le réseau de la maison n'a plus de mot de passe : il est ouvert à tous les appareils du réseau dès qu'il est activé dans l'onglet Service. Le réglage `lan_password`, la page de connexion, les routes `POST /albireo/v1/lan/login` et `POST /albireo/v1/lan/logout` et le cookie de session sont retirés. Un mot de passe enregistré par une version antérieure n'est plus lu, et disparaît de `settings.json` au prochain enregistrement des réglages. Changement incompatible pour un client qui utilisait ces routes, d'où le passage à la version 5.
- La fiche « Accès depuis le réseau » le dit : sur un Wi-Fi partagé ou public, ne pas l'activer.

---

## 4.32.1 — 15 novembre 2026

### Accès et documents

- Le bouton de la page de l'interface de programmation (API) passe du bas du panneau latéral à la barre du haut, à côté de l'engrenage, dans toutes les vues. Il quitte le menu de l'engrenage, qui garde les onglets des paramètres et les notes de version.

---

## 4.32.0 — 15 novembre 2026

### Accès et documents

- Un bouton dans la barre du haut d'une discussion ouvre « Contexte de la prochaine question » : ce que le modèle lirait si l'on envoyait maintenant ce qui est tapé, assemblé comme pour un envoi réel (consigne système, mémoire, historique, brouillon, outils de l'agent et de la recherche web quand ils sont actifs). Le service en compte le total exact (`POST /albireo/v1/count`), rapporté à la taille du contexte du modèle ; chaque message montre une estimation de ses jetons et son texte. La fenêtre rappelle qu'à l'envoi des extraits de documents peuvent s'ajouter et que les échanges les plus anciens peuvent être résumés.
- Le menu de l'engrenage, en haut à droite, donne accès à tous les onglets des paramètres (Général, Modèles, Modèle, Mémoire, Données, Service, À propos), aux notes de version et à la page de l'interface. Le bouton « Paramètres » en bas à gauche, qui faisait double emploi, est retiré.
- Les explications « ? » du contexte et du débit décrivent la mesure exacte : fenêtre de cinq secondes, passes du moteur, préchauffage compté, tokens repris du cache non comptés.
- La page de l'interface de programmation est entièrement en français : descriptions des routes, et libellés de Swagger UI (« Essayer », « Paramètres », « Réponses », filtre des sections).

### Corrections

- Les boutons « Agent » et « Web » ne sont plus grisés sans explication quand le raisonnement approfondi est coupé : un appui les active et active le raisonnement quand le modèle en a besoin pour agir, avec un message qui le dit ; sans outils dans le modèle, un message explique pourquoi l'agent est indisponible. Ils restent pâles tant qu'ils ne peuvent pas servir.

---

## 4.31.1 — 15 novembre 2026

### Accès et documents

- La ligne « Contexte » et le débit du moteur, en bas à gauche, ont chacun un bouton « ? » qui ouvre une explication : ce que mesure la ligne, ses chiffres du moment, et, pour le contexte, les couleurs de la barre et le résumé des échanges les plus anciens au-delà de la moitié du contexte.
- Le README d'Albireo est traduit en français.
- Pseudalis a désormais sa propre numérotation (2.0.0) et ses propres notes de version, dans sa propre documentation ; les changements de Pseudalis n'apparaissent plus ici.

---

## 4.31.0 — 15 novembre 2026

### Accès et documents

- Passage entre Albireo et Pseudalis : un sélecteur « Albireo | Pseudalis » sous le logo de chacune des deux applications, montré sur le Mac lui-même quand l'autre application y tourne. Albireo trouve Pseudalis par son dossier de données (`PSEUDALIS_HOME`, sinon `~/.local/share/pseudalis`) et le port de ses réglages (route `GET /albireo/v1/pseudalis`) ; Pseudalis trouvait déjà Albireo. Aucun jeton d'administration ne passe d'une application à l'autre.
- Débit du moteur en direct, en bas à gauche : les tokens lus (prompts, documents) et écrits (réponses) par seconde, sur les cinq dernières secondes, relus chaque seconde ; au repos, les dernières valeurs restent affichées en plus pâle (route légère `GET /albireo/v1/speed`).
- La page de l'interface de programmation (bouton « API ») est refaite : en-tête en français avec le retour à l'application, le passage à l'interface de Pseudalis, le fichier `openapi.json` et un bouton de thème (système, clair, sombre) ; une carte « Démarrage rapide » avec des exemples curl, Python et JavaScript prêts à copier, remplis avec l'adresse et le certificat de ce service ; Swagger UI aux couleurs de l'application, en clair et en sombre, avec un filtre des sections.

### Pseudalis

- L'application de Pseudalis est réorganisée : un menu à gauche (protéger des fichiers, restaurer, protéger un texte, et l'administration quand le jeton est donné), une section à la fois, l'état du service et le débit en direct de son moteur (octets lus et écrits par seconde, route `GET /v1/speed`) dans le menu, un thème sombre, le sélecteur vers Albireo. Sa page d'interface prend le même habillage que celle d'Albireo, en anglais et en français.
- `tools/open_pseudalis.sh` ouvre l'application avec son jeton d'administration, comme l'icône le fait sous Windows, sans que le jeton paraisse dans la liste des processus. La description de l'interface donne le chemin du jeton sur macOS.

---

## 4.30.2 — 15 novembre 2026

### Réglages

- Les fiches de l'onglet Service décrivent l'état actuel du moteur : la fiche « GPU du Mac » liste ce qui reste sur le processeur (Gemma 3 1B, les experts de Gemma 4 26B-A4B, le modèle de recherche, les passes qui lisent une image, les prompts des mélanges d'experts autres que Qwen 3.6) au lieu d'annoncer que Gemma 4 lit ses prompts sur le processeur, et ses seuils de contrôle (1 %, 5 % en clés 8 bits, 25 % pour un mélange d'experts en 8 bits) ; la fiche « GPU : prompts jusqu'à » décrit les têtes de 512 de Gemma 4 et la fenêtre glissante ; la fiche « Hors ligne » cite la bibliothèque du Mac.
- L'onglet Modèles ne dit plus qu'un mélange d'experts tourne sur le processeur seulement : les experts de Qwen 3.6 et de LFM2 passent par le GPU depuis les versions 4.7.0 et 4.21.0 ; seul Gemma 4 26B-A4B reste sur le processeur. Les formats acceptés par le GPU (Q5_K, Q8_0 et Q5_0 en plus pour Qwen 3.5, LFM2 et les mélanges d'experts) entrent dans l'avis donné sur chaque modèle.

---

## 4.30.1 — 15 novembre 2026

### Corrections

- Un projecteur d'images d'un type connu du moteur (Gemma 3, Gemma 4, Qwen3-VL et Qwen 3.5) ne s'associe plus qu'à un modèle de sa famille. À largeur égale, le projecteur de Qwen3.5-4B était associé à Gemma 3 4B dans la bibliothèque du Mac, et le vrai projecteur de Gemma 3 restait seul ; la même règle vaut pour les imports.

---

## 4.30.0 — 15 novembre 2026

### Accès et documents

- La bibliothèque du Mac : un dossier de fichiers GGUF (réglage « Bibliothèque du Mac » de l'onglet Service, par défaut le dossier « library » des données du service) que le service lit sans réseau et sans jamais y écrire. Le bouton « Rafraîchir depuis le Mac » de l'onglet Modèles la liste dans une section « Sur ce Mac » : chaque modèle avec son architecture, sa quantification, sa taille, le projecteur d'images qui va avec lui et la mention « déjà dans Albireo » ; ceux que le moteur ne lit pas sont en gris. « Charger dans Albireo » installe le modèle et son projecteur par une copie, un clone APFS qui ne prend pas de place sur le même disque, après vérification de leur empreinte ; le fichier reste dans la bibliothèque. Routes `GET /albireo/v1/library` et `POST /albireo/v1/library/load`. Un dossier que d'autres comptes du Mac peuvent modifier est refusé.
- Les modèles Gemma 3 et Gemma 4 dont le vocabulaire contient les tokens d'image sont reconnus comme lisant les images, ce qui leur associe leur projecteur lors d'un import.

### Corrections

- Le mémo du portage annonçait 113 vérifications du banc de la page ; il y en avait 112. Le banc en compte 114 avec les deux vérifications de la bibliothèque.

---

## 4.29.0 — 15 novembre 2026

### Modèles

- Gemma 4 26B-A4B, le mélange d'experts de la famille, est pris en charge sur le processeur. Dans chaque couche, un bloc feed-forward dense et 128 experts, dont 8 sont choisis pour chaque token, travaillent côte à côte, et leurs sorties normalisées sont additionnées ; le routeur lit l'état normalisé sans poids, avec son échelle propre, et la sortie de chaque expert reçoit la sienne. Les couches globales ont 2 têtes de clés et valeurs, les couches à fenêtre glissante 8 : le moteur lit désormais ce nombre couche par couche. Vérification par rapport à llama.cpp 0.9.0, sur le processeur et en choix glouton, avec gemma-4-26B-A4B-it UD-Q4_K_M : un calcul avec raisonnement de 233 tokens identique mot pour mot ; une réponse sur un journal de 2 820 tokens identique ; un paragraphe identique jusqu'à une quasi-égalité de la référence (0,494 contre 0,339). Le GPU reste inutilisé pour ce modèle. Le service ne refuse plus ces dépôts dans sa recherche.

### Corrections

- Pour les modèles Gemma 4 dont le gabarit l'écrit (le 26B-A4B, pas le E2B), un raisonnement vide est ajouté au prompt quand aucun raisonnement n'est demandé, comme le fait le gabarit ; sans lui, le prompt comptait quatre tokens de moins que celui de la référence.

---

## 4.28.0 — 15 novembre 2026

### Modèles

- Les modèles Gemma 3 qui lisent des images (à partir du 4B) les lisent avec leur projecteur (type `gemma3`) : l'image est redimensionnée dans un carré de 896 pixels, son rapport d'aspect gardé et le reste rempli de noir, lue par un encodeur SigLIP de 27 blocs, puis ses patchs sont regroupés par carrés de 4 × 4, ce qui donne toujours 256 tokens par image. Comme dans llama.cpp, les 256 tokens d'une image se voient les uns les autres dans le modèle de langage, au lieu de ne voir que ceux qui les précèdent ; une image est donc toujours lue en une seule passe. Vérification par rapport à llama.cpp 0.9.0, sur le processeur et en choix glouton, avec gemma-3-4b-it Q4_K_M et son projecteur F16 : même nombre de tokens de prompt (274) ; avec les clés et valeurs en demi-précision, une description identique mot pour mot et, pour une image en PNG, des écarts seulement sur des quasi-égalités de la référence (0,444 contre 0,415 ; 0,466 contre 0,37). Une passe qui contient une image reste sur le processeur. Encodage d'une image sur MacBook Air M2 en mode économie d'énergie : 26 à 30 s, à mesurer hors de ce mode.

---

## 4.27.0 — 15 novembre 2026

### Performances

- Les modèles Gemma 4 dense lisent aussi leurs prompts sur le GPU : l'attention des prompts en tuiles prend les têtes de 512 valeurs en deux tranches de 256, pour tenir dans la mémoire rapide du GPU. Au chargement, le contrôle trouve les logits du prompt à 0,48 % de ceux du processeur, avec le même token le plus probable. Sur un journal de 2 622 tokens, la réponse est la même que sur le processeur. Vitesse à mesurer sur le Mac mini.

---

## 4.26.2 — 15 novembre 2026

### Plateforme

- Albireo et Pseudalis se lient à la zlib de macOS au lieu d'en compiler une copie ; la licence de zlib n'est plus livrée avec les programmes, ni listée dans la page « Composants et licences ».
- La bibliothèque dlib, sur laquelle reposent Albireo et Pseudalis, ne vise plus que macOS : son interface Python et sa copie de CBLAS sont retirées, et son code ne contient plus de conditions Apple ni Windows (versions Windows des services de base, contournements de Visual Studio, branches des fichiers de construction, exemples et tests, soit 7 233 lignes). Les bibliothèques tierces qu'elle embarque sont inchangées. Aucun changement de comportement ; les builds de dlib, d'Albireo et de Pseudalis ne produisent plus aucun avertissement.

---

## 4.26.1 — 14 novembre 2026

### Plateforme

- Le moteur processeur ne contient plus de conditions de plateforme : les noyaux NEON et les produits par Accelerate s'appliquent toujours, et la compilation s'arrête avec un message clair sans les instructions de produit scalaire des puces Apple. Les versions portables de l'attention et de l'encodeur d'images, devenues inutiles, sont retirées (244 lignes retirées, 29 ajoutées), et les commentaires qui décrivaient encore les noyaux x86 sont corrigés. Aucun changement de comportement.

---

## 4.26.0 — 14 novembre 2026

### Performances

- Les modèles Gemma 4 dense écrivent leurs réponses sur le GPU : têtes d'attention de 256 et de 512 valeurs, couches qui partagent les clés et valeurs d'une couche antérieure, norme des valeurs, entrée propre à chaque couche, échelle de sortie et plafond des logits. Les prompts restent lus par le processeur. Sur Gemma 4 E2B, les 150 tokens écrits par le GPU après un journal de 2 622 tokens sont identiques à ceux du processeur calculant en nombres à virgule flottante. Vitesse à mesurer sur le Mac mini.

### Corrections

- Les noyaux GPU lisent les échelles des clés et valeurs sur 8 bits à leur place réelle quand une couche a des têtes plus étroites que celles que prévoit le cache (couches de 256 valeurs de Gemma 4 dans un cache prévu pour 512).

---

## 4.25.1 — 14 novembre 2026

### Moteur

- Les noyaux GPU des étapes d'écriture acceptent des têtes d'attention de 512 valeurs (écriture des clés et valeurs, attention, remise en place des sorties), première étape du passage de Gemma 4 au GPU. Gemma 4 reste sur le processeur tant que les autres étapes ne sont pas faites.

---

## 4.25.0 — 14 novembre 2026

Reprise à la main de trois nouveautés d'Albireo Community Edition 1.0.14, 1.0.15 et 1.0.17 (Cydral Technology). Avec les versions 4.23.0 et 4.24.0, elle termine la reprise des sept nouveautés retenues.

### Interface

- Une barre sous la ligne d'état indique la part du contexte du modèle qu'occupe la discussion affichée (tokens comptés par le service, sur le contexte du modèle), en orange à partir des trois quarts et en rouge à partir de 90 %. Elle est mesurée de nouveau quand la discussion, son modèle ou ses options changent.
- La fenêtre d'une discussion est le contexte du modèle, et non plus le contexte de travail calculé d'après la vitesse de lecture : les échanges les plus anciens sont résumés au-delà de la moitié de ce contexte. Le contexte de travail continue de régler la place des documents lus en entier, des extraits et du résumé.
- La zone de saisie, la modification d'une question, les instructions globales, les instructions d'un projet et la mémoire dessinent le markdown au fil de la frappe : gras, italique, barré, surligné (`==texte==`), code, titres, listes, citations et liens, leurs marques en gris clair. Le texte envoyé au modèle reste le markdown tapé. Entrée continue une liste, Tab et Maj+Tab décalent ses éléments, Cmd+B et Cmd+I mettent en gras ou en italique, Cmd+Z et Cmd+Maj+Z annulent et rétablissent.
- Les questions du fil sont dessinées de la même façon, et le surlignage `==texte==` est aussi rendu dans les réponses.

---

## 4.24.0 — 14 novembre 2026

Reprise à la main de trois nouveautés d'Albireo Community Edition 1.0.14 et 1.0.15 (Cydral Technology).

### Moteur

- Sans budget de raisonnement ni effort élevé, le raisonnement prend au plus la moitié des tokens de la réponse, 32 768 tokens au plus, pour que la réponse garde sa place après un raisonnement qui s'éternise. Un budget à -1 ou à `null` supprime cette limite, et l'effort `high` aussi.
- Les appels d'outils dont un modèle laisse les guillemets du code sans échappement, des caractères de contrôle bruts ou des barres obliques inverses isolées sont réparés : le moteur cherche la seule lecture qui donne des appels valides, d'après les paramètres que déclarent les outils de la requête, et laisse le texte tel quel quand aucune lecture, ou plus d'une, ne convient.

### Modèles

- Le manifeste des modèles livrés désigne Qwen3-VL 4B Instruct, qui répond sans phase de raisonnement, à la place de Qwen3-VL 4B Thinking, comme le catalogue de l'original, que lit le service, le fait déjà pour une installation neuve. Fichiers vérifiés auprès de Hugging Face (taille et SHA-256).

---

## 4.23.0 — 14 novembre 2026

Reprise à la main de deux nouveautés d'Albireo Community Edition 1.0.15 (Cydral Technology), publiées après la dernière fusion du fork.

### Agent

- L'agent n'exécute plus un appel d'outil qui répète un appel antérieur de la même réponse dont le résultat est encore lu, ni une recherche dont les mots reprennent ceux de deux recherches antérieures, ni plus de 8 recherches par outil. Après un second refus ou au-delà de ce budget, les outils s'arrêtent : l'étape suivante n'exécute plus d'appel, puis une dernière étape sans outils demande au modèle de répondre avec les résultats obtenus. Les appels non exécutés sont affichés comme tels, et une note sous la réponse indique pourquoi l'agent s'est arrêté.
- Les consignes des outils web précisent que Wikipédia contient peu d'actualité et qu'une même recherche reformulée retrouve les mêmes articles.

### Confidentialité

- « Supprimer toutes les discussions et tous les projets » supprime aussi la mémoire, le nom de l'utilisateur et les instructions globales, dans la même transaction, dans l'onglet qui supprime comme dans les autres. Une mise à jour de la mémoire en cours s'arrête, et une remise à zéro est datée pour qu'aucune mise à jour commencée avant ne réécrive l'ancienne mémoire.

### Corrections

- Le banc d'essai de la page attend que le modèle soit chargé avant de poser ses questions.

---

## 4.22.1 — 14 novembre 2026

### Corrections

- Le service lancé en arrière-plan par un script s'arrête désormais par SIGINT (Ctrl-C ou `kill -INT`) : un shell non interactif lance ses tâches avec ce signal ignoré, et macOS ne le transmettait pas. Même correction dans Pseudalis.
- `bench_runtime` ne lit plus au-delà de son prompt quand celui-ci compte moins de 64 tokens, et refuse un prompt vide ou zéro étape au lieu d'afficher un temps infini.
- Pseudalis : le lecteur indique le nombre de ses parcours et s'il est au repos (`scans`, `idle` de `GET /v1/drive`, lus à l'instant) ; son test attend ce repos au lieu de délais fixes, qui échouaient sur un Mac lent.
- Compilation sans avertissement d'Albireo, de Pseudalis et des exemples de dlib (deux variables jamais lues dans dlib, accolades superflues dans deux exemples, option `-s` de l'éditeur de liens, obsolète sur macOS, remplacée par `-x`).

---

## 4.22.0 — 14 novembre 2026

### Performances

- Les modèles Gemma 3 dont la largeur est un multiple de 256 (4B, 12B, 27B) passent au GPU, pour l'écriture comme pour la lecture des prompts : les noyaux d'attention du GPU tiennent compte de la fenêtre glissante des couches qui en ont une, chaque type de couche a sa table de positions rotatives, et deux noyaux nouveaux calculent la porte GELU et ajoutent les sorties normalisées. Le GPU donne les logits du processeur à 0,07 à 0,10 % près en demi-précision ; sur un prompt de 2 816 tokens, qui dépasse la fenêtre de 1 024 positions, la réponse est celle du processeur et de llama.cpp, et une réponse de 150 tokens est identique à celle du processeur. Le 1B (largeur 1 152) reste sur le processeur. Vitesse à mesurer sur le Mac mini.
- Gemma 4 reste sur le processeur.

---

## 4.21.0 — 14 novembre 2026

### Performances

- Les modèles LFM2-MoE passent au GPU : le routage du GPU sait choisir les experts par sigmoïde avec un biais de choix et laisser denses les premières couches. Le GPU donne les logits du processeur à 0,06 à 0,37 % près en demi-précision, sur des prompts de 29 à 1 200 tokens. Vitesse à mesurer sur le Mac mini (les premières mesures, en mode économie d'énergie, ne sont pas retenues).
- Sur un long prompt, LFM2.5-8B-A1B raisonne autrement sur le GPU que sur le processeur, comme llama.cpp sur son propre GPU, dont la pensée est la même : ce modèle est sensible aux différences d'arrondi entre les deux.

### Corrections

- Le contrôle du GPU au chargement admet 25 % d'écart pour un mélange d'experts avec les clés et valeurs sur 8 bits, le token le plus probable devant rester le même : une différence d'arrondi suffit à changer l'expert d'un token. LFM2.5-8B-A1B : 7,7 % et 13,6 % en 8 bits, 0,13 % et 0,11 % en demi-précision.

---

## 4.20.0 — 14 novembre 2026

### Performances

- Les modèles LFM2 sans mélange d'experts passent au GPU, pour l'écriture comme pour la lecture des prompts : un noyau Metal calcule la convolution courte et tient l'état de chaque conversation, que le GPU prend sans copie, comme pour Qwen 3.5 ; les longs prompts sont lus par morceaux aux points de reprise. LFM2.5-1.2B-Instruct Q8_0 sur MacBook Air M2, mesures alternées : lecture d'un prompt de 512 tokens de 287-296 à 433-462 tokens/s, écriture de 35-36 à 40 tokens/s ; sur un prompt de 2 623 tokens, réponse identique à celle du processeur et lecture à 420 tokens/s au lieu de 260.
- LFM2-MoE, Gemma 3 et Gemma 4 restent sur le processeur.

### Corrections

- Le contrôle du GPU au chargement admettait 5 % d'écart sur un prompt avec les clés et valeurs sur 8 bits, mais 1 % sur les étapes qui le suivent, alors qu'elles en héritent les différences d'arrondi ; les étapes reçoivent désormais la même limite dans ce cas (le token le plus probable doit toujours être le même). Avec LFM2.5-1.2B, l'écart était de 2,2 % en 8 bits et de 0,10 % en demi-précision.

---

## 4.19.0 — 14 novembre 2026

### Plateforme

- Le moteur lit les modèles Gemma 3 de Google (architecture `gemma3`), sur le processeur : une couche globale toutes les six, les autres à fenêtre glissante (512 positions pour le 1B, 1 024 pour le 4B), une base de positions rotatives propre à chaque type de couche et la mise à l'échelle linéaire sur les seules couches globales. Format de conversation de Gemma 3 : prompt identique à son gabarit sur cinq conversations. Le tokenizer donne les mêmes tokens que llama.cpp sur 22 textes de test. Vérification par rapport à llama.cpp 0.9.0, sur le processeur et en choix glouton : avec gemma-3-1b-it et gemma-3-4b-it Q4_K_M, divergences seulement sur des quasi-égalités de la référence (par exemple 0,516 contre 0,484), et réponse identique sur un prompt de 2 816 tokens qui dépasse la fenêtre glissante. Vitesse sur MacBook Air M2, processeur : 1B, écriture de 25 à 28 tokens/s, lecture d'un prompt de 512 tokens à 396 à 436 tokens/s ; 4B, écriture de 16 à 17 tokens/s, lecture à 88 à 92 tokens/s.
- Les images de Gemma 3 (projecteur) et les versions de recherche (EmbeddingGemma) ne sont pas encore prises en charge. Le gabarit de Gemma 3 n'a pas d'outils.

### Accès et documents

- La recherche Hugging Face marque les dépôts Gemma 3 comme compatibles, sans GPU.

---

## 4.18.0 — 14 novembre 2026

### Plateforme

- Les modèles LFM2 appellent des outils (mode agent), dans leur notation propre : outils déclarés en JSON dans le message système (« List of tools: [...] »), appels écrits à la manière de Python entre `<|tool_call_start|>` et `<|tool_call_end|>` (`[get_weather(city='Paris', days=3)]`, valeurs `True`, `False`, `None`, listes et dictionnaires), résultats dans un tour `tool`. Le prompt suit le gabarit de chaque modèle à l'octet près : quatre conversations avec outils comparées à llama.cpp 0.9.0 pour LFM2.5-1.2B-Instruct, LFM2.5-8B-A1B et LFM2.5-Audio-1.5B, dont une qui contient des arguments de tous les types, et une cinquième (raisonnement puis appel) pour LFM2.5-8B-A1B. LFM2.5-1.2B-Instruct appelle l'outil météo, reçoit son résultat et répond comme llama.cpp, avec le même nombre de tokens de prompt aux deux tours ; LFM2.5-8B-A1B raisonne, appelle l'outil, puis donne la même réponse finale.
- La recherche Hugging Face et le catalogue annoncent de nouveau les outils pour LFM2.

---

## 4.17.1 — 14 novembre 2026

### Corrections

- Avec les clés et valeurs sur 8 bits (format « auto » des modèles de langue), les valeurs sont désormais tournées avant l'arrondi, comme les clés l'étaient déjà (signes pseudo-aléatoires puis transformée de Walsh-Hadamard), et la sortie de l'attention est remise en place ensuite, sur le processeur comme sur le GPU. llama.cpp procède de même. Sans cette rotation, LFM2.5-8B-A1B perdait un détail d'un prompt de 2 622 tokens ; il le retrouve désormais en 8 bits.
- LFM2 revient au format 8 bits par défaut, comme les autres modèles de langue (en 4.17.0, il restait en demi-précision faute de cette rotation).

### Performances

- Coût de la rotation non mesurable sur MacBook Air M2 : Qwen3-VL 2B Q4_K_M, quatre essais en alternance avec la version précédente, écriture sur le processeur de 29,1 à 32,9 tokens/s contre 27,5 à 34,7, lecture de 4 096 tokens sur le GPU de 288 à 297 tokens/s contre 281 à 300 (un essai perturbé de la version précédente écarté).

---

## 4.17.0 — 14 novembre 2026

### Plateforme

- Le moteur lit les modèles LFM2 et LFM2-MoE de Liquid AI (architectures `lfm2` et `lfm2moe`), sur le processeur : couches à convolution courte, dont l'état par conversation tient en deux positions, et couches d'attention ; pour LFM2-MoE, 32 experts dont 4 par token, routés par sigmoïde avec un biais de choix, après deux couches denses. La reprise d'une conversation depuis l'état gardé et les points de reprise toutes les 256 positions fonctionnent comme pour Qwen 3.5. Vérification par rapport à llama.cpp 0.9.0, sur le processeur et en choix glouton : avec LFM2.5-1.2B-Instruct Q8_0, deux réponses sur quatre identiques (87 et 150 tokens), les deux autres jusqu'à une quasi-égalité de la référence (par exemple 0,26 contre 0,213), réponse identique sur un prompt de 2 623 tokens, et réponses identiques aux deuxième et troisième tours d'une conversation reprise depuis l'état gardé ; avec LFM2.5-8B-A1B Q4_K_M, raisonnement et réponse jusqu'à une quasi-égalité sur quatre questions. Vitesse sur MacBook Air M2, processeur : LFM2.5-1.2B Q8_0, écriture de 35 à 36 tokens/s, lecture d'un prompt de 512 tokens à 253 à 281 tokens/s ; LFM2.5-8B-A1B Q4_K_M, écriture de 34 tokens/s, lecture à 141 à 149 tokens/s.
- Format de conversation de LFM2 : prompt identique à son gabarit sur huit conversations, token de début de texte compris ; le raisonnement que le modèle ouvre lui-même (`<think>`) est séparé de la réponse. Les appels d'outils de LFM2 ne sont pas encore pris en charge. Seuls LFM2.5-350M, 1.2B-Instruct, Audio-1.5B (en texte) et 8B-A1B ont été essayés ; LFM2.5-24B-A2B ne l'a pas été.

### Réglages

- Avec le format de clés et valeurs « auto », les modèles LFM2 gardent leurs clés et valeurs en demi-précision : en 8 bits, LFM2.5-8B-A1B perdait un détail d'un prompt de 2 622 tokens. Le surcoût reste faible, ces modèles n'ayant que six couches d'attention (12 Ko par token).

### Accès et documents

- La recherche Hugging Face marque les dépôts LFM2 comme compatibles, sans GPU, et ne propose plus les fichiers annexes du modèle LFM2.5-Audio (tokenizer audio, vocoder). Le catalogue n'annonce pas d'outils pour LFM2. Vérifié avec un service d'essai : LFM2.5-1.2B-Instruct et LFM2.5-350M ajoutés depuis Hugging Face, installés et interrogés en français.

### Corrections

- L'ajout d'un modèle depuis Hugging Face sans le champ `projector` (facultatif) était refusé (« invalid repository or file name ») : la lecture de ce champ absent invalidait celle des deux autres.

---

## 4.16.0 — 14 novembre 2026

### Plateforme

- Les modèles Gemma 4 lisent les images, avec leur projecteur (type `gemma4v`) : encodeur de 16 couches dont chaque produit écrête son entrée et sa sortie aux bornes du fichier, positions des patchs par colonne et par ligne, regroupement des patchs par carrés de 3 × 3. Une image prend de 70 à 140, 280 ou 1 120 tokens selon le détail demandé (« low », « auto » ou « high »), son rapport d'aspect gardé. Vérification par rapport à llama.cpp 0.9.0, sur le processeur et en choix glouton, avec Gemma 4 E2B Q4_K_M et son projecteur F16, sur quatre images (carrée, large, haute, grande) : même nombre de tokens de prompt dans les quatre cas ; une description identique mot pour mot, les trois autres jusqu'à une quasi-égalité de la référence (par exemple 0,477 contre 0,468). Encodage sur MacBook Air M2 : 0,8 s pour une image de 121 tokens, 2,5 à 2,8 s pour 273 tokens.
- La partie son du projecteur de Gemma 4 n'est pas lue.

### Accès et documents

- La recherche Hugging Face propose les projecteurs des dépôts Gemma 4 (« Avec la lecture des images »). Vérifié avec un service d'essai : Gemma 4 E2B et son projecteur ajoutés depuis Hugging Face, installés, puis une image décrite en français.

---

## 4.15.0 — 14 novembre 2026

### Plateforme

- Les modèles Gemma 4 appellent des outils (mode agent), dans leur notation propre : outils déclarés dans le tour système (`<|tool>declaration:…<tool|>`), appels `<|tool_call>call:nom{…}<tool_call|>`, résultats `<|tool_response>…<tool_response|>`, chaînes entre `<|"|>`. Le prompt suit le gabarit du modèle à l'octet près : huit conversations comparées à Jinja2 3.1.6, dont six aussi à llama.cpp 0.9.0 (une conversation que llama.cpp refuse, une autre dont il retire la description de la réponse d'un outil). Gemma 4 E2B appelle l'outil, reçoit son résultat et s'en sert dans sa réponse, identique à celle de llama.cpp en choix glouton.
- Quand le raisonnement est demandé, la pensée qui précède un appel d'outil est gardée dans les tours suivants, comme le fait llama.cpp ; le début du prompt reste ainsi le même d'une requête à l'autre et reste lu depuis le cache. Après les résultats des outils, le prompt rouvre le raisonnement, comme le gabarit, et la réponse en est séparée.

---

## 4.14.0 — 13 novembre 2026

### Plateforme

- Le moteur lit les modèles Gemma 4 de Google sans mélange d'experts (architecture `gemma4`), sur le processeur : couches à fenêtre glissante de 512 positions et couches globales, avec des têtes d'attention de 256 et de 512 valeurs et deux bases de positions rotatives ; clés et valeurs des 20 dernières couches reprises de couches précédentes ; entrées propres à chaque couche ; logits plafonnés. Vérification par rapport à llama.cpp 0.9.0, sur le processeur et en choix glouton, avec Gemma 4 E2B Q4_K_M : même premier token ; sur trois questions de 150 tokens, divergences seulement sur des quasi-égalités de la référence (par exemple 0,571 contre 0,427) ; sur un prompt de 2 210 tokens, qui dépasse la fenêtre glissante, réponse identique. Gemma 4 E2B Q4_K_M sur MacBook Air M2, processeur : écriture de 21 à 24 tokens/s, lecture d'un prompt de 512 tokens à 143 à 153 tokens/s.
- Le tokenizer de Gemma 4 (fusions BPE classées sur un texte où les espaces deviennent « ▁ ») donne les mêmes tokens que llama.cpp sur 22 textes de test.
- Format de conversation de Gemma 4 : prompt identique à son gabarit sur six conversations ; le raisonnement, quand il est demandé, est séparé de la réponse. Les appels d'outils et les images de Gemma 4 ne sont pas encore pris en charge.
- Seul Gemma 4 E2B a été essayé. Les versions à mélange d'experts (26B-A4B) sont refusées au chargement.

### Accès et documents

- La recherche Hugging Face marque les dépôts Gemma 4 comme compatibles, sans GPU, et les versions à mélange d'experts comme non prises en charge ; les petits modèles de brouillon (`mtp-…`) des dépôts ne sont plus proposés comme modèles.

---

## 4.13.2 — 13 novembre 2026

### Corrections

- La fiche du réglage « GPU : prompts jusqu'à » cite les mesures alternées de la version 4.11.0 (16 384 tokens : 171 tokens/s sur le GPU contre 67 sur le processeur) au lieu de mesures isolées antérieures.

---

## 4.13.1 — 13 novembre 2026

### Corrections

- Modèles Qwen 3.5 et 3.6 : quand le GPU échoue au milieu d'un long prompt, lu en plusieurs morceaux, l'état des couches linéaires et la longueur de la conversation sont rendus tels qu'avant le prompt, que le processeur relit alors en entier. Auparavant, la requête échouait (« sequence storage was not reserved »). Vérifié par une panne simulée au deuxième morceau : même réponse que sur le processeur seul.

---

## 4.13.0 — 13 novembre 2026

### Plateforme

- Les modèles Qwen 3.5 lisent les images, avec leur projecteur (du même type que celui de Qwen3-VL) et les mêmes positions rotatives entrelacées. Vérification par rapport à llama.cpp 0.9.0, sur le processeur et en choix glouton, avec Qwen3.5-4B Q4_K_M et son projecteur F16 : la description d'un perroquet est identique mot pour mot, celle d'un zèbre jusqu'à une quasi-égalité (« grass » contre « grasses ») ; même nombre de tokens de prompt (277, dont 256 pour l'image). Encodage d'une image de 512 × 512 points : 1,7 s sur un MacBook Air M2.
- La recherche Hugging Face propose le projecteur des dépôts Qwen 3.5 (Q8_0, sinon F16). Un modèle installé avant cette version n'a pas de projecteur. Les projecteurs de Qwen 3.6 à mélange d'experts, pas encore essayés, ne sont pas proposés.

### Corrections

- Les positions rotatives que le moteur donne pour chaque token (modèles qui lisent les images) sont transmises à chaque morceau d'un prompt coupé aux points de reprise, pour les modèles Qwen 3.5 et 3.6.

---

## 4.12.1 — 13 novembre 2026

### Corrections

- Les modèles Qwen 3.5 et 3.6 appellent de nouveau leurs outils (mode agent) : leurs appels s'écrivent sous forme XML (`<tool_call>`, `<function=nom>`, `<parameter=clé>`), que le moteur ne lisait pas pour ce format de conversation. Le prompt avec outils suit désormais leur gabarit à l'octet près (vérifié sur trois conversations, dont deux appels dans une réponse) ; Qwen3.5-4B appelle l'outil, reçoit son résultat et s'en sert dans sa réponse.

---

## 4.12.0 — 13 novembre 2026

### Performances

- Les prompts des modèles Qwen 3.5 et 3.6 à mélange d'experts (`qwen35moe`) sont lus sur le GPU. Au lieu d'un produit par token et par expert, chaque expert multiplie d'un coup tous les tokens qui l'ont choisi : produits groupés, poids développés dans la mémoire du GPU par tuiles de 32 lignes sur 64 colonnes, produits de matrices 8 × 8. Qwen 3.6 11B-A3B Q4_K_M sur MacBook Air M2, mesures alternées : prompt de 512 tokens 107 à 112 → 196 à 198 tokens/s, de 2 048 tokens 121 à 122 → 175 à 176 tokens/s. Prompt de 4 005 tokens, même réponse que sur le processeur : 150 contre 94 tokens/s. Contrôle au chargement : logits à 0,14 % de ceux du processeur.
- Les autres mélanges d'experts (Qwen3 MoE, Mixtral, Granite MoE), jamais essayés sur le GPU, gardent leurs prompts sur le processeur.

---

## 4.11.12 — 13 novembre 2026

### Corrections

- La page « Composants et licences » liste de nouveau les programmes du service (Albireo, dlib, Mbed TLS, cpp-httplib, zlib, SQLite, libpng, libjpeg) avec le texte de leur licence : le build copie ces textes dans le dossier `licenses` à côté du service. Le texte de la licence d'Albireo, retiré par erreur avec les fichiers propres à Windows, est rétabli, sans la liste des composants Windows (OpenVINO, CUDA, Visual C++).
- Sur un écran étroit (860 points ou moins, un téléphone par exemple), le panneau latéral est fermé à l'ouverture de la page, au lieu de la recouvrir, et se referme une fois une discussion ou une page choisie.

---

## 4.11.11 — 12 novembre 2026

### Interface

- Fin de la réorganisation du code de la page, sans changement visible : les réglages d'affichage (`preferences.js`), la navigation (`navigation.js`) et la mise en page (`layout.js`) quittent `app.js`, qui ne garde que le démarrage (156 lignes au lieu de plus de 7 000) et la carte des 22 modules de la page.

---

## 4.11.10 — 12 novembre 2026

### Interface

- Réorganisation du code de la page, sans changement visible : la synchronisation entre onglets (`tabs.js`), le panneau latéral (`sidebar.js`), les actions sur une discussion (`conversations.js`) et le travail d'arrière-plan, titres et compression (`background.js`), quittent `app.js`, qui ne garde que les réglages d'affichage, la navigation, la mise en page et le démarrage.

---

## 4.11.9 — 12 novembre 2026

### Interface

- Réorganisation du code de la page, sans changement visible : la zone de saisie (`composer.js`) et l'écriture des réponses, avec la compression des échanges anciens et les étapes de l'agent (`generation.js`), quittent `app.js`.

---

## 4.11.8 — 12 novembre 2026

### Interface

- Réorganisation du code de la page, sans changement visible : la zone principale et le fil d'une discussion (barre du haut, accueil, questions, réponses, appels d'outils, défilement) quittent `app.js` pour `thread.js`.

---

## 4.11.7 — 12 novembre 2026

### Interface

- Réorganisation du code de la page, sans changement visible : l'état du service et des modèles (`status.js`), les listes et la recherche (`lists.js`) et les brouillons de la zone de saisie (`drafts.js`) quittent `app.js`.

---

## 4.11.6 — 12 novembre 2026

### Interface

- Réorganisation du code de la page, sans changement visible : la mémoire des discussions quitte `app.js` pour `memory.js`.

---

## 4.11.5 — 12 novembre 2026

### Interface

- Réorganisation du code de la page, sans changement visible : l'indexation des documents et les descriptions des images de projets (`indexing.js`), les fichiers et images joints (`files.js`) et les pages des projets (`projects.js`) quittent `app.js`.

---

## 4.11.4 — 12 novembre 2026

### Interface

- Réorganisation du code de la page, sans changement visible : la construction du contexte envoyé au modèle (parts du contexte de travail, estimation des tokens, message système, messages) quitte `app.js` pour `context.js`.

---

## 4.11.3 — 12 novembre 2026

### Interface

- Réorganisation du code de la page, sans changement visible : les boîtes de dialogue et les menus (`dialogs.js`), puis les paramètres, les notes de version et la page des licences (`settings.js`) quittent `app.js`.

---

## 4.11.2 — 12 novembre 2026

### Interface

- Réorganisation du code de la page, sans changement visible : l'état partagé (`state.js`) et les outils communs (`dom.js`) quittent le fichier principal `app.js`.

---

## 4.11.1 — 12 novembre 2026

### Sécurité

- Un fichier créé par l'agent dont l'extension est de celles que macOS exécute ou ouvre comme un programme (`.command`, `.app`, `.pkg`, `.dmg`, `.sh`, `.scpt`, `.workflow`, `.webloc`, etc.) reçoit l'extension `.txt` en plus, comme le faisaient déjà les extensions exécutables de Windows, conservées pour les autres appareils du réseau.

### Corrections

- Le message affiché quand aucun modèle n'est actif renvoie à l'onglet Modèles des paramètres, et non plus au menu de la zone de notification de Windows.
- La liste des licences ne mentionne plus cuDNN ni SVOX Pico, qui ne font pas partie de cette version.
- Interface : 31 textes et 5 règles de style qui n'étaient plus utilisés sont retirés.

---

## 4.11.0 — 12 novembre 2026

### Performances

- L'attention des prompts sur le GPU calcule ses scores et sa somme pondérée par des produits de matrices 8 × 8 (instructions `simdgroup_matrix` de Metal), et charge ses clés et valeurs huit nombres à la fois. Ce noyau remplace celui de la 4.10.0. Qwen3-VL 2B sur MacBook Air M2, clés et valeurs en 8 bits, mesures alternées : prompt de 512 tokens 533 → 603 à 608 tokens/s (le processeur : 227 à 243), de 4 096 tokens 198 → 423 à 424 (le processeur : 170 à 177), de 8 192 tokens 106 → 295 (le processeur : 115 à 117), de 16 384 tokens 171 (le processeur : 67).

### Réglages

- La limite de contexte des prompts lus par le GPU (« GPU : prompts jusqu'à ») passe de 4 096 à 262 144 positions : le GPU est désormais plus rapide à toutes les longueurs mesurées. Prompts d'environ 3 660 tokens, même réponse que sur le processeur : Qwen3-VL 2B 423 contre 168 tokens/s, Qwen3-VL 4B 152 contre 62, Qwen3.5-4B 139 contre 80, Qwen3.5-0.8B 493 contre 419.

---

## 4.10.0 — 12 novembre 2026

### Performances

- L'attention des prompts sur le GPU lit les clés et valeurs par tuiles : un groupe de calcul traite 4 à 16 tokens consécutifs et charge chaque tranche de 32 positions une seule fois pour eux. Qwen3-VL 2B sur MacBook Air M2, mesures alternées : prompt de 512 tokens 512 à 516 → 533 tokens/s, de 4 096 tokens 145 → 198 tokens/s (le processeur : 171 à 181).
- La limite de contexte des prompts lus par le GPU passe de 2 048 à 4 096 positions (réglage « GPU : prompts jusqu'à »), le GPU étant désormais plus rapide jusqu'à cette longueur. Prompts d'environ 3 660 tokens, même réponse que sur le processeur : Qwen3-VL 2B 206 contre 170 tokens/s, Qwen3-VL 4B 74 contre 63, Qwen3.5-4B 107 contre 81. Au-delà, à 8 192 positions, le processeur reste plus rapide (2B : 118 à 123 contre 106).

---

## 4.9.0 — 12 novembre 2026

### Performances

- La lecture des prompts des modèles Qwen 3.5 s'exécute sur le GPU, à partir de 24 tokens. Les poids aux formats Q5_K, Q8_0 et Q5_0 sont développés sur le GPU. Qwen3.5-4B Q4_K_M sur MacBook Air M2, prompt de 783 tokens, mesures alternées : 86 tokens/s sur le processeur, 148 à 149 tokens/s sur le GPU. Les points de reprise sont conservés : un prompt est coupé tous les 256 positions et l'état est copié entre deux morceaux.

### Corrections

- Les produits des prompts sur le GPU portent sur un nombre de lignes multiple de 32. Avec 24 à 31 tokens, ou 40, Metal Performance Shaders rendait des valeurs non numériques pour une matrice de Qwen3.5-0.8B, et la réponse était remplacée par une suite de points d'exclamation. Le contrôle au chargement utilise désormais un prompt de 29 tokens, qui fait apparaître ce cas.

---

## 4.8.0 — 12 novembre 2026

### Performances

- Points de reprise pour les modèles Qwen 3.5 et 3.6 : pendant la lecture d'un prompt, l'état des couches linéaires est copié toutes les 256 positions (les 4 plus récents par conversation, 1 Go au plus en tout). Une conversation qui ne partage qu'un début avec une précédente (même prompt système, message modifié ou relancé) reprend au point le plus proche au lieu de tout relire. Essai avec un prompt système de 794 tokens partagé par deux questions : la seconde reprend 768 tokens, avec la même réponse que posée seule (Qwen3.5-0.8B et Qwen3.5-4B).

---

## 4.7.0 — 12 novembre 2026

### Performances

- Les mélanges d'experts écrivent leurs réponses sur le GPU : produit du routeur, choix des experts (softmax et sélection des plus probables), produits des experts choisis par indirection, expert partagé et somme pondérée. Les prompts de ces modèles restent sur le processeur.
- Le GPU lit aussi le format de poids Q5_0, employé par certains fichiers pour les experts trop étroits pour les formats K.
- Qwen 3.6 réduit à 11B-A3B (Q4_K_M) sur MacBook Air M2, mesures alternées sur 200 tokens : 24,4 à 25,0 tokens/s sur le processeur, 26,1 à 26,3 tokens/s sur le GPU. Le contrôle au chargement trouve des logits à 0,00006 % de ceux du processeur ; réponses identiques pour une question et pour une conversation à trois tours.
- Seule l'architecture Qwen 3.5 / 3.6 MoE a été vérifiée sur le GPU. Les autres mélanges d'experts (Qwen3 MoE, Mixtral, Granite MoE) y sont admis sans avoir été essayés ; le contrôle au chargement les laisse au processeur en cas d'écart.

---

## 4.6.0 — 12 novembre 2026

### Plateforme

- Nouvelle architecture de modèles : Qwen 3.5 et 3.6 à mélange d'experts (`qwen35moe`, par exemple Qwen3.6-35B-A3B) : les couches linéaires de Qwen 3.5, 256 experts dont 8 par token, et un expert partagé dosé par une porte sigmoïde. Ces modèles s'exécutent sur le processeur ; le GPU ne prend pas encore les mélanges d'experts.
- Vérification par rapport à llama.cpp 0.9.0 sur processeur, en choix glouton, avec un Qwen 3.6 réduit à 11B-A3B (Q4_K_M) : une réponse identique en entier, deux autres identiques jusqu'à une hésitation du modèle (0,061 contre 0,058 ; 0,399 contre 0,390). Ce modèle écrit à 24,7 tokens/s sur le processeur d'un MacBook Air M2.

### Accès et documents

- La recherche Hugging Face indique les dépôts Qwen 3.5 et 3.6 à mélange d'experts comme compatibles.

---

## 4.5.0 — 12 novembre 2026

### Performances

- Les étapes d'écriture des modèles Qwen 3.5 s'exécutent sur le GPU par Metal : couches Gated DeltaNet (convolution, normes, règle delta, norme à porte) et attention à porte. Qwen3.5-4B Q4_K_M sur MacBook Air M2, mesures alternées sur 200 tokens : 11,7 à 12,2 tokens/s sur le processeur, 19,5 tokens/s sur le GPU. La lecture des prompts de ces modèles reste sur le processeur.
- Le GPU calcule aussi les produits des poids aux formats Q5_K et Q8_0, présents dans les fichiers Qwen 3.5 en Q4_K_M.
- Le contrôle au chargement compare le GPU au processeur : logits à 0,03 à 0,04 % près pour Qwen3.5-4B, même token le plus probable. Réponses identiques sur le GPU et sur le processeur, pour une question, trois questions traitées ensemble et une conversation à trois tours.

### Plateforme

- L'état des conversations des modèles Qwen 3.5 est rangé dans une zone réservée, que le GPU lit et écrit sans copie. Au plus 16 requêtes simultanées et 32 conversations en cache pour ces modèles.

### Accès et documents

- La recherche Hugging Face annonce « GPU possible » pour les fichiers Qwen 3.5 en Q4_K et Q6_K.

---

## 4.4.0 — 12 novembre 2026

### Plateforme

- Nouvelle architecture de modèles : Qwen 3.5 (`qwen35`, de 0,8B à 27B). Trois couches sur quatre sont des couches « Gated DeltaNet », une attention linéaire qui conserve un état de taille fixe par conversation ; la quatrième est une attention à porte de sortie. Les modèles Qwen 3.5 s'exécutent sur le processeur ; le GPU n'est pas encore utilisé pour eux.
- Vérification par rapport à llama.cpp 0.9.0 sur processeur, en choix glouton : réponses identiques sur 150 tokens (Qwen3.5-4B Q4_K_M ; Qwen3.5-0.8B Q8_0 sur une question sur trois, les deux autres divergeant sur des candidats à égalité au centième près) ; gabarit de conversation identique au gabarit Jinja du modèle, avec et sans raisonnement.

### Accès et documents

- La recherche Hugging Face indique les dépôts Qwen 3.5 comme compatibles. Pour ces modèles, elle n'annonce ni « GPU possible » ni lecture des images, que le moteur ne prend pas encore en charge.

### Performances

- Seules les couches d'attention conservent des clés et valeurs (une sur quatre pour Qwen 3.5), ce qui réduit d'autant la mémoire par token.
- Qwen3.5-4B Q4_K_M sur MacBook Air M2, processeur : écriture 10,2 à 11,5 tokens/s.

### Corrections

- Une conversation n'est reprise qu'à une position que le modèle sait reprendre : pour Qwen 3.5, au début ou à la fin exacte du texte déjà lu. La relecture anticipée de l'historique en tient compte ; sans cette correction, elle était abandonnée dès le troisième tour.

---

## 4.3.0 — 12 novembre 2026

### Accès et documents

- Les recherches Hugging Face et les listes de fichiers des dépôts sont conservées sur le Mac (les 30 plus récentes de chaque sorte). Hors ligne, ou si Hugging Face ne répond pas, la dernière réponse conservée est affichée avec sa date.
- L'onglet Modèles propose deux boutons : « Rafraîchir depuis le Mac » (liste, réserve et dernière recherche, sans réseau) et « Rafraîchir depuis Hugging Face » (catalogue depuis GitHub, dernière recherche depuis Hugging Face). Les recherches conservées sont listées sous le champ de recherche.
- Au démarrage, les modèles installés avant la version 4.2.0 sont ajoutés à la réserve, sous forme de clones.
- API : paramètre `local=1` et champ `cached_at` pour `/albireo/v1/hub/search` et `/albireo/v1/hub/files` ; nouvelle route `/albireo/v1/hub/recent`.

### Corrections

- Une copie entrée dans la réserve porte la date de son entrée, et non celle du fichier d'origine : l'ordre de retrait au-delà du plafond est respecté.

---

## 4.2.0 — 12 novembre 2026

### Accès et documents

- Chaque modèle téléchargé est gardé dans la réserve du Mac dès la fin de son téléchargement, et non plus seulement à sa suppression.
- L'onglet Modèles propose « Restaurer depuis le Mac » pour un modèle dont tous les fichiers sont dans la réserve, en ligne comme hors ligne.
- En ligne, une restauration reprend les fichiers sains de la réserve et ne télécharge que les fichiers absents ou altérés. Une copie altérée est retirée de la réserve.

### Réglages

- Nouveau réglage « Réserve des modèles » (onglet Service, groupe Modèles) : plafond de 0 à 1 000 Go, 200 Go par défaut. Il ne compte que les copies des modèles supprimés ; au-delà, les moins récemment utilisées sont retirées en premier. La carte affiche la place utilisée et propose « Vider la réserve ».
- API : `GET /albireo/v1/reserve` (contenu et place) et `DELETE /albireo/v1/reserve` (vidage) ; champ `in_reserve` dans la liste des modèles.

### Performances

- Les copies de modèles (réserve, restauration, import) sont des clones APFS : instantanées, sans place disque supplémentaire tant que le fichier ne change pas.
- L'empreinte SHA-256 utilise CommonCrypto et les instructions SHA de la puce : 2,1 Go/s contre 0,29 Go/s auparavant (M2). Restauration de Qwen3-VL 4B Thinking et de son projecteur (2,8 Go) : 6,1 à 6,8 s contre 23 s, sans place prise.

---

## 4.1.1 — 12 novembre 2026

### Plateforme

- La version 4.0.0 à 4.1.0, écrite sous Windows, est compilée et testée sur Mac (puce M2) : test complet d'Albireo 18 étapes sur 18, de Pseudalis 34 sur 34.

### Sécurité

- Les contrôles des dossiers (données, modèles, réserve, import) lisent les listes de contrôle d'accès (ACL) de macOS. Une entrée qui autorise un autre compte à écrire, supprimer ou changer les droits fait refuser le dossier ; une entrée qui interdit est acceptée. Un dossier sécurisé par le service perd une telle entrée.

### Accès et documents

- Restauration depuis la réserve vérifiée avec le service sur Mac : Qwen3-VL 4B Thinking et son projecteur (2,8 Go) restaurés hors ligne en 23 secondes, empreintes conformes ; une copie altérée est refusée sans installation ; en ligne, le modèle est alors téléchargé de nouveau.

---

## 4.1.0 — 12 novembre 2026

### Accès et documents

- En mode hors ligne, un modèle du catalogue peut être restauré depuis la réserve lorsque tous ses fichiers sont présents et vérifiés. Cette opération ne recourt jamais au réseau, même si le réglage change pendant son exécution.
- La page des modèles signale les échecs de restauration et de téléchargement.

### Corrections

- Une réserve incomplète ou altérée ne remplace pas la progression d'un téléchargement antérieur. En ligne, le repli vers le catalogue reste disponible.
- La fonction qui retire les paramètres des adresses dans les messages compile de nouveau et préserve les séparateurs de ligne.

---

## 4.0.5 — 12 novembre 2026

### Corrections

- L'outil de préparation des modèles signale les fichiers GGUF invalides ou tronqués sans afficher de trace d'erreur Python.

---

## 4.0.4 — 12 novembre 2026

### Accès et documents

- La suppression d'un modèle conserve dans `<données>/reserve` les fichiers dont l'empreinte correspond à celle enregistrée. Une réinstallation les restaure sans réseau quand tous les fichiers attendus sont présents et conformes ; sinon, le téléchargement reprend depuis le catalogue.

### Sécurité

- La réserve est protégée par des permissions de dossier 0700 et de fichier 0600. Une copie absente, altérée ou non conforme n'est pas installée.

---

## 4.0.3 — 12 novembre 2026

### Réglages

- Le service ne recherche et ne propose plus que le moteur CPU construit pour macOS. Les anciennes valeurs de moteur et d'accélérateur enregistrées sont remplacées par `auto` ; l'API refuse les choix de moteur non pris en charge.
- La liste des options de moteur expose uniquement le choix CPU. Les entrées de licence CUDA et OpenVINO ne sont plus annoncées.

---

## 4.0.2 — 12 novembre 2026

### Corrections

- Les contrôles de dossiers sur macOS vérifient maintenant le compte propriétaire et les permissions POSIX ; les dossiers sécurisés par Albireo sont limités au compte courant. Les ACL étendues ne sont pas évaluées.

---

## 4.0.1 — 12 novembre 2026

### Corrections

- Le message de migration des certificats indique maintenant que la clé du serveur est conservée au format PEM avec des permissions de fichier restreintes.

---

## 4.0.0 — 12 novembre 2026

### Accès et documents

- Plus aucune clé : le catalogue des modèles n'est plus signé et le service ne vérifie plus de signature. Il lit `catalog.json` à son adresse, dans le dépôt de l'original, ou dans un dossier.
- L'espace de publication de l'original (téléchargements par un lien partagé protégé par un mot de passe) est retiré : chaque modèle se télécharge directement à l'adresse que donne le catalogue, en trois tentatives par segment. Le délai perdu à interroger l'espace avant chaque téléchargement disparaît.
- L'import d'un dossier de disque n'exige plus que `catalog.json` : le fichier `catalog.json.sig` n'est plus lu ni attendu. Les modèles listés restent contrôlés par leur nom, leur taille et leur empreinte SHA-256.
- Les outils de signature et de publication de l'original (`albireo-sign`, `fill_public_link.py`, `public_link.py`) sont retirés.

### Sécurité

- L'import d'un dossier accepte désormais un catalogue non signé. Un dossier fourni par un tiers peut donc déclarer ses propres modèles : n'importer que des dossiers de confiance. Les empreintes SHA-256 continuent de vérifier chaque fichier téléchargé ou importé.
- Le masquage des adresses de l'espace de publication dans le journal et dans les erreurs est retiré avec l'espace ; les adresses de requête (clés de recherche) restent retirées des messages.

---

## 3.2.0 — 11 novembre 2026

### Modèles

- Recherche de tous les modèles GGUF publiés sur Hugging Face, depuis l'onglet « Modèles », les plus téléchargés d'abord. Les modèles que le moteur ne sait pas lire (architecture non prise en charge, format de poids non lu, fichier découpé en plusieurs parties) sont affichés en gris, à la fin de la liste, avec la raison.
- Pour un dépôt compatible, liste de ses fichiers avec leur taille, l'unité de calcul attendue (GPU possible ou processeur) et une alerte quand un fichier dépasse la moitié de la mémoire du Mac ; lecture des images proposée quand le dépôt fournit un projecteur.
- Un fichier choisi rejoint une liste personnelle, gardée par le service à côté du catalogue de l'original : il se télécharge, se vérifie par son empreinte SHA-256, s'installe et s'active comme les modèles du catalogue.
- Routes ajoutées : `GET /albireo/v1/hub/search`, `GET /albireo/v1/hub/files`, `POST /albireo/v1/hub/add`.

---

## 3.1.1 — 11 novembre 2026

### Interface

- Page d'accueil : la zone de saisie est placée au milieu de l'écran, sous le message de bienvenue.
- iPad et iPhone : les fenêtres (paramètres, fiches) tiennent dans la hauteur réellement visible, barres de Safari déduites, et défilent jusqu'en bas au toucher ; l'application occupe la même hauteur visible.
- Le bouton « À propos » du panneau latéral a été retiré : l'onglet reste accessible par l'engrenage de la barre supérieure.

---

## 3.1.0 — 11 novembre 2026

### Modèles

- Nouvel onglet « Modèles » dans les paramètres : catalogue des modèles avec leurs spécialités (général, code, cybersécurité, vision, raisonnement, outils), mention « Conseillé », « Possible » ou « Déconseillé » calculée d'après la mémoire du Mac et la vitesse d'écriture estimée, téléchargement et annulation depuis l'interface, suppression d'un modèle installé, rafraîchissement de la liste.
- Chaque modèle dispose d'une fiche explicative (principe, avantages, inconvénients, schéma de la mémoire, explications à trois niveaux), également accessible depuis le bas de la page d'accueil.
- Le modèle choisi est activé pour l'ensemble des fonctions du service ; le modèle de recherche dans les documents reste distinct.

### Interface

- Le sélecteur de fonction (Général, Code, Cybersécurité) de la barre supérieure et le réglage « Fonction par défaut » ont été retirés.
- Les quatre exemples de questions de la page d'accueil ont été retirés.
- Le modèle utilisé est affiché sous la zone de saisie et dans le panneau latéral ; ce dernier indique désormais l'unité de calcul (GPU ou processeur) au lieu du nom technique du moteur.

---

## 3.0.0 — 11 novembre 2026

Version majeure : une route de l'interface a été retirée.

### Retraits

- La lecture des réponses à voix haute a été retirée, avec la route `POST /v1/audio/speech` de l'interface compatible OpenAI, la route `GET /albireo/v1/speech/voices`, le programme `albireo-speech`, la bibliothèque de synthèse SVOX Pico et sa voix française. Les applications qui appelaient ces routes reçoivent désormais une réponse 404.
- Le bouton « Lire à voix haute » des réponses n'apparaît plus.

---

## 2.0.2 — 11 novembre 2026

### Interface

- La fiche « Pas de serrure sur ce Mac » a été retirée de l'onglet « Service ». Les conséquences de ce choix restent décrites dans la section « Sécurité » de la version 2.0.0.

### Code

- Les commentaires du code source d'Albireo et de Pseudalis sont rédigés en français. Le comportement du programme est inchangé : un contrôle automatique a vérifié, fichier par fichier, que seuls les commentaires ont été modifiés.

---

## 2.0.1 — 11 novembre 2026

### Interface

- Le logo d'Albireo, en haut du panneau latéral, ramène à la page d'accueil : il ouvre une nouvelle discussion et efface la saisie en cours ainsi que les pièces jointes en attente.

---

## 2.0.0 — 11 novembre 2026

Première version de la branche macOS. Elle repart d'Albireo Community Edition 1.0.12 (dépôt d'origine, commit `184ea00`) et ne vise plus que les Mac à puce Apple.

### Plateforme

- Albireo fonctionne exclusivement sur macOS, puce Apple (arm64). Le code propre à Windows, à Linux, aux processeurs x86, à CUDA et à OpenVINO a été retiré, ainsi que l'icône de la zone de notification, l'installateur et le mécanisme de mise à jour d'origine.
- L'interface et la synthèse vocale sont proposées en français uniquement ; le choix de la langue, les traductions et les voix étrangères ont été retirés. Les titres de discussion, la mémoire et la lecture à voix haute supposent des échanges en français.

### Performances

- Moteur GPU Metal : les étapes d'écriture et la lecture des prompts de 24 à 2 048 positions s'exécutent sur le GPU de la puce, sans copie des poids grâce à la mémoire unifiée. Sur MacBook Air M2, l'écriture passe de 18,3–19,0 à 21,3–22,1 tokens/s (modèle de 4B) et la lecture de 512 tokens de 91,5–93,5 à 153–156 tokens/s.
- Un contrôle au chargement de chaque modèle compare le GPU au processeur et rend la main au processeur en cas d'écart ou d'incident.
- Processeur : noyaux NEON pour les formats Q4_K et Q6_K et pour l'attention, produits des prompts par le framework Accelerate, écriture répartie sur les cœurs de performance.

### Réglages

- Nouvel onglet « Service » dans les paramètres : dix-neuf réglages du service et du moteur, appliqués immédiatement ou après un redémarrage du service, chacun accompagné d'une fiche explicative (principe, avantages, inconvénients, schéma, explications à trois niveaux).
- Valeurs conseillées pour le Mac, issues des mesures, rétablies par un bouton dédié.
- Sauvegarde et restauration des réglages sous un libellé.
- Nouveaux réglages : seuils des prompts traités par le GPU, attente active des threads, préparation de la question suivante, dossier des modèles.
- Icône d'engrenage dans la barre supérieure, sur toutes les pages : accès direct aux paramètres, à l'onglet « Service », à « À propos » et aux notes de version.
- La ligne « GPU » de l'onglet « À propos » indique l'usage du GPU par chaque modèle chargé et la mémoire qu'il y occupe.

### Accès et documents

- Accès depuis le réseau local, en HTTP sur un port dédié (8444 par défaut), avec un mot de passe facultatif.
- Dossier de documents sur le Mac : les fichiers peuvent être joints depuis ce dossier, et toute pièce jointe ajoutée dans l'interface y est copiée.
- Copie dans le presse-papiers disponible hors connexion chiffrée.
- Lien « Notes de version » dans l'onglet « À propos », qui affiche le présent document.

### Sécurité

- Le jeton d'administration et le contrôle des en-têtes `Host` et `Origin` ont été retirés : sur le Mac, toute requête locale peut modifier les réglages. Ce choix convient à un usage personnel ; il expose le service à une page web malveillante ouverte sur le même Mac.
- Sans mot de passe, l'accès réseau est ouvert à tout appareil du réseau local, et le trafic n'est pas chiffré.
- Le mot de passe réseau, lorsqu'il est défini, est conservé sous forme d'empreinte PBKDF2-HMAC-SHA-256 ; les sessions reposent sur un cookie signé valable trente jours.

### Corrections

- Le redémarrage du service dans un nouveau processus utilise le chemin réel du programme sur macOS.
- Correction d'un débordement d'écriture dans le noyau d'attention Metal (version de développement).

---

## 1.0.12 (base de l'original) — 9 au 11 novembre 2026

Branche macOS en développement, avant sa numérotation propre. Les numéros de cette époque sont ceux de la version de l'original sur laquelle elle reposait.

- Intégration d'Albireo 1.0.12 de l'original : clés et valeurs des modèles de langue rangées en entiers de 8 bits par défaut.
- Attention NEON pour les clés et valeurs en 8 bits : lecture d'un prompt de 4 096 tokens de 36–38 à 158–162 tokens/s, écriture qui suit de 9 à 22,5 tokens/s (modèle de 2B).
- Noyaux Q4_K et Q6_K : sommes conservées en registres vectoriels.
- Écriture des réponses répartie sur les cœurs de performance, lecture des prompts sur tous les cœurs.

---

## 1.0.11 (base de l'original) — 6 au 9 novembre 2026

- Première compilation complète d'Albireo et de Pseudalis sur macOS arm64 : moteurs AVX2 exclus, en-tête d'ordre des octets de macOS pour la synthèse vocale d'alors, sources NEON de libpng, frameworks CoreFoundation et Security liés au serveur HTTP, date de modification des fichiers lue au format de macOS.
- Fonctionnement à l'exécution : chemin du programme lu par `_NSGetExecutablePath`, mémoire et processeur lus par les interfaces de macOS ; premier démarrage du service et première réponse sur Mac.
- Noyaux NEON pour les formats Q4_K et Q6_K, exacts au bit près par rapport au code d'origine ; produit en flottants NEON pour les prompts ; attention NEON. Écriture du modèle de 2B de 7–11 à 33–37 tokens/s.
- Produits des prompts par le framework Accelerate, et attention de l'encodeur d'images par Accelerate : encodage d'une image de 512 × 512 de 8,9–10,3 s à 1,8–2,2 s.
- Pseudalis : test complet à 28 étapes sur 28.

---

## 1.0.8 (base de l'original) — 4 au 6 novembre 2026

- Création de la branche macOS à partir d'Albireo 1.0.8 de l'original.
- Première compilation de dlib et de ses exemples sur Mac Apple Silicon, sans erreur ; relevé des cinq causes d'échec de la compilation d'Albireo et de Pseudalis.
