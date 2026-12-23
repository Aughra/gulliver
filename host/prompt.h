// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_PROMPT_H_
#define GULLIVER_HOST_PROMPT_H_

/*
    Le prompt d'une discussion, assemblé par le service (morceau 9 de docs/inventaire-javascript.md), à
    l'identique de la page qui le fait (web/js/context.js) :
      - estimate_tokens : les tokens d'un texte estimés d'après ses caractères, le budget de la page ;
      - whole_tokens : les tokens des documents qu'un modèle lit en entier ;
      - knowledge_mode : « none », « whole » ou « search », selon que les documents du projet tiennent ;
      - day_text : un jour avec son nom en anglais (« 2026-12-10 (Thursday) ») ;
      - system_prompt : le message système, celui qui ne change pas d'une question à la suivante.
    Les textes des consignes sont ceux de la page, mot pour mot : un espace de différence change le prompt,
    et test_prompt les compare aux fichiers de la page quand on lui donne son dossier.
    Les longueurs se comptent comme en JavaScript, en unités UTF-16 (voir titles.h) ; as_data et as_attr,
    dont le message système se sert, sont dans spotlight.h.
*/

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "../common/json.h"

namespace gulliver
{
    /*
        Les tokens d'un texte, estimés d'après ses caractères, comme la page les compte : 3,6 caractères par
        token dans les alphabets latins (tout ce qui est sous U+0370), trois tokens pour quatre caractères
        pour les kana, les idéogrammes et le hangul (U+3040–U+30FF, U+3400–U+9FFF, U+AC00–U+D7AF,
        U+F900–U+FAFF), et 2,2 caractères par token pour les autres écritures.  Un caractère hors du plan de
        base (un emoji) compte pour **deux** caractères latins, comme la paire de substituts que voit
        JavaScript.  C'est un budget, non un compte : la route /gulliver/v1/count, elle, passe par le
        tokenizer du modèle.
    */
    long estimate_tokens(const std::string& text);

    // Les capacités d'un modèle dont le prompt a besoin : son contexte de travail et sa vitesse de lecture.
    struct prompt_caps
    {
        long working = 8192;
        double read = 128;
    };

    // Les tokens des documents qu'un modèle aux capacités caps lit en entier, dans leur part et leur temps.
    double whole_tokens(const prompt_caps& caps, double share, double seconds);

    /*
        Comment les documents d'un projet arrivent au modèle : « none » sans document, « search » quand la
        discussion le demande (knowledgeSearch) ou qu'ils ne tiennent pas dans leur part du contexte, et
        « whole » quand ils y tiennent.  project et conversation sont les objets de la page.
    */
    std::string knowledge_mode(const json& project, const prompt_caps& caps, const json& conversation);

    // Un jour « AAAA-MM-JJ » suivi de son nom en anglais ; le texte tel quel s'il n'a pas cette forme.
    std::string day_text(const std::string& day);

    // Les consignes du message système : le contenu des documents, les outils de l'agent, la citation du web.
    extern const char* const data_rule;
    extern const char* const agent_instructions;
    extern const char* const citation_instructions;
    // Les consignes des outils web, avec ou sans recherche (instructions de web/js/web.js).
    std::string web_instructions(bool search);

    /*
        Ce que le message système prend de la page et que le service ne déduit pas : les réglages
        (userName, systemPrompt, memoryEnabled) et le jeu d'outils de la question.  Le **jour** est
        toujours une entrée, jamais celui de la machine : la page peut tourner dans un autre fuseau que le
        Mac.
    */
    struct prompt_tools
    {
        bool agent = false, web = false, search = false;
    };

    /*
        Le message système d'une discussion : le projet et ses documents d'abord, que les discussions du
        projet partagent, puis le jour où elle a commencé, la règle des contenus donnés au modèle (R34 du
        guide ANSSI-PA-119), le nom de l'utilisateur, la consigne de l'humain, la mémoire telle qu'elle
        était alors, et les consignes des outils pour finir.  Les parties sont jointes par une ligne vide.
        today est le jour à écrire quand la discussion n'en porte pas (le « c.day || today() » de la page) :
        c'est une entrée, pour que le service ne lise pas l'horloge du Mac à la place de celle du navigateur.
        conversation, project et settings sont les objets de la page (project nul ou vide quand la
        discussion n'a pas de projet, ou que son projet a été supprimé).  set porte les outils de la
        question ; quand il est nul (la dernière étape d'une réponse dont les outils se sont arrêtés),
        stopped garde les règles de citation si les étapes d'avant avaient le web.
    */
    std::string system_prompt(const json& conversation, const json& project, const json& settings,
        const prompt_caps& caps, const prompt_tools* set, const prompt_tools* stopped,
        const std::string& today);

