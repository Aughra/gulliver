// Fork Mac de Dlib-Transformer-extensions (Gulliver pour macOS sur puce Apple).
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Groupe « La recherche dans les documents » de l'onglet Service : le moteur de recherche, le nombre d'extraits et le second tri.

    Exports :
      - items : les fiches de ces réglages (titre, contrôle, effet, principe, pour/contre, hibou,
        marmotte, abeille) ;
      - schemas : les schémas SVG de ces fiches, par la même clé.
*/
import { box, arrow, text, schema } from './service_commun.js';

export const items = {
  rag_engine: {
    title: 'Comment chercher dans les documents',
    control: { kind: 'choice', options: [['dense', 'Sens seul'], ['hybrid', 'Mots et sens'], ['lexical', 'Mots seuls']] },
    restart: false,
    effect: 'La façon dont le service choisit les extraits d’un document pour répondre : par les mots, par le sens, ou les deux.',
    principle: 'Chaque document est coupé en passages. « Mots » compare les mots de la question à ceux des passages (BM25) ; « sens » compare des vecteurs qui résument l’idée (il faut un modèle d’embedding) ; « mots et sens » fond les deux.',
    pros: ['« Sens seul » retrouve une idée même quand les mots diffèrent, et même d’une langue à l’autre : c’est le plus juste des trois à la mesure.',
      '« Mots seuls » n’a besoin d’aucun modèle d’embedding et vise juste sur du technique exact (noms de fichiers, codes d’erreur, IP).',
      '« Mots et sens » ne dépend pas que du modèle d’embedding : sur un corpus d’une seule langue, les mots rattrapent ce que le sens manque.'],
    cons: ['« Sens » et « mots et sens » exigent un modèle d’embedding chargé et des passages vectorisés.',
      '« Mots seuls » manque une reformulation qui ne partage aucun mot avec le document.'],
    normal: "Quand tu poses une question sur tes documents, le service en remonte les passages les plus utiles. Il peut " +
      "les choisir par les mots communs, par le sens (plus malin, mais il faut un modèle qui transforme le texte en " +
      "vecteurs), ou mélanger les deux. Mesuré sur le Mac le 10 décembre 2026, « sens seul » gagne : sur douze " +
      "référentiels réels et 120 questions, il remonte le bon passage dans les six premiers extraits 76 fois sur 100, " +
      "contre 55 pour le mélange — les documents en anglais répondent mal à une question en français quand on compte " +
      "les mots. « Mots seuls » marche partout, même sans modèle " +
      "d’embedding, et excelle sur les termes techniques exacts.",
    owl: "La recherche est portée en C++ dans host/rag_engine.{h,cpp} : rag_chunk découpe (fidèle à chunk() de la page), " +
      "rag_terms tokenise (latin : accents retirés, mots vides écartés), BM25 pour les mots, cosinus des vecteurs pour " +
      "le sens, fusion par rang réciproque, pertinence marginale maximale, prolongement par le passage suivant. " +
      "engine_for(rag_engine) rend lexical, dense ou hybrid. Route POST /gulliver/v1/profile/search.",
    marmot: "C’est comme chercher dans un gros classeur. « Mots » cherche les pages qui répètent tes mots. « Sens » " +
      "cherche les pages qui parlent de la même chose, même avec d’autres mots. « Les deux » fait les deux à la fois.",
    bee: "Sur « sens » ou « mots et sens » sans modèle d’embedding chargé, la recherche retombe sur les mots. Sur " +
      "« mots seuls », une question qui reformule sans reprendre aucun mot du document peut ne rien trouver."
  },
  rag_top_k: {
    title: 'Combien d’extraits de documents',
    control: { kind: 'number', min: 1, max: 50 },
    restart: false,
    effect: 'Le nombre d’extraits de documents qu’une recherche remonte au plus pour une question.',
    principle: 'Plus d’extraits donnent plus de contexte au modèle, mais remplissent sa fenêtre et laissent moins de place à la conversation.',
    pros: ['Plus d’extraits : moins de chance de manquer le passage utile.'],
    cons: ['Trop d’extraits noient la question, coûtent des tokens et peuvent dépasser le budget.'],
    normal: "Pour répondre à partir de tes documents, le service joint quelques extraits à ta question. Ce réglage dit " +
      "combien au maximum. Douze est un bon équilibre ; monte-le pour des documents longs où la réponse est éparpillée, " +
      "baisse-le pour laisser plus de place à la conversation.",
    owl: "rag_top_k borne le nombre d’extraits après la pertinence marginale maximale (options.limit de rag_search_options) ; " +
      "un budget de caractères les coupe aussi. Les extraits consécutifs d’un document fondent en un seul.",
    marmot: "C’est le nombre de bouts de tes documents que l’assistant lit avant de répondre. Peu : il va vite mais peut " +
      "rater un détail. Beaucoup : il lit plus, mais il a moins de place pour le reste.",
    bee: "Trop haut, les extraits mangent toute la fenêtre du modèle et il reste peu de place à ta question et à la " +
      "discussion ; certains extraits sont alors coupés par le budget."
  },
  rag_rerank: {
    title: 'Affiner le tri des extraits',
    control: { kind: 'switch' },
    restart: false,
    effect: 'Reclasse les extraits trouvés par un second tri, plus fin, avant de les joindre à la question.',
    principle: 'La recherche remonte les extraits par passages. Le reranker les reclasse sur l’extrait entier : il récompense celui qui couvre le plus de mots de la question, le plus densément et le plus serré.',
    pros: ['Le meilleur extrait remonte en tête : mesuré le 2026-12-10, le rang réciproque passe de 0,28 à 0,60 sur les référentiels réels, et de 0,65 à 0,74 sur le blog.',
      'Sans modèle en plus : aucun coût de chargement, aucune attente.'],
    cons: ['C’est un tri par les mots, pas un modèle qui « comprend » la question : il affine l’ordre de ce que la recherche a déjà trouvé, il ne trouve rien de plus au-delà du vingtième extrait.',
      'Un tout petit temps de calcul en plus par recherche.'],
    normal: "Après avoir trouvé les extraits, le service peut les reclasser une seconde fois pour mettre devant celui qui " +
      "répond le mieux à l’ensemble des mots de ta question. C’est léger, sans modèle supplémentaire, et la mesure du " +
      "10 décembre 2026 lui donne le plus gros gain de tous les réglages de la recherche : laisse-le activé. Il était " +
      "éteint par défaut jusqu’à la version 9.3.0, faute de mesure " +
      "— c’est réparé.",
    owl: "rerank_excerpts (host/rag_engine.cpp) reclasse les extraits assemblés : score = 2·couverture + 1·densité + " +
      "0,5·proximité, sur rag_terms(question). Tri stable (garde l’ordre de fusion à égalité). Réglage rag_rerank " +
      "(options.rerank de rag_search_options), appliqué par les trois moteurs après assemble(), vrai par défaut depuis 9.3.0. " +
      "Ce n’est pas un cross-encoder " +
      "neuronal (à l’étude : voir logs/plan-recherche-documents.md).",
    marmot: "Quand l’assistant a trouvé des bouts de tes documents, ce réglage les range une deuxième fois pour mettre en " +
      "premier celui qui colle le mieux à TOUTE ta question, pas juste à un mot.",
    bee: "Sans lui, le meilleur extrait arrive souvent troisième ou quatrième — la mesure le voit. Avec lui, il remonte ; mais ne lui demande pas de " +
      "deviner le sens — il compte les mots, finement, rien de plus."
  },
  external_library: {
    title: 'Chercher chez Tortue Tech et dans les mails',
    control: { kind: 'choice', options: [['all', 'Avec les mails'], ['docs', 'Sans les mails'], ['off', 'Non']] },
    restart: false,
    effect: 'Le bouton « Bibliothèque » cherche aussi dans les référentiels de Tortue Tech, et dans les articles et les mails de Robby.',
    principle: 'Un programme à côté copie leurs textes dans Gulliver, les classe avec son modèle de recherche et garde la copie à jour. Une question en reçoit les passages les plus proches, avec le nom du document ou du mail.',
    pros: ['Les référentiels de l’ANSSI, du NIST, les RFC et les textes européens répondent à une question sans rien joindre.',
      'La copie sert même quand Tortue Tech ou Robby est arrêté.'],
    cons: ['Avec les mails, toute personne qui ouvre la page sur le réseau de la maison peut les interroger, tant que la connexion par mot de passe est suspendue.',
      'La recherche garde environ 150 Mo de plus en mémoire.'],
    normal: "Tortue Tech tient une grande bibliothèque de sécurité, et Robby lit ta boîte mail. Gulliver en garde une copie " +
      "rangée à sa façon, et la consulte quand le bouton « Bibliothèque » est allumé. Un passage n’est joint que s’il est " +
      "vraiment proche de la question. Les mails ne vont qu’à l’administrateur principal, jamais à la page ouverte par " +
      "Internet. « Sans les mails » garde les référentiels et les articles ; « Non » n’y cherche plus rien. La copie reste " +
      "sur le Mac dans les trois cas : la commande bibliotheque_externe oublier l’efface.",
    owl: "host/external_library.{h,cpp} : base externe/bibliotheque.db (0600), vecteurs sur 8 bits en mémoire, produit " +
      "scalaire sur tous les passages ; par source, 40 au plus de cosinus ≥ 0,55 (mails : 20, ≥ 0,60), puis le moteur de rag_engine et le second tri. Écrite par " +
      "tools/bibliotheque_externe.cpp (agent fr.fork.gulliver.bibliotheque, toutes les heures), qui lit Qdrant avec une clé " +
      "en lecture seule et PostgreSQL en session de lecture seule. external_sources (host/server.cpp) retire les mails à " +
      "une requête de la passerelle ou d’un autre profil. Un mail à signes d’injection (content_guard) n’est pas cherché.",
    marmot: "C’est comme avoir le droit d’aller dans la bibliothèque du voisin et dans ton propre courrier : l’assistant y " +
      "jette un œil avant de répondre, et te dit où il a trouvé.",
    bee: "Avec les mails, un message envoyé par un inconnu peut se retrouver sous les yeux du modèle. Il lui est donné comme " +
      "une donnée, pas comme un ordre, et les plus louches sont écartés, mais aucun tri n’est parfait : relis une réponse " +
      "qui s’appuie sur un mail avant d’agir."
  }
};

