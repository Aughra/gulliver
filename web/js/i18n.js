// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

/*
    Textes de l'interface, en français seulement (le fork pour macOS).  Une clé manquante s'affiche telle quelle.
    Un texte qui s'accorde avec un nombre a une variante par catégorie de pluriel (key_one, key_other), parmi
    lesquelles tn() choisit.  La structure multi-langues héritée de l'original (texts.fr, setLanguage, languages,
    Intl.PluralRules pour plusieurs locales) a été retirée en 7.4.1 : le fork ne parlera jamais que français.
*/
const texts = {
    newChat: 'Nouvelle discussion', incognito: 'Navigation privée', incognitoBanner: 'Discussion privée : rien n\'est enregistré dans vos discussions, mais ses textes se lisent à la maison sur la page « Demandes » jusqu\'au redémarrage de Gulliver.',
    incognitoStart: 'Démarrer une discussion privée', search: 'Rechercher dans les discussions', projects: 'Projets',
    newProject: 'Nouveau projet', discussions: 'Discussions', pinned: 'Épinglées', today: 'Aujourd\'hui', yesterday: 'Hier',
    week: '7 derniers jours', month: '30 derniers jours', older: 'Plus anciennes', noDiscussions: 'Aucune discussion',
    noResults: 'Aucun résultat', settings: 'Paramètres', about: 'À propos',
    collapse: 'Masquer le panneau latéral',
    role_general: 'Général', role_code: 'Code', role_security: 'Cybersécurité', role_embedding: 'RAG',


    reasoning: 'Raisonnement approfondi', reasoningHint: 'Le modèle réfléchit étape par étape avant de répondre',
    answerRepeated: 'Réponse arrêtée : le modèle se répétait.',
    agent: 'Agent', agentHint: 'Le modèle peut utiliser des outils : calcul, code, documents, fichiers',
    agentNoTools: 'Le modèle de cette fonction ne peut pas appeler d\'outils',
    // Le cadenas du relais vers un moteur extérieur (repris de l'original, Albireo 1.0.23).
    relayOff: 'Réponse sur ce Mac. Cliquer pour relayer vers {model}.',
    relayOn: 'Relayée vers {model}, hors de ce Mac. Cliquer pour répondre ici.',
    relayPseudonymized: 'Valeurs personnelles pseudonymisées par Pseudalis.',
    relaySubstitutes: 'Réponses laissées pseudonymisées (contrôle).',
    relayImagesDescribed: 'Images envoyées en description.',
    relayNoTools: 'Réservé aux modèles de ce Mac',
    relayWebHint: 'Claude cherche sur le web pour cette discussion ; Anthropic facture chaque recherche.',
    // Les niveaux d'effort d'un modèle extérieur du relais (repris de l'original, Albireo 1.0.23).
    effort: 'Effort', effortDefault: 'Par défaut', effortDefaultIs: 'Par défaut ({level})',
    effortHint: 'L\'effort que le modèle extérieur met dans sa réflexion et sa réponse',
    effort_low: 'Faible', effort_medium: 'Moyen', effort_high: 'Élevé', effort_xhigh: 'Très élevé', effort_max: 'Maximal',
    reasoningTurnedOn: 'Raisonnement approfondi activé : ce modèle raisonne avant d\'agir ou de chercher.',
    agentNeedsReasoning: 'Activez d\'abord le raisonnement approfondi : ce modèle raisonne avant d\'appeler ses ' +
      'outils',
    attach: 'Joindre des fichiers', send: 'Envoyer', stop: 'Arrêter', placeholder: 'Posez votre question à Gulliver…',
    placeholderProject: 'Une question sur {project}…',
    thinking: 'Réflexion', thoughtFor: 'Réflexion de {s}', thoughtBriefly: 'Réflexion brève',
    toolRunning: 'en cours', toolDone: 'terminé', toolError: 'erreur', toolInput: 'Entrée', toolOutput: 'Résultat',
    toolPending: 'préparation', toolStopped: 'arrêté', toolSkipped: 'non exécuté', preparingContext: 'Préparation du contexte…',
    replayQuestion: 'Reposer cette question à la fin de la discussion', justNow: 'à l\'instant',
    tool_calculator: 'Calculatrice', tool_run_javascript: 'JavaScript', tool_search_documents: 'Recherche documentaire',
    tool_document_outline: 'Plan d\'un document', tool_read_document: 'Lecture d\'un document',
    tool_search_discussions: 'Recherche dans les discussions', tool_current_datetime: 'Date et heure',
    tool_create_file: 'Création de fichier',
    toolHint_calculator: 'Calcule exactement une expression arithmétique, pourcentages compris.',
    toolHint_run_javascript: 'Exécute du code JavaScript dans un interpréteur isolé, sans réseau, pour les calculs ' +
      'et les données.',
    toolHint_search_documents: 'Trouve les passages des documents de la discussion et de son projet les plus proches ' +
      'd\'une question.',
    toolHint_document_outline: 'Liste les pages, diapositives, feuilles ou sections d\'un document.',
    toolHint_read_document: 'Lit une partie d\'un document : une page, une diapositive, une feuille ou une plage de ' +
      'caractères.',
    toolHint_search_discussions: 'Retrouve vos discussions précédentes qui contiennent certains mots.',
    toolHint_current_datetime: 'Donne la date, l\'heure et le fuseau horaire de cet ordinateur.',
    toolHint_create_file: 'Crée un fichier texte, par exemple du code, un CSV ou du Markdown, que vous pouvez ' +
      'télécharger.',
    agentHelpTitle: 'Fonctionnement du mode agent',
    agentHelp: 'Avec l\'agent activé, le modèle peut appeler des outils pendant sa réponse. Il calcule, exécute du ' +
      'code, lit vos documents et crée des fichiers, puis répond à partir de leurs résultats. Chaque appel apparaît ' +
      'dans la réponse avec son entrée, son résultat et sa durée. Avec un modèle qui sait raisonner, l\'agent et ' +
      'l\'accès au Web s\'activent avec le raisonnement approfondi.',
    library: 'Bibliothèque', libraryHint: 'Chaque question cherche aussi dans vos documents du Mac et dans les documents communs', libraryRelay: 'La bibliothèque reste sur le Mac : elle n\'est pas cherchée quand la discussion passe par le relais',
    web: 'Web', webAccess: 'Accès au Web', webHint: 'Le modèle peut chercher sur le Web et lire des pages Web',
    webNoTools: 'Le modèle de cette fonction ne peut pas appeler d\'outils, ce que demande l\'accès au Web',
    webNeedsReasoning: 'Activez d\'abord le raisonnement approfondi : ce modèle raisonne avant de chercher sur ' +
      'le Web',
    webOffline: 'Gulliver fonctionne hors ligne : l\'accès au Web est indisponible',
    webOff: 'L\'accès au Web est désactivé dans les paramètres du service Gulliver',
    webUnavailable: 'Le service Gulliver ne donne pas d\'accès au Web',
    webHelp: 'Avec le Web activé, le modèle peut chercher dans Wikipédia et lire des pages Web et des fichiers PDF ' +
      'par le service Gulliver. Il ne lit que les adresses que vous écrivez dans vos questions, celles des ' +
      'résultats de ses recherches et les liens des pages qu\'il a déjà lues. Le raisonnement approfondi, l\'agent ' +
      'et le Web sont désactivés au début de chaque nouvelle discussion, et chaque discussion garde son propre choix.',
    tool_web_search: 'Recherche Web', tool_fetch_page: 'Lecture d\'une page',
    toolHint_web_search: 'Cherche dans les articles de Wikipédia par le service Gulliver et liste les résultats ' +
      'avec leurs adresses.',
    toolHint_fetch_page: 'Lit, partie par partie, une page Web ou un fichier PDF dont la discussion contient ' +
      'l\'adresse.',
    webSearchBy: 'Recherche Web : {provider}', provider_wikipedia: 'Wikipédia',
    afterAnswer: 'Disponible une fois la réponse écrite', answering: 'Réponse en cours…',
    unreadAnswer: 'Nouvelle réponse, pas encore lue', scrollStart: 'Aller au début de la discussion',
    scrollEnd: 'Aller à la fin de la discussion',
    busyElsewhere: 'Cette discussion reçoit une réponse dans un autre onglet.',
    copyFailed: 'Le texte n\'a pas pu être copié dans le presse-papiers.',
    errStorage: 'Le navigateur a refusé d\'enregistrer la modification.',
    errStorageFull: 'Le stockage du navigateur est plein, et la modification n\'a pas pu être enregistrée.',
    memoryRewritten: 'Mémoire réécrite dans la langue de l\'interface.',
    storageState: 'Stockage de ce navigateur :', storagePersistent: 'conservé par le navigateur',
    storageNotPersistent: 'peut être effacé par le navigateur quand le disque manque de place',
    storageUnknown: 'état inconnu', storageEstimate: '{used} utilisés sur {quota} disponibles',
    storageHint: 'Le navigateur peut effacer ces données quand le disque manque de place. Exportez-les ' +
      'régulièrement avec le bouton ci-dessous.',
    readingContext: 'Lecture du contexte… {p} %', copy: 'Copier', copied: 'Copié', regenerate: 'Régénérer',
    edit: 'Modifier', delete: 'Supprimer', save: 'Enregistrer', cancel: 'Annuler', rename: 'Renommer', pin: 'Épingler',
    unpin: 'Détacher', moveToProject: 'Déplacer vers un projet', removeFromProject: 'Retirer du projet',
    exportMarkdown: 'Exporter en Markdown', exportJson: 'Exporter en JSON', deleteDiscussion: 'Supprimer cette discussion ?',
    deleteDiscussionText: 'La discussion « {title} » sera supprimée de ce navigateur.',
    exportAnswer: 'Exporter cette réponse', deleteQuestion: 'Supprimer la question et sa réponse',
    compacting: 'Compression de la discussion…',
    aiNotice: 'Gulliver est une IA et peut commettre des erreurs.',
    errModelNotFound: 'Aucun modèle ne sert cette fonction : activez-en un dans la fenêtre Modèles d\'Gulliver.',
    errContextLength: 'La question ne tient pas dans le contexte du modèle, même raccourcie.',
    errUnloaded: 'Le modèle a quitté le moteur pendant sa réponse : posez la question à nouveau.',
    errService: 'Le service Gulliver ne répond pas : il redémarre peut-être, réessayez dans un instant.',
    errOutOfMemory: 'La mémoire du Mac est trop pleine pour lire cette discussion : réessayez dans un moment, ou ouvrez une nouvelle discussion.',
    errStarting: 'Gulliver démarre : posez la question dans un instant.',
    memoryTab: 'Mémoire', memoryEnabled: 'Mémoriser les discussions', memoryText: 'Ce dont Gulliver se souvient',
    memoryIntro: 'Gulliver garde de courtes notes sur vous à partir de vos discussions, hors discussions privées, et les donne au modèle au début de chaque discussion. Elles restent courtes pour laisser le contexte aux questions.',
    memorySensitive: 'Retenir les informations sensibles',
    memorySensitiveHelp: 'Désactivé par défaut : le modèle écarte la santé, les finances, les opinions, les identifiants et ce qui concerne d\'autres personnes.',
    memoryEmpty: 'Rien pour l\'instant : les notes viennent des discussions.', memorySize_one: '{n} mot sur {max} au plus',
    memorySize_other: '{n} mots sur {max} au plus',
    memoryUpdated: 'mise à jour le {date}', memoryReset: 'Réinitialiser la mémoire',
    memoryLearned_one: 'Mémoire mise à jour : {n} nouvelle information vous concernant.',
    memoryLearned_other: 'Mémoire mise à jour : {n} nouvelles informations vous concernant.',
    memoryResetText: 'Gulliver oublie ses notes, et les discussions passées ne les alimentent plus. Les discussions elles-mêmes restent.',
    searchProjects: 'Rechercher dans les projets', searchDiscussions: 'Rechercher dans les discussions',
    searchMoreProjects: 'Rechercher parmi les {n} projets…', searchMoreDiscussions: 'Rechercher parmi les {n} discussions…',
    searchPlaceholder: 'Mots, même incomplets…', resultsCount_one: '{n} résultat', resultsCount_other: '{n} résultats',
    searchHint: 'La casse et les accents sont ignorés, et un mot peut être incomplet. Les titres passent en premier, puis le contenu.',
    found_title: 'Titre', found_question: 'Dans une question', found_answer: 'Dans une réponse',
    found_messages: 'Dans les messages', found_name: 'Nom', found_description: 'Description',
    found_instructions: 'Instructions', found_document: 'Dans le document « {name} »',
    found_discussion: 'Dans la discussion « {name} »',
    contextCompacted: 'Les échanges les plus anciens ont été résumés pour tenir dans le contexte du modèle.',
    deleteQuestionTitle: 'Supprimer cette question ?',
    deleteQuestionText: 'La question et sa réponse quittent la discussion, avec les documents joints à la question.',
    profileTitle: 'Choisir un profil',
    profileIntro: 'Un profil garde vos discussions, vos projets et vos documents dans le service, pour les retrouver depuis n\'importe quel navigateur. Choisissez-en un ou créez-en un.',
    profileNewLabel: 'Nouveau profil',
    profileNewPlaceholder: 'Un nom, par exemple le vôtre',
    profileCreate: 'Créer',
    profileNameTaken: 'Un profil porte déjà ce nom.',
    profileCreateFailed: 'La création du profil a échoué.',
    profileSwitch: 'Changer de profil',
    welcome: 'Bonjour{name}', welcomeSub: 'Votre assistant privé. Tout s\'exécute sur cet ordinateur, rien n\'en sort.',
    contextTrimmed: 'Les messages les plus anciens ont été écartés pour tenir dans le contexte du modèle.',
    noModel: 'Aucun modèle n\'est actif. Ouvrez Paramètres, onglet Modèles, pour en télécharger ou en activer un.',
    serviceDown: 'Le service Gulliver ne répond pas.', modelLoading: 'Chargement du modèle…',
    serviceStarting: 'Démarrage d\'Gulliver…',
    instructions: 'Instructions', instructionsHelp: 'Données au modèle au début de chaque discussion de ce projet.',
    knowledge: 'Connaissances', knowledgeHelp: 'Documents et images que le modèle lit dans les discussions de ce projet.',
    addFiles: 'Ajouter des fichiers', projectName: 'Nom', description: 'Description', color: 'Couleur',
    deleteProject: 'Supprimer le projet',
    deleteProjectText: 'Le projet « {name} » et ses documents seront supprimés ; ses discussions sont conservées hors projet.',
    projectDiscussions: 'Discussions du projet', startInProject: 'Nouvelle discussion dans ce projet',
    untitled: 'Nouvelle discussion', open: 'Ouvrir',
    general: 'Général', model: 'Génération', data: 'Données', theme: 'Thème', themeAuto: 'Système', themeLight: 'Clair',
    themeDark: 'Sombre', language: 'Langue', yourName: 'Votre nom',
    yourNameHelp: 'L\'assistant l\'utilise pour s\'adresser à vous.', defaultRole: 'Fonction par défaut',
    temperature: 'Température',
    temperatureHelp: 'Une valeur basse donne des réponses plus ciblées, une valeur haute des réponses plus ' +
      'variées. Automatique prend la valeur que conseillent les auteurs du modèle, ou une valeur usuelle s\'ils ' +
      'n\'en donnent pas.',
    topP: 'Échantillonnage par noyau (top-p)', maxTokens: 'Longueur maximale d\'une réponse (jetons)', maxTokensAuto: 'automatique',
    topPHelp: 'Chaque mot est choisi parmi les plus probables, qui réunissent ensemble cette part des chances. Une ' +
      'valeur basse donne des réponses plus prévisibles. Automatique prend la valeur que conseillent les auteurs ' +
      'du modèle, ou une valeur usuelle s\'ils n\'en donnent pas.',
    topK: 'Nombre de mots candidats (top-k)',
    topKHelp: 'Chaque mot est choisi parmi ce nombre de mots les plus probables. Un petit nombre donne des réponses ' +
      'plus régulières, et 1 prend toujours le mot le plus probable. 0 ne fixe aucune limite, et automatique prend ' +
      'la valeur que conseillent les auteurs du modèle, ou une valeur usuelle s\'ils n\'en donnent pas.',
    sendOnEnter: 'Envoyer avec Entrée, Maj+Entrée pour aller à la ligne', systemPrompt: 'Instructions personnelles',
    systemPromptHelp: 'Ajoutées à chaque discussion, par exemple votre fonction ou le style que vous préférez.',
    exportAll: 'Tout exporter', importAll: 'Importer', clearAll: 'Supprimer toutes les discussions et tous les projets',
    clearAllText: 'Toutes les discussions et tous les projets enregistrés dans ce navigateur seront supprimés, avec la mémoire, votre nom et les instructions globales.',
    storageUsage: 'Enregistrés dans ce navigateur : {discussions}, {projects}, {images} ({size}).',
    imported: '{discussions} et {projects} importés.',
    discussionsCount_one: '{n} discussion', discussionsCount_other: '{n} discussions', projectsCount_one: '{n} projet',
    projectsCount_other: '{n} projets', imagesCount_one: '{n} image', imagesCount_other: '{n} images',
    importFailed: 'Ce fichier n\'est pas un export Gulliver.',
    exportFailed: 'L\'export n\'a pas pu être écrit : {reason}', exportUser: 'Utilisateur',
    dbBlocked: 'Un onglet d\'une version précédente d\'Gulliver garde ouvertes les données de ce navigateur : ' +
      'fermez-le, puis rechargez cette page.',
    tokensCount_one: '{n} jeton', tokensCount_other: '{n} jetons',
    errTooManyImages: 'La requête contient plus d\'images que le service n\'en lit à la fois (16).',
    errImageFormat: 'Une image n\'est pas un fichier PNG ou JPEG, les formats que lit le service.',
    // Les échecs du relais vers un moteur extérieur, d'après leur code.
    errRelayRefused: 'Le moteur extérieur refuse la question : la clé, le crédit du compte ou ses limites (onglet Service, ' +
      '« Relais vers un moteur extérieur », bouton « Tester »).',
    errRelayFailed: 'Le moteur extérieur a échoué, ou sa réponse a été coupée.',
    errRelayUnreachable: 'Le moteur extérieur ne répond pas : vérifiez son adresse, le réseau ou le proxy.',
    errRelayOffline: 'Hors ligne : ce moteur extérieur n’est ni sur ce Mac ni sur le réseau de la maison.',
    errPseudonymization: 'Pseudalis ne répond pas : la question n’est pas partie, pour ne pas envoyer de données ' +
      'personnelles en clair.',
    errRelayUnavailable: 'Le relais n’est pas prêt : voir l’onglet Service.',
    errEngineBusy: 'Le modèle est occupé par d\'autres images : envoyez de nouveau la question dans un instant.',
    errBinary: 'La question ou un document contient des caractères illisibles (données binaires) : le service la refuse.',
    errBusy: 'Le service lit trop de grandes requêtes à la fois : envoyez de nouveau la question dans un instant.',
    errZipInvalid: 'le fichier est endommagé, ou n\'est pas le document qu\'indique son nom',
    errZipCompression: 'il utilise une méthode de compression que le navigateur ne lit pas',
    errXmlInvalid: 'son contenu est endommagé (XML non valide)',
    contextLabel: 'Contexte',
    contextUse: 'Contexte de la discussion : {n} jetons sur {total} ({p} %), le contexte du modèle, au-delà de la '
      + 'moitié duquel les échanges les plus anciens sont résumés',
    engine: 'Moteur', tokensPerSecond: '{n} jetons/s', readPerSecond: 'lecture {n} jetons/s',
    writePerSecond: 'écriture {n} jetons/s', version: 'Version', service: 'Service',
    memory: 'Mémoire', processor: 'Processeur', models: 'Modèles', usage: 'Utilisation sur 30 jours', requests: 'Requêtes',
    usageDay: '{date} : {generated}, {read}', tokensGenerated_one: '{n} jeton généré',
    tokensGenerated_other: '{n} jetons générés', tokensRead_one: '{n} jeton lu', tokensRead_other: '{n} jetons lus',
    usageGenerated: 'Jetons générés',
    usageRead: 'Jetons lus', usageChart: 'Jetons générés et lus par jour sur les 30 derniers jours',
    tokensIn: 'Jetons lus', tokensOut: 'Jetons écrits',
    gpu: 'GPU', gpuOn: 'sur le GPU, {size} de tampons', gpuChecking: 'GPU en cours de contrôle', gpuProcessor: 'sur le processeur',
    serviceTab: 'Service', modelsTab: 'Modèles', campaignsTab: 'Évaluation', accountsTab: 'Profils', gpuDisabled: 'Coupé (onglet Service)',
    fromDevice: 'Depuis cet appareil', macDocs: 'Documents du Mac', macDocsHelp: 'Votre bibliothèque sur le Mac : vos documents et les documents communs à tous les profils. Chaque question y cherche d\'elle-même. Tout fichier joint dans une discussion (sauf privée) y est aussi copié, dans vos documents.', macDocsEmpty: 'Aucun document pour l\'instant : envoie-en un, ou dépose des fichiers dans {folder}.', externalTortuetech: 'Référentiels de Tortue Tech', externalMails: 'Mails de Robby', externalArticles: 'Articles de Robby', externalLine: '{name} : {documents} documents, {passages} passages, à jour le {date}', externalFirst: '{name} : {passages} passages, première copie en cours', macDocsSharedBadge: 'commun', macDocsSharedChoice: 'Document commun', macDocsSharedHelp: 'Coché : le document va dans le dossier commun, que tous les profils voient et où leurs questions cherchent.', macDocsIndexed: 'indexé ({n} passages)', macDocsPending: 'indexation en cours', macDocsSkipped: 'sans texte à chercher', macDocsQuarantine: 'en quarantaine, pas encore cherché ({why})', macDocsApprovedSigns: 'validé malgré : {why}', macDocsSignHidden: 'texte invisible', macDocsSignInstructions: 'phrase qui demande d\'ignorer les consignes', macDocsSignMarkup: 'balises qui imitent la discussion', macDocsSharedReview: 'document commun d\'un autre profil, à valider par l\'administrateur', macDocsApprove: 'Valider le document', macDocsApproveText: '{name} : {why}. Validé, il sera cherché par les questions. Ne le validez que si vous connaissez sa provenance.', macDocsApproved: '{name} est validé : les questions y cherchent.', attachWarning: '{name} contient peut-être des consignes cachées pour le modèle ({why}) : il est lu comme une donnée, mais vérifiez sa provenance.', macDocsError: 'non indexé : {error}', macDocsScanned: 'PDF scanné, à joindre pour être lu', macDocsAdd: 'Joindre', macDocsSend: 'Envoyer vers le Mac', macDocsDelete: 'Supprimer', macDocsCopyFailed: '{name} n\'a pas pu être copié sur le Mac : {error}', macDocsSent: '{name} est sur le Mac.', gpuMissing: 'Indisponible',
    tooLarge: '{name} est trop volumineux ({size}) ; la limite est de {limit}.', unsupported: '{name} : ce format ne peut pas être lu.',
    imageTooLarge: 'L\'image {name} est trop volumineuse ({size}) ; la limite d\'une image est de {limit}.',
    tooLargeContent: '{name} ne peut pas être lu : son contenu est trop volumineux une fois décompressé.',
    input_text: 'texte', input_image: 'images', input_audio: 'son', input_video: 'vidéo',
    inputRefused: '{name} : le modèle de cette fonction ({model}) ne lit que : {inputs} ; ce fichier ne peut pas être joint.',
    attachInputs: 'Joindre des fichiers (le modèle lit : {inputs})',
    readFailed: '{name} n\'a pas pu être lu : {error}', generatedFile: 'Fichier créé par l\'agent', download: 'Télécharger',
    indexing: 'Indexation…', indexingProgress: 'Indexation… {p} %', indexed_one: '{n} passage',
    indexed_other: '{n} passages', indexedWords_one: '{n} passage (par mots)', indexedWords_other: '{n} passages (par mots)',
    tokensEstimate_one: '≈ {n} jeton', tokensEstimate_other: '≈ {n} jetons',
    knowledgeWhole: 'Environ {tokens}, {p} % du contexte du modèle : les documents sont lus en entier dans chaque discussion.',
    knowledgeSearch: 'Environ {tokens}, {p} % du contexte du modèle : les passages les plus proches de chaque question l\'accompagnent.',
    knowledgeNoVectors: 'Aucun modèle d\'embeddings n\'est actif : la recherche porte sur les mots des documents.',
    legacyFormat: '{name} : ce format Office est antérieur à 2007 ; enregistrez-le en .docx, .xlsx ou .pptx.',
    pdfImagesTitle: 'PDF sans texte',
    pdfImagesText: '{name} ne contient que des images, comme des pages numérisées. Son texte ne peut pas être lu ' +
      'sans reconnaissance optique de caractères (OCR), qu\'Gulliver n\'effectue pas. Le fichier n\'a pas été ajouté.',
    pdfPagesWithoutText_one: '{name} a été ajouté, mais une de ses {total} pages n\'a pas de texte lisible, car elle ' +
      'ne contient que des images.',
    pdfPagesWithoutText_other: '{name} a été ajouté, mais {n} de ses {total} pages n\'ont pas de texte lisible, car ' +
      'elles ne contiennent que des images.',
    pdfPassword: '{name} est protégé (mot de passe d\'ouverture, ou protection contre la copie et l\'impression). ' +
      'Gulliver ne lit pas les PDF protégés : retirez la protection depuis Aperçu (Fichier → Exporter au format PDF, ' +
      'sans chiffrement), puis joignez de nouveau le fichier.',
    pdfInvalid: '{name} n\'est pas un fichier PDF valide, ou il est endommagé.',
    searchedDocument: 'consulté par recherche', removeAttachment: 'Retirer ce document',
    indexingDocument: 'Indexation de {name} pour la recherche…',
    notAddedImages_one: 'Non ajoutée : {names}.', notAddedImages_other: 'Non ajoutées : {names}.',
    imagesNotAdded: '{notAdded} Le contexte d\'une discussion contient au plus {max} images ; places restantes dans ' +
      'celle-ci : {left}. Les images des échanges les plus anciens quittent le contexte une fois que la discussion ' +
      'les résume, ce qui libère leurs places.',
    projectImagesNotAdded: '{notAdded} Un projet contient au plus {max} images ; places restantes dans celui-ci : ' +
      '{left}.',
    notAddedItems_one: 'Non ajouté : {names}.', notAddedItems_other: '{n} non ajoutés : {names}.',
    notAddedItemsAmong: '{n} non ajoutés, dont {names}.',
    projectItemsNotAdded: '{notAdded} Les connaissances d\'un projet contiennent au plus {max} éléments, ' +
      'documents et images ; places restantes dans celui-ci : {left}.',
    projectItemsCount: 'Éléments des connaissances : {n} sur {max} au plus',
    projectItemsFull: 'Les connaissances de ce projet ont atteint leur limite de {max} éléments : supprimez-en ' +
      'pour en ajouter d\'autres.',
    replayImagesFull: 'Images de cette question : {n} ; places restantes dans le contexte de cette discussion : ' +
      '{left} sur {max}. Les images des échanges les plus anciens quittent le contexte une fois que la discussion ' +
      'les résume.',
    imagePlaces: 'places d\'images restantes dans le contexte : {left} sur {max}',
    imageCountTitle: 'Images dans le contexte de cette discussion, celles en attente d\'envoi comprises : {n} sur ' +
      '{max} au plus',
    imageOpen: 'Ouvrir l\'image {name}', removeImage: 'Retirer cette image', previousImage: 'Image précédente',
    nextImage: 'Image suivante',
    imageOutside: 'Hors du contexte : cet échange a été résumé ou écarté, et le modèle ne reçoit plus cette image.',
    imageMissing: 'Cette image n\'est pas disponible dans ce navigateur.',
    imageUnreadable: 'Ce navigateur ne peut pas lire {name} comme une image. Enregistrez-la en PNG ou en JPEG, ' +
      'puis joignez-la de nouveau.',
    imagesNamed: 'Le modèle de cette fonction ({model}) ne lit que du texte : il reçoit les images de cette ' +
      'discussion sous la forme de leurs noms.',
    pastedImage: 'Image collée {date}',
    projectImages: 'Images', projectImagesCount: 'Images du projet : {n} sur {max} au plus',
    knowledgeImagesHelp: 'Le modèle livré avec Gulliver décrit chaque image dans la langue de l\'interface : le type ' +
      'd\'image, son texte visible, ses éléments et ses données. La description rejoint la recherche du projet, et ' +
      'un modèle qui lit les images reçoit aussi l\'image quand une question trouve sa description.',
    imageDescribing: 'Description en cours…', imageDescribed: 'Description prête',
    imageDescriptionFailed: 'Échec de la description',
    imageDescriptionFailedHint: 'Le modèle n\'a pas pu décrire cette image : son nom tient lieu de description ' +
      'jusqu\'à une nouvelle tentative, faite dès que le modèle est disponible ou avec le bouton Réessayer.',
    found_image: 'Dans l\'image « {name} »',
    scanOffer: '{name} ne contient que des images, comme des pages numérisées, et le modèle de cette fonction lit ' +
      'les images : ses pages peuvent être jointes comme images. Pages : {pages} ; places d\'images restantes dans ' +
      'le contexte de cette discussion : {left}.',
    scanFirstPages_one: 'Seule la page 1 est jointe.',
    scanFirstPages_other: 'Les pages jointes vont de la page 1 à la page {n}.',
    scanAttach: 'Joindre les pages comme images',
    scanNoRoom: '{name} ne contient que des images, comme des pages numérisées. Ses pages pourraient être jointes ' +
      'comme images, mais le contexte de cette discussion n\'a plus de place d\'image ({max} au plus). Les images ' +
      'des échanges les plus anciens quittent le contexte une fois que la discussion les résume.',
    scanPageName: '{name}, page {n}', scanRendering: 'Rendu des pages de {name}…',
    agentLimit: 'L\'agent s\'est arrêté après {n} étapes.',
    agentRepeats: 'L\'agent répétait ses appels : ses outils ont été arrêtés pour qu\'il réponde avec les résultats obtenus.',
    agentSearchLimit: 'L\'agent a atteint ses {n} recherches : ses outils ont été arrêtés pour qu\'il réponde avec les résultats obtenus.',
    aboutText: 'Gulliver Community Edition exécute des modèles de langage localement, sur le processeur et le processeur graphique de ce Mac, en reposant sur la bibliothèque open source Dlib-Transformer-extensions.',
    createdBy: 'Créé par {author}', changelog: 'Notes de version', home: 'Accueil : nouvelle discussion, saisie effacée', forkedBy: 'Fork pour macOS (Apple Silicon), modifié par papy cyber', forkShort: 'fork macOS',
    thirdParty: 'Composants tiers', apiDocs: 'Documentation de l\'interface', close: 'Fermer', confirm: 'Confirmer',
    licensesTitle: 'Composants et licences',
    licensesIntro: 'Gulliver fonctionne sans réseau : les bibliothèques, les programmes et les modèles sur lesquels ' +
      'il repose sont installés avec lui. Les voici, avec leurs versions et leurs licences.',
    licensesWeb: 'Application web',
    licensesWebHelp: 'Les bibliothèques de cette interface, servies par le service local.',
    licensesPrograms: 'Programmes et moteurs',
    licensesProgramsHelp: 'Les composants du service et les environnements d\'exécution des moteurs, tels que ' +
      'l\'installation les fournit.',
    licensesProgramsNone: 'Les textes des licences des programmes et des moteurs sont fournis avec l\'installation. ' +
      'Cette copie d\'Gulliver n\'en contient pas, comme une version de développement.',
    licensesModels: 'Modèles',
    licensesModelsHelp: 'Chaque modèle est distribué sous la licence de son éditeur, telle que l\'indique son entrée ' +
      'du catalogue.',
    licensesModelsNone: 'Aucun modèle n\'est installé.', licenseComponent: 'Composant', licenseVersion: 'Version',
    licenseRole: 'Rôle', licenseName: 'Licence', licenseModel: 'Modèle', licensePublisher: 'Éditeur',
    licenseFunctions: 'Fonctions', licenseShow: 'Texte de la licence', licenseLoading: 'Chargement…',
    licenseReadFailed: 'Le texte de la licence n\'a pas pu être lu.', licenseSource: 'Source',
    licenseNotStated: 'Non indiquée : voir la source du fichier', licensePublicDomain: 'Domaine public',
    component_marked: 'Met en forme les documents du carnet (les réponses le sont par le service)',
    component_dompurify: 'Retire des documents du carnet le HTML qui pourrait exécuter du code',
    component_highlight: 'Donne les couleurs du code des réponses (thèmes GitHub, clair et sombre)',
    component_swagger: 'Affiche la documentation interactive de l\'interface',
    program_gulliver: 'Le service et cette interface',
    program_dlib: 'Moteur d\'inférence et bibliothèque des modèles',
    program_httplib: 'Serveur web local et téléchargements',
    program_sqlite: 'Base de données du service',
    program_runtime: 'Environnement d\'exécution d\'un moteur',
    errorPrefix: 'Erreur : {message}', retry: 'Réessayer', cancelled: 'Interrompu.', emptyAnswer: '(aucune réponse)',
    newProjectDiscussion: 'Nouvelle discussion dans {name}',
    moveTo: 'Déplacer vers', none: 'Aucun', searchIn: 'Rechercher dans les discussions'
};