    /*
        Les images que porte une requête (media de la page).  read dit que le modèle les lit.  urls donne
        l'URL de données d'une image par son identifiant ; une clé absente est le « null » de la page, et
        l'image reçoit alors son nom.  placeholders est la variante des estimations (estimateMedia de
        web/js/context.js) : **toute** image rend une URL vide, qui n'est pas nulle, si bien que l'image
        compte sans porter ses données.
    */
    struct prompt_media
    {
        bool read = false;
        bool placeholders = false;
        std::map<std::string, std::string> urls;
    };

    /*
        Les raccourcissements que l'ajustement décide (cuts de web/js/generation.js, fitContext).  La page
        les tient dans une Map dont les clés sont tantôt des chaînes (une pièce jointe, une question),
        tantôt **des objets** (une étape, un appel d'outil) ; un objet ne traverse pas le JSON en gardant
        son identité, et ces deux-là sont donc désignés par leur position dans la discussion, **comptée
        depuis son premier message**, non depuis contextStart : l'ajustement essaie plusieurs débuts avec
        les mêmes coupes, et une position relative désignerait alors une autre étape à chaque essai, là où
        la page suit l'objet lui-même.
          - texts : par identifiant, les clés que la page a déjà en chaînes (a.id et m.id) ;
          - results : le résultat d'un appel, qui garde son début, par « message/étape/appel » ;
          - no_reasoning : les étapes qui perdent leur raisonnement, par « message/étape » (la page n'y met
            jamais qu'une longueur nulle : shortenOldest enlève un raisonnement en entier) ;
          - summary : la longueur gardée du résumé, -1 pour aucune coupe (le null de la page) ;
          - steps : les étapes les plus anciennes omises de la réponse en cours d'écriture.
        Un objet vide (aucune coupe) est le cas le plus fréquent : l'ajustement commence par là.
    */
    struct context_cuts
    {
        std::map<std::string, long> texts;
        std::map<std::string, long> results;
        std::set<std::string> no_reasoning;
        long summary = -1;
        long steps = 0;
    };

    // La clé de position d'une étape (« message/étape ») et d'un appel d'outil (« message/étape/appel »).
    std::string step_key(long message, long step);
    std::string call_key(long message, long step, long call);

    /*
        Le texte d'une question pour le modèle (userContent de web/js/context.js) : le jour où elle a été
        posée quand elle en porte un, ses documents joints (annoncés seulement quand ils sont trop longs
        pour être lus en entier), ses extraits, puis son texte.  cuts raccourcit les textes par leur fin,
        par leur identifiant : une question et ses pièces jointes en ont un, et aucune position n'entre ici.
    */
    std::string user_content(const json& message, const context_cuts* cuts);

    /*
        Les messages d'une requête (apiMessages de web/js/context.js), la liste exacte que reçoit le
        moteur : le message système, puis les échanges depuis contextStart, le résumé de ceux qui sont
        partis en tête de la première question qui reste.  Les images d'une question passent avant son
        texte, les dix plus récentes de la discussion, parmi elles les images du projet trouvées pour
        chaque question ; un modèle qui ne lit pas les images, et une image que le navigateur n'a pas,
        reçoivent leurs noms.  L'ordre des clés de chaque message est celui de la page, parce que c'est
        l'ordre que le moteur reçoit.
    */
    /*
        Une image d'une requête, telle que l'ajustement la pèse : l'objet que la page retrouve par
        imageParts, la table qui relie une partie d'image à son image (web/js/context.js).
    */
    struct prompt_image
    {
        std::string id;
        long width = 0;
        long height = 0;
    };

    /*
        Les images d'une requête par leur position « message/partie » dans la liste qu'api_messages rend,
        la place de la WeakMap de la page, qui ne traverse pas le JSON.  Les index sont ceux de la liste
        rendue, message système compris, parce que c'est cette liste que l'ajustement pèse.
    */
    using prompt_image_map = std::map<std::string, prompt_image>;

    json api_messages(const json& conversation, const std::string& system, const context_cuts* cuts,
        const prompt_media& media, prompt_image_map* images = nullptr);

    // La part de la place laissée aux échanges qu'une discussion garde après une coupe (keptShare).
    constexpr double kept_share = 0.3;

    /*
        Les tokens d'une image, tels que le service les a mesurés (measured, par identifiant), sinon
        d'après sa taille : un token par carré de 32 sur 32 pixels, et deux de plus (imageTokens de
        web/js/context.js).  Une image sans taille connue compte pour 512 sur 512.
    */
    long image_tokens(const prompt_image& image, const std::map<std::string, long>& measured);

    // Le poids d'une liste de messages : les caractères de ses textes, les tokens de ses images.
    struct prompt_weight
    {
        double chars = 0;
        double tokens = 0;
    };