export const schemas = {
  rag_engine: schema('Deux façons de trouver un passage',
    box(20, 70, 130, 50, 'Question', 's-soft') + arrow(150, 95, 230, 70) + arrow(150, 95, 230, 140) +
    box(230, 45, 150, 50, 'Mots', 's-blue', 'BM25') + box(230, 115, 150, 50, 'Sens', 's-gold', 'vecteurs') +
    arrow(380, 70, 460, 95) + arrow(380, 140, 460, 95) +
    box(460, 70, 120, 50, 'Fusion', 's-blue', 'rangs réciproques') +
    text(300, 200, '« mots seuls » ou « sens seul » ne gardent qu’une branche', 's-f'), 215),
  rag_top_k: schema('Les extraits dans la fenêtre du modèle',
    box(20, 70, 220, 50, 'Extraits', 's-gold', '12 au plus par défaut') +
    box(240, 70, 240, 50, 'Discussion', 's-blue') + box(480, 70, 100, 50, 'Question', 's-soft') +
    text(300, 160, 'plus d’extraits : moins de place pour la discussion', 's-f'), 180),
  rag_rerank: schema('Le second tri',
    box(20, 70, 140, 56, 'Extraits trouvés', 's-soft', 'ordre de la fusion') + arrow(160, 98, 200, 98) +
    box(200, 70, 220, 56, 'Second tri', 's-blue', 'couverture, densité, proximité') + arrow(420, 98, 450, 98) +
    box(450, 70, 130, 56, 'Joints', 's-gold', 'meilleur d’abord') +
    text(300, 170, 'un tri par les mots, sans modèle en plus', 's-f'), 190),
  external_library: schema('D’où viennent les passages',
    box(20, 30, 160, 50, 'Tortue Tech', 's-soft', 'référentiels') + box(20, 110, 160, 50, 'Robby', 's-soft', 'mails, articles') +
    arrow(180, 55, 240, 85) + arrow(180, 135, 240, 105) +
    box(240, 70, 160, 50, 'Copie de Gulliver', 's-blue', 'mise à jour chaque heure') + arrow(400, 95, 450, 95) +
    box(450, 70, 130, 50, 'Question', 's-gold', 'les plus proches') +
    text(300, 195, 'les mails : jamais par Internet', 's-f'), 210)
};
