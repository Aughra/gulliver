// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    L'élève de l'atelier (fork pour macOS, 2026-12-04, étape 2 de « instruire l'apprenti ») : affine un petit modèle
    dense de la famille llama / granite sur les leçons écrites par son maître (atelier_maitre), pour qu'il devine plus
    souvent le token que le maître choisirait.

        atelier_eleve verifier                                    # passe arrière contre différences finies
        atelier_eleve comparer apprenti.gguf lecons.bin           # passe avant contre le moteur de Gulliver
        atelier_eleve gemm     apprenti.gguf [essais=5]           # Accelerate contre le GPU, formes de l'entraîneur
        atelier_eleve mesurer  apprenti.gguf lecons.bin           # perte et accord sur les leçons de validation
        atelier_eleve instruire apprenti.gguf lecons.bin sortie.gguf [epoques=2] [pas=5e-5] [lot=16] [lambda=0]

    Le modèle est calculé en nombres pleins (float), ses poids développés depuis le GGUF ; les produits de matrices
    passent par Accelerate (BLAS).  La perte est l'entropie croisée sur les tokens de la réponse du maître seulement :
    l'apprenti n'écrit jamais le prompt.  Avec lambda > 0 (chantier X1), la cible n'est plus le seul token choisi
    par le maître mais sa distribution, les k tokens qu'il garde et leurs probabilités, écrits dans les leçons par
    « atelier_maitre distributions » : q = (1 - lambda) · token choisi + lambda · distribution renormalisée.  La
    perte de validation reste l'entropie croisée contre le token choisi, pour rester comparable d'un élève à l'autre.  L'accord est la part des positions où le token le plus probable de l'élève
    est celui du maître, ce qu'une étape du moteur garde.  Une leçon sur vingt sert à la validation, jamais à
    l'entraînement.  L'optimiseur est AdamW (pas qui monte sur 30 pas puis descend en cosinus jusqu'au dixième,
    norme des gradients bornée à 1).  sortie.gguf est une copie du fichier de l'apprenti où chaque tenseur est réécrit
    à sa place, dans son format (Q8_0, F16 ou F32) : mêmes métadonnées, même vocabulaire.

    Modèles acceptés : architectures llama, mistral et granite (multiplicateurs de granite compris), denses, sans
    biais, sans normes de q et k, rotation des positions sans YaRN.  C'est le cas de Granite 4.0 350M et 1B.
*/

#define ACCELERATE_NEW_LAPACK
#include <Accelerate/Accelerate.h>
#include <dispatch/dispatch.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <random>
#include <set>
#include <source_location>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "../engine/cpu_runtime.h"
#include "../engine/metal_device.h"
#include "../engine/model_config.h"
#include "../engine/model_file.h"
#include "../engine/qkernels.h"
#include "../engine/thread_pool.h"
#include "lecons.h"
#include "lora.h"
#include "meilleur.h"
#include "reecrire.h"
#include "tampon.h"

using namespace gulliver;

namespace
{
    using clock_type = std::chrono::steady_clock;

    // ------------------------------------------------------------------------------------------------------------
    // Petits outils de calcul, en float ou en double.

    /*
        Le relevé des produits de matrices (chantier X9, étape 0 : savoir où va le temps avant d'écrire du Metal).
        Chaque appel de mm s'étiquette tout seul par sa ligne, grâce au paramètre std::source_location que le
        compilateur remplit : les trente sites d'appel n'ont pas une ligne à changer.  Éteint (ATELIER_PROFIL non
        mis à 1), le relevé ne coûte qu'un test de booléen, et l'horloge n'est pas même lue.  Les compteurs sont
        atomiques : les produits par tête d'attention sont appelés depuis plusieurs fils (pour(H, …)).
    */
    const bool profil_mm = []() { const char* e = std::getenv("ATELIER_PROFIL"); return e && *e == '1'; }();

    /*
        Le pipeline des leçons (chantier X9, étape 11).  Le pas 0 a mesuré que le GPU ne calcule que 54,6 % du
        temps et que le processeur en attend 40,4 % : les deux calculateurs se relaient au lieu de travailler
        ensemble.  Les 16 leçons d'un lot étant **mathématiquement indépendantes** — elles lisent les mêmes poids,
        que rien ne modifie avant la fin du lot —, la passe avant de la suivante peut tourner pendant la passe
        arrière de la courante.  Elle le peut **sans toucher à la justesse** : la passe avant n'écrit rien dans
        l'accumulateur de gradients, de sorte que les seize contributions s'y ajoutent toujours dans l'ordre des
        leçons.  ATELIER_PIPELINE=0 revient à l'enchaînement séquentiel, dans le même binaire.
    */
    const bool pipeline = []() {
        const char* e = std::getenv("ATELIER_PIPELINE");
        return !(e && *e == '0');
    }();

    /*
        Les produits de l'attention sur le GPU (chantier X9, pas 1 à 3).  **Éteint par défaut, et c'est une mesure
        qui le décide** ; trois relevés l'ont établi, et le dernier clôt la voie.

        **La mesure du pas entier** (douze relevés alternés, trois tours, quatre configurations, 2026-12-09) :
        avec le pipeline des leçons — la configuration réelle —, le pas passe de **7,876 à 8,022 s**, soit 1 531 à
        1 504 tokens/s : le GPU **perd 1,8 %**.  Sans pipeline il gagnerait 3 % (11,881 → 11,517 s), mais cette
        configuration n'est pas celle du programme.  La région de l'aller, elle, passe de 1,076 à 2,074 s avec le
        pipeline (×1,93) et de 0,983 à 1,498 s sans (×1,52) : le second fil **double** l'attente des scores
        (0,793 s contre 0,366 s), et c'est la seconde cause, réelle mais minoritaire.

        **La première cause, chiffrée par le banc réparé** (`atelier_eleve gemm`, lots à la disposition du code) :
        à T = 400, le chemin du code fait **306 GF/s** sur les scores et **312** sur la sortie, contre 1 219 et
        1 431 au processeur — **×0,25 et ×0,22**.  Un lot unique de seize têtes donnerait 565 et 1 402 GF/s, soit
        1,8 à 4,5 fois mieux, et c'est ce lot-là que le banc de la 9.0.4 mesurait quand il promettait l'égalité :
        les clés étant partagées par groupe (GQA, KVH = 4), le code ne peut grouper que **quatre** têtes, et quatre
        têtes ne remplissent pas cette puce.  Rendre les matrices contiguës rattrape une part de l'écart (395 et
        655 GF/s) sans le combler.

        **Ce que la même mesure ouvre** : à T = 1 024 les rapports remontent à ×0,79 et ×0,59, et le lot unique
        atteint 3 232 GF/s.  La voie des lots n'est donc pas mauvaise en soi : elle est mauvaise **à la longueur
        des leçons de cet atelier** (351 tokens en moyenne).  Un atelier à longues leçons la rouvrirait, et un
        noyau qui traite toutes les têtes en une grille — comme `attention_nax`, déjà écrit pour le moteur — n'aurait
        pas du tout ce défaut, le partage des clés ne le gênant pas.

        Le code est gardé parce qu'il est juste (la perte, l'accord et la norme des gradients sont identiques
        chiffre pour chiffre entre les deux chemins sur deux pas), qu'il porte son témoin, et qu'il est la base de
        l'une ou l'autre de ces deux suites.  ATELIER_ATTN_GPU=1 l'allume ; une règle du projet veut qu'une
        optimisation ne soit gardée allumée que si elle gagne en mesure alternée, et celle-ci perd.
    */
    const bool attn_gpu = []() {
        const char* e = std::getenv("ATELIER_ATTN_GPU");
        return e && *e == '1';
    }();


    struct site_mm
    {
        std::atomic<uint64_t> ns{ 0 }, appels{ 0 }, termes{ 0 };   // termes : la somme des M·N·K
        std::atomic<unsigned> ligne{ 0 };
        const char* fonction = nullptr;
    };
    site_mm sites_mm[128];   // une entrée par ligne d'appel, trouvée par sondage linéaire : jamais deux sites confondus

    void relever_mm(const std::source_location& ou, long M, long N, long K, uint64_t ns)
    {
        const unsigned ligne = static_cast<unsigned>(ou.line());
        for (unsigned i = 0; i < 128; ++i)
        {
            site_mm& s = sites_mm[(ligne + i) % 128];
            unsigned vu = s.ligne.load(std::memory_order_acquire);
            if (vu == 0 && s.ligne.compare_exchange_strong(vu, ligne)) { s.fonction = ou.function_name(); vu = ligne; }
            if (vu != ligne) continue;   // la place est prise par un autre site : on sonde la suivante
            s.ns += ns;
            s.appels += 1;
            s.termes += static_cast<uint64_t>(M) * static_cast<uint64_t>(N) * static_cast<uint64_t>(K);
            return;
        }
    }

    // « avant » ou « arriere » plutôt que la signature complète que donne source_location.
    const char* passe_de(const char* fonction)
    {
        if (!fonction) return "?";
        if (std::strstr(fonction, "::arriere(")) return "arriere";
        if (std::strstr(fonction, "::avant(")) return "avant";
        return fonction;
    }

    /*
        Les produits par tête d'attention tournent dans une région parallèle (pour(H, …) et pour(KVH, …)) : la somme
        de leurs durées additionne les fils et dépasse donc le temps réellement écoulé.  On mesure à part le temps
        **mural** de ces deux régions, seul comparable aux sites séquentiels.
    */
    std::atomic<uint64_t> mural_tetes[2]{ { 0 }, { 0 } };   // 0 : passe avant, 1 : passe arrière

    /*
        Le temps où le GPU a **réellement calculé** (chantier X9, étape 11, pas 0).  Metal horodate chaque envoi ;
        `gpu_milliseconds()` rend l'intervalle du début du premier au bout du dernier d'une passe.  La somme sur
        toutes les attentes est un **majorant** de l'occupation du GPU : les trous où le GPU attend que le
        processeur encode la suite d'une même passe y sont comptés.  Un majorant suffit à la décision, et il va
        dans le bon sens — s'il laisse de la place, le pipeline des leçons a de quoi la prendre ; s'il frôle le
        temps mural, le GPU est saturé et recouvrir ne déplacerait que l'attente.
    */
    std::atomic<uint64_t> gpu_ns{ 0 };       // nanosecondes où le GPU a calculé, toutes passes confondues
    std::atomic<uint64_t> gpu_passes{ 0 };   // le nombre de passes attendues
    /*
        Le nombre de produits encodés (chantier X9, relevé du 2026-12-08).  Il dit si le majorant ci-dessus est
        serré : une passe qui n'encode **qu'un** produit n'a pas de trou intérieur, et son horodatage est alors la
        durée réelle du calcul.  Sans ce compteur, « le GPU calcule 91,7 % du temps » ne permet pas de décider si
        le GPU est saturé — et c'est de cette décision que dépend tout le reste du chantier.
    */
    std::atomic<uint64_t> gpu_noyaux{ 0 };
    // L'occupation du GPU sans les trous d'une passe : la somme des durées de chaque tampon (minorant).
    std::atomic<uint64_t> gpu_busy_ns{ 0 };

    /*
        Où le GPU attend (chantier X9, plan logs/plan-x9-trous-gpu.md).  L'écart entre le majorant et le minorant
        ci-dessus est le temps où le GPU a fini un tampon et attend le suivant de la même passe.  On l'attribue au
        site d'envoi après lequel il s'est produit : les cinq endroits qui envoient sans attendre, plus « fin de
        passe » pour ce qui part à l'attente elle-même.  Dire *où* ce temps se trouve départage les deux gisements
        du chantier : grouper les envois, ou donner l'attention tête par tête au GPU.
    */
    enum site_envoi { SE_VOC_DE = 0, SE_MLP_DOWN, SE_MLP_GU, SE_ATTN_DWO, SE_ATTN_DWQKV, SE_FIN, SE_N };
    const char* const noms_sites[SE_N] = { "dE voc", "dW down", "dW g,u", "dW o", "dW qkv", "fin de passe" };
    /*
        Les trous se comptent **algébriquement** : un trou négatif veut dire que les horodatages de deux tampons
        consécutifs se chevauchent, donc que le GPU n'a pas attendu entre eux.  Les écarter ferait une somme plus
        grande que l'écart « majorant moins minorant », qui est une identité : ce dernier vaut exactement la somme
        algébrique des trous.  C'est ce qu'a montré le premier passage, où le contrôle d'intégrité a refusé le
        tableau (12,088 s relevées contre 9,403 s attendues).
    */
    std::atomic<int64_t> trous_ns[SE_N]{};
    std::atomic<int64_t> trous_perdus_ns{ 0 };     // les trous qu'aucun site ne réclame (contrôle d'intégrité)
    std::atomic<int64_t> chevauchements_ns{ 0 };   // la part négative, pour information

    /*
        Dans les deux régions de l'attention, ce qui est un produit de matrices et ce qui n'en est pas (le softmax
        causal à l'aller, sa dérivée au retour).  Ces compteurs **additionnent les fils**, comme le relevé par site :
        seul leur rapport a un sens, et le temps mural de la région le ramène en secondes réelles.  Sans cette
        séparation, un portage des produits sur le GPU laisserait ignorer si le gain manquant vient du softmax resté
        au processeur ou du portage lui-même.
    */
    std::atomic<uint64_t> attn_prod_ns[2]{ { 0 }, { 0 } };   // 0 : passe avant, 1 : passe arrière
    std::atomic<uint64_t> attn_soft_ns[2]{ { 0 }, { 0 } };