    /*
        Le poids d'une liste de messages pour les estimations de l'ajustement (weigh de
        web/js/context.js) : les caractères de ses textes comptés comme JavaScript compte
        JSON.stringify(message).length, et les tokens de ses images.  images dit, par position, laquelle
        des parties porte une image ; sans elle, toutes les parties comptent comme du texte.
    */
    prompt_weight weigh(const json& list, const prompt_image_map* images,
        const std::map<std::string, long>& measured);

    /*
        Les tokens par caractère de texte, déduits d'une liste pesée à w et mesurée à tokens : ce que les
        images prennent est retiré d'abord, sans dépasser neuf dixièmes du compte, et l'échelle ne descend
        pas sous 0,02 (tokenEstimate de web/js/context.js).
    */
    double token_scale(const prompt_weight& w, double tokens);

    // Les tokens estimés d'une liste pesée à w, à cette échelle (le « of » de tokenEstimate).
    double estimated_tokens(const prompt_weight& w, double scale);

    // Les tokens qu'une discussion garde une fois ses plus anciens échanges partis (keptTokens).
    double kept_tokens(double fixed, double room);

    /*
        Le début d'une discussion qui ramène sa requête à target tokens au plus (nextStart de
        web/js/generation.js) : la première question après le début actuel pour laquelle elle tient, la
        dernière question qui reçoit une réponse au plus ; -1 quand aucune question ne peut partir.
        tokens_at donne les tokens estimés de la requête construite avec un début donné : c'est
        l'appelant qui l'assemble et qui l'estime, comme la page passe build et estimate.
    */
    long next_start(const json& conversation, const std::function<double(long start)>& tokens_at,
        double target);

    /*
        Raccourcit les textes les plus anciens de la discussion pour lui faire rendre excess caractères
        (shortenOldest de web/js/generation.js), dans cet ordre : le résumé et les échanges d'avant la
        dernière question, les raisonnements de la réponse en cours, les résultats de ses outils, le texte
        de la dernière question, puis les résultats de sa dernière étape.  Un texte garde 200 caractères
        au moins et un raisonnement part en entier ; quand les textes d'avant la question n'ont plus rien
        à donner, les étapes les plus anciennes de la réponse partent (cuts.steps).  Les coupes
        s'ajoutent à celles que cuts porte déjà : appelée deux fois, la fonction reprend où elle s'était
        arrêtée.  Rend faux quand il ne reste rien à retirer.
    */
    bool shorten_oldest(const json& conversation, context_cuts& cuts, long excess);

    /*
        La longueur du texte que JSON.stringify(value) donnerait, en unités UTF-16, sans l'écrire : c'est
        par elle que l'ajustement pèse un message (le JSON.stringify(m).length de weigh, web/js/context.js).
        json::dump() ne peut pas la rendre, pour deux raisons mesurées : elle compte des **octets UTF-8**
        (« accents éàü et 日本語 😀 » dans un message fait 49 unités et 60 octets), et elle échappe U+007F en
        « \u007f » là où JavaScript le garde tel quel.  Le détail du compte, par point de code d'une chaîne :
        2 pour les guillemets, 2 pour un guillemet, un antislash ou l'un des cinq échappements courts
        (\b \f \n \r \t), 6 pour les autres caractères sous U+0020, 2 pour un caractère hors du plan de
        base (sa paire de substituts), 1 sinon.
        Limite assumée : un **nombre** est compté par l'écriture de json::dump, qui peut différer de celle
        de JavaScript.  Les messages d'api_messages n'en portent aucun — tout y est chaîne, objet ou tableau.
    */

    /*
        L'ajustement d'une requête à la place du modèle (fitContext de web/js/generation.js), réduit à ce
        qui est du calcul : construire la liste, la peser, en déduire l'échelle, et raccourcir les textes
        les plus anciens jusqu'à ce qu'elle tienne.

        Ce que cette fonction ne fait **pas**, et qui reste à son appelant : écrire un résumé (c'est une
        requête au modèle), déplacer le début de la discussion dans la base, réindexer les documents qui
        en sortent, attendre une compression lancée ailleurs, annuler, afficher.  Quand plus aucune coupe
        de texte ne suffit mais qu'un début plus tardif rendrait la place, elle ne compresse pas : elle
        rend ce début dans next_start et s'arrête là, à l'appelant de décider et de la rappeler.
    */

    /*
        Les coupes, les images et les mesures telles qu'elles traversent le JSON (la route de l'ajustement
        et les cas du test les lisent ainsi, pour que les deux côtés lisent le même) :
          - cuts : {texts: {id: longueur}, results: {clé: longueur}, no_reasoning: [clé], summary, steps} ;
          - media : {read, placeholders, urls: {id: url}} ;
          - measured : {id: tokens}.
        cuts_from_json rend faux quand la valeur n'est pas un objet (aucune coupe), et laisse alors les
        coupes telles quelles.
    */
    bool cuts_from_json(const json& value, context_cuts& out);
    json cuts_to_json(const context_cuts& cuts);
    prompt_media media_from_json(const json& value);
    std::map<std::string, long> measured_from_json(const json& value);

