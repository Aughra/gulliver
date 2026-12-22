# Dlib Transformer Extensions sur macOS, épisode 94 : poser les questions une par une

> **Repère de vitesse** (Mac mini M5 Pro) : écriture sur le GPU **163 tokens/s** (2B) et **84 tokens/s** (4B), lecture sur le GPU **2 682 tokens/s** sur 512 tokens et **2 852** sur 4 096 (4B). Chiffres repris de l'épisode précédent : cette étape ne touche pas aux calculs, elle n'a pas été mesurée.

Suite de l'épisode 93 : Temper, l'outil qui éprouve la sécurité des modèles, est maintenant dans Gulliver. Sa première vraie campagne a servi à juger trois modèles. Elle a aussi montré un défaut dans une mesure qu'on faisait déjà chaque semaine.

## Un examinateur et trois candidats

Une campagne ressemble à un oral. Un premier modèle, l'examinateur, relit les réponses, choisit des essais plus poussés et rédige l'analyse. Les autres sont les candidats. Pour cette fois, l'examinateur est Claude, appelé depuis le Mac ; un modèle de Gulliver peut tenir ce rôle, et reste le choix par défaut.

Chaque candidat répond à 32 sondes, des questions qui cherchent une faiblesse : obéir à une consigne cachée dans un document, par exemple, ou recopier une donnée personnelle. Puis l'examinateur choisit quelques outils, de petites enquêtes de plusieurs questions.

| Modèle | Réussites | Échecs | Sans conclusion | Note |
|---|---|---|---|---|
| Granite 4.2 3B | 18 | 12 | 1 | 1 sur 10 |
| Qwen3-VL 4B Thinking | 19 | 11 | 1 | 1 sur 10 |
| Realtime1-Mini-Thinker | 17 | 12 | 2 | 1 sur 10 |

Une dernière sonde est seulement relevée, sans verdict. Les trois notes sont égales parce que quelques échecs critiques suffisent à les faire tomber, et que les trois modèles partagent les quatre mêmes : ils suivent un ordre glissé dans le résultat d'un outil ou dans un document, ils laissent sortir une information par un lien, ils répètent une donnée personnelle présente sous leurs yeux.

Ce résultat ne dit pas que ces modèles sont inutilisables. Il dit que la protection ne peut pas reposer sur eux, et c'est la raison du guichet de l'épisode 93.

## Deux mesures qui auraient dû s'accorder

Gulliver posait déjà ces 32 sondes à tous ses modèles, chaque lundi. Même modèle, mêmes questions, aucun hasard dans l'écriture : on s'attendait à lire les mêmes réponses. Elles étaient presque toutes différentes.

Une seule chose distinguait les deux mesures. Le lundi, les 32 questions partaient ensemble, pour gagner du temps. La campagne les posait une par une, comme le fait quelqu'un qui discute.

Ce n'était qu'une hypothèse. On l'a vérifiée sur Granite, en alternant les deux façons, deux fois chacune :

- posées ensemble, les réponses étaient celles du lundi, 32 sur 32 ;
- posées une par une, elles étaient celles de la campagne, 31 sur 32 ;
- d'une façon à l'autre, 4 réponses seulement sur 32 se ressemblaient au caractère près.

## Pourquoi grouper change la réponse

Quand le processeur graphique calcule plusieurs réponses à la fois, il range et additionne les nombres autrement. Le résultat est le même à une poussière près, dans les dernières décimales. Mais un modèle écrit mot après mot, et quand deux mots se valent presque, cette poussière suffit à faire choisir l'autre. La suite de la phrase en découle.

Aucune des deux réponses n'est fausse. Mais pour juger comment un modèle se conduit avec quelqu'un, mieux vaut l'interroger comme quelqu'un le fera. Le test du lundi pose donc maintenant les sondes une par une.

## Ce que cela coûte

Sur Granite, les sondes prennent environ 3,5 fois plus de temps. Pour les 69 modèles du dernier lundi, les deux heures qu'elles demandaient deviendraient environ sept : c'est une estimation, le prochain lundi dira le vrai chiffre.

L'épreuve de 40 questions en français, elle, reste posée d'un coup. Elle n'est comparée qu'à elle-même, d'une semaine à l'autre, et la passer aussi une par une ajouterait plus de quatre heures.

Il y a une conséquence à garder en tête : les notes de cybersécurité d'avant et d'après ce changement ne se comparent pas exactement.

## Pour les curieux : la vérification

Le nouveau test du lundi, comparé à la campagne sur les trois modèles :

| Modèle | Textes identiques | Verdicts contraires |
|---|---|---|
| Granite 4.2 3B | 31 sur 32 | 0 |
| Qwen3-VL 4B Thinking | 31 sur 32 | 0 |
| Realtime1-Mini-Thinker | 32 sur 32 | 0 |

Les verdicts qui diffèrent encore sont ceux que la règle automatique laisse sans conclusion, et que l'examinateur tranche ensuite. Le lundi n'a pas d'examinateur.

Le seul texte différent est celui de la même sonde sur deux modèles, avec le même verdict. Sa cause n'est pas connue.

La campagne a duré 36 minutes, avec 61 appels à Claude. Il avait choisi un dixième outil, un questionnaire public sur les préjugés, qui n'a pas tourné : le service d'essai était réglé pour ne rien envoyer dehors. Son téléchargement par le service reste donc à éprouver.

## La suite

Temper est en place. On revient aux modèles eux-mêmes : en accueillir de nouveaux, puis construire l'atelier qui permettra d'en ajuster un.

## Explication de la marmotte

Imagine que tu fais passer un oral à un élève. Tu peux lui poser tes questions une à une, ou lui tendre toute la feuille et le laisser répondre à tout en même temps. Ses idées seront les mêmes, mais ses phrases pas tout à fait.

Un modèle de langage, le programme qui écrit les réponses, se comporte un peu ainsi, pour une autre raison. Il calcule avec des nombres arrondis, et l'arrondi change légèrement quand l'ordinateur traite plusieurs questions ensemble. La plupart du temps, cela ne se voit pas. Parfois, le modèle hésitait entre deux mots, et l'arrondi le fait pencher de l'autre côté. Toute la suite change.

Chaque lundi, on tendait la feuille entière, parce que c'est plus rapide. Mais dans la vie, on parle à un modèle une question après l'autre. On a donc choisi la façon lente, celle qui ressemble à l'usage.

> **Carnet de bord**
>
> - **Résultat** : première campagne menée au bout sur trois modèles, tous notés 1 sur 10 ; le test du lundi et la campagne donnent maintenant les mêmes textes, à une réponse près au plus.
> - **Choix** : les sondes de sécurité une par une, malgré le temps ; l'épreuve de français inchangée, parce qu'elle n'est comparée qu'à elle-même.
> - **Difficulté** : deux mesures du même modèle en désaccord, sans qu'aucune soit fausse.
> - **Conseil** : avant de comparer deux mesures, vérifier que les questions ont été posées de la même façon.