    struct chrono_part
    {
        std::atomic<uint64_t>* ou;
        clock_type::time_point t0;
        explicit chrono_part(std::atomic<uint64_t>& a)
            : ou(profil_mm ? &a : nullptr), t0(profil_mm ? clock_type::now() : clock_type::time_point{}) {}
        ~chrono_part()
        {
            if (ou)
                *ou += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                    clock_type::now() - t0).count());
        }
    };

    struct chrono_mural
    {
        int lequel;
        clock_type::time_point t0;
        explicit chrono_mural(int l) : lequel(l), t0(profil_mm ? clock_type::now() : clock_type::time_point{}) {}
        ~chrono_mural()
        {
            if (profil_mm)
                mural_tetes[lequel] += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                    clock_type::now() - t0).count());
        }
    };

    /*
        Le relevé par phase (chantier X9, étape 4 bis).  Le relevé par site d'appel ci-dessus ne chronomètre que mm,
        et mm ne voit plus ni le bloc du vocabulaire ni le MLP : ils sont partis au GPU.  Il manquait donc un
        instrument qui partitionne le temps d'un pas sans supposer que tout le temps est dans des produits de
        matrices — la remise à zéro des gradients, la norme des gradients et le pas d'AdamW n'en sont pas.

        Les leçons d'un lot sont traitées l'une après l'autre (la boucle du lot est séquentielle ; le parallélisme
        est à l'intérieur : pour(H, …), Accelerate, par(...) d'AdamW).  Un chronomètre posé à la frontière de ces
        fonctions mesure donc du temps réellement écoulé, et les phases s'additionnent — contrairement aux sites de
        l'attention tête par tête, qui additionnent dix-huit fils.
    */
    enum phase_id
    {
        PH_LOT, PH_AVANT, PH_PERTE, PH_ARRIERE, PH_ZERO, PH_NORME, PH_ADAMW,
        // Les six endroits où l'on attend le GPU (étape 4 quater) : savoir lequel pèse dit ce qu'un recouvrement
        // pourrait rendre, les produits d'un même envoi ayant tous le même coût.
        PH_ATT_MLP_GU, PH_ATT_MLP_DOWN, PH_ATT_VOC_AV, PH_ATT_VOC_AR, PH_ATT_MLP_AR1, PH_ATT_MLP_AR2,
        PH_ATT_ATTN_S, PH_ATT_ATTN_O,
        PH_ATT_FIN,
        // Le travail élémentaire, celui qui n'est ni un produit de matrices ni une attente (étape 10, pas 0) :
        // il coupe les chaînes de produits en deux envois, et c'est la seule part du temps qu'aucun relevé ne
        // chiffrait encore.  Comme les attentes, ces phases sont **dedans** avant et arriere : comptées en plus.
        // Aucune n'est posée dans une région parallèle ; le softmax, qui y vit, est déjà mesuré en temps mural.
        PH_EL_RMSNORM, PH_EL_ROPE, PH_EL_SILU, PH_EL_SILU_AR, PH_EL_AJOUTS, PH_EL_EMBEDDINGS,
        PH_N
    };
    const char* const noms_phases[PH_N] = {
        "lot", "avant", "perte", "arriere", "zero", "norme", "adamw",
        "att:mlp g,u", "att:mlp down", "att:voc av", "att:voc ar", "att:mlp ar1", "att:mlp ar2",
        "att:attn S", "att:attn O",
        "att:fin",
        "el:rmsnorm", "el:rope", "el:silu", "el:silu'", "el:ajouts", "el:embeddings"
    };
    constexpr int PH_ATT_PREMIERE = PH_ATT_MLP_GU;   // à partir d'ici, des attentes : comptées en plus, elles sont dedans
    constexpr int PH_EL_PREMIERE = PH_EL_RMSNORM;    // à partir d'ici, le travail élémentaire : dedans aussi
    std::atomic<uint64_t> ns_phases[PH_N]{};

    struct chrono_phase
    {
        phase_id quoi;
        clock_type::time_point t0;
        explicit chrono_phase(phase_id q) : quoi(q), t0(profil_mm ? clock_type::now() : clock_type::time_point{}) {}
        ~chrono_phase()
        {
            if (profil_mm)
                ns_phases[quoi] += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                    clock_type::now() - t0).count());
        }
    };

    // Remet les compteurs à zéro : la validation d'avant l'entraînement passe aussi par mm, et elle ne fait que des
    // passes avant — la compter fausserait la part de la passe arrière.  Les phases en sont remises à zéro aussi,
    // pour la même raison : « avant » paraîtrait sinon plus lourde qu'elle n'est dans les pas mesurés.
    void oublier_profil_mm()
    {
        for (site_mm& s : sites_mm) { s.ns = 0; s.appels = 0; s.termes = 0; }   // la ligne reste : le site est le même
        mural_tetes[0] = 0;
        mural_tetes[1] = 0;
        for (int i = 0; i < 2; ++i) { attn_prod_ns[i] = 0; attn_soft_ns[i] = 0; }
        gpu_ns = 0;
        gpu_passes = 0;
        gpu_noyaux = 0;
        gpu_busy_ns = 0;
        for (int i = 0; i < SE_N; ++i) trous_ns[i] = 0;
        trous_perdus_ns = 0;
        chevauchements_ns = 0;
        for (std::atomic<uint64_t>& n : ns_phases) n = 0;
    }

    void afficher_phases(double mural);   // définie plus bas : le tableau des phases, appelé en fin de relevé
    void afficher_trous(double mural, double majorant, double minorant);   // définie plus bas : où le GPU attend

    // Le tableau des sites, du plus coûteux au moins, avec la part de chacun et la part cumulée : c'est elle qui
    // dit où il devient inutile de porter davantage sur le GPU.
    void afficher_profil_mm(double mural = 0)
    {
        if (!profil_mm) return;
        std::vector<const site_mm*> v;
        uint64_t total = 0;
        for (const site_mm& s : sites_mm)
            if (s.appels.load() != 0) { v.push_back(&s); total += s.ns.load(); }
        if (total == 0) return;
        std::sort(v.begin(), v.end(), [](const site_mm* a, const site_mm* b) { return a->ns.load() > b->ns.load(); });
        std::printf("\nles produits de matrices, du plus coûteux au moins (ATELIER_PROFIL=1) :\n");
        std::printf("  ligne  passe    appels      secondes   part   cumul   GFLOP/s\n");
        double cumul = 0;
        for (const site_mm* s : v)
        {
            const double sec = static_cast<double>(s->ns.load()) / 1e9;
            const double part = 100.0 * static_cast<double>(s->ns.load()) / static_cast<double>(total);
            cumul += part;
            std::printf("  %5u  %-8s %8llu  %10.3f  %5.1f%%  %5.1f%%  %8.1f\n", s->ligne.load(),
                        passe_de(s->fonction), static_cast<unsigned long long>(s->appels.load()), sec, part,
                        cumul, sec > 0 ? 2e-9 * static_cast<double>(s->termes.load()) / sec : 0.0);
        }
        std::printf("  total %.3f s de produits de matrices", static_cast<double>(total) / 1e9);
        if (mural > 0) std::printf(", pour %.3f s d'entraînement (temps mural)", mural);
        std::printf("\n");
        /*
            Les sites appelés dans une région parallèle additionnent les fils : leur seconde ne vaut pas celle d'un
            site séquentiel.  Le temps mural des deux régions de l'attention les remet à l'échelle.
        */
        const double av = static_cast<double>(mural_tetes[0].load()) / 1e9;
        const double ar = static_cast<double>(mural_tetes[1].load()) / 1e9;
        if (av > 0 || ar > 0)
        {
            std::printf("  dont l'attention tête par tête, en temps mural : %.3f s à l'aller, %.3f s au retour", av, ar);
            if (mural > 0) std::printf(" (%.1f %% de l'entraînement)", 100.0 * (av + ar) / mural);
            std::printf("\n  (leurs sites ci-dessus additionnent les fils : leurs secondes ne sont pas comparables"
                        " aux autres, leurs GFLOP/s le sont)\n");
            /*
                Ce qui, dans ces deux régions, est un produit de matrices et ce qui n'en est pas.  Les deux
                compteurs additionnent les fils : seul leur rapport a un sens, et le temps mural de la région le
                ramène en secondes réelles.  C'est ce partage qui dit ce qu'un portage des produits sur le GPU
                peut au mieux rendre au processeur, et ce que le softmax garderait.

                **Le rapport ne vaut que pour le chemin processeur.**  Dès que les produits partent au GPU, leur
                compteur mesure un seul fil — l'encodage et l'attente — tandis que le softmax en additionne dix-huit :
                les deux ne sont plus dans la même unité, et leur rapport ne veut plus rien dire.  Pour le chemin
                GPU, les chiffres à lire sont les phases att:attn S et att:attn O, qui sont du temps mural.  C'est
                dit ici plutôt que calculé faux : un relevé qui mentirait sur ce partage ferait croire, après le
                portage, que le softmax coûte ce que coûte en réalité l'attente du GPU.
            */
            const char* const quand[2] = { "aller", "retour" };
            const double murals[2] = { av, ar };
            for (int i = 0; i < 2; ++i)
            {
                const double pr = static_cast<double>(attn_prod_ns[i].load());
                const double so = static_cast<double>(attn_soft_ns[i].load());
                if (pr + so <= 0 || murals[i] <= 0) continue;
                const double part = pr / (pr + so);
                // i = 0 est l'aller, le seul porté à ce jour : son rapport n'a de sens que sous le témoin.
                if (i == 0 && attn_gpu)
                {
                    std::printf("    %-7s produits **sur le GPU** : lire les phases att:attn S et att:attn O ;"
                                " le rapport produits/softmax ne vaut que sans ATELIER_ATTN_GPU=1\n", quand[i]);
                    continue;
                }
                std::printf("    %-7s produits %.1f %% (%.3f s réelles), softmax %.1f %% (%.3f s) :"
                            " un portage des produits rendrait au mieux %.3f s\n",
                            quand[i], 100.0 * part, murals[i] * part, 100.0 * (1.0 - part),
                            murals[i] * (1.0 - part), murals[i] * part);
            }
        }
        /*
            L'occupation du GPU (étape 11, pas 0).  C'est le chiffre qui dit si porter **plus** de calcul sur le
            GPU a encore un sens, ou si le sujet est devenu de remplir l'attente du processeur.
        */
        const double gns = static_cast<double>(gpu_ns.load()) / 1e9;
        if (gns > 0 && mural > 0)
        {
            const uint64_t passes = gpu_passes.load(), noyaux = gpu_noyaux.load();
            const double par_passe = passes ? static_cast<double>(noyaux) / static_cast<double>(passes) : 0.0;
            std::printf("  le GPU a calculé %.3f s sur %.3f s de pas, soit %.1f %% (majorant : les trous d'une"
                        " même passe y sont comptés), en %llu passes de %.3f ms en moyenne\n",
                        gns, mural, 100.0 * gns / mural,
                        static_cast<unsigned long long>(passes),
                        passes ? 1e3 * gns / static_cast<double>(passes) : 0.0);
            std::printf("  %llu produits encodés, soit %.2f par passe : %s\n",
                        static_cast<unsigned long long>(noyaux), par_passe,
                        par_passe < 1.05 ? "une passe n'en encode qu'un, le majorant est la durée réelle"
                                         : "une passe en encode plusieurs, le majorant compte leurs trous");
            const double bns = static_cast<double>(gpu_busy_ns.load()) / 1e9;
            if (bns > 0)
                std::printf("  sans ces trous, le GPU a calculé %.3f s, soit %.1f %% du pas (minorant) :"
                            " il est donc occupé entre %.1f et %.1f %%\n",
                            bns, 100.0 * bns / mural, 100.0 * bns / mural, 100.0 * gns / mural);
            afficher_trous(mural, gns, bns);
        }
        afficher_phases(mural);
    }

    /*
        Où le GPU attend, par site d'envoi (plan logs/plan-x9-trous-gpu.md).  Le contrôle d'intégrité vient
        d'abord : si la somme des trous relevés ne retombe pas sur l'écart entre le majorant et le minorant, le
        tableau est faux, et un tableau faux mais plausible est pire que pas de tableau.
    */
    void afficher_trous(double mural, double majorant, double minorant)
    {
        double total = 0;
        for (int i = 0; i < SE_N; ++i) total += static_cast<double>(trous_ns[i].load()) / 1e9;
        const double perdus = static_cast<double>(trous_perdus_ns.load()) / 1e9;
        const double chev = static_cast<double>(chevauchements_ns.load()) / 1e9;
        const double attendu = majorant - minorant;
        if (total + perdus <= 0 || attendu <= 0) return;
        const double ecart = std::fabs(total + perdus - attendu);
        std::printf("\n  où le GPU attend le processeur, par site d'envoi (%.3f s en tout, %.1f %% du pas) :\n",
                    total + perdus, 100.0 * (total + perdus) / mural);
        if (ecart > 0.02 * attendu)
        {
            std::printf("    ATTENTION : la somme des trous (%.3f s) ne retombe pas sur l'écart majorant moins"
                        " minorant (%.3f s) ; le tableau ci-dessous n'est pas fiable\n", total + perdus, attendu);
        }
        if (chev < 0)
            std::printf("    (dont %.3f s de chevauchements : deux tampons dont les horodatages se recouvrent,"
                        " comptés en moins)\n", -chev);
        std::pair<double, const char*> rangs[SE_N];
        for (int i = 0; i < SE_N; ++i)
            rangs[i] = { static_cast<double>(trous_ns[i].load()) / 1e9, noms_sites[i] };
        std::sort(rangs, rangs + SE_N, [](const auto& a, const auto& b) { return a.first > b.first; });
        // La part se rapporte au pas, non au total des trous : les chevauchements étant comptés en moins, des
        // parts rapportées à ce total dépasseraient 100 % en s'additionnant.
        for (int i = 0; i < SE_N; ++i)
        {
            if (rangs[i].first == 0) continue;
            std::printf("    %-14s %7.3f s  %5.1f %% du pas\n", rangs[i].second, rangs[i].first,
                        100.0 * rangs[i].first / mural);
        }
        if (perdus > 0)
            std::printf("    %-14s %7.3f s  (trous qu'aucun site ne réclame : un envoi non nommé)\n",
                        "non attribué", perdus);
    }

    /*
        Le tableau des phases, de la plus coûteuse à la moins.  « attente » est comptée **en plus** : elle est à
        l'intérieur d'« avant » et d'« arriere », et c'est elle qui dit en secondes ce que coûtent les attentes du
        GPU — donc si grouper davantage les envois vaudrait encore quelque chose.  Les autres phases partitionnent
        le pas : leur somme doit approcher le temps mural de l'entraînement sans le dépasser.
    */
    void afficher_phases(double mural)
    {
        uint64_t total = 0, attentes = 0, elementaire = 0;
        for (int i = 0; i < PH_N; ++i)
        {
            if (i < PH_ATT_PREMIERE) total += ns_phases[i].load();
            else if (i < PH_EL_PREMIERE) attentes += ns_phases[i].load();
            else elementaire += ns_phases[i].load();
        }
        if (total == 0) return;
        int ordre[PH_N];
        for (int i = 0; i < PH_N; ++i) ordre[i] = i;
        std::sort(ordre, ordre + PH_N, [](int a, int b) { return ns_phases[a].load() > ns_phases[b].load(); });
        std::printf("\n  les phases d'un pas, de la plus coûteuse à la moins :\n");
        std::printf("    phase          secondes   part   cumul\n");
        double cumul = 0;
        for (int k = 0; k < PH_N; ++k)
        {
            const int i = ordre[k];
            const uint64_t ns = ns_phases[i].load();
            if (ns == 0) continue;
            const double sec = static_cast<double>(ns) / 1e9;
            const double part = 100.0 * static_cast<double>(ns) / static_cast<double>(total);
            if (i >= PH_EL_PREMIERE)
            {
                std::printf("    %-12s %9.3f  %5.1f%%    (travail élémentaire, compté en plus)\n",
                            noms_phases[i], sec, part);
                continue;
            }
            if (i >= PH_ATT_PREMIERE)
            {
                std::printf("    %-12s %9.3f  %5.1f%%    (attente du GPU, comptée en plus)\n",
                            noms_phases[i], sec, part);
                continue;
            }
            cumul += part;
            std::printf("    %-12s %9.3f  %5.1f%%  %5.1f%%\n", noms_phases[i], sec, part, cumul);
        }
        if (attentes > 0)
            std::printf("    attentes du GPU en tout : %.3f s, soit %.1f %% du pas\n",
                        static_cast<double>(attentes) / 1e9,
                        100.0 * static_cast<double>(attentes) / static_cast<double>(total));
        if (elementaire > 0)
            std::printf("    travail élémentaire en tout : %.3f s, soit %.1f %% du pas\n",
                        static_cast<double>(elementaire) / 1e9,
                        100.0 * static_cast<double>(elementaire) / static_cast<double>(total));
        std::printf("    total %.3f s de phases", static_cast<double>(total) / 1e9);
        if (mural > 0)
            std::printf(", pour %.3f s d'entraînement (%.1f %% ; le reste est le chargement, la validation et "
                        "l'affichage)", mural, 100.0 * static_cast<double>(total) / 1e9 / mural);
        std::printf("\n");
        /*
            Sous le pipeline des leçons (étape 11), la préparation de la leçon suivante tourne sur un second fil :
            ses phases s'ajoutent à celles du fil principal et le total dépasse le temps écoulé.  Les compteurs
            restent justes un à un — ils sont atomiques —, mais leurs **parts** ne veulent plus rien dire.  Le dire
            vaut mieux que laisser lire un tableau qui somme à 140 %.
        */
        if (pipeline)
            std::printf("    (pipeline des leçons actif : la préparation de la leçon suivante tourne sur un second"
                        " fil, donc les phases s'additionnent au-delà du temps écoulé ; pour un relevé dont les"
                        " parts ont un sens, ATELIER_PIPELINE=0)\n");
    }

    /*
        Le garde-fou sous lequel un produit de matrices reste sur le processeur (chantier X9, étapes 3c et 4b) :
        encoder un produit et attendre le GPU coûte des dizaines de microsecondes, qu'un produit minuscule ne
        rentabiliserait pas.  Il porte sur le nombre de termes, M · N · K, et se règle par ATELIER_GPU_MIN, en
        millions de termes.

        Ce n'est **qu'un** garde-fou : la décision de porter vient de l'endroit du code — produit_gpu n'est appelé
        que là où la mesure a montré que le GPU gagne (le bloc du vocabulaire, le MLP), jamais sur les projections
        de l'attention, où il perd 15 à 20 %.  Un seuil ne saurait pas faire ce tri : la longueur des leçons va de
        quelques dizaines de tokens à 1 024, de sorte que les tailles des deux familles se recouvrent.
    */
    const double gpu_min_termes = []() {
        const char* e = std::getenv("ATELIER_GPU_MIN");
        return 1e6 * (e && *e ? std::atof(e) : 100.0);
    }();

    /*
        Le témoin de l'étape 4 ter : ATELIER_NORME_SEQ=1 rend à la norme des gradients sa boucle séquentielle d'une
        seule traite.  Il ne sert qu'à mesurer, mais il sert à cela de la seule façon juste — le même programme
        comparé à lui-même dans la même séance, comme ATELIER_GPU=0 pour le GPU.  Sans lui, il faudrait comparer
        deux binaires, et la recompilation entre les deux apporterait tout ce qu'elle change par ailleurs.
    */
    const bool norme_sequentielle = []() {
        const char* e = std::getenv("ATELIER_NORME_SEQ");
        return e && *e == '1';
    }();

    /*
        Le recouvrement (chantier X9, étape 7) : ATELIER_RECOUVRE=0 fait attendre le GPU après les gradients de
        poids au lieu de les laisser en vol.  C'est le témoin de mesure, dans le même binaire, comme ATELIER_GPU=0
        et ATELIER_NORME_SEQ=1 — et c'est aussi le moyen de vérifier, en une seconde, qu'un écart de justesse vient
        bien de là et non d'ailleurs.
    */
    const bool recouvrir = []() {
        const char* e = std::getenv("ATELIER_RECOUVRE");
        return !(e && *e == '0');
    }();

    /*
        Les quatre gradients de poids de l'attention au GPU (chantier X9, étape 8) ; ATELIER_ATTN_DW=0 les rend au
        processeur.  Pourquoi les y mettre alors que le GPU **perd 15 %** sur ces matrices carrées de 1 024 : parce
        que depuis l'étape 7, un calcul que personne n'attend ne coûte plus le temps qu'il prend.  Un calcul 15 %
        plus lent qui se fait pendant que le processeur travaille vaut mieux qu'un calcul rapide qui occupe le seul
        cœur disponible.  Les quatre projections de l'**aller**, elles, restent sur le processeur : on les attend.
    */
    const bool attn_dw_gpu = []() {
        const char* e = std::getenv("ATELIER_ATTN_DW");
        return !(e && *e == '0');
    }();

    /*
        s = silu(g)·u gardé d'une passe à l'autre (chantier X9, étape 10) ; ATELIER_S_GARDE=0 le fait **refaire**
        par la passe arrière, comme avant, et c'est le témoin de mesure.  Le relevé du pas 0 avait chiffré ce
        recalcul à 1,724 s sur un pas de 61 s (2,8 %), soit 2,4 fois le même calcul à l'aller : au retour, g et u
        arrivent froids de la garde (184 Mo) au lieu de sortir du GPU.
    */
    const bool s_gardee = []() {
        const char* e = std::getenv("ATELIER_S_GARDE");
        return !(e && *e == '0');
    }();

    // C[M×N] = alpha · op(A) · op(B) + beta · C, matrices rangées par lignes.
    void mm(bool ta, bool tb, long M, long N, long K, float alpha, const float* A, long lda, const float* B, long ldb,
            float beta, float* C, long ldc, const std::source_location& ou = std::source_location::current())
    {
        const auto t0 = profil_mm ? clock_type::now() : clock_type::time_point{};
        cblas_sgemm(CblasRowMajor, ta ? CblasTrans : CblasNoTrans, tb ? CblasTrans : CblasNoTrans,
                    static_cast<int>(M), static_cast<int>(N), static_cast<int>(K), alpha, A, static_cast<int>(lda),
                    B, static_cast<int>(ldb), beta, C, static_cast<int>(ldc));
        if (profil_mm)
            relever_mm(ou, M, N, K,
                       static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                           clock_type::now() - t0).count()));
    }
    void mm(bool ta, bool tb, long M, long N, long K, double alpha, const double* A, long lda, const double* B,
            long ldb, double beta, double* C, long ldc)
    {
        cblas_dgemm(CblasRowMajor, ta ? CblasTrans : CblasNoTrans, tb ? CblasTrans : CblasNoTrans,
                    static_cast<int>(M), static_cast<int>(N), static_cast<int>(K), alpha, A, static_cast<int>(lda),
                    B, static_cast<int>(ldb), beta, C, static_cast<int>(ldc));
    }

    // fn(i) pour i < n, réparti sur les cœurs par paquets.
    template <typename F>
    void par(long n, F fn)
    {
        if (n < 64)
        {
            for (long i = 0; i < n; ++i) fn(i);
            return;
        }
        const long chunk = std::max<long>(1, n / 64);
        const long parts = (n + chunk - 1) / chunk;
        dispatch_apply(static_cast<size_t>(parts), DISPATCH_APPLY_AUTO, ^(size_t p) {
            const long a = static_cast<long>(p) * chunk, b = std::min(n, a + chunk);
            for (long i = a; i < b; ++i) fn(i);
        });
    }

    // fn(i) pour i < n, un i par tâche (les têtes de l'attention).
    template <typename F>
    void pour(long n, F fn)
    {
        dispatch_apply(static_cast<size_t>(n), DISPATCH_APPLY_AUTO, ^(size_t i) { fn(static_cast<long>(i)); });
    }

    // ------------------------------------------------------------------------------------------------------------
    // La forme du modèle et ses poids.

    struct forme
    {
        long V = 0, D = 0, L = 0, H = 0, KVH = 0, hd = 0, F = 0, rope_dims = 0;
        double eps = 1e-5, es = 1.0, rs = 1.0, as = 0.0, ls = 1.0;
        double rope_base = 10000.0, rope_freq_scale = 1.0, rope_attn_factor = 1.0;
        // Qwen3 : une norme par tête sur les requêtes et les clés, et la rotation par moitiés de tête.
        bool normes_qk = false, moities = false;
        long Dq() const { return H * hd; }
        long Dkv() const { return KVH * hd; }
    };

    /*
        Les poids d'une couche, et ceux du modèle, rangés à la suite dans un seul tableau (pour l'optimiseur).
        Ce tableau est un tampon de l'atelier (chantier X9, étape 2) : en flottants simples, sa mémoire vient du
        GPU, que la mémoire unifiée du Mac laisse lire et écrire au processeur sans une copie ; en double, et quand
        il n'y a pas de GPU, c'est de la mémoire ordinaire.  Un poids<R> se déplace donc, mais ne se copie pas.
    */
    template <typename R>
    struct poids
    {
        forme f;
        atelier::tampon<R> all;
        // Décalages dans all.
        size_t E = 0, on = 0;
        struct couche { size_t an, wq, wk, wv, wo, fn, wg, wu, wd, qn, kn; };   // qn, kn : seulement avec normes_qk
        std::vector<couche> c;

        /*
            En fenêtre (QLoRA, étape 12b), les sept matrices de toutes les couches partagent la même place : une
            seule couche y est dépliée à la fois.  Les normes restent à demeure.  Le vocabulaire vient en dernier,
            pour que les gradients puissent s'en passer sans déplacer le reste.
        */
        void disposer_fenetre(const forme& fo, bool vocabulaire)
        {
            f = fo;
            size_t at = 0;
            auto take = [&](size_t n) { const size_t a = at; at += n; return a; };
            const size_t D = static_cast<size_t>(f.D), Dq = static_cast<size_t>(f.Dq()),
                         Dkv = static_cast<size_t>(f.Dkv()), F = static_cast<size_t>(f.F);
            couche x{};
            x.wq = take(Dq * D); x.wk = take(Dkv * D); x.wv = take(Dkv * D); x.wo = take(D * Dq);
            x.wg = take(F * D); x.wu = take(F * D); x.wd = take(D * F);
            c.assign(static_cast<size_t>(f.L), x);
            for (auto& l : c)
            {
                l.an = take(D); l.fn = take(D);
                if (f.normes_qk) { l.qn = take(static_cast<size_t>(f.hd)); l.kn = take(static_cast<size_t>(f.hd)); }
            }
            on = take(D);
            E = at;
            if (vocabulaire) take(static_cast<size_t>(f.V) * D);
            all.assign(at, R(0));
        }

        void disposer(const forme& fo)
        {
            f = fo;
            size_t at = 0;
            auto take = [&](size_t n) { const size_t a = at; at += n; return a; };
            const size_t D = static_cast<size_t>(f.D), Dq = static_cast<size_t>(f.Dq()),
                         Dkv = static_cast<size_t>(f.Dkv()), F = static_cast<size_t>(f.F);
            E = take(static_cast<size_t>(f.V) * D);
            c.resize(static_cast<size_t>(f.L));
            for (auto& l : c)
            {
                l.an = take(D); l.wq = take(Dq * D); l.wk = take(Dkv * D); l.wv = take(Dkv * D);
                l.wo = take(D * Dq); l.fn = take(D); l.wg = take(F * D); l.wu = take(F * D); l.wd = take(D * F);
                if (f.normes_qk) { l.qn = take(static_cast<size_t>(f.hd)); l.kn = take(static_cast<size_t>(f.hd)); }
            }
            on = take(D);
            all.assign(at, R(0));
        }
        R* p(size_t off) { return all.data() + off; }
        const R* p(size_t off) const { return all.data() + off; }
        // L'opérande d'un noyau du GPU qui commence au tenseur rangé à off ; invalide hors du GPU.
        gulliver::metal_view vue(size_t off) const { return all.vue(off); }
    };

    /*
        Les poids en fenêtre : « presenter » met une couche en place avant qu'on la lise, « rendre » reprend son
        gradient quand la passe arrière la quitte.  Le vocabulaire est alors gelé : son gradient n'est pas formé.
    */
    struct crochets
    {
        std::function<void(long)> presenter, rendre;
    };

    // LoRA (étape 12a) corrige les sept matrices de chaque couche ; embeddings et normes restent gelés.
    template <typename R>
    atelier::lora<R> corrections(const poids<R>& w, long rang, double alpha, unsigned graine)
    {
        const forme& f = w.f;
        atelier::lora<R> lo;
        for (const auto& c : w.c)
        {
            lo.ajouter(c.wq, f.Dq(), f.D);
            lo.ajouter(c.wk, f.Dkv(), f.D);
            lo.ajouter(c.wv, f.Dkv(), f.D);
            lo.ajouter(c.wo, f.D, f.Dq());
            lo.ajouter(c.wg, f.F, f.D);
            lo.ajouter(c.wu, f.F, f.D);
            lo.ajouter(c.wd, f.D, f.F);
        }
        lo.preparer(rang, alpha, graine);
        return lo;
    }

    // Le produit de matrices de l'atelier, sous la forme que lora.h attend.
    const auto mm_lora = [](bool ta, bool tb, long M, long N, long K, auto alpha, const auto* A, long lda,
                            const auto* B, long ldb, auto beta, auto* C, long ldc)
    { mm(ta, tb, M, N, K, alpha, A, lda, B, ldb, beta, C, ldc); };

    // Une leçon et son format : l'en-tête partagé avec le maître.
    using atelier::lecon;

    // ------------------------------------------------------------------------------------------------------------
    // Le calcul : passe avant (qui garde ce dont la passe arrière a besoin), perte, passe arrière.

    /*
        Une cible douce : pour chaque ligne r, les k tokens que le maître garde et leurs probabilités, rangés à
        tok + r·k et prob + r·k (probabilités sur tout le vocabulaire, non renormalisées : l'élève les renormalise
        sur les k gardés).  lambda est la part de cette distribution dans la cible, le reste allant au seul token
        que le maître a choisi.
    */
    struct cible_douce
    {
        const int* tok = nullptr;
        const float* prob = nullptr;
        long k = 0;
        double lambda = 1.0;
    };

    template <typename R>
    struct calcul
    {
        const poids<R>& w;
        const crochets* fen = nullptr;
        explicit calcul(const poids<R>& w_, const crochets* fen_ = nullptr) : w(w_), fen(fen_) {}

        // Ce que la passe avant garde, par couche.
        struct garde
        {
            atelier::tampon<R> q0, k0;   // q et k d'avant leur norme, et l'inverse de leur taille (Qwen3)
            std::vector<R> rq, rk;
            std::vector<R> x, r1, xm, r2;
            /*
                xn et O deviennent des tampons à l'étape 8 : ce sont les opérandes des quatre gradients de poids de
                l'attention (dW_q, dW_k, dW_v lisent xn, dW_o lit O), que cette étape confie au GPU.  Ils
                appartiennent à la garde de leur couche, donc personne ne les réécrit tant qu'elle vit : ils n'ont
                pas besoin d'être dédoublés.
            */
            atelier::tampon<R> xn, O;
            /*
                Les trois tableaux du MLP (chantier X9, étape 4a) : la norme d'entrée, et les deux projections que
                la porte SiLU combine.  Ce sont des tampons parce qu'ils sont opérandes des neuf produits du MLP,
                que l'étape 4b porte sur le GPU.
            */
            atelier::tampon<R> xn2, g, u;
            /*
                Les quatre tableaux de l'attention (chantier X9, pas 1) : les requêtes, les clés, les valeurs et
                les scores.  Ils étaient de la mémoire ordinaire tant que l'attention restait sur le processeur, et
                un commentaire de l'étape 4a disait même que P, qui pèse H · T · T flottants — 0,29 Go pour les 28
                couches à T = 400, 1,88 Go à T = 1 024 —, n'avait aucune raison de prendre la mémoire du GPU.  Le
                pas 1 y porte les six produits de l'attention, et cette raison existe donc.  Ce n'est pas un
                surcoût : la mémoire de cette machine est unifiée, un tampon Metal est la même mémoire qu'un
                std::vector occuperait, et le softmax continue de lire et d'écrire P sur le processeur sans aucune
                copie, entre deux produits que le GPU fait sur le même tableau.
            */
            atelier::tampon<R> q, k, v, P;
            /*
                s = silu(g)·u, **gardé** depuis l'étape 10 au lieu d'être refait à la passe arrière : le relevé du
                pas 0 donnait 1,724 s au recalcul contre 0,726 s au même calcul à l'aller, parce qu'au retour g et
                u arrivent froids de la garde (184 Mo) au lieu de sortir du GPU.  Le coût est T·F flottants par
                couche, 92 Mo par leçon, moins du tiers de ce que P occupe déjà.
            */
            atelier::tampon<R> s;
        };
        std::vector<garde> g_;
        std::vector<R> x_, xf_, rf_, cos_, sin_;
        /*
            Les trois tableaux du bloc du vocabulaire (chantier X9, étape 3b) : les logits, les lignes retenues de
            la dernière norme, et leur gradient.  Ce sont des tampons parce que les trois produits de ce bloc
            passeront sur le GPU, et des membres parce qu'ils se réemploient d'une leçon à l'autre : z_ fait
            Rn × V flottants, soit 160 Mo sur l'apprenti, qu'on ne redemande pas seize fois par pas.
        */
        atelier::tampon<R> z_, sel_, dsel_;
        /*
            Les tableaux de travail du MLP et de l'attention (chantier X9, étape 4a bis) : opérandes des neuf
            produits du MLP que l'étape 4b porte sur le GPU, et donc des tampons ; membres plutôt que tableaux
            locaux parce qu'un tableau local serait repris à chaque leçon et à chaque couche, alors qu'il garde la
            même taille.  Chacun est écrit en entier avant d'être lu — c'est ce que le relevé des dix premiers pas
            vérifie, puisque devenus membres ils gardent sinon les valeurs de la couche précédente.
        */
        atelier::tampon<R> a_, ds_, dg_, du_, dxn_;
        /*
            Les quatre gradients d'activations de l'attention (chantier X9, étape 8) : tampons parce qu'ils sont les
            opérandes des quatre gradients de poids que cette étape confie au GPU, et membres pour ne pas être
            repris à chaque leçon.  Pas dédoublés : la couche suivante ne les réécrit qu'après son premier
            attendre_gpu() (celui de mlp ar1), qui aura attendu ce qui est en vol.
        */
        atelier::tampon<R> dO_, dq_, dk_, dv_;
        /*
            da et s sont les deux seuls tampons de travail **dédoublés** (chantier X9, étape 7, pas 4) : le gradient
            de poids dW_down les lit, et il reste en vol pendant que la couche suivante les réécrit — ce qu'elle fait
            tout au début, avant la moindre attente.  Les couches paires emploient le jeu 0, les impaires le jeu 1,
            de sorte qu'une écriture ne touche jamais ce qu'un calcul en vol est en train de lire ; l'attente qui
            suit arrive bien avant qu'on revienne au même jeu.  Coût : 4,9 Mo pour T = 400, contre 1,8 Go pour P.
        */
        atelier::tampon<R> da_[2];
        std::unique_ptr<gulliver::metal_device::commands> cmd_;   // les produits encodés en attente du GPU
        std::vector<long> rows_;   // positions dont on calcule les logits
        long T_ = 0;

        /*
            Le même produit que mm, mais encodé pour le GPU, et seulement s'il peut l'être (chantier X9, étape 3c) :
            renvoie faux — sans rien encoder — quand les opérandes ne sont pas dans la mémoire du GPU, quand il n'y
            a pas de GPU, quand on calcule en double (Metal n'en a pas) ou quand le produit est trop petit pour que
            l'encodage soit rentable.  L'appelant fait alors appel à mm, comme avant.

            Les produits encodés s'accumulent dans une même liste de commandes, que attendre_gpu() exécute : c'est
            ce qui permet d'en porter deux qui se suivent sans attendre le GPU entre eux.  Tout code processeur qui
            lit un résultat du GPU doit appeler attendre_gpu() avant — c'est l'erreur la plus facile à commettre
            ici, et elle se verrait comme un résultat qui change d'une exécution à l'autre.
        */
        /*
            Le produit peut-il aller au GPU ?  La question se pose **avant** d'encoder quoi que ce soit, parce
            qu'un groupe de produits doit y aller en entier ou pas du tout : encoder le premier puis se replier sur
            le processeur pour le suivant referait le premier deux fois, ce qui est sans effet pour un produit qui
            écrit (beta = 0) mais **faux** pour un produit qui accumule (beta = 1), comme les gradients des poids.
        */
        bool gpu_possible(long M, long N, long K, const atelier::tampon<R>& A, const atelier::tampon<R>& B,
                          const atelier::tampon<R>& C) const
        {
            if constexpr (!std::is_same_v<R, float>) return false;
            else
            {
                if (!A.sur_gpu() || !B.sur_gpu() || !C.sur_gpu()) return false;
                if (static_cast<double>(M) * static_cast<double>(N) * static_cast<double>(K) < gpu_min_termes)
                    return false;
                return atelier::gpu_atelier() != nullptr;
            }
        }

        bool produit_gpu(bool ta, bool tb, long M, long N, long K, R alpha,
                         const atelier::tampon<R>& A, size_t offA, long lda,
                         const atelier::tampon<R>& B, size_t offB, long ldb, R beta,
                         atelier::tampon<R>& C, size_t offC, long ldc)
        {
            if constexpr (!std::is_same_v<R, float>) return false;
            else
            {
                if (!gpu_possible(M, N, K, A, B, C)) return false;
                gulliver::metal_device* gpu = atelier::gpu_atelier();
                if (!cmd_) cmd_ = gpu->begin();
                cmd_->gemm(A.vue(offA), static_cast<unsigned>(M), static_cast<unsigned>(K),
                           static_cast<unsigned>(lda), B.vue(offB), static_cast<unsigned>(N),
                           static_cast<unsigned>(ldb), C.vue(offC), static_cast<unsigned>(ldc), alpha, beta, ta, tb);
                if (profil_mm) ++gpu_noyaux;
                return true;
            }
        }

        /*
            La même question pour un **lot** de produits (chantier X9, pas 1, étape 2), et sans le seuil de
            taille : ATELIER_GPU_MIN (100 millions de termes) est calibré pour les gros produits séquentiels du
            vocabulaire et du MLP, alors qu'un lot de l'attention en fait 41 millions à T = 400 **par
            construction** — l'appliquer n'éteindrait pas une étape douteuse, il éteindrait l'étape entière.  La
            décision vient donc de l'endroit du code et du témoin ATELIER_ATTN_GPU, comme pour les quatre
            projections de l'attention, que l'étape 4b a laissées au processeur par décision de code.
        */
        bool gpu_possible_lot(const atelier::tampon<R>& A, const atelier::tampon<R>& B,
                              const atelier::tampon<R>& C) const
        {
            if constexpr (!std::is_same_v<R, float>) return false;
            else
            {
                if (!A.sur_gpu() || !B.sur_gpu() || !C.sur_gpu()) return false;
                return atelier::gpu_atelier() != nullptr;
            }
        }

        /*
            Un lot de produits de même forme, les matrices espacées de saut* flottants dans leurs tampons.  Un
            saut nul veut dire « la même matrice pour tout le lot », ce dont les clés et les valeurs de l'attention
            ont besoin : elles sont partagées par les têtes de requêtes d'un groupe.  Les trois dispositions sont
            éprouvées par test_atelier_tampon.
        */
        bool produit_gpu_lot(bool ta, bool tb, long M, long N, long K, R alpha,
                             const atelier::tampon<R>& A, size_t offA, long lda, long sautA,
                             const atelier::tampon<R>& B, size_t offB, long ldb, long sautB, R beta,
                             atelier::tampon<R>& C, size_t offC, long ldc, long sautC, long lot)
        {
            if constexpr (!std::is_same_v<R, float>) return false;
            else
            {
                if (!gpu_possible_lot(A, B, C)) return false;
                gulliver::metal_device* gpu = atelier::gpu_atelier();
                if (!cmd_) cmd_ = gpu->begin();
                cmd_->gemm_batch(A.vue(offA), static_cast<unsigned>(M), static_cast<unsigned>(K),
                                 static_cast<unsigned>(lda), static_cast<unsigned>(sautA), B.vue(offB),
                                 static_cast<unsigned>(N), static_cast<unsigned>(ldb),
                                 static_cast<unsigned>(sautB), C.vue(offC), static_cast<unsigned>(ldc),
                                 static_cast<unsigned>(sautC), alpha, beta, ta, tb, static_cast<unsigned>(lot));
                if (profil_mm) ++gpu_noyaux;
                return true;
            }
        }

        // Exécute ce qui a été encodé et attend le GPU ; sans effet si rien ne l'a été.
        /*
            Envoie au GPU ce qui est encodé **sans l'attendre**, et garde la liste ouverte pour la suite : le
            processeur reprend aussitôt, et le GPU travaille pendant ce temps.  La file Metal étant sérielle, le
            prochain attendre_gpu() attend aussi ce qui est parti par ici — ce qui donne gratuitement l'attente
            décalée que l'étape 7 cherchait.  À n'employer que pour un résultat que personne ne lit avant cette
            prochaine attente : les gradients de poids, qui ne servent qu'à la fin du lot.
        */
        void envoyer_gpu(site_envoi site)
        {
            if (!cmd_) return;
            if (!recouvrir) { attendre_gpu(PH_ATT_FIN); return; }
            // L'ordre des envois de la passe : le trou n° i s'est produit après le i-ième tampon, donc après le
            // site enregistré ici.  Un cran d'écart attribuerait chaque trou au site voisin.
            if (profil_mm) sites_.push_back(site);
            cmd_->flush();
        }

        void attendre_gpu(phase_id ou)
        {
            if (!cmd_) return;
            chrono_phase ph(ou);   // comptée en plus : elle est à l'intérieur d'avant et d'arriere
            cmd_->finish();
            // Ce que le GPU a passé à calculer cette passe (étape 11, pas 0) ; sous le relevé seulement, pour ne
            // pas ajouter un appel par attente aux mesures de vitesse.
            if (profil_mm)
            {
                gpu_ns += static_cast<uint64_t>(cmd_->gpu_milliseconds() * 1e6);
                gpu_busy_ns += static_cast<uint64_t>(cmd_->gpu_busy_milliseconds() * 1e6);
                ++gpu_passes;
                // Les trous de la passe, dans l'ordre d'envoi : le dernier tampon est celui que finish() vient
                // d'attendre, et il n'a pas de trou après lui, d'où n-1 trous pour n tampons.
                double gaps[64];
                const long n = cmd_->gpu_gaps(gaps, 64);
                for (long i = 0; i < n; ++i)
                {
                    const int64_t ns = static_cast<int64_t>(gaps[i] * 1e6);
                    if (ns < 0) chevauchements_ns += ns;
                    if (i < static_cast<long>(sites_.size())) trous_ns[sites_[static_cast<size_t>(i)]] += ns;
                    else trous_perdus_ns += ns;
                }
                sites_.clear();
            }
            cmd_.reset();
        }

        // L'ordre des sites d'envoi de la passe courante (relevé seulement).
        std::vector<site_envoi> sites_;

        std::vector<R> dn_;   // le retour à travers une norme de q ou de k

        void tables(long T)
        {
            const forme& f = w.f;
            const long half = f.rope_dims / 2;
            cos_.assign(static_cast<size_t>(T * half), R(0));
            sin_.assign(static_cast<size_t>(T * half), R(0));
            const double theta_scale = std::pow(f.rope_base, -2.0 / static_cast<double>(f.rope_dims));
            for (long pos = 0; pos < T; ++pos)
            {
                double tp = 1.0;
                for (long i = 0; i < half; ++i)
                {
                    // Comme cpu_runtime::ensure_rope : l'angle en float, multiplié par le facteur d'échelle.
                    const float theta = static_cast<float>(f.rope_freq_scale)
                        * static_cast<float>(static_cast<double>(pos) * tp);
                    cos_[static_cast<size_t>(pos * half + i)] = static_cast<R>(std::cos(theta) * f.rope_attn_factor);
                    sin_[static_cast<size_t>(pos * half + i)] = static_cast<R>(std::sin(theta) * f.rope_attn_factor);
                    tp *= theta_scale;
                }
            }
        }

        // Rotation des positions (paires consécutives, ou moitiés de tête pour Qwen3) de rows lignes de heads têtes ; inverse : la transposée.
        void rope(R* x, long T, long heads, bool inverse) const
        {
            chrono_phase ph(PH_EL_ROPE);   // tous les sites d'un coup : quatre appels par couche, aucun dans pour(H, …)
            const forme& f = w.f;
            const long half = f.rope_dims / 2, hd = f.hd;
            const long pas = f.moities ? 1 : 2, ecart = f.moities ? half : 1;
            par(T, [&](long t) {
                const R* c = cos_.data() + t * half;
                const R* s = sin_.data() + t * half;
                for (long h = 0; h < heads; ++h)
                {
                    R* v = x + (t * heads + h) * hd;
                    for (long i = 0; i < half; ++i)
                    {
                        const R x0 = v[pas * i], x1 = v[pas * i + ecart];
                        if (!inverse)
                        {
                            v[pas * i] = x0 * c[i] - x1 * s[i];
                            v[pas * i + ecart] = x0 * s[i] + x1 * c[i];
                        }
                        else
                        {
                            v[pas * i] = x0 * c[i] + x1 * s[i];
                            v[pas * i + ecart] = -x0 * s[i] + x1 * c[i];
                        }
                    }
                }
            });
        }

        // T lignes de D nombres (D = 0 : la largeur du modèle) ; Qwen3 y passe aussi chaque tête de q et de k.
        void rmsnorm(const R* x, const R* gamma, R* y, R* rinv, long T, long D = 0) const
        {
            chrono_phase ph(PH_EL_RMSNORM);
            if (D == 0) D = w.f.D;
            const R eps = static_cast<R>(w.f.eps);
            par(T, [&](long t) {
                const R* xr = x + t * D;
                R ss = 0;
                for (long i = 0; i < D; ++i) ss += xr[i] * xr[i];
                const R r = R(1) / std::sqrt(ss / static_cast<R>(D) + eps);
                rinv[t] = r;
                for (long i = 0; i < D; ++i) y[t * D + i] = xr[i] * r * gamma[i];
            });
        }

        // dx (ajouté) et dgamma (ajouté) de y = x · r · gamma.
        void rmsnorm_back(const R* x, const R* gamma, const R* rinv, const R* dy, R* dx, R* dgamma, long T, long D = 0) const
        {
            if (D == 0) D = w.f.D;
            std::vector<R> dg(static_cast<size_t>(T * D));
            par(T, [&](long t) {
                const R* xr = x + t * D;
                const R* dyr = dy + t * D;
                const R r = rinv[t];
                R dot = 0;
                for (long i = 0; i < D; ++i) dot += dyr[i] * gamma[i] * xr[i];
                const R k = r * r * r * dot / static_cast<R>(D);
                for (long i = 0; i < D; ++i)
                {
                    dx[t * D + i] += r * dyr[i] * gamma[i] - k * xr[i];
                    dg[static_cast<size_t>(t * D + i)] = dyr[i] * xr[i] * r;
                }
            });
            for (long t = 0; t < T; ++t)
                for (long i = 0; i < D; ++i) dgamma[i] += dg[static_cast<size_t>(t * D + i)];
        }

        /*
            La passe avant sur tokens ; rows : les positions dont on veut les logits (dans z_, rows × V, déjà divisés
            par le multiplicateur des logits).
        */
        void avant(const std::vector<int>& tokens, const std::vector<long>& rows)
        {
            const forme& f = w.f;
            const long T = static_cast<long>(tokens.size()), D = f.D, Dq = f.Dq(), Dkv = f.Dkv(), F = f.F;
            const long H = f.H, hd = f.hd, grp = f.H / f.KVH;
            T_ = T;
            rows_ = rows;
            tables(T);
            x_.assign(static_cast<size_t>(T * D), R(0));
            for (long t = 0; t < T; ++t)
            {
                const R* e = w.p(w.E) + static_cast<size_t>(tokens[static_cast<size_t>(t)]) * static_cast<size_t>(D);
                for (long i = 0; i < D; ++i) x_[static_cast<size_t>(t * D + i)] = e[i] * static_cast<R>(f.es);
            }
            g_.resize(static_cast<size_t>(f.L));
            const R as = static_cast<R>(f.as != 0.0 ? f.as : 1.0 / std::sqrt(static_cast<double>(hd)));
            const R rs = static_cast<R>(f.rs);
            for (long li = 0; li < f.L; ++li)
            {
                if (fen) fen->presenter(li);
                const auto& c = w.c[static_cast<size_t>(li)];
                garde& G = g_[static_cast<size_t>(li)];
                G.x = x_;
                G.r1.resize(static_cast<size_t>(T));
                G.xn.dimensionner(static_cast<size_t>(T * D));
                rmsnorm(x_.data(), w.p(c.an), G.xn.data(), G.r1.data(), T);
                G.q.dimensionner(static_cast<size_t>(T * Dq));
                G.k.dimensionner(static_cast<size_t>(T * Dkv));
                G.v.dimensionner(static_cast<size_t>(T * Dkv));
                mm(false, true, T, Dq, D, R(1), G.xn.data(), D, w.p(c.wq), D, R(0), G.q.data(), Dq);
                mm(false, true, T, Dkv, D, R(1), G.xn.data(), D, w.p(c.wk), D, R(0), G.k.data(), Dkv);
                mm(false, true, T, Dkv, D, R(1), G.xn.data(), D, w.p(c.wv), D, R(0), G.v.data(), Dkv);
                if (f.normes_qk)
                {
                    const auto normer = [&](atelier::tampon<R>& y, atelier::tampon<R>& avant_norme,
                                            std::vector<R>& ri, size_t gamma, long tetes) {
                        avant_norme.dimensionner(static_cast<size_t>(T * tetes * hd));
                        std::copy_n(y.data(), T * tetes * hd, avant_norme.data());
                        ri.resize(static_cast<size_t>(T * tetes));
                        rmsnorm(avant_norme.data(), w.p(gamma), y.data(), ri.data(), T * tetes, hd);
                    };
                    normer(G.q, G.q0, G.rq, c.qn, H);
                    normer(G.k, G.k0, G.rk, c.kn, f.KVH);
                }
                rope(G.q.data(), T, H, false);
                rope(G.k.data(), T, f.KVH, false);
                G.P.assign(static_cast<size_t>(H * T * T), R(0));
                G.O.assign(static_cast<size_t>(T * Dq), R(0));
                /*
                    L'attention de la couche (chantier X9, pas 1, étape 2).  Ses produits sont petits et nombreux —
                    un par tête, 20 MFLOP à T = 400, quand une latence d'envoi en coûte l'équivalent — et ils ne
                    valent d'être portés qu'en **lots** : le pas 0 avait mesuré MPS deux à trois fois plus lent sur
                    seize noyaux à la file, et la 9.0.4 l'a égalé ou dépassé dès que les têtes tiennent dans un
                    seul noyau.

                    Un lot **par groupe de têtes de clés**, et non un seul pour les H têtes : les clés et les
                    valeurs sont partagées par les grp têtes de requêtes d'un groupe, de sorte qu'un lot unique
                    ferait lire la même tête de clés par toutes.  Les requêtes et la sortie sont entrelacées (pas
                    de Dq, matrices espacées de hd), les clés et les valeurs répétées (espacement nul) : trois
                    dispositions que test_atelier_tampon éprouve, parce que rien ne garantissait que MPS les
                    accepte.

                    Le softmax causal reste sur le processeur, dans sa région parallèle : la mémoire étant unifiée,
                    il lit et écrit P entre les deux lots **sans aucune copie**.  Le porter demanderait un noyau
                    Metal dont l'exp ne rendrait pas le dernier bit de std::exp, et il ne pèse que 7,5 % du pas.
                */
                // Le softmax d'une tête, écrit une fois pour les deux chemins : le dupliquer serait deux fois la
                // même occasion de se tromper.
                auto softmax_tete = [&](long h) {
                    chrono_part ps(attn_soft_ns[0]);
                    R* P = G.P.data() + static_cast<size_t>(h) * T * T;
                    for (long i = 0; i < T; ++i)
                    {
                        R* row = P + i * T;
                        R mx = row[0];
                        for (long j = 1; j <= i; ++j) mx = std::max(mx, row[j]);
                        R sum = 0;
                        for (long j = 0; j <= i; ++j) { row[j] = std::exp(row[j] - mx); sum += row[j]; }
                        const R inv = R(1) / sum;
                        for (long j = 0; j <= i; ++j) row[j] *= inv;
                        for (long j = i + 1; j < T; ++j) row[j] = 0;
                    }
                };
                const bool attn_av = attn_gpu && gpu_possible_lot(G.q, G.k, G.P)
                    && gpu_possible_lot(G.P, G.v, G.O);
                { chrono_mural ch(0);
                if (attn_av)
                {
                    { chrono_part pp(attn_prod_ns[0]);
                    for (long kg = 0; kg < f.KVH; ++kg)
                        produit_gpu_lot(false, true, T, T, hd, as, G.q,
                                        static_cast<size_t>(kg) * grp * hd, Dq, hd, G.k,
                                        static_cast<size_t>(kg) * hd, Dkv, 0, R(0), G.P,
                                        static_cast<size_t>(kg) * grp * T * T, T, T * T, grp);
                    attendre_gpu(PH_ATT_ATTN_S); }
                    pour(H, softmax_tete);
                    { chrono_part pp(attn_prod_ns[0]);
                    for (long kg = 0; kg < f.KVH; ++kg)
                        produit_gpu_lot(false, false, T, hd, T, R(1), G.P,
                                        static_cast<size_t>(kg) * grp * T * T, T, T * T, G.v,
                                        static_cast<size_t>(kg) * hd, Dkv, 0, R(0), G.O,
                                        static_cast<size_t>(kg) * grp * hd, Dq, hd, grp);
                    attendre_gpu(PH_ATT_ATTN_O); }
                }
                else
                    pour(H, [&](long h) {
                        const long kg = h / grp;
                        R* P = G.P.data() + static_cast<size_t>(h) * T * T;
                        { chrono_part pp(attn_prod_ns[0]);
                        mm(false, true, T, T, hd, as, G.q.data() + h * hd, Dq, G.k.data() + kg * hd, Dkv,
                           R(0), P, T); }
                        softmax_tete(h);
                        { chrono_part pp(attn_prod_ns[0]);
                        mm(false, false, T, hd, T, R(1), P, T, G.v.data() + kg * hd, Dkv, R(0),
                           G.O.data() + h * hd, Dq); }
                    });
                }
                a_.dimensionner(static_cast<size_t>(T * D));
                atelier::tampon<R>& a = a_;
                mm(false, true, T, D, Dq, R(1), G.O.data(), Dq, w.p(c.wo), Dq, R(0), a.data(), D);
                { chrono_phase ph(PH_EL_AJOUTS);
                for (size_t i = 0; i < x_.size(); ++i) x_[i] += rs * a[i]; }
                G.xm = x_;
                G.r2.resize(static_cast<size_t>(T));
                G.xn2.dimensionner(static_cast<size_t>(T * D));
                rmsnorm(x_.data(), w.p(c.fn), G.xn2.data(), G.r2.data(), T);
                G.g.dimensionner(static_cast<size_t>(T * F));
                G.u.dimensionner(static_cast<size_t>(T * F));
                /*
                    Le MLP sur le GPU (chantier X9, étape 4b) : 43,8 % du temps d'entraînement, et le seul endroit
                    où le GPU gagne nettement (×1,85 sur ces deux projections).  Les deux se suivent sans rien
                    entre elles : un seul envoi, une seule attente, que la porte SiLU impose juste après puisqu'elle
                    lit g et u sur le processeur.  Dans un groupe, tous les produits passent ou aucun.
                */
                const bool mlp_av = gpu_possible(T, F, D, G.xn2, w.all, G.g) && gpu_possible(T, F, D, G.xn2, w.all, G.u);
                if (mlp_av)
                {
                    produit_gpu(false, true, T, F, D, R(1), G.xn2, 0, D, w.all, c.wg, D, R(0), G.g, 0, F);
                    produit_gpu(false, true, T, F, D, R(1), G.xn2, 0, D, w.all, c.wu, D, R(0), G.u, 0, F);
                    attendre_gpu(PH_ATT_MLP_GU);
                }
                else
                {
                    mm(false, true, T, F, D, R(1), G.xn2.data(), D, w.p(c.wg), D, R(0), G.g.data(), F);
                    mm(false, true, T, F, D, R(1), G.xn2.data(), D, w.p(c.wu), D, R(0), G.u.data(), F);
                }
                // La passe avant attend son produit tout de suite : le jeu employé n'importe pas, et elle a
                // terminé avant que la passe arrière commence.
                // s est gardé pour la passe arrière (étape 10) : chaque couche a le sien, donc l'astuce de
                // parité des tampons de l'étape 7 n'a plus lieu d'être pour lui — plus personne ne réécrit ce
                // qu'un gradient de poids en vol est en train de lire.
                G.s.dimensionner(static_cast<size_t>(T * F));
                atelier::tampon<R>& s = G.s;
                { chrono_phase ph(PH_EL_SILU);
                par(T, [&](long t) {
                    for (long i = t * F; i < (t + 1) * F; ++i)
                    {
                        const R gv = G.g[static_cast<size_t>(i)];
                        s[static_cast<size_t>(i)] = gv / (R(1) + std::exp(-gv)) * G.u[static_cast<size_t>(i)];
                    }
                }); }
                // La descente du MLP, seule : l'addition qui suit lit a sur le processeur.
                if (produit_gpu(false, true, T, D, F, R(1), G.s, 0, F, w.all, c.wd, F, R(0), a_, 0, D))
                    attendre_gpu(PH_ATT_MLP_DOWN);
                else
                    mm(false, true, T, D, F, R(1), s.data(), F, w.p(c.wd), F, R(0), a.data(), D);
                { chrono_phase ph(PH_EL_AJOUTS);
                for (size_t i = 0; i < x_.size(); ++i) x_[i] += rs * a[i]; }
            }
            xf_.resize(static_cast<size_t>(T * D));
            rf_.resize(static_cast<size_t>(T));
            rmsnorm(x_.data(), w.p(w.on), xf_.data(), rf_.data(), T);
            const long Rn = static_cast<long>(rows.size());
            sel_.dimensionner(static_cast<size_t>(Rn * D));
            for (long r = 0; r < Rn; ++r)
                std::copy_n(xf_.data() + rows[static_cast<size_t>(r)] * D, D, sel_.data() + r * D);
            z_.dimensionner(static_cast<size_t>(Rn * f.V));
            // Le bloc du vocabulaire : le plus gros produit de la passe avant (quarante mille millions de termes
            // sur une leçon moyenne), porté sur le GPU quand il peut l'être.  La perte lit z_ juste après, d'où
            // l'attente avant de rendre la main.
            const R ls_e = static_cast<R>(1.0 / f.ls);
            if (produit_gpu(false, true, Rn, f.V, D, ls_e, sel_, 0, D, w.all, w.E, D, R(0), z_, 0, f.V))
                attendre_gpu(PH_ATT_VOC_AV);
            else
                mm(false, true, Rn, f.V, D, ls_e, sel_.data(), D, w.p(w.E), D, R(0), z_.data(), f.V);
        }

        /*
            Perte (somme sur les rows lignes) et accord ; remplace z_ par dperte/dz, multiplié par scale.

            Sans cible douce, c'est l'entropie croisée contre targets : le seul token que le maître a choisi.
            Avec une cible douce (chantier X1), c'est l'entropie croisée contre la distribution du maître, mélangée
            à la précédente : q = (1 - lambda) · dur + lambda · douce, la douce étant les k tokens gardés par le
            maître, renormalisés sur eux-mêmes.  Les deux ont le même gradient par rapport aux logits, p - q, ce
            qui ne change rien à la passe arrière.  L'accord reste le même dans les deux cas : la part des lignes
            où le token le plus probable de l'élève est celui que le maître a choisi, le seul chiffre qui compte
            pour un brouillon gardé.
        */
        double perte(const std::vector<int>& targets, long& accords, R scale, const cible_douce* douce = nullptr)
        {
            const long V = w.f.V, Rn = static_cast<long>(targets.size());
            std::vector<double> l(static_cast<size_t>(Rn));
            std::vector<char> ok(static_cast<size_t>(Rn));
            const long kd = douce ? douce->k : 0;
            const double lam = douce ? douce->lambda : 0.0;
            par(Rn, [&](long r) {
                R* z = z_.data() + r * V;
                const long best = static_cast<long>(std::max_element(z, z + V) - z);
                const R mx = z[best];
                const int t = targets[static_cast<size_t>(r)];
                const R zt = z[t];
                // Les logits bruts des tokens du maître, avant que z ne devienne des exponentielles.
                std::vector<double> zs(static_cast<size_t>(kd)), qn(static_cast<size_t>(kd));
                double masse = 0;
                for (long j = 0; j < kd; ++j)
                {
                    const int tj = douce->tok[r * kd + j];
                    zs[static_cast<size_t>(j)] = static_cast<double>(z[tj]);
                    qn[static_cast<size_t>(j)] = static_cast<double>(douce->prob[r * kd + j]);
                    masse += qn[static_cast<size_t>(j)];
                }
                if (masse > 0) for (double& q : qn) q /= masse;
                // Une exponentielle par logit, gardée pour le gradient ; la somme en double.
                double sum = 0;
                for (long i = 0; i < V; ++i) { z[i] = std::exp(z[i] - mx); sum += static_cast<double>(z[i]); }
                const double lsum = std::log(sum);
                double perte_r = (1.0 - lam) * (lsum - static_cast<double>(zt - mx));
                for (long j = 0; j < kd; ++j)
                    perte_r += lam * qn[static_cast<size_t>(j)] * (lsum - (zs[static_cast<size_t>(j)] - static_cast<double>(mx)));
                l[static_cast<size_t>(r)] = perte_r;
                ok[static_cast<size_t>(r)] = best == t;
                const R k = static_cast<R>(1.0 / sum) * scale;
                for (long i = 0; i < V; ++i) z[i] *= k;
                z[t] -= static_cast<R>((1.0 - lam)) * scale;
                for (long j = 0; j < kd; ++j)
                    z[douce->tok[r * kd + j]] -= static_cast<R>(lam * qn[static_cast<size_t>(j)]) * scale;
            });
            double total = 0;
            for (long r = 0; r < Rn; ++r) { total += l[static_cast<size_t>(r)]; accords += ok[static_cast<size_t>(r)]; }
            return total;
        }

        // La passe arrière, depuis z_ (dperte/dz) : ajoute les gradients dans d (même disposition que w).
        void arriere(const std::vector<int>& tokens, poids<R>& d)
        {
            const forme& f = w.f;
            const long T = T_, D = f.D, Dq = f.Dq(), Dkv = f.Dkv(), F = f.F, H = f.H, hd = f.hd, grp = f.H / f.KVH;
            const long Rn = static_cast<long>(rows_.size());
            const R ls = static_cast<R>(1.0 / f.ls), rs = static_cast<R>(f.rs);
            const R as = static_cast<R>(f.as != 0.0 ? f.as : 1.0 / std::sqrt(static_cast<double>(hd)));
            // Les logits : z = sel · Eᵀ · ls.
            sel_.dimensionner(static_cast<size_t>(Rn * D));
            dsel_.dimensionner(static_cast<size_t>(Rn * D));
            for (long r = 0; r < Rn; ++r)
                std::copy_n(xf_.data() + rows_[static_cast<size_t>(r)] * D, D, sel_.data() + r * D);
            /*
                Les deux gradients du bloc du vocabulaire, encodés à la suite quand le GPU les prend : une seule
                attente pour les deux, au lieu d'une par produit.  L'attente vient avant les replis sur mm, pour
                qu'aucun calcul du processeur ne puisse lire ce que le GPU n'a pas fini d'écrire.
            */
            /*
                L'ordre d'encodage compte (chantier X9, étape 7) : dsel est sur le chemin critique — la passe
                arrière des couches l'attend —, tandis que dE ne sera lu qu'à la fin du lot, par la norme et par
                AdamW.  Le chemin critique part donc le premier, pour qu'une attente placée entre les deux
                n'attende que lui.  Les deux produits sont indépendants : cibles différentes, mêmes opérandes en
                lecture seule.
            */
            const bool e2 = produit_gpu(false, false, Rn, D, f.V, ls, z_, 0, f.V, w.all, w.E, D, R(0), dsel_, 0, D);
            attendre_gpu(PH_ATT_VOC_AR);
            // dE part sans qu'on l'attende : il ne sera lu qu'à la fin du lot, et z_ comme sel_ ne seront réécrits
            // qu'à la leçon suivante.  L'attente de fin de passe arrière le rattrape, après les 28 couches.
            const bool e1 = fen || produit_gpu(true, false, f.V, D, Rn, ls, z_, 0, f.V, sel_, 0, D, R(1), d.all, d.E, D);
            if (!fen) envoyer_gpu(SE_VOC_DE);
            if (!e1) mm(true, false, f.V, D, Rn, ls, z_.data(), f.V, sel_.data(), D, R(1), d.p(d.E), D);
            if (!e2) mm(false, false, Rn, D, f.V, ls, z_.data(), f.V, w.p(w.E), D, R(0), dsel_.data(), D);
            std::vector<R> dxf(static_cast<size_t>(T * D), R(0)), dx(static_cast<size_t>(T * D), R(0));
            for (long r = 0; r < Rn; ++r)
                for (long i = 0; i < D; ++i) dxf[static_cast<size_t>(rows_[static_cast<size_t>(r)] * D + i)] += dsel_[static_cast<size_t>(r * D + i)];
            rmsnorm_back(x_.data(), w.p(w.on), rf_.data(), dxf.data(), dx.data(), d.p(d.on), T);

            // da garde ses deux jeux (le dW_down en vol lit celui de la couche d'avant) ; s n'en a plus besoin,
            // chaque couche ayant le sien dans sa garde (étape 10).
            for (int j = 0; j < 2; ++j) da_[j].dimensionner(static_cast<size_t>(T * D));
            ds_.dimensionner(static_cast<size_t>(T * F));
            dg_.dimensionner(static_cast<size_t>(T * F));
            du_.dimensionner(static_cast<size_t>(T * F));
            dxn_.dimensionner(static_cast<size_t>(T * D));
            atelier::tampon<R>& ds = ds_;
            atelier::tampon<R>& dg = dg_;
            atelier::tampon<R>& du = du_;
            atelier::tampon<R>& dxn = dxn_;
            dO_.dimensionner(static_cast<size_t>(T * Dq));
            dq_.dimensionner(static_cast<size_t>(T * Dq));
            dk_.dimensionner(static_cast<size_t>(T * Dkv));
            dv_.dimensionner(static_cast<size_t>(T * Dkv));
            atelier::tampon<R>& dO = dO_;
            atelier::tampon<R>& dq = dq_;
            atelier::tampon<R>& dk = dk_;
            atelier::tampon<R>& dv = dv_;
            for (long li = f.L - 1; li >= 0; --li)
            {
                if (fen) fen->presenter(li);
                const auto& c = w.c[static_cast<size_t>(li)];
                const auto& cd = d.c[static_cast<size_t>(li)];
                garde& G = g_[static_cast<size_t>(li)];
                // Le jeu de da de cette couche : l'autre est peut-être encore lu par le dW_down en vol.
                const int jeu = static_cast<int>(li & 1);
                atelier::tampon<R>& da = da_[jeu];
                atelier::tampon<R>& s = G.s;   // calculé à l'aller et gardé (étape 10)
                if (!s_gardee)
                {
                    // Le témoin : refaire ce que l'aller a déjà fait, dans le même tampon et aux mêmes valeurs.
                    chrono_phase ph(PH_EL_SILU);
                    par(T, [&](long t) {
                        for (long i = t * F; i < (t + 1) * F; ++i)
                        {
                            const R gv = G.g[static_cast<size_t>(i)];
                            s[static_cast<size_t>(i)] = gv / (R(1) + std::exp(-gv)) * G.u[static_cast<size_t>(i)];
                        }
                    });
                }
                // La montée : x += rs · (silu(g) · u) · Wdᵀ.
                { chrono_phase ph(PH_EL_AJOUTS);
                for (size_t i = 0; i < da.size(); ++i) da[i] = rs * dx[i]; }
                // Les deux produits de la descente au retour : un envoi, une attente — les dérivées de SiLU qui
                // suivent lisent ds sur le processeur.
                const bool mlp_ar1 = gpu_possible(D, F, T, da, s, d.all) && gpu_possible(T, F, D, da, w.all, ds_);
                if (mlp_ar1)
                {
                    // ds d'abord : les dérivées de SiLU qui suivent le lisent sur le processeur.  dW_down ensuite :
                    // rien ne le lit avant la fin du lot (étape 7).
                    produit_gpu(false, false, T, F, D, R(1), da, 0, D, w.all, c.wd, F, R(0), ds_, 0, F);
                    attendre_gpu(PH_ATT_MLP_AR1);
                    // dW_down part sans qu'on l'attende : il lit da et s du jeu de cette couche, que la couche
                    // suivante ne touche pas (elle emploie l'autre jeu), et l'attente d'après le rattrape.
                    produit_gpu(true, false, D, F, T, R(1), da, 0, D, s, 0, F, R(1), d.all, cd.wd, F);
                    envoyer_gpu(SE_MLP_DOWN);
                }
                else
                {
                    mm(true, false, D, F, T, R(1), da.data(), D, s.data(), F, R(1), d.p(cd.wd), F);
                    mm(false, false, T, F, D, R(1), da.data(), D, w.p(c.wd), F, R(0), ds.data(), F);
                }
                { chrono_phase ph(PH_EL_SILU_AR);
                par(T, [&](long t) {
                    for (long i = t * F; i < (t + 1) * F; ++i)
                    {
                        const size_t k = static_cast<size_t>(i);
                        const R gv = G.g[k], sg = R(1) / (R(1) + std::exp(-gv));
                        du[k] = ds[k] * gv * sg;
                        dg[k] = ds[k] * G.u[k] * sg * (R(1) + gv * (R(1) - sg));
                    }
                }); }
                /*
                    Les quatre produits de la porte et de la montée au retour : un seul envoi.  L'ordre compte — le
                    troisième écrit dxn avec beta = 0 et le quatrième l'accumule avec beta = 1 —, et MPS exécute les
                    produits d'un même envoi dans l'ordre où ils y sont entrés, chacun voyant ce que le précédent a
                    écrit.  Un repli partiel donnerait n'importe quoi : d'où « tous ou aucun ».
                */
                const bool mlp_ar2 = gpu_possible(F, D, T, dg_, G.xn2, d.all) && gpu_possible(F, D, T, du_, G.xn2, d.all)
                    && gpu_possible(T, D, F, dg_, w.all, dxn_) && gpu_possible(T, D, F, du_, w.all, dxn_);
                if (mlp_ar2)
                {
                    // Les deux dxn d'abord — ils sont le chemin critique, et leur ordre entre eux reste imposé
                    // (beta = 0 puis beta = 1) ; les deux gradients de poids ensuite (étape 7).
                    produit_gpu(false, false, T, D, F, R(1), dg_, 0, F, w.all, c.wg, D, R(0), dxn_, 0, D);
                    produit_gpu(false, false, T, D, F, R(1), du_, 0, F, w.all, c.wu, D, R(1), dxn_, 0, D);
                    attendre_gpu(PH_ATT_MLP_AR2);
                    /*
                        Les deux gradients de poids partent sans qu'on les attende.  Ce qu'ils lisent le permet :
                        G.xn2 appartient à la garde de cette couche et personne ne le réécrit, dg_ et du_ ne seront
                        réécrits qu'après le prochain attendre_gpu() (celui de mlp ar1, à la couche suivante), qui
                        les aura donc attendus.  Pendant ce temps, le processeur fait toute l'attention de la couche.
                    */
                    produit_gpu(true, false, F, D, T, R(1), dg_, 0, F, G.xn2, 0, D, R(1), d.all, cd.wg, D);
                    produit_gpu(true, false, F, D, T, R(1), du_, 0, F, G.xn2, 0, D, R(1), d.all, cd.wu, D);
                    envoyer_gpu(SE_MLP_GU);
                }
                else
                {
                    mm(true, false, F, D, T, R(1), dg.data(), F, G.xn2.data(), D, R(1), d.p(cd.wg), D);
                    mm(true, false, F, D, T, R(1), du.data(), F, G.xn2.data(), D, R(1), d.p(cd.wu), D);
                    mm(false, false, T, D, F, R(1), dg.data(), F, w.p(c.wg), D, R(0), dxn.data(), D);
                    mm(false, false, T, D, F, R(1), du.data(), F, w.p(c.wu), D, R(1), dxn.data(), D);
                }
                rmsnorm_back(G.xm.data(), w.p(c.fn), G.r2.data(), dxn.data(), dx.data(), d.p(cd.fn), T);
                // L'attention : x += rs · O · Woᵀ.
                { chrono_phase ph(PH_EL_AJOUTS);
                for (size_t i = 0; i < da.size(); ++i) da[i] = rs * dx[i]; }
                // dW_o part au GPU sans qu'on l'attende, et le processeur enchaîne aussitôt sur dO, qui est le
                // chemin critique (les têtes le lisent) et où le GPU serait plus lent.
                if (attn_dw_gpu && gpu_possible(D, Dq, T, da, G.O, d.all))
                {
                    produit_gpu(true, false, D, Dq, T, R(1), da, 0, D, G.O, 0, Dq, R(1), d.all, cd.wo, Dq);
                    envoyer_gpu(SE_ATTN_DWO);
                }
                else
                    mm(true, false, D, Dq, T, R(1), da.data(), D, G.O.data(), Dq, R(1), d.p(cd.wo), Dq);
                mm(false, false, T, Dq, D, R(1), da.data(), D, w.p(c.wo), Dq, R(0), dO.data(), Dq);
                std::fill(dk.begin(), dk.end(), R(0));
                std::fill(dv.begin(), dv.end(), R(0));
                // Une tête de clés à la fois par fil : ses têtes de requêtes ajoutent dans les mêmes dk et dv.
                { chrono_mural ch(1);
                pour(f.KVH, [&](long kg) {
                    std::vector<R> dP(static_cast<size_t>(T * T));
                    for (long h = kg * grp; h < (kg + 1) * grp; ++h)
                    {
                        const R* P = G.P.data() + static_cast<size_t>(h * T * T);
                        { chrono_part pp(attn_prod_ns[1]);
                        mm(false, true, T, T, hd, R(1), dO.data() + h * hd, Dq, G.v.data() + kg * hd, Dkv, R(0), dP.data(), T);
                        mm(true, false, T, hd, T, R(1), P, T, dO.data() + h * hd, Dq, R(1), dv.data() + kg * hd, Dkv); }
                        { chrono_part ps(attn_soft_ns[1]);
                        for (long i = 0; i < T; ++i)
                        {
                            R* dr = dP.data() + i * T;
                            const R* pr = P + i * T;
                            R dot = 0;
                            for (long j = 0; j <= i; ++j) dot += dr[j] * pr[j];
                            for (long j = 0; j <= i; ++j) dr[j] = pr[j] * (dr[j] - dot) * as;
                            for (long j = i + 1; j < T; ++j) dr[j] = 0;
                        } }
                        { chrono_part pp(attn_prod_ns[1]);
                        mm(false, false, T, hd, T, R(1), dP.data(), T, G.k.data() + kg * hd, Dkv, R(0), dq.data() + h * hd, Dq);
                        mm(true, false, T, hd, T, R(1), dP.data(), T, G.q.data() + h * hd, Dq, R(1), dk.data() + kg * hd, Dkv); }
                    }
                }); }
                rope(dq.data(), T, H, true);
                rope(dk.data(), T, f.KVH, true);
                if (f.normes_qk)
                {
                    const auto retour = [&](atelier::tampon<R>& dy, const atelier::tampon<R>& avant_norme,
                                            const std::vector<R>& ri, size_t gamma, size_t dgamma, long tetes) {
                        dn_.assign(static_cast<size_t>(T * tetes * hd), R(0));
                        rmsnorm_back(avant_norme.data(), w.p(gamma), ri.data(), dy.data(), dn_.data(), d.p(dgamma),
                                     T * tetes, hd);
                        std::copy_n(dn_.data(), T * tetes * hd, dy.data());
                    };
                    retour(dq, G.q0, G.rq, c.qn, cd.qn, H);
                    retour(dk, G.k0, G.rk, c.kn, cd.kn, f.KVH);
                }
                /*
                    Les trois gradients de poids des projections d'entrée : au GPU, en vol, puis le processeur
                    enchaîne sur les trois dxn, qui sont le chemin critique.  « Tous ou aucun » : gpu_possible
                    répond pour les trois avant qu'on encode, sinon un repli partiel compterait deux fois un
                    gradient qui s'accumule (le défaut trouvé à l'étape 4b).
                */
                const bool attn_dw = attn_dw_gpu && gpu_possible(Dq, D, T, dq, G.xn, d.all)
                    && gpu_possible(Dkv, D, T, dk, G.xn, d.all) && gpu_possible(Dkv, D, T, dv, G.xn, d.all);
                if (attn_dw)
                {
                    produit_gpu(true, false, Dq, D, T, R(1), dq, 0, Dq, G.xn, 0, D, R(1), d.all, cd.wq, D);
                    produit_gpu(true, false, Dkv, D, T, R(1), dk, 0, Dkv, G.xn, 0, D, R(1), d.all, cd.wk, D);
                    produit_gpu(true, false, Dkv, D, T, R(1), dv, 0, Dkv, G.xn, 0, D, R(1), d.all, cd.wv, D);
                    envoyer_gpu(SE_ATTN_DWQKV);
                }
                else
                {
                    mm(true, false, Dq, D, T, R(1), dq.data(), Dq, G.xn.data(), D, R(1), d.p(cd.wq), D);
                    mm(true, false, Dkv, D, T, R(1), dk.data(), Dkv, G.xn.data(), D, R(1), d.p(cd.wk), D);
                    mm(true, false, Dkv, D, T, R(1), dv.data(), Dkv, G.xn.data(), D, R(1), d.p(cd.wv), D);
                }
                mm(false, false, T, D, Dq, R(1), dq.data(), Dq, w.p(c.wq), D, R(0), dxn.data(), D);
                mm(false, false, T, D, Dkv, R(1), dk.data(), Dkv, w.p(c.wk), D, R(1), dxn.data(), D);
                mm(false, false, T, D, Dkv, R(1), dv.data(), Dkv, w.p(c.wv), D, R(1), dxn.data(), D);
                rmsnorm_back(G.x.data(), w.p(c.an), G.r1.data(), dxn.data(), dx.data(), d.p(cd.an), T);
                if (fen)
                {
                    // Les gradients de cette couche peuvent être encore en vol, et la suivante reprend leur place.
                    attendre_gpu(PH_ATT_FIN);
                    fen->rendre(li);
                }
            }
            /*
                L'attente garantie de fin de passe arrière (chantier X9, étape 7).  Dès qu'un gradient de poids part
                au GPU sans qu'on l'attende, il peut être encore en vol ici — et la boucle qui suit accumule dans
                **la même** zone que dE, ligne d'embedding par ligne d'embedding, sur le processeur : ce serait une
                course sur les mêmes octets, et un gradient silencieusement faux.  La norme des gradients, juste
                après, lirait de toute façon un d.all incomplet.
            */
            attendre_gpu(PH_ATT_FIN);

            if (fen) return;   // vocabulaire gelé

            // L'entrée : x0 = E[token] · es.
            chrono_phase ph_emb(PH_EL_EMBEDDINGS);
            const R es = static_cast<R>(f.es);
            for (long t = 0; t < T; ++t)
            {
                R* de = d.p(d.E) + static_cast<size_t>(tokens[static_cast<size_t>(t)]) * static_cast<size_t>(D);
                for (long i = 0; i < D; ++i) de[i] += es * dx[static_cast<size_t>(t * D + i)];
            }
        }
    };

    // ------------------------------------------------------------------------------------------------------------
    // Lecture du GGUF de l'apprenti, écriture du GGUF de l'élève.

    forme forme_de(const model_config& cfg)
    {
        const bool llama_like = cfg.arch == "llama" || cfg.arch == "mistral" || cfg.arch == "granite";
        const bool qwen3 = cfg.arch == "qwen3";
        if ((!llama_like && !qwen3) || cfg.n_experts > 0 || cfg.recurrent() || cfg.qkv_bias || cfg.qk_norm != qwen3 || cfg.fused_qkv
            || cfg.yarn || !cfg.rope_freq_factors.empty() || cfg.rope != (qwen3 ? rope_style::neox : rope_style::norm) || !cfg.tied_embeddings)
            throw std::runtime_error("atelier_eleve: only dense llama, granite and qwen3 models with tied embeddings, "
                                     "no bias and plain rotary positions are supported");
        forme f;
        f.V = cfg.vocab; f.D = cfg.d_model; f.L = cfg.n_layers; f.H = cfg.n_heads; f.KVH = cfg.n_kv_heads;
        f.hd = cfg.head_dim; f.F = cfg.d_ffn; f.rope_dims = cfg.rope_dims; f.eps = cfg.rms_eps;
        f.es = cfg.embedding_scale; f.rs = cfg.residual_scale; f.as = cfg.attention_scale; f.ls = cfg.logit_scale;
        f.rope_base = cfg.rope_base; f.rope_freq_scale = cfg.rope_freq_scale; f.rope_attn_factor = cfg.rope_attn_factor;
        f.normes_qk = qwen3; f.moities = qwen3;
        if (f.rope_dims != f.hd) throw std::runtime_error("atelier_eleve: partial rotary positions are not supported");
        return f;
    }

    // Le nom GGUF de chaque morceau de poids, avec son décalage et son nombre d'éléments.
    struct morceau { std::string nom; size_t off; size_t n; long couche = -1; bool norme = false; };

    std::vector<morceau> morceaux(const poids<float>& w)
    {
        const forme& f = w.f;
        const size_t D = static_cast<size_t>(f.D), Dq = static_cast<size_t>(f.Dq()),
                     Dkv = static_cast<size_t>(f.Dkv()), F = static_cast<size_t>(f.F);
        std::vector<morceau> m;
        m.push_back({ "token_embd.weight", w.E, static_cast<size_t>(f.V) * D, -1, false });
        for (long li = 0; li < f.L; ++li)
        {
            const auto& c = w.c[static_cast<size_t>(li)];
            const std::string b = "blk." + std::to_string(li) + ".";
            m.push_back({ b + "attn_norm.weight", c.an, D, li, true });
            m.push_back({ b + "attn_q.weight", c.wq, Dq * D, li, false });
            m.push_back({ b + "attn_k.weight", c.wk, Dkv * D, li, false });
            m.push_back({ b + "attn_v.weight", c.wv, Dkv * D, li, false });
            m.push_back({ b + "attn_output.weight", c.wo, D * Dq, li, false });
            m.push_back({ b + "ffn_norm.weight", c.fn, D, li, true });
            m.push_back({ b + "ffn_gate.weight", c.wg, F * D, li, false });
            m.push_back({ b + "ffn_up.weight", c.wu, F * D, li, false });
            m.push_back({ b + "ffn_down.weight", c.wd, D * F, li, false });
            if (f.normes_qk)
            {
                m.push_back({ b + "attn_q_norm.weight", c.qn, static_cast<size_t>(f.hd), li, true });
                m.push_back({ b + "attn_k_norm.weight", c.kn, static_cast<size_t>(f.hd), li, true });
            }
        }
        m.push_back({ "output_norm.weight", w.on, D, -1, true });
        return m;
    }

    // Un tenseur du fichier, déplié en float (rangé par lignes : une ligne GGUF = une ligne de la matrice).
    void deplier(const model_file& file, const morceau& m, float* ou)
    {
        const tensor_view* t = file.find(m.nom);
        if (!t || t->elements() != m.n) throw std::runtime_error("atelier_eleve: tensor " + m.nom + " is missing or has another shape");
        const long cols = static_cast<long>(t->dims[0]);
        const long rows = static_cast<long>(m.n) / cols;
        const size_t rb = qk_row_bytes(t->type, cols);
        par(rows, [&](long r) {
            qk_dequantize_row(t->type, t->data + static_cast<size_t>(r) * rb, ou + static_cast<size_t>(r * cols), cols);
        });
    }

    // Les poids du fichier.  En fenêtre, les matrices des couches n'y sont pas : elles viendront une couche à la fois.
    poids<float> charger(const model_file& file, const model_config& cfg, bool fenetre = false)
    {
        // L'élève se réécrit d'un bloc, par copie de son fichier : un modèle en plusieurs fichiers n'en est pas un.
        if (file.part_count() > 1)
            throw std::runtime_error("atelier_eleve: a model split into several files cannot be trained");
        poids<float> w;
        if (fenetre) w.disposer_fenetre(forme_de(cfg), true);
        else w.disposer(forme_de(cfg));
        for (const morceau& m : morceaux(w))
            if (!fenetre || m.couche < 0 || m.norme) deplier(file, m, w.p(m.off));
        return w;
    }

    // Les sept matrices de chaque couche, dans l'ordre de « corrections ».
    std::vector<std::vector<morceau>> matrices_de(const poids<float>& w)
    {
        std::vector<std::vector<morceau>> r(static_cast<size_t>(w.f.L));
        for (const morceau& m : morceaux(w))
            if (m.couche >= 0 && !m.norme) r[static_cast<size_t>(m.couche)].push_back(m);
        return r;
    }

    bool reecrivable(ggml_type t) { return t == ggml_type::Q8_0 || t == ggml_type::F16 || t == ggml_type::F32; }

    uint16_t vers_demi(float x)
    {
        __fp16 h = static_cast<__fp16>(x);
        uint16_t u;
        std::memcpy(&u, &h, 2);
        return u;
    }

    // Une ligne de float dans le format du tenseur (Q8_0 comme ggml : échelle max|x|/127, arrondi au plus proche).
    void encoder(ggml_type type, const float* x, long n, uint8_t* out)
    {
        if (type == ggml_type::F32) { std::memcpy(out, x, static_cast<size_t>(n) * 4); return; }
        if (type == ggml_type::F16)
        {
            for (long i = 0; i < n; ++i) { const uint16_t h = vers_demi(x[i]); std::memcpy(out + 2 * i, &h, 2); }
            return;
        }
        if (type != ggml_type::Q8_0) throw std::runtime_error("atelier_eleve: only Q8_0, F16 and F32 tensors can be written");
        for (long b = 0; b < n / 32; ++b)
        {
            const float* v = x + b * 32;
            float amax = 0;
            for (int i = 0; i < 32; ++i) amax = std::max(amax, std::fabs(v[i]));
            const float d = amax / 127.0f;
            const float id = d != 0.0f ? 1.0f / d : 0.0f;
            uint8_t* blk = out + b * 34;
            const uint16_t h = vers_demi(d);
            std::memcpy(blk, &h, 2);
            for (int i = 0; i < 32; ++i) blk[2 + i] = static_cast<uint8_t>(static_cast<int8_t>(std::lround(v[i] * id)));
        }
    }

    // Copie du fichier d'origine, chaque tenseur réécrit à sa place.
    void ecrire_gguf(const model_file& file, const poids<float>& w, const std::string& sortie,
                     const crochets* fen = nullptr)
    {
        /*
            Une base que « encoder » ne sait pas refaire (Q4_K_M) : ses matrices passent en Q8_0, et le fichier est
            refait autour d'elles.  Le vocabulaire et les normes, gelés avec LoRA, sont recopiés tels quels.
        */
        std::map<std::string, ggml_type> nouveaux;
        std::map<std::string, morceau> par_nom;
        bool sur_place = true;
        for (const morceau& m : morceaux(w))
        {
            const ggml_type t = file.find(m.nom)->type;
            sur_place = sur_place && reecrivable(t);
            if (m.couche < 0 || m.norme) continue;
            nouveaux[m.nom] = reecrivable(t) ? t : ggml_type::Q8_0;
            par_nom.emplace(m.nom, m);
        }
        if (!sur_place)
        {
            long presente = -1;
            atelier::reecrire_gguf(file, nouveaux, sortie, [&](const tensor_view& t, ggml_type type, std::vector<uint8_t>& buf) {
                const morceau& m = par_nom.at(t.name);
                if (fen && m.couche != presente) fen->presenter(m.couche);
                presente = m.couche;
                const long cols = static_cast<long>(t.dims[0]);
                const size_t rb = qk_row_bytes(type, cols);
                par(static_cast<long>(m.n) / cols, [&](long r) {
                    encoder(type, w.p(m.off) + static_cast<size_t>(r * cols), cols, buf.data() + static_cast<size_t>(r) * rb);
                });
            });
            return;
        }

        const std::string tmp = sortie + ".partial";
        {
            std::ifstream in(file.path(), std::ios::binary);
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            out << in.rdbuf();
            if (!out) throw std::runtime_error("atelier_eleve: cannot write " + tmp);
        }
        std::fstream out(tmp, std::ios::binary | std::ios::in | std::ios::out);
        for (const morceau& m : morceaux(w))
        {
            if (fen && m.couche >= 0) fen->presenter(m.couche);
            const tensor_view* t = file.find(m.nom);
            const long cols = static_cast<long>(t->dims[0]);
            const long rows = static_cast<long>(m.n) / cols;
            const size_t rb = qk_row_bytes(t->type, cols);
            std::vector<uint8_t> buf(rb * static_cast<size_t>(rows));
            par(rows, [&](long r) { encoder(t->type, w.p(m.off) + static_cast<size_t>(r * cols), cols, buf.data() + static_cast<size_t>(r) * rb); });
            out.seekp(static_cast<std::streamoff>(t->data - file.data()));
            out.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
        }
        out.close();
        if (!out) throw std::runtime_error("atelier_eleve: cannot write " + tmp);
        if (std::rename(tmp.c_str(), sortie.c_str()) != 0) throw std::runtime_error("atelier_eleve: cannot rename " + tmp);
    }

    // ------------------------------------------------------------------------------------------------------------
    // Les leçons.

    std::vector<lecon> lire_lecons(const std::string& path, long max_len)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in) throw std::runtime_error("atelier_eleve: cannot read " + path);
        std::vector<lecon> out;
        lecon l;
        while (atelier::lire_lecon(in, l))
        {
            const long nr = static_cast<long>(l.tokens.size()) - l.prompt;
            if (nr <= 0 || l.prompt <= 0) continue;
            // Une leçon trop longue est coupée ; ses distributions le sont avec elle.
            if (static_cast<long>(l.tokens.size()) > max_len)
            {
                l.tokens.resize(static_cast<size_t>(max_len));
                if (l.k > 0)
                {
                    const size_t garde = static_cast<size_t>((max_len - l.prompt) * l.k);
                    if (garde < l.dist_tok.size()) { l.dist_tok.resize(garde); l.dist_p.resize(garde); }
                }
            }
            if (static_cast<long>(l.tokens.size()) > l.prompt) out.push_back(l);
        }
        return out;
    }

    // Les positions qui prédisent un token de la réponse, et ces tokens.
    void cibles(const lecon& l, std::vector<long>& rows, std::vector<int>& targets)
    {
        rows.clear();
        targets.clear();
        for (long p = l.prompt - 1; p + 1 < static_cast<long>(l.tokens.size()); ++p)
        {
            rows.push_back(p);
            targets.push_back(l.tokens[static_cast<size_t>(p + 1)]);
        }
    }

    // Perte moyenne et accord sur des leçons.
    void evaluer(const poids<float>& w, const std::vector<lecon>& ls, double& perte, double& accord,
                 const crochets* fen = nullptr)
    {
        calcul<float> c(w, fen);
        double total = 0;
        long n = 0, ok = 0;
        std::vector<long> rows;
        std::vector<int> targets;
        for (const lecon& l : ls)
        {
            cibles(l, rows, targets);
            c.avant(l.tokens, rows);
            total += c.perte(targets, ok, 0.0f);
            n += static_cast<long>(targets.size());
        }
        perte = total / std::max<long>(1, n);
        accord = static_cast<double>(ok) / std::max<long>(1, n);
    }

    // ------------------------------------------------------------------------------------------------------------
    // Les commandes.

    // La passe arrière d'un modèle minuscule tiré au hasard, en double, contre des différences finies centrées.
    // qwen : la forme de Qwen3, avec ses normes de q et de k et sa rotation par moitiés de tête.
    int verifier(bool qwen)
    {
        forme f;
        f.V = 37; f.D = 16; f.L = 2; f.H = 4; f.KVH = 2; f.hd = 4; f.F = 24; f.rope_dims = 4;
        f.es = 3.0; f.rs = 0.5; f.as = 0.3; f.ls = 2.0; f.rope_base = 100.0; f.eps = 1e-5;
        poids<double> w, d;
        f.normes_qk = f.moities = qwen;
        std::printf("%s\n", qwen ? "qwen3 shape:" : "llama shape:");
        w.disposer(f);
        d.disposer(f);
        std::mt19937 rng(7);
        std::normal_distribution<double> nd(0.0, 0.3);
        for (auto& v : w.all) v = nd(rng);
        for (long li = 0; li < f.L; ++li)
        {
            for (long i = 0; i < f.D; ++i) { w.p(w.c[static_cast<size_t>(li)].an)[i] += 1.0; w.p(w.c[static_cast<size_t>(li)].fn)[i] += 1.0; }
            for (long i = 0; qwen && i < f.hd; ++i) { w.p(w.c[static_cast<size_t>(li)].qn)[i] += 1.0; w.p(w.c[static_cast<size_t>(li)].kn)[i] += 1.0; }
        }
        for (long i = 0; i < f.D; ++i) w.p(w.on)[i] += 1.0;
        const std::vector<int> tokens = { 3, 17, 5, 9, 30, 1, 22, 8, 14 };
        const std::vector<long> rows = { 3, 4, 5, 6, 7 };
        const std::vector<int> targets = { 9, 30, 1, 22, 8 };
        /*
            Une cible douce de fantaisie pour le second contrôle (chantier X1) : quatre tokens par ligne, dont
            celui que le maître a choisi, avec des probabilités qui ne font pas 1 (l'élève les renormalise).
        */
        const long kd = 4;
        std::vector<int> dtok(static_cast<size_t>(rows.size() * kd));
        std::vector<float> dprob(static_cast<size_t>(rows.size() * kd));
        for (size_t r = 0; r < rows.size(); ++r)
        {
            const int t = targets[r];
            const int autres[3] = { (t + 5) % 37, (t + 11) % 37, (t + 23) % 37 };
            dtok[r * kd + 0] = t;
            dprob[r * kd + 0] = 0.55f;
            for (long j = 0; j < 3; ++j)
            {
                dtok[r * kd + 1 + j] = autres[j] == t ? (t + 1) % 37 : autres[j];
                dprob[r * kd + 1 + j] = 0.11f + 0.03f * static_cast<float>(j);
            }
        }
        double pire_global = 0;
        // Deux contrôles : la cible dure (lambda 0), puis la distribution mélangée (lambda 0,5).
        for (int essai = 0; essai < 2; ++essai)
        {
            cible_douce douce;
            douce.tok = dtok.data();
            douce.prob = dprob.data();
            douce.k = kd;
            douce.lambda = 0.5;
            const cible_douce* dp = essai == 0 ? nullptr : &douce;
            auto loss = [&](const poids<double>& p) {
                calcul<double> c(p);
                c.avant(tokens, rows);
                long ok = 0;
                return c.perte(targets, ok, 1.0, dp);
            };
            std::fill(d.all.begin(), d.all.end(), 0.0);
            {
                calcul<double> c(w);
                c.avant(tokens, rows);
                long ok = 0;
                c.perte(targets, ok, 1.0, dp);
                c.arriere(tokens, d);
            }
            double worst = 0;
            long checked = 0;
            const double h = 1e-5;
            for (size_t i = 0; i < w.all.size(); ++i)
            {
                const double keep = w.all[i];
                w.all[i] = keep + h;
                const double lp = loss(w);
                w.all[i] = keep - h;
                const double lm = loss(w);
                w.all[i] = keep;
                const double num = (lp - lm) / (2 * h);
                const double err = std::fabs(num - d.all[i]) / std::max(1e-6, std::fabs(num) + std::fabs(d.all[i]));
                worst = std::max(worst, err);
                ++checked;
            }
            std::printf("gradient check (%s): %ld parameters, worst relative error %.3g\n",
                        essai == 0 ? "the chosen token" : "the master's distribution, lambda 0.5", checked, worst);
            pire_global = std::max(pire_global, worst);
        }
        /*
            Troisième contrôle, exact celui-là : la cible douce est une combinaison de cibles dures (le token
            choisi avec le poids 1 - lambda, puis chaque token du maître avec lambda fois sa probabilité
            renormalisée).  La perte étant linéaire en la cible, son gradient doit être la même combinaison des
            gradients durs, chacun déjà vérifié ci-dessus.  Ce contrôle ne dépend d'aucune différence finie : il
            dit si le mélange est juste, là où les différences finies ne disent que l'ordre de grandeur.
        */
        {
            const double lam = 0.5;
            double masse = 0;
            for (long j = 0; j < kd; ++j) masse += dprob[static_cast<size_t>(j)];   // même masse à chaque ligne
            cible_douce douce;
            douce.tok = dtok.data();
            douce.prob = dprob.data();
            douce.k = kd;
            douce.lambda = lam;
            poids<double> dd, dc;
            dd.disposer(f);
            dc.disposer(f);
            std::fill(dd.all.begin(), dd.all.end(), 0.0);
            std::fill(dc.all.begin(), dc.all.end(), 0.0);
            {
                calcul<double> c(w);
                c.avant(tokens, rows);
                long ok = 0;
                c.perte(targets, ok, 1.0, &douce);
                c.arriere(tokens, dd);
            }
            double valeur_douce = 0, valeur_melange = 0;
            {
                calcul<double> c(w);
                c.avant(tokens, rows);
                long ok = 0;
                valeur_douce = c.perte(targets, ok, 1.0, &douce);
            }
            const auto ajouter = [&](const std::vector<int>& cible, double poids_de_la_cible) {
                poids<double> g;
                g.disposer(f);
                std::fill(g.all.begin(), g.all.end(), 0.0);
                calcul<double> c(w);
                c.avant(tokens, rows);
                long ok = 0;
                valeur_melange += poids_de_la_cible * c.perte(cible, ok, 1.0);
                c.arriere(tokens, g);
                for (size_t i = 0; i < dc.all.size(); ++i) dc.all[i] += poids_de_la_cible * g.all[i];
            };
            ajouter(targets, 1.0 - lam);
            for (long j = 0; j < kd; ++j)
            {
                std::vector<int> cible(rows.size());
                for (size_t r = 0; r < rows.size(); ++r) cible[r] = dtok[r * kd + j];
                ajouter(cible, lam * dprob[static_cast<size_t>(j)] / masse);
            }
            double pire = 0;
            for (size_t i = 0; i < dd.all.size(); ++i)
                pire = std::max(pire, std::fabs(dd.all[i] - dc.all[i])
                                      / std::max(1e-12, std::fabs(dd.all[i]) + std::fabs(dc.all[i])));
            const double ecart_valeur = std::fabs(valeur_douce - valeur_melange)
                / std::max(1e-12, std::fabs(valeur_douce) + std::fabs(valeur_melange));
            std::printf("mixture check: the soft loss against the same mixture of hard losses, relative error %.3g; "
                        "its gradient against the same mixture of hard gradients, worst relative error %.3g\n",
                        ecart_valeur, pire);
            if (pire > 1e-10 || ecart_valeur > 1e-12) return 1;
        }
        /*
            Quatrième contrôle : LoRA par projection.  Les nombres entraînés sont B et A ; les poids du modèle n'en
            sont que la conséquence.  B part au hasard et non à zéro : à zéro, le gradient de A serait nul et ne
            prouverait rien.  Le départ à zéro, lui, doit rendre la base au bit près.
        */
        {
            atelier::lora<double> lo = corrections(w, 2, 6.0, 11);
            poids<double> we;
            we.disposer(f);
            std::copy(w.all.begin(), w.all.end(), we.all.begin());
            lo.appliquer(w.all.data(), we.all.data(), mm_lora);
            const bool intacte = std::equal(w.all.begin(), w.all.end(), we.all.begin());
            for (const auto& x : lo.mats)
                for (size_t i = 0; i < static_cast<size_t>(x.n * lo.r); ++i) lo.p[x.b + i] = nd(rng);
            auto loss = [&]() {
                lo.appliquer(w.all.data(), we.all.data(), mm_lora);
                calcul<double> c(we);
                c.avant(tokens, rows);
                long ok = 0;
                return c.perte(targets, ok, 1.0);
            };
            loss();
            std::fill(d.all.begin(), d.all.end(), 0.0);
            {
                calcul<double> c(we);
                c.avant(tokens, rows);
                long ok = 0;
                c.perte(targets, ok, 1.0);
                c.arriere(tokens, d);
            }
            lo.projeter(d.all.data(), mm_lora);
            // La même leçon avec une seule couche en place à la fois (étape 12b) : mêmes gradients, au bit près.
            bool pareils = true;
            {
                poids<double> wf, df;
                wf.disposer_fenetre(f, true);
                df.disposer_fenetre(f, false);
                std::copy_n(w.p(w.E), static_cast<size_t>(f.V * f.D), wf.p(wf.E));
                std::copy_n(w.p(w.on), static_cast<size_t>(f.D), wf.p(wf.on));
                for (size_t li = 0; li < w.c.size(); ++li)
                {
                    std::copy_n(w.p(w.c[li].an), static_cast<size_t>(f.D), wf.p(wf.c[li].an));
                    std::copy_n(w.p(w.c[li].fn), static_cast<size_t>(f.D), wf.p(wf.c[li].fn));
                    if (!qwen) continue;
                    std::copy_n(w.p(w.c[li].qn), static_cast<size_t>(f.hd), wf.p(wf.c[li].qn));
                    std::copy_n(w.p(w.c[li].kn), static_cast<size_t>(f.hd), wf.p(wf.c[li].kn));
                }
                atelier::lora<double> lf = corrections(wf, 2, 6.0, 11);
                lf.p = lo.p;
                crochets cr;
                cr.presenter = [&](long li) {
                    for (size_t i = static_cast<size_t>(li) * 7; i < static_cast<size_t>(li + 1) * 7; ++i)
                        lf.appliquer_une(lf.mats[i], w.all.data() + lo.mats[i].off, wf.p(lf.mats[i].off), mm_lora);
                };
                cr.rendre = [&](long li) {
                    for (size_t i = static_cast<size_t>(li) * 7; i < static_cast<size_t>(li + 1) * 7; ++i)
                        lf.projeter_une(lf.mats[i], df.p(lf.mats[i].off), 1.0, mm_lora);
                    std::fill(df.all.begin(), df.all.end(), 0.0);
                };
                calcul<double> c(wf, &cr);
                c.avant(tokens, rows);
                long ok = 0;
                c.perte(targets, ok, 1.0);
                c.arriere(tokens, df);
                pareils = lf.g == lo.g;
                std::printf("window check: one layer in place at a time, %zu numbers instead of %zu, gradients %s\n",
                            wf.all.size(), w.all.size(), pareils ? "identical" : "DIFFERENT");
            }
            if (!pareils) return 1;
            double pire = 0;
            const double h = 1e-5;
            for (size_t i = 0; i < lo.p.size(); ++i)
            {
                const double keep = lo.p[i];
                lo.p[i] = keep + h;
                const double lp = loss();
                lo.p[i] = keep - h;
                const double lm = loss();
                lo.p[i] = keep;
                const double num = (lp - lm) / (2 * h);
                pire = std::max(pire, std::fabs(num - lo.g[i])
                                      / std::max(1e-6, std::fabs(num) + std::fabs(lo.g[i])));
            }
            std::printf("LoRA gradient check (rank 2): %zu parameters, worst relative error %.3g; "
                        "a fresh correction leaves the base %s\n", lo.p.size(), pire, intacte ? "untouched" : "CHANGED");
            if (!intacte) return 1;
            pire_global = std::max(pire_global, pire);
        }
        std::fflush(stdout);
        // Les différences finies de la cible douce portent sur une perte plus petite : le seuil y est plus large,
        // et c'est le contrôle du mélange ci-dessus qui dit si elle est juste.
        return pire_global < 5e-5 ? 0 : 1;
    }

    // Les logits de l'élève contre ceux du moteur de Gulliver (processeur, poids développés en float).
    /*
        Le banc des produits de matrices : Accelerate (le chemin actuel de l'entraîneur) contre le GPU, sur les
        formes que l'entraîneur emploie vraiment, lues dans le GGUF de l'apprenti.  C'est l'étape 0 bis du chantier
        X9 : les gros produits tournent déjà à plus de 1 400 GFLOP/s sur le processeur du Mac, et porter sur le GPU
        n'aurait aucun sens s'il ne faisait pas mieux.  Mesures alternées (processeur, GPU, processeur, GPU…) dans
        la même séance, comme l'exige la règle de mesure, et l'écart numérique est contrôlé : une vitesse sans
        justesse ne vaudrait rien.  Le GPU travaille dans ses propres tampons, mais la mémoire du Mac étant unifiée
        il n'y a aucune copie : le processeur remplit les mêmes octets.
    */
    int banc_gemm(const std::string& path, long essais)
    {
        auto file = std::make_shared<model_file>(path);
        model_config cfg = read_model_config(*file);
        poids<float> w = charger(*file, cfg);
        const forme& f = w.f;
        std::string pourquoi;
        std::unique_ptr<metal_device> gpu = metal_device::open(pourquoi);
        if (!gpu) { std::printf("pas de GPU : %s\n", pourquoi.c_str()); return 1; }
        const long T = 400;   // la longueur d'une leçon moyenne
        struct cas { const char* quoi; long M, N, K; };
        const cas tests[] = {
            { "vocabulaire (aller)", T, f.V, f.D },
            { "MLP, porte et montée", T, f.F, f.D },
            { "MLP, descente", T, f.D, f.F },
            { "attention, requêtes", T, f.Dq(), f.D },
            { "attention, sortie", T, f.D, f.Dq() },
        };
        std::printf("GPU : %s ; modèle D=%ld F=%ld V=%ld Dq=%ld ; %ld essais par configuration\n",
                    gpu->name().c_str(), f.D, f.F, f.V, f.Dq(), essais);
        std::printf("charge : %s\n\n", [] { double l[3]{}; getloadavg(l, 3);
                     static char b[64]; std::snprintf(b, sizeof b, "%.2f %.2f %.2f", l[0], l[1], l[2]); return b; }());
        /*
            La latence d'un envoi, mesurée avant tout le reste (chantier X9, étape 9) : une liste de commandes
            **vide**, commitée et attendue.  Ce chiffre est indispensable pour lire les autres : le relevé par
            phase comptait 18 000 attentes du GPU par pas de dix leçons, et si chacune coûte une fraction de
            milliseconde avant même le premier calcul, alors une part de ce que le programme appelle « attente du
            GPU » n'est pas du calcul que le processeur pourrait reprendre à son compte, mais un péage payé à
            chaque envoi — et la bonne réponse est d'envoyer moins souvent, non de partager le calcul.
        */
        {
            double vide = 1e30;
            for (long e = 0; e < essais + 5; ++e)
            {
                const auto t0 = clock_type::now();
                auto cmd = gpu->begin();
                cmd->finish();
                vide = std::min(vide, std::chrono::duration<double>(clock_type::now() - t0).count());
            }
            std::printf("  latence d'un envoi vide (liste de commandes commitée et attendue) : %.3f ms\n\n",
                        1e3 * vide);
        }

        std::printf("  configuration            M     N     K   processeur       GPU    rapport   écart relatif\n");
        for (const cas& c : tests)
        {
            const size_t na = static_cast<size_t>(c.M) * c.K, nb = static_cast<size_t>(c.N) * c.K,
                         nc = static_cast<size_t>(c.M) * c.N;
            metal_buffer A = gpu->allocate(4 * na), B = gpu->allocate(4 * nb), C = gpu->allocate(4 * nc);
            float* a = static_cast<float*>(A.contents());
            float* b = static_cast<float*>(B.contents());
            float* cg = static_cast<float*>(C.contents());
            std::mt19937 rng(7);
            std::uniform_real_distribution<float> u(-0.05f, 0.05f);
            for (size_t i = 0; i < na; ++i) a[i] = u(rng);
            for (size_t i = 0; i < nb; ++i) b[i] = u(rng);
            std::vector<float> ref(nc, 0.0f);
            double tc = 1e30, tg = 1e30;   // le meilleur temps de chacun : le moins pollué par le reste de la machine
            for (long e = 0; e < essais; ++e)
            {
                // Le processeur, dans son propre tableau : le résultat du GPU reste intact pour la comparaison.
                auto t0 = clock_type::now();
                mm(false, true, c.M, c.N, c.K, 1.0f, a, c.K, b, c.K, 0.0f, ref.data(), c.N);
                tc = std::min(tc, std::chrono::duration<double>(clock_type::now() - t0).count());
                std::fill_n(cg, nc, 0.0f);
                t0 = clock_type::now();
                auto cmd = gpu->begin();
                cmd->gemm(A, static_cast<unsigned>(c.M), static_cast<unsigned>(c.K), static_cast<unsigned>(c.K),
                          B, static_cast<unsigned>(c.N), static_cast<unsigned>(c.K),
                          C, static_cast<unsigned>(c.N), 1.0f, 0.0f);
                cmd->finish();
                tg = std::min(tg, std::chrono::duration<double>(clock_type::now() - t0).count());
            }
            double worst = 0, echelle = 0;
            for (size_t i = 0; i < nc; ++i)
            {
                worst = std::max(worst, std::fabs(static_cast<double>(cg[i]) - ref[i]));
                echelle = std::max(echelle, std::fabs(static_cast<double>(ref[i])));
            }
            const double flops = 2.0 * static_cast<double>(c.M) * c.N * c.K;
            // L'échelle est affichée exprès : un écart nul ne prouve rien si le résultat lui-même est nul.
            std::printf("  %-22s %4ld %5ld %5ld  %6.0f GF/s %6.0f GF/s  ×%5.2f  %8.1e  (échelle %.3f)\n", c.quoi,
                        c.M, c.N, c.K, 1e-9 * flops / tc, 1e-9 * flops / tg, tc / tg,
                        echelle > 0 ? worst / echelle : -1.0, echelle);
            std::fflush(stdout);
        }


        /*
            L'attention tête par tête, **à la disposition du vrai code** (chantier X9, pas 3 du plan
            logs/plan-x9-attention-gpu.md).

            Ce bloc a menti, et il faut dire comment.  Jusqu'au pas 2 il rangeait les H têtes côte à côte et les
            groupait toutes en **un** lot ; il a promis l'égalité sur les scores et +62 % sur la sortie, et le
            portage de la 9.1.0 a mesuré 1,9 fois le temps du processeur.  Le code, lui, ne peut pas grouper les H
            têtes : les clés et les valeurs sont partagées par groupe (GQA), et un lot unique ferait lire la même
            tête de clés par toutes les têtes de requêtes.  Il fait donc KVH lots de grp têtes — quatre fois moins
            de travail par noyau sur l'apprenti des mesures — et il lit des matrices entrelacées (les requêtes au
            pas Dq, la sortie au pas Dq) avec un opérande droit partagé (saut 0).

            Quatre chemins sont donc mesurés sur les **vrais** tampons, pour que la comparaison de deux colonnes
            voisines n'isole qu'une seule différence à la fois :

              1. processeur, pour(H, …) avec les vrais pas de ligne, comme calcul le fait ;
              2. GPU, KVH lots de grp têtes : les deux appels de produit_gpu_lot() du code ;
              3. GPU, un lot de H têtes, à la même disposition : la seule différence avec le 2 est la **taille du
                 lot**.  Cette disposition est celle que le code n'a pas ; son résultat est faux par construction
                 (toutes les têtes liraient la même tête de clés), donc seul son temps est lu ;
              4. GPU, KVH lots de grp têtes mais **tout contigu** : les requêtes recopiées côte à côte pour les
                 scores, la sortie écrite côte à côte pour P·V.  La seule différence avec le 2 est
                 l'**entrelacement**.  Cette colonne existe parce que la mesure du code donne la sortie P·V 1,8
                 fois plus chère que les scores à travail identique, et que son résultat entrelacé est le seul
                 suspect.  Le temps n'inclut pas la recopie qu'il faudrait faire ensuite : T·Dq flottants, soit
                 1,6 Mo par couche, de l'ordre du centième de milliseconde à 258 Go/s.

            L'écart relatif n'est calculé que sur le chemin 2, le seul dont le résultat doive être juste.

            Côté processeur, les H produits tournent dans une région parallèle, comme dans l'entraîneur : les
            mesurer sur un seul cœur comparerait le GPU à un processeur bridé et surévaluerait le gain d'un ordre
            de grandeur.

            Le P du banc est du bruit centré, là où le vrai P est une distribution (positive, de somme 1 par
            ligne).  Cela ne change pas le temps d'un produit, seulement l'échelle de l'écart relatif affiché.
        */
        {
            const long H = f.H, hd = f.hd, KVH = f.KVH, grp = H / KVH, Dq = f.Dq(), Dkv = f.Dkv();
            const long Tmax = 1024;   // la plus grande longueur mesurée ; les tampons sont alloués une fois
            const size_t nq = static_cast<size_t>(Tmax) * Dq, nkv = static_cast<size_t>(Tmax) * Dkv,
                         nP = static_cast<size_t>(H) * Tmax * Tmax;
            metal_buffer Bq = gpu->allocate(4 * nq), Bqc = gpu->allocate(4 * nq);
            metal_buffer Bk = gpu->allocate(4 * nkv), Bv = gpu->allocate(4 * nkv);
            metal_buffer BP = gpu->allocate(4 * nP);
            metal_buffer BO = gpu->allocate(4 * nq), BOc = gpu->allocate(4 * nq);
            float* q = static_cast<float*>(Bq.contents());
            float* k = static_cast<float*>(Bk.contents());
            float* v = static_cast<float*>(Bv.contents());
            float* P = static_cast<float*>(BP.contents());
            std::mt19937 rng(11);
            std::uniform_real_distribution<float> u(-0.05f, 0.05f);
            for (size_t i = 0; i < nq; ++i) q[i] = u(rng);
            for (size_t i = 0; i < nkv; ++i) { k[i] = u(rng); v[i] = u(rng); }
            for (size_t i = 0; i < nP; ++i) P[i] = u(rng);
            std::memcpy(Bqc.contents(), q, 4 * nq);

            std::printf("\n  l'attention tête par tête, à la disposition du code : H = %ld têtes en %ld groupes,"
                        " donc des lots de %ld\n", H, KVH, grp);
            std::printf("  configuration              T    hd      processeur   %ld lots de %ld   1 lot de %ld"
                        "   %ld lots contigus   rapport   ms/couche   écart relatif\n", KVH, grp, H, KVH);
            struct cas_tete { const char* quoi; long T; bool scores; };
            const cas_tete tetes[] = {
                { "scores Q.K^T", 400, true },
                { "sortie P.V", 400, false },
                { "scores Q.K^T", 1024, true },
                { "sortie P.V", 1024, false },
            };
            std::vector<float> ref(nP, 0.0f);   // reçoit P (scores) ou O (sortie) selon le cas
            for (const cas_tete& c : tetes)
            {
                const long T2 = c.T;
                const size_t pas_tete = static_cast<size_t>(T2) * T2;
                double tc = 1e30, tg = 1e30, tl = 1e30, tk = 1e30;
                for (long e = 0; e < essais; ++e)
                {
                    // 1. Le processeur, aux vrais pas de ligne.
                    auto t0 = clock_type::now();
                    pour(H, [&](long h) {
                        const long kg = h / grp;
                        if (c.scores)
                            mm(false, true, T2, T2, hd, 1.0f, q + h * hd, Dq, k + kg * hd, Dkv, 0.0f,
                               ref.data() + static_cast<size_t>(h) * pas_tete, T2);
                        else
                            mm(false, false, T2, hd, T2, 1.0f, P + static_cast<size_t>(h) * pas_tete, T2,
                               v + kg * hd, Dkv, 0.0f, ref.data() + h * hd, Dq);
                    });
                    tc = std::min(tc, std::chrono::duration<double>(clock_type::now() - t0).count());

                    // 2. Le GPU, KVH lots de grp têtes : les appels du code, au bit près.
                    t0 = clock_type::now();
                    auto cmd = gpu->begin();
                    for (long kg = 0; kg < KVH; ++kg)
                    {
                        if (c.scores)
                            cmd->gemm_batch(metal_view(Bq, 4 * static_cast<size_t>(kg) * grp * hd),
                                static_cast<unsigned>(T2), static_cast<unsigned>(hd),
                                static_cast<unsigned>(Dq), static_cast<unsigned>(hd),
                                metal_view(Bk, 4 * static_cast<size_t>(kg) * hd), static_cast<unsigned>(T2),
                                static_cast<unsigned>(Dkv), 0,
                                metal_view(BP, 4 * static_cast<size_t>(kg) * grp * pas_tete),
                                static_cast<unsigned>(T2), static_cast<unsigned>(pas_tete), 1.0f, 0.0f,
                                false, true, static_cast<unsigned>(grp));
                        else
                            cmd->gemm_batch(metal_view(BP, 4 * static_cast<size_t>(kg) * grp * pas_tete),
                                static_cast<unsigned>(T2), static_cast<unsigned>(T2),
                                static_cast<unsigned>(T2), static_cast<unsigned>(pas_tete),
                                metal_view(Bv, 4 * static_cast<size_t>(kg) * hd), static_cast<unsigned>(hd),
                                static_cast<unsigned>(Dkv), 0,
                                metal_view(BO, 4 * static_cast<size_t>(kg) * grp * hd),
                                static_cast<unsigned>(Dq), static_cast<unsigned>(hd), 1.0f, 0.0f,
                                false, false, static_cast<unsigned>(grp));
                    }
                    cmd->finish();
                    tg = std::min(tg, std::chrono::duration<double>(clock_type::now() - t0).count());

                    // 3. Le même travail en **un** lot de H têtes : la disposition que le code n'a pas.
                    t0 = clock_type::now();
                    auto un = gpu->begin();
                    if (c.scores)
                        un->gemm_batch(metal_view(Bq), static_cast<unsigned>(T2), static_cast<unsigned>(hd),
                            static_cast<unsigned>(Dq), static_cast<unsigned>(hd), metal_view(Bk),
                            static_cast<unsigned>(T2), static_cast<unsigned>(Dkv), 0, metal_view(BP),
                            static_cast<unsigned>(T2), static_cast<unsigned>(pas_tete), 1.0f, 0.0f,
                            false, true, static_cast<unsigned>(H));
                    else
                        un->gemm_batch(metal_view(BP), static_cast<unsigned>(T2), static_cast<unsigned>(T2),
                            static_cast<unsigned>(T2), static_cast<unsigned>(pas_tete), metal_view(Bv),
                            static_cast<unsigned>(hd), static_cast<unsigned>(Dkv), 0, metal_view(BO),
                            static_cast<unsigned>(Dq), static_cast<unsigned>(hd), 1.0f, 0.0f,
                            false, false, static_cast<unsigned>(H));
                    un->finish();
                    tl = std::min(tl, std::chrono::duration<double>(clock_type::now() - t0).count());

                    // 4. KVH lots de grp têtes, mais **tout contigu** : requêtes côte à côte, sortie côte à côte.
                    t0 = clock_type::now();
                    auto co = gpu->begin();
                    for (long kg = 0; kg < KVH; ++kg)
                    {
                        if (c.scores)
                            co->gemm_batch(metal_view(Bqc, 4 * static_cast<size_t>(kg) * grp * T2 * hd),
                                static_cast<unsigned>(T2), static_cast<unsigned>(hd),
                                static_cast<unsigned>(hd), static_cast<unsigned>(T2 * hd),
                                metal_view(Bk, 4 * static_cast<size_t>(kg) * hd), static_cast<unsigned>(T2),
                                static_cast<unsigned>(Dkv), 0,
                                metal_view(BP, 4 * static_cast<size_t>(kg) * grp * pas_tete),
                                static_cast<unsigned>(T2), static_cast<unsigned>(pas_tete), 1.0f, 0.0f,
                                false, true, static_cast<unsigned>(grp));
                        else
                            co->gemm_batch(metal_view(BP, 4 * static_cast<size_t>(kg) * grp * pas_tete),
                                static_cast<unsigned>(T2), static_cast<unsigned>(T2),
                                static_cast<unsigned>(T2), static_cast<unsigned>(pas_tete),
                                metal_view(Bv, 4 * static_cast<size_t>(kg) * hd), static_cast<unsigned>(hd),
                                static_cast<unsigned>(Dkv), 0,
                                metal_view(BOc, 4 * static_cast<size_t>(kg) * grp * T2 * hd),
                                static_cast<unsigned>(hd), static_cast<unsigned>(T2 * hd), 1.0f, 0.0f,
                                false, false, static_cast<unsigned>(grp));
                    }
                    co->finish();
                    tk = std::min(tk, std::chrono::duration<double>(clock_type::now() - t0).count());
                }
                /*
                    L'écart relatif ne vaut que pour le chemin 2 : il faut donc le recalculer après lui, et non
                    après les chemins 3 et 4 qui ont écrasé le résultat.  Un envoi de plus, hors chronomètre.
                */
                {
                    auto cmd = gpu->begin();
                    for (long kg = 0; kg < KVH; ++kg)
                    {
                        if (c.scores)
                            cmd->gemm_batch(metal_view(Bq, 4 * static_cast<size_t>(kg) * grp * hd),
                                static_cast<unsigned>(T2), static_cast<unsigned>(hd),
                                static_cast<unsigned>(Dq), static_cast<unsigned>(hd),
                                metal_view(Bk, 4 * static_cast<size_t>(kg) * hd), static_cast<unsigned>(T2),
                                static_cast<unsigned>(Dkv), 0,
                                metal_view(BP, 4 * static_cast<size_t>(kg) * grp * pas_tete),
                                static_cast<unsigned>(T2), static_cast<unsigned>(pas_tete), 1.0f, 0.0f,
                                false, true, static_cast<unsigned>(grp));
                        else
                            cmd->gemm_batch(metal_view(BP, 4 * static_cast<size_t>(kg) * grp * pas_tete),
                                static_cast<unsigned>(T2), static_cast<unsigned>(T2),
                                static_cast<unsigned>(T2), static_cast<unsigned>(pas_tete),
                                metal_view(Bv, 4 * static_cast<size_t>(kg) * hd), static_cast<unsigned>(hd),
                                static_cast<unsigned>(Dkv), 0,
                                metal_view(BO, 4 * static_cast<size_t>(kg) * grp * hd),
                                static_cast<unsigned>(Dq), static_cast<unsigned>(hd), 1.0f, 0.0f,
                                false, false, static_cast<unsigned>(grp));
                    }
                    cmd->finish();
                }
                const float* obtenu = c.scores ? P : static_cast<const float*>(BO.contents());
                const size_t compares = c.scores ? static_cast<size_t>(H) * pas_tete
                                                 : static_cast<size_t>(T2) * Dq;
                double worst = 0, echelle = 0;
                for (size_t i = 0; i < compares; ++i)
                {
                    worst = std::max(worst, std::fabs(static_cast<double>(obtenu[i]) - ref[i]));
                    echelle = std::max(echelle, std::fabs(static_cast<double>(ref[i])));
                }
                const double flops = 2.0 * static_cast<double>(T2) * (c.scores ? T2 : hd)
                                   * (c.scores ? hd : T2) * static_cast<double>(H);
                /*
                    Le rapport affiché est celui du **chemin du code** (colonne 2) contre le processeur, et non
                    celui du meilleur des quatre : c'est en affichant le meilleur que ce banc a laissé un chiffre
                    flatteur en tête du relevé, et promis un gain que le portage n'a pas trouvé.
                */
                std::printf("  %-22s %5ld %5ld  %6.0f GF/s %6.0f GF/s %6.0f GF/s %6.0f GF/s  ×%5.2f  %6.2f ms"
                            "  %8.1e  (échelle %.3f)\n",
                            c.quoi, T2, c.scores ? hd : T2, 1e-9 * flops / tc, 1e-9 * flops / tg,
                            1e-9 * flops / tl, 1e-9 * flops / tk, tc / tg, 1e3 * tg,
                            echelle > 0 ? worst / echelle : -1.0, echelle);
                std::fflush(stdout);
            }
        }

        /*
            Les deux en même temps (chantier X9, étape 9) : la même forme, calculée par le processeur **pendant**
            que le GPU la calcule de son côté, chacun chronométrant sa propre boucle.

            Pourquoi cette mesure existe : le partage d'un produit entre les deux calculateurs a été essayé et il
            **perd**, alors que l'arithmétique le donnait gagnant de quatre points (le processeur met 2,00 ms par
            site de la porte et de la montée, le GPU 1,48 ms ; les faire ensemble devrait prendre 0,85 ms).  La
            latence d'un envoi est écartée (0,015 ms) et la bande passante aussi (26 Go/s sur 258).  Reste
            l'hypothèse d'un budget partagé : sur cette puce, deux calculs de plein régime ne s'additionneraient
            pas.  Si c'est vrai, les deux débits ci-dessous tombent nettement sous leurs valeurs en solitaire, et
            la règle à retenir est qu'on ne recouvre utilement un calcul de plein régime qu'avec un calcul lent —
            ce que faisaient les étapes 7 et 8, qui ont gagné, l'attention du processeur n'allant qu'à 136 GF/s.
        */
        {
            const cas c = { "MLP, porte et montée", T, f.F, f.D };
            const size_t na = static_cast<size_t>(c.M) * c.K, nb = static_cast<size_t>(c.N) * c.K,
                         nc = static_cast<size_t>(c.M) * c.N;
            metal_buffer A = gpu->allocate(4 * na), B = gpu->allocate(4 * nb), C = gpu->allocate(4 * nc);
            float* a2 = static_cast<float*>(A.contents());
            float* b2 = static_cast<float*>(B.contents());
            std::mt19937 rng(7);
            std::uniform_real_distribution<float> u(-0.05f, 0.05f);
            for (size_t i = 0; i < na; ++i) a2[i] = u(rng);
            for (size_t i = 0; i < nb; ++i) b2[i] = u(rng);
            std::vector<float> ac(na), bc(nb), cc(nc, 0.0f);
            std::copy_n(a2, na, ac.begin());
            std::copy_n(b2, nb, bc.begin());
            const double flops = 2.0 * static_cast<double>(c.M) * c.N * c.K * static_cast<double>(essais);

            std::atomic<bool> partez{ false };
            double tcpu = 0;
            std::thread fil([&] {
                while (!partez.load(std::memory_order_acquire)) { }
                const auto t0 = clock_type::now();
                for (long e = 0; e < essais; ++e)
                    mm(false, true, c.M, c.N, c.K, 1.0f, ac.data(), c.K, bc.data(), c.K, 0.0f, cc.data(), c.N);
                tcpu = std::chrono::duration<double>(clock_type::now() - t0).count();
            });
            partez.store(true, std::memory_order_release);
            const auto t0 = clock_type::now();
            for (long e = 0; e < essais; ++e)
            {
                auto cmd = gpu->begin();
                cmd->gemm(A, static_cast<unsigned>(c.M), static_cast<unsigned>(c.K), static_cast<unsigned>(c.K),
                          B, static_cast<unsigned>(c.N), static_cast<unsigned>(c.K),
                          C, static_cast<unsigned>(c.N), 1.0f, 0.0f);
                cmd->finish();
            }
            const double tgpu = std::chrono::duration<double>(clock_type::now() - t0).count();
            fil.join();
            std::printf("\n  les deux en même temps, sur « MLP, porte et montée » (%ld fois chacun) :\n"
                        "    processeur %6.0f GF/s   GPU %6.0f GF/s   somme %6.0f GF/s\n",
                        essais, 1e-9 * flops / tcpu, 1e-9 * flops / tgpu,
                        1e-9 * flops / tcpu + 1e-9 * flops / tgpu);
            std::fflush(stdout);
        }
        return 0;
    }

    // Le modèle tel quel, ses matrices en Q8_0 : ce qu'écrit un entraînement LoRA dont les corrections sont nulles.
    int reecrire(const std::string& gguf, const std::string& sortie)
    {
        const auto file = std::make_shared<const model_file>(gguf);
        poids<float> w = charger(*file, read_model_config(*file), true);
        const std::vector<std::vector<morceau>> matrices = matrices_de(w);
        crochets cr;
        cr.presenter = [&](long li) {
            for (const morceau& m : matrices[static_cast<size_t>(li)]) deplier(*file, m, w.p(m.off));
        };
        ecrire_gguf(*file, w, sortie, &cr);
        std::printf("%s written\n", sortie.c_str());
        return 0;
    }

    int comparer(const std::string& path, const std::string& lecons)
    {
        auto file = std::make_shared<model_file>(path);
        model_config cfg = read_model_config(*file);
        // Une couche dépliée à la fois : même calcul, et un modèle de 4 milliards de paramètres y tient.
        poids<float> w = charger(*file, cfg, true);
        const std::vector<std::vector<morceau>> matrices = matrices_de(w);
        crochets cr;
        cr.presenter = [&](long li) {
            for (const morceau& m : matrices[static_cast<size_t>(li)]) deplier(*file, m, w.p(m.off));
        };
        std::vector<lecon> ls = lire_lecons(lecons, 1024);
        if (ls.empty()) throw std::runtime_error("atelier_eleve: no lesson");
        const lecon& l = ls[0];
        std::vector<long> rows;
        for (long p = 0; p < static_cast<long>(l.tokens.size()); p += 7) rows.push_back(p);
        calcul<float> c(w, &cr);
        c.avant(l.tokens, rows);

        qk_set_exact_products(true);
        thread_pool pool(static_cast<int>(std::thread::hardware_concurrency()));
        cpu_runtime rt(file, cfg, pool, size_t(1) << 30, 256, kv_format::f16);
        const int seq = rt.create_sequence();
        rt.reserve_sequence(seq, static_cast<long>(l.tokens.size()));
        forward_batch b;
        b.tokens = l.tokens;
        b.segments.push_back({ seq, 0, static_cast<long>(l.tokens.size()) });
        b.logit_rows = rows;
        std::vector<float> logits;
        rt.forward(b, logits);
        double worst = 0, scale = 0;
        long same = 0;
        for (size_t r = 0; r < rows.size(); ++r)
        {
            const float* a = c.z_.data() + r * static_cast<size_t>(cfg.vocab);
            const float* e = logits.data() + r * static_cast<size_t>(cfg.vocab);
            for (long i = 0; i < cfg.vocab; ++i)
            {
                worst = std::max(worst, static_cast<double>(std::fabs(a[i] - e[i])));
                scale = std::max(scale, static_cast<double>(std::fabs(e[i])));
            }
            same += (std::max_element(a, a + cfg.vocab) - a) == (std::max_element(e, e + cfg.vocab) - e);
        }
        std::printf("%zu positions of a lesson of %zu tokens: largest logit gap %.4g (largest logit %.4g), "
                    "same most likely token at %ld of %zu\n", rows.size(), l.tokens.size(), worst, scale, same, rows.size());
        return worst <= 1e-2 * scale && same == static_cast<long>(rows.size()) ? 0 : 1;
    }

    void partager(const std::vector<lecon>& ls, std::vector<lecon>& train, std::vector<lecon>& valid)
    {
        for (size_t i = 0; i < ls.size(); ++i) (i % 20 == 19 ? valid : train).push_back(ls[i]);
    }

    /*
        Ce que les leçons contiennent, quand elles portent les distributions du maître (chantier X1) : la part des
        positions où le premier token de la distribution est bien celui que le maître a écrit — un contrôle du
        rejeu, qui doit retrouver le choix de la dictée —, et la masse de probabilité que les k tokens gardés
        représentent.
    */
    void decrire_lecons(const std::vector<lecon>& ls)
    {
        long positions = 0, premier_juste = 0, avec = 0;
        double masse = 0;
        for (const lecon& l : ls)
        {
            if (l.k <= 0) continue;
            ++avec;
            const long nr = static_cast<long>(l.tokens.size()) - l.prompt;
            for (long j = 0; j < nr; ++j)
            {
                const size_t base = static_cast<size_t>(j * l.k);
                if (base + static_cast<size_t>(l.k) > l.dist_tok.size()) break;
                ++positions;
                premier_juste += l.dist_tok[base] == l.tokens[static_cast<size_t>(l.prompt + j)] ? 1 : 0;
                double somme = 0;
                for (long i = 0; i < l.k; ++i) somme += l.dist_p[base + static_cast<size_t>(i)];
                masse += somme;
            }
        }
        if (avec == 0) { std::printf("these lessons hold no distribution\n"); return; }
        std::printf("distributions: %ld of %zu lessons, %ld positions; the master's most likely token is the one he "
                    "wrote in %.3f %% of them; the kept tokens hold %.4f of his probability\n",
                    avec, ls.size(), positions, 100.0 * static_cast<double>(premier_juste) / std::max<long>(1, positions),
                    masse / std::max<long>(1, positions));
    }

    int mesurer(const std::string& path, const std::string& lecons)
    {
        auto file = std::make_shared<model_file>(path);
        model_config cfg = read_model_config(*file);
        poids<float> w = charger(*file, cfg);
        std::vector<lecon> train, valid;
        const std::vector<lecon> toutes = lire_lecons(lecons, 1024);
        decrire_lecons(toutes);
        partager(toutes, train, valid);
        double p = 0, a = 0;
        const auto t0 = clock_type::now();
        evaluer(w, valid, p, a);
        std::printf("validation: %zu lessons, loss %.4f, agreement %.2f %% (%.0f s)\n", valid.size(), p, 100 * a,
                    std::chrono::duration<double>(clock_type::now() - t0).count());
        return 0;
    }

    /*
        Les blocs dont l'absence coûte le moins (chantier R9).  À chaque tour, chaque bloc encore là est sauté et la
        perte mesurée ; le moins utile part, et l'on recommence avec ceux qui restent, parce que deux blocs inutiles
        séparément peuvent se remplacer l'un l'autre.  Le choix se fait sur des leçons d'entraînement : celles de
        validation ne servent qu'à juger.
    */
    int choisir_blocs(const std::string& path, const std::string& lecons, long combien, const std::string& sortie)
    {
        const auto file = std::make_shared<const model_file>(path);
        poids<float> w = charger(*file, read_model_config(*file));
        if (combien < 1 || combien >= w.f.L)
            throw std::runtime_error("atelier_eleve: a model of " + std::to_string(w.f.L) + " blocks cannot lose " +
                                     std::to_string(combien));
        std::vector<lecon> train, valid, choix;
        partager(lire_lecons(lecons, 1024), train, valid);
        const size_t n = std::min<size_t>(60, train.size());
        for (size_t i = 0; i < n; ++i) choix.push_back(train[i * train.size() / n]);
        double p = 0, a = 0;
        evaluer(w, choix, p, a);
        std::printf("%ld blocks, %zu training lessons to choose: loss %.4f, agreement %.2f %%\n", w.f.L, choix.size(), p,
                    100 * a);
        evaluer(w, valid, p, a);
        std::printf("validation: %zu lessons, loss %.4f, agreement %.2f %%\n", valid.size(), p, 100 * a);

        std::vector<long> restent(static_cast<size_t>(w.f.L));
        std::iota(restent.begin(), restent.end(), 0L);
        std::set<long> retires;
        // Sauter un bloc : la liste des couches perd une entrée, les poids ne bougent pas.
        const auto sauter = [&](size_t i) {
            const auto c = w.c[i];
            w.c.erase(w.c.begin() + static_cast<long>(i));
            --w.f.L;
            return c;
        };
        for (long tour = 1; tour <= combien; ++tour)
        {
            size_t meilleur = 0;
            double moindre = std::numeric_limits<double>::infinity();
            for (size_t i = 0; i < restent.size(); ++i)
            {
                const auto c = sauter(i);
                evaluer(w, choix, p, a);
                w.c.insert(w.c.begin() + static_cast<long>(i), c);
                ++w.f.L;
                std::printf("round %ld, without block %ld: loss %.4f, agreement %.2f %%\n", tour, restent[i], p, 100 * a);
                std::fflush(stdout);
                if (p < moindre) { moindre = p; meilleur = i; }
            }
            if (!std::isfinite(moindre)) throw std::runtime_error("atelier_eleve: no block gives a finite loss");
            sauter(meilleur);
            retires.insert(restent[meilleur]);
            std::printf("round %ld: block %ld removed, loss %.4f\n", tour, restent[meilleur], moindre);
            restent.erase(restent.begin() + static_cast<long>(meilleur));
        }
        evaluer(w, valid, p, a);
        std::printf("validation without these %ld blocks: loss %.4f, agreement %.2f %%\n", combien, p, 100 * a);
        if (!sortie.empty())
        {
            atelier::retirer_blocs(*file, retires, sortie);
            std::printf("%s written, %zu blocks\n", sortie.c_str(), restent.size());
        }
        return 0;
    }

    int instruire(const std::string& path, const std::string& lecons, const std::string& sortie, long epoques,
                  double pas_max, long lot, double lambda)
    {
        auto file = std::make_shared<model_file>(path);
        model_config cfg = read_model_config(*file);
        /*
            LoRA (étape 12) : ce qu'on entraîne n'est plus le tableau des poids mais les corrections B et A, et les
            poids en sont refaits depuis la base gelée.  Avec ATELIER_FENETRE=1, la base reste compressée dans son
            fichier et une seule couche est dépliée à la fois.
        */
        const long rang = []() { const char* e = std::getenv("ATELIER_LORA"); return e ? std::atol(e) : 0L; }();
        const bool fenetre = []() { const char* e = std::getenv("ATELIER_FENETRE"); return e && *e == '1'; }();
        if (fenetre && rang <= 0) throw std::runtime_error("atelier_eleve: ATELIER_FENETRE needs ATELIER_LORA");
        const bool en_double = pipeline && !fenetre;   // deux leçons en vol se disputeraient la fenêtre
        const double alpha = [rang]() {
            const char* e = std::getenv("ATELIER_LORA_ALPHA");
            return e ? std::atof(e) : 2.0 * static_cast<double>(rang);
        }();
        const long arret_pas = []() { const char* e = std::getenv("ATELIER_PAS"); return e ? std::atol(e) : 0L; }();
        poids<float> w = charger(*file, cfg, fenetre);
        for (const morceau& m : morceaux(w))
            if (arret_pas <= 0 && rang <= 0 && !reecrivable(file->find(m.nom)->type))
                throw std::runtime_error("atelier_eleve: " + m.nom + " is in a format that cannot be written back; "
                                         "only LoRA (ATELIER_LORA) or a short run (ATELIER_PAS) is possible on this model");
        atelier::lora<float> lo;
        poids<float> base, d;
        if (rang > 0)
        {
            lo = corrections(w, rang, alpha, 1234);
            std::printf("LoRA: rank %ld, alpha %g, %zu trained numbers%s\n", rang, alpha, lo.p.size(),
                        fenetre ? ", one layer in place at a time" : "");
        }
        if (rang > 0 && !fenetre)
        {
            base.disposer(w.f);
            std::copy(w.all.begin(), w.all.end(), base.all.begin());
        }
        if (fenetre) d.disposer_fenetre(w.f, false);
        else d.disposer(w.f);
        long en_place = -1;
        const std::vector<std::vector<morceau>> matrices = matrices_de(w);
        crochets cr;
        cr.presenter = [&](long li) {
            if (li == en_place) return;
            for (size_t i = 0; i < 7; ++i)
            {
                const morceau& m = matrices[static_cast<size_t>(li)][i];
                deplier(*file, m, w.p(m.off));
                lo.appliquer_une(lo.mats[static_cast<size_t>(li) * 7 + i], nullptr, w.p(m.off), mm_lora);
            }
            en_place = li;
        };
        cr.rendre = [&](long li) {
            for (size_t i = 0; i < 7; ++i)
            {
                const morceau& m = matrices[static_cast<size_t>(li)][i];
                float* g = d.p(m.off);
                lo.projeter_une(lo.mats[static_cast<size_t>(li) * 7 + i], g, 1.0f, mm_lora);
                par(static_cast<long>(m.n / 65536 + 1), [&](long b) {
                    const size_t i0 = std::min(m.n, static_cast<size_t>(b) * 65536);
                    std::fill(g + i0, g + std::min(m.n, i0 + 65536), 0.0f);
                });
            }
        };
        const crochets* const fen = fenetre ? &cr : nullptr;
        // Les corrections ont changé : les poids sont à refaire.
        const auto refaire = [&]() {
            if (fenetre) en_place = -1;
            else if (rang > 0) lo.appliquer(base.all.data(), w.all.data(), mm_lora);
        };
        std::vector<lecon> train, valid;
        const std::vector<lecon> toutes = lire_lecons(lecons, 1024);
        decrire_lecons(toutes);
        partager(toutes, train, valid);
        // Une validation plus courte pendant l'entraînement (les 120 premières leçons de validation), complète à la fin.
        std::vector<lecon> vpetit(valid.begin(), valid.begin() + std::min<long>(120, static_cast<long>(valid.size())));
        double vp = 0, va = 0;
        evaluer(w, vpetit, vp, va, fen);
        long avec = 0;
        for (const lecon& l : train) avec += l.k > 0 ? 1 : 0;
        if (lambda > 0 && avec == 0)
            throw std::runtime_error("atelier_eleve: these lessons hold no distribution; run atelier_maitre "
                                     "distributions first, or train with lambda 0");
        std::printf("before: %zu training lessons (%ld with the master's distributions, lambda %.2f), "
                    "%zu validation lessons; validation loss %.4f, agreement %.2f %%\n",
                    train.size(), avec, lambda, valid.size(), vp, 100 * va);
        std::fflush(stdout);

        float* const nombres = rang > 0 ? lo.p.data() : w.all.data();
        const float* const pentes = rang > 0 ? lo.g.data() : d.all.data();
        const size_t n_nombres = rang > 0 ? lo.p.size() : w.all.size();
        atelier::tampon<float> m1, m2;
        m1.assign(n_nombres, 0.0f); m2.assign(n_nombres, 0.0f);
        const long par_epoque = (static_cast<long>(train.size()) + lot - 1) / lot;
        const long total = par_epoque * epoques, chauffe = std::min<long>(30, total / 10 + 1);
        /*
            Le meilleur élève (étape 11, logs/plan-atelier.md) : à chaque validation, l'élève et les moyennes
            glissantes de ses poids concourent, et la perte la plus basse est gardée.  La copie reste en mémoire
            vive (1,4 Go) : l'écrire à chaque progrès userait le SSD pour rien.  Les moyennes ne sont que lues sur
            l'élève : l'entraînement, lui, est le même avec ou sans elles.
        */
        const std::vector<double> reglages = []() {
            const char* e = std::getenv("ATELIER_MOYENNE");
            return atelier::lire_moyennes(e ? e : "");
        }();
        if (rang > 0 && !reglages.empty())
            throw std::runtime_error("atelier_eleve: ATELIER_LORA and ATELIER_MOYENNE cannot be used together");
        std::vector<poids<float>> moyennes(reglages.size());
        for (poids<float>& m : moyennes)
        {
            m.disposer(w.f);
            std::copy(w.all.begin(), w.all.end(), m.all.begin());
        }
        const auto nom = [&](int qui) {
            if (qui == 0) return std::string("student");
            char t[32];
            std::snprintf(t, sizeof t, "average %g", reglages[static_cast<size_t>(qui - 1)]);
            return std::string(t);
        };
        const auto candidat = [&](int qui) -> const poids<float>& {
            return qui == 0 ? w : moyennes[static_cast<size_t>(qui - 1)];
        };
        const int candidats = 1 + static_cast<int>(moyennes.size());
        atelier::meilleur choix;
        choix.perte = vp;   // il faut au moins faire mieux que l'élève d'avant l'entraînement
        // Avec LoRA, garder le meilleur, c'est garder ses corrections : la base ne change pas.
        poids<float> garde;
        std::vector<float> garde_lora = lo.p;
        if (rang <= 0) garde.disposer(w.f);
        const auto avec_le_meilleur = [&](const auto& faire) {
            if (rang <= 0) { faire(garde); return; }
            std::swap(lo.p, garde_lora);
            refaire();
            faire(w);
            std::swap(lo.p, garde_lora);
            refaire();
        };
        const float b1 = 0.9f, b2 = 0.999f, eps = 1e-8f;
        std::mt19937 rng(1234);
        std::vector<size_t> ordre(train.size());
        std::iota(ordre.begin(), ordre.end(), size_t(0));
        long pas = 0;
        /*
            Un seul calcul pour toutes les leçons (chantier X9, étape 3a) : ses tableaux sont réemployés au lieu
            d'être réalloués seize fois par pas, ce que des tampons du GPU rendraient coûteux.  C'est ce que
            « evaluer » fait depuis toujours ; la passe arrière, elle, n'avait jamais été enchaînée, et le relevé
            des dix premiers pas le vérifie chiffre pour chiffre.
        */
        calcul<float> c(w, fen);
        /*
            Le second jeu, pour le pipeline (étape 11) : un objet de calcul ne tient qu'une **référence** aux
            poids, donc le dédoubler ne duplique que les tableaux de travail et les gardes, jamais les 350
            millions de paramètres.  Il n'est alloué que si le pipeline sert : ses gardes pèsent plusieurs
            centaines de mégaoctets, et un entraînement séquentiel n'a pas à les payer.
        */
        std::unique_ptr<calcul<float>> c2;
        if (en_double) c2 = std::make_unique<calcul<float>>(w);
        calcul<float>* jeux[2] = { &c, c2.get() };
        const auto t0 = clock_type::now();
        long tokens_vus = 0;
        // Un jeu par leçon en vol (étape 11) : la préparation de la suivante écrit dans le sien.
        std::vector<long> rows_j[2];
        std::vector<int> targets_j[2];
        oublier_profil_mm();
        for (long e = 0; e < epoques; ++e)
        {
            std::shuffle(ordre.begin(), ordre.end(), rng);
            for (long b = 0; b < par_epoque; ++b)
            {
                { chrono_phase ph(PH_ZERO); std::fill(d.all.begin(), d.all.end(), 0.0f);
                  std::fill(lo.g.begin(), lo.g.end(), 0.0f); }
                const size_t a = static_cast<size_t>(b * lot), z = std::min(ordre.size(), a + static_cast<size_t>(lot));
                long n_cibles = 0;
                for (size_t i = a; i < z; ++i) n_cibles += static_cast<long>(train[ordre[i]].tokens.size()) - train[ordre[i]].prompt;
                double somme = 0;
                long ok = 0;
                /*
                    Le pipeline des leçons (étape 11) : préparer une leçon, c'est choisir ses cibles puis faire sa
                    passe avant, et cela ne touche ni l'accumulateur de gradients ni rien que les autres leçons
                    lisent.  On le fait donc **à l'avance**, sur un fil, pendant que la passe arrière de la leçon
                    courante occupe le GPU — qui n'est occupé qu'à 54,6 % du temps, pendant que le processeur en
                    attend 40,4 %.  L'ordre des accumulations dans `d` ne change pas : la justesse reste identique
                    au bit.
                */
                auto preparer = [&](size_t i, int jeu) {
                    const lecon& l = train[ordre[i]];
                    { chrono_phase ph(PH_LOT); cibles(l, rows_j[jeu], targets_j[jeu]); }
                    { chrono_phase ph(PH_AVANT); jeux[jeu]->avant(l.tokens, rows_j[jeu]); }
                };
                preparer(a, 0);   // la première leçon n'a rien à recouvrir
                for (size_t i = a; i < z; ++i)
                {
                    const lecon& l = train[ordre[i]];
                    // Sans pipeline, un seul jeu existe : la parité ne doit pas désigner le second, qui est nul.
                    const int jeu = en_double ? static_cast<int>((i - a) % 2) : 0;
                    const int suivant = en_double ? 1 - jeu : 0;
                    // La suivante part devant, si le pipeline sert et qu'il en reste une.
                    std::thread avance;
                    if (en_double && i + 1 < z)
                        avance = std::thread([&preparer, i, suivant]() { preparer(i + 1, suivant); });
                    cible_douce douce;
                    douce.tok = l.dist_tok.data();
                    douce.prob = l.dist_p.data();
                    douce.k = l.k;
                    douce.lambda = lambda;
                    const bool utilisable = l.k > 0 && lambda > 0
                        && static_cast<long>(l.dist_tok.size()) >= static_cast<long>(targets_j[jeu].size()) * l.k;
                    {
                        chrono_phase ph(PH_PERTE);
                        somme += jeux[jeu]->perte(targets_j[jeu], ok, 1.0f / static_cast<float>(n_cibles),
                                                  utilisable ? &douce : nullptr);
                    }
                    { chrono_phase ph(PH_ARRIERE); jeux[jeu]->arriere(l.tokens, d); }
                    tokens_vus += static_cast<long>(l.tokens.size());
                    if (avance.joinable()) avance.join();
                    else if (!en_double && i + 1 < z) preparer(i + 1, suivant);
                }
                if (rang > 0 && !fenetre) lo.projeter(d.all.data(), mm_lora);
                // Norme des gradients bornée à 1, puis AdamW.
                double nn = 0;
                float clip = 1.0f;
                {
                    /*
                        La somme des carrés des 350 millions de gradients, par blocs de taille **fixe** (chantier
                        X9, étape 4 ter).  Une seule boucle séquentielle coûtait 0,287 s par pas — 4 cycles par
                        élément, la latence d'une chaîne d'additions en double sur un seul cœur —, soit 3,7 % de
                        l'entraînement.  Les blocs étant de taille fixe et leurs sommes additionnées dans l'ordre
                        des indices, le résultat ne dépend ni du nombre de fils ni de l'ordre où ils finissent :
                        une autre machine donne le même nombre.  Et il est plus précis que la somme séquentielle,
                        l'erreur d'une somme croissant avec le nombre de termes.
                    */
                    chrono_phase ph(PH_NORME);
                    if (norme_sequentielle)
                    {
                        for (size_t i = 0; i < n_nombres; ++i) nn += static_cast<double>(pentes[i]) * pentes[i];
                    }
                    else
                    {
                        constexpr size_t par_bloc = 4u << 20;   // 4 Mi éléments : 84 blocs pour 350 M de paramètres
                        const size_t blocs = (n_nombres + par_bloc - 1) / par_bloc;
                        std::vector<double> sommes(blocs, 0.0);
                        par(static_cast<long>(blocs), [&](long b2) {
                            const size_t i0 = static_cast<size_t>(b2) * par_bloc;
                            const size_t i1 = std::min(n_nombres, i0 + par_bloc);
                            double s2 = 0;
                            for (size_t i = i0; i < i1; ++i) s2 += static_cast<double>(pentes[i]) * pentes[i];
                            sommes[static_cast<size_t>(b2)] = s2;
                        });
                        for (double s2 : sommes) nn += s2;   // dans l'ordre des blocs : déterministe
                    }
                    clip = static_cast<float>(std::min(1.0, 1.0 / (std::sqrt(nn) + 1e-12)));
                }
                ++pas;
                const double prog = static_cast<double>(pas - chauffe) / std::max<long>(1, total - chauffe);
                const double lr = pas <= chauffe ? pas_max * pas / chauffe
                    : pas_max * (0.1 + 0.9 * 0.5 * (1 + std::cos(3.141592653589793 * std::min(1.0, prog))));
                const float c1 = 1.0f / (1.0f - std::pow(b1, static_cast<float>(pas)));
                const float c2 = 1.0f / (1.0f - std::pow(b2, static_cast<float>(pas)));
                const float flr = static_cast<float>(lr);
                std::vector<float> parts;
                for (double g : reglages) parts.push_back(atelier::part_gardee(g, pas));
                {
                    chrono_phase ph(PH_ADAMW);
                    par(static_cast<long>(n_nombres / 4096 + 1), [&](long blk) {
                        const size_t i0 = static_cast<size_t>(blk) * 4096, i1 = std::min(n_nombres, i0 + 4096);
                        for (size_t i = i0; i < i1; ++i)
                        {
                            const float g = pentes[i] * clip;
                            m1[i] = b1 * m1[i] + (1 - b1) * g;
                            m2[i] = b2 * m2[i] + (1 - b2) * g * g;
                            nombres[i] -= flr * (m1[i] * c1) / (std::sqrt(m2[i] * c2) + eps);
                        }
                        for (size_t k = 0; k < moyennes.size(); ++k)
                        {
                            const float g = parts[k];
                            float* m = moyennes[k].all.data();
                            for (size_t i = i0; i < i1; ++i) m[i] = g * m[i] + (1 - g) * w.all[i];
                        }
                    });
                    refaire();
                }
                const double s = std::chrono::duration<double>(clock_type::now() - t0).count();
                std::printf("epoch %ld step %ld/%ld: loss %.4f, agreement %.2f %%, gradient norm %.3f, rate %.2e, "
                            "%.0f tokens/s\n", e + 1, pas, total, somme / n_cibles, 100.0 * ok / n_cibles,
                            std::sqrt(nn), lr, tokens_vus / s);
                std::fflush(stdout);
                // Aussi à la fin de chaque époque : ce qu'on y écrit doit avoir été jugé.
                if (pas % 50 == 0 || b + 1 == par_epoque)
                {
                    for (int q = 0; q < candidats; ++q)
                    {
                        evaluer(candidat(q), vpetit, vp, va, fen);
                        const bool devant = choix.proposer(vp, pas, q);
                        if (devant && rang > 0) garde_lora = lo.p;
                        else if (devant) std::copy(candidat(q).all.begin(), candidat(q).all.end(), garde.all.begin());
                        std::printf("  validation (%zu lessons), %s: loss %.4f, agreement %.2f %%%s\n", vpetit.size(),
                                    nom(q).c_str(), vp, 100 * va, devant ? ", best so far" : "");
                    }
                    std::fflush(stdout);
                }
                // ATELIER_PAS=N arrête après N pas, sans écrire de modèle : c'est l'entraînement court du relevé
                // des produits de matrices (chantier X9, étape 0), qui n'a pas besoin d'un élève au bout.
                if (arret_pas > 0 && pas >= arret_pas)
                {
                    std::printf("arrêt demandé après %ld pas (ATELIER_PAS) ; aucun modèle écrit\n", pas);
                    afficher_profil_mm(std::chrono::duration<double>(clock_type::now() - t0).count());
                    return 0;
                }
            }
            if (choix.candidat < 0)
                std::printf("epoch %ld: no better than before the training, nothing written\n", e + 1);
            else
            {
                avec_le_meilleur([&](const poids<float>& p) { ecrire_gguf(*file, p, sortie, fen); });
                std::printf("epoch %ld: best (%s, step %ld, loss %.4f) written to %s\n", e + 1,
                            nom(choix.candidat).c_str(), choix.pas, choix.perte, sortie.c_str());
            }
            std::fflush(stdout);
        }
        // Les leçons de validation que le choix n'a jamais vues : juger le meilleur sur celles qui l'ont fait
        // choisir le flatterait.
        const std::vector<lecon> neuves(valid.begin() + static_cast<std::ptrdiff_t>(vpetit.size()), valid.end());
        const auto bilan = [&](const poids<float>& p, const std::string& qui) {
            evaluer(p, valid, vp, va, fen);
            std::printf("after, %s: validation (%zu lessons) loss %.4f, agreement %.2f %%", qui.c_str(), valid.size(),
                        vp, 100 * va);
            if (!neuves.empty())
            {
                evaluer(p, neuves, vp, va, fen);
                std::printf("; never used to choose (%zu lessons) loss %.4f, agreement %.2f %%", neuves.size(), vp,
                            100 * va);
            }
            std::printf("\n");
            std::fflush(stdout);
        };
        for (int q = 0; q < candidats; ++q) bilan(candidat(q), nom(q));
        if (choix.candidat >= 0)
            avec_le_meilleur([&](const poids<float>& p) { bilan(p, "best, written"); });
        afficher_profil_mm(std::chrono::duration<double>(clock_type::now() - t0).count());
        return choix.candidat >= 0 ? 0 : 1;
    }
}