    struct fit_request
    {
        json conversation;                      // la discussion, avec les étapes déjà faites de la réponse en cours
        std::string system;                     // le message système, déjà calculé par l'appelant
        prompt_media media;                     // les images telles que le modèle les reçoit
        std::map<std::string, long> measured;   // les tokens des images que le service a déjà mesurées
        long reserve = 0;                       // la place laissée à la réponse
        context_cuts kept;                      // les coupes des étapes précédentes, à reprendre
        double spare = 0;                       // la part de place libérée en plus aux étapes de l'agent (0 ou 0,25)
        bool probe = false;                     // ne faire que le premier compte : rendre la main si la liste ne tient pas
    };

    struct fit_result
    {
        json messages;              // la liste ajustée, message système compris
        double tokens = 0;          // ses tokens, tels que le compteur les a comptés
        long context = 0;           // la place du modèle ; 0 quand le compteur n'a pas répondu
        context_cuts cuts;          // les coupes appliquées, à repasser à l'appel suivant
        bool trimmed = false;       // des textes ont été raccourcis
        bool overflow = false;      // plus rien à retirer, et la liste ne tient toujours pas
        long next_start = -1;       // le début que l'appelant devrait prendre ; -1 : rien à faire de ce côté
        bool fits = false;          // la liste rendue tient dans la place des messages
        double scale = 0;           // les tokens par caractère déduits du compte, quand il a fallu l'estimer ; 0 sinon
    };

    /*
        count(liste) rend les tokens et la place du modèle, comme /gulliver/v1/count : un objet avec
        « tokens » (nombre) et « context » (nombre) ; tout autre réponse arrête l'ajustement, qui rend
        alors la liste telle quelle avec context à 0, comme la page le fait.  Le compteur est un paramètre
        pour que la fonction se vérifie sans moteur ni modèle.
        Au plus douze essais, comme la page.
    */
    fit_result fit_context(const fit_request& request, const std::function<json(const json& list)>& count);

    /*
        Le message système d'une requête de la page (9.33.0).  Un texte est rendu tel quel : c'est ce qu'envoie une
        page plus ancienne, encore déployée.  Un objet {project, settings, caps: {working, read}, tools, stopped,
        today} est composé ici par system_prompt ; tools et stopped sont {agent, web, search}, ou nuls.  Une
        capacité absente ou nulle prend sa valeur par défaut, comme dans la page (8 192 tokens, 128 par seconde).
    */
    std::string system_from_json(const json& value, const json& conversation);

    // La part de la place laissée aux échanges qui fait compresser les plus anciens en arrière-plan.
    constexpr double compact_share = 0.5;

    struct context_request
    {
        json conversation;
        std::string system;
        bool reads = false;                     // le modèle lit les images : elles comptent par leurs tokens
        std::map<std::string, long> measured;   // les tokens des images déjà mesurées
        long reserve = 0;                       // la place laissée à la réponse
        bool compaction = false;                // dire aussi où couper la discussion (un compte de plus)
    };

    struct context_result
    {
        json messages;                  // la liste de la requête, les images par leur nom
        std::vector<double> weights;    // les tokens estimés de chaque message de cette liste
        double tokens = 0;              // ses tokens comptés ; 0 quand le compteur n'a pas répondu
        double estimated = 0;           // les tokens de la requête, images comprises
        long context = 0;               // le contexte du modèle ; 0 quand il est inconnu
        double room = 0;                // la place des messages, réserve de la réponse retirée
        double scale = 0;               // les tokens par caractère de ses textes
        long next_start = -1;           // le début à prendre en compressant ; -1 : rien à compresser
    };

    /*
        Ce qu'une discussion occupe dans le contexte de son modèle (9.33.0), pour la ligne de contexte, l'aperçu et
        la compression en arrière-plan de la page.  Le compteur, celui de fit_context, ne reçoit que du texte ; les
        images s'ajoutent par leurs tokens.  Avec compaction, next_start dit quels échanges résumer quand ils
        prennent compact_share de leur place : ceux qui ramènent la discussion à kept_tokens.
    */
    context_result measure_context(const context_request& request,
        const std::function<json(const json& list)>& count);

    /*
        La réponse de POST /gulliver/v1/profile/context : le corps {conversation, system, images, measured, reserve,
        compaction} lu, mesuré, et rendu en {messages, weights, tokens, estimated, context, room, scale, next_start}.
    */
    json context_reply(const json& body, const std::function<json(const json& list)>& count);

    size_t js_json_length(const json& value);
}

#endif  // GULLIVER_HOST_PROMPT_H_