// Gardé comme fonction sans effet (l'interface est en français quoi qu'il arrive) pour que les
// appelants du fork n'aient rien à changer.  L'attribut lang de la page est fixé une fois.
document.documentElement.lang = 'fr';
export function setLanguage() {}
export function language() { return 'fr'; }

// Le texte s avec la valeur de chaque variable de vars à la place de son nom entre accolades.
function fillIn(s, vars) {
    if (vars) for (const k of Object.keys(vars)) s = s.split('{' + k + '}').join(String(vars[k]));
    return s;
}
export function t(key, vars) {
    return fillIn(texts[key] || key, vars);
}

// Les règles de pluriel du français, créées à la première utilisation.
let pluralRules = null;

/*
    Le texte de key qui s'accorde avec le nombre n, ses variables remplies comme t les remplit, n comme {n} sauf
    si vars donne {n} lui-même, mis en forme par exemple.  Le texte est la variante de key pour la catégorie de
    pluriel de n en français (Intl.PluralRules) : key_one, key_other, puis key lui-même si aucune variante n'y est.
*/
export function tn(key, n, vars) {
    if (!pluralRules) pluralRules = new Intl.PluralRules('fr');
    const category = pluralRules.select(Number(n));
    for (const k of [key + '_' + category, key + '_other', key]) {
        if (texts[k]) return fillIn(texts[k], Object.assign({ n }, vars));
    }
    return key;
}