namespace
{
    // Retirer des blocs déjà choisis, donnés en liste (« 12,13 »), sans refaire la mesure.
    int retirer(const std::string& path, const std::string& liste, const std::string& sortie)
    {
        std::set<long> retires;
        for (size_t p = 0; p <= liste.size();)
        {
            const size_t fin = std::min(liste.find(',', p), liste.size());
            const std::string mot = liste.substr(p, fin - p);
            if (mot.empty() || mot.size() > 4 || mot.find_first_not_of("0123456789") != std::string::npos ||
                !retires.insert(std::stol(mot)).second)
                throw std::runtime_error("atelier_eleve: a list of blocks such as 12,13 is expected, not " + liste);
            p = fin + 1;
        }
        atelier::retirer_blocs(model_file(path), retires, sortie);
        std::printf("%s written without %zu blocks\n", sortie.c_str(), retires.size());
        return 0;
    }
}

int main(int argc, char** argv)
{
    try
    {
        const std::string c = argc > 1 ? argv[1] : "";
        if (c == "verifier") return verifier(false) | verifier(true);
        if (c == "comparer" && argc >= 4) return comparer(argv[2], argv[3]);
        if (c == "reecrire" && argc >= 4) return reecrire(argv[2], argv[3]);
        if (c == "gemm" && argc >= 3) return banc_gemm(argv[2], argc > 3 ? std::atol(argv[3]) : 5);
        if (c == "mesurer" && argc >= 4) return mesurer(argv[2], argv[3]);
        if (c == "blocs" && argc >= 5)
            return choisir_blocs(argv[2], argv[3], std::atol(argv[4]), argc > 5 ? argv[5] : "");
        if (c == "retirer" && argc >= 5) return retirer(argv[2], argv[3], argv[4]);
        if (c == "instruire" && argc >= 5)
            return instruire(argv[2], argv[3], argv[4], argc > 5 ? std::atol(argv[5]) : 2,
                             argc > 6 ? std::atof(argv[6]) : 5e-5, argc > 7 ? std::atol(argv[7]) : 16,
                             argc > 8 ? std::atof(argv[8]) : 0.0);
        std::printf("usage: atelier_eleve verifier\n"
                    "       atelier_eleve comparer apprenti.gguf lecons.bin\n"
                    "       atelier_eleve reecrire modele.gguf sortie.gguf\n"
                    "       atelier_eleve mesurer apprenti.gguf lecons.bin\n"
                    "       atelier_eleve blocs modele.gguf lecons.bin combien [sortie.gguf]\n"
                    "       atelier_eleve retirer modele.gguf 12,13 sortie.gguf\n"
                    "       atelier_eleve gemm apprenti.gguf [essais=5]\n"
                    "       atelier_eleve instruire apprenti.gguf lecons.bin sortie.gguf [epoques=2] [pas=5e-5] [lot=16]"
                    " [lambda=0]\n"
                    "\n"
                    "       ATELIER_PROFIL=1  relève le temps de chacun des produits de matrices de l'entraînement\n"
                    "       ATELIER_PAS=N     arrête l'entraînement après N pas, sans écrire de modèle\n"
                    "       ATELIER_MOYENNE=0.97,0.99  essaie aussi ces moyennes glissantes des poids (1,4 Go chacune)\n"
                    "       ATELIER_LORA=16   n'entraîne qu'une correction étroite de ce rang (ATELIER_LORA_ALPHA=32)\n"
                    "       ATELIER_FENETRE=1 avec ATELIER_LORA, garde la base compressée et déplie une couche à la fois\n");
        return 2;
    }
    catch (const std::exception& e)
    {
        std::printf("atelier_eleve: %s\n", e.what());
        return 1;
    }
}
