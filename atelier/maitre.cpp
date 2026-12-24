// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Le maître de l'atelier (fork pour macOS, 2026-12-04, étape 1 de « instruire l'apprenti ») : le grand modèle écrit
    lui-même ce que son apprenti apprendra.

        atelier_maitre questions grand.gguf themes.txt questions.txt [par_theme=10]
        atelier_maitre trier     questions.txt gardees.txt
        atelier_maitre reponses  grand.gguf questions.txt lecons.bin [tokens=400] [debut=0] [nombre=0]
        atelier_maitre distributions grand.gguf lecons.bin lecons-dist.bin [k=16] [debut=0] [nombre=0]

    « questions » : pour chaque thème de themes.txt, le modèle propose par_theme questions variées qu'un utilisateur
    poserait (en français, ou en anglais pour un thème marqué « [en] ») ; une question par ligne dans questions.txt.
    « trier » : garde les questions qui se comprennent seules, une fois chacune (`questions.h`) ; aucun modèle n'est lu.
    « reponses » : pour chaque question, le prompt rendu avec le format de discussion du modèle, puis sa réponse
    gloutonne (le token le plus probable, celui que l'apprenti doit deviner pour qu'une étape le garde), au plus
    tokens tokens.  lecons.bin reçoit, à la suite, une leçon par question (ajoutée en fin de fichier : une génération
    interrompue reprend avec debut) :

        uint32 tokens du prompt, uint32 tokens de la réponse, puis les int32 du prompt et de la réponse,

    les tokens étant ceux du grand modèle (le token de fin compris quand la réponse s'arrête d'elle-même) ; le format
    exact, celui que lit l'élève, est décrit dans `lecons.h`.  Aucune conversation de l'utilisateur n'entre :
    seulement les thèmes du fichier et ce que le modèle en tire.  Ces deux commandes écrivent plusieurs séquences à
    la fois sur le GPU (8, la taille des passes de plusieurs tokens).

    Quand le fichier des questions finit par .jsonl, chaque ligne est un objet {"system", "user", …} : le prompt porte
    alors la consigne et le message.  Le même objet, avec sa réponse en texte (« reponse »), est écrit à la suite de
    lecons.bin.jsonl, dans l'ordre des leçons (les demandes de la ville d'Eux, atelier_eux), avec « finie » : faux quand la
    réponse a été coupée à la longueur demandée.  Un champ « system_lecon » facultatif remplace « system » dans la leçon :
    le maître suit des consignes que l'élève ne verra pas (atelier_sources).

    ATELIER_GPU=0 fait calculer le maître par le processeur seul : ses poids restent alors des pages du fichier, que
    macOS peut jeter et relire, au lieu d'une mémoire retenue par le GPU ; il tient ainsi à côté du modèle du service.
    ATELIER_COEURS borne le nombre de fils (tous les cœurs sinon).

    « distributions » : relit des leçons déjà écrites et y ajoute, à chaque position de la réponse, les k tokens les
    plus probables du maître et leurs probabilités, pour que l'élève apprenne sur sa distribution et non sur son
    seul token préféré (X1 de la partie 5 de la feuille de route).  Les tokens des leçons ne changent pas : la
    réponse est relue d'un bloc, comme une question, au lieu d'être réécrite token par token, ce qui va environ huit
    fois plus vite (lecture contre écriture).  Une leçon qui portait déjà ses distributions est recopiée telle
    quelle.
*/

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "../common/gguf_reader.h"
#include "../common/json.h"
#include "lecons.h"
#include "questions.h"
#include "../engine/chat_format.h"
#include "../engine/cpu_runtime.h"
#include "../engine/hf_tokenizer.h"
#include "../engine/metal_device.h"
#include "../engine/model_config.h"
#include "../engine/model_file.h"
#include "../engine/thread_pool.h"

using namespace gulliver;

namespace
{
    using clock_type = std::chrono::steady_clock;

    // Une demande au maître : une question seule, ou une consigne et un message (fichier .jsonl).
    struct demande
    {
        std::string system, user;
        json origine;       // la ligne du fichier .jsonl, recopiée avec la réponse
    };

    // Le grand modèle, sur le GPU.
    struct maitre
    {
        std::shared_ptr<model_file> file;
        model_config cfg;
        hf_tokenizer tok;
        std::unique_ptr<chat_format> format;
        std::unique_ptr<cpu_runtime> rt;
        std::vector<int> stops;
        std::vector<float> logits;
        // Les questions rendues avec le raisonnement ouvert (commande reponses-raisonnees), pour un apprenti qui
        // doit aussi deviner les raisonnements du modèle.
        bool raisonnement = false;

        // gpu nul : tout se calcule sur le processeur (ATELIER_GPU=0).
        maitre(const char* path, thread_pool& pool, metal_device* gpu, long context, long sequences)
        {
            {
                gguf_reader g(path);
                tok.load_from_gguf(g);
            }
            file = std::make_shared<model_file>(path);
            cfg = read_model_config(*file);
            const size_t per_token = 2 * static_cast<size_t>(cfg.n_layers) * static_cast<size_t>(cfg.n_kv_heads)
                * kv_row_bytes(kv_format::f16, cfg.head_dim);
            rt = std::make_unique<cpu_runtime>(file, cfg, pool,
                per_token * static_cast<size_t>((context + 512) * sequences), 256, kv_format::f16);
            if (gpu)
            {
                rt->set_gpu_prompts(24, context + 64);
                rt->set_gpu(*gpu, [](int, const std::string& m) { std::fprintf(stderr, "%s\n", m.c_str()); });
                rt->check_gpu();
            }
            file->warm_up(false);
            format = chat_format::detect(tok, cfg.chat_template);
            stops = format->stop_tokens();
            if (tok.eos_id() >= 0) stops.push_back(tok.eos_id());
        }

        bool stop(int t) const { return std::find(stops.begin(), stops.end(), t) != stops.end(); }

        std::vector<int> prompt(const demande& d)
        {
            std::vector<chat_message> messages;
            for (const auto& [role, texte] : { std::pair("system", &d.system), std::pair("user", &d.user) })
            {
                if (texte == &d.system && texte->empty()) continue;
                messages.emplace_back();
                messages.back().role = role;
                messages.back().content = *texte;
            }
            render_options opt;
            current_dates(opt);
            opt.reasoning = raisonnement && format->supports_reasoning();
            std::vector<prompt_piece> pieces;
            format->render(messages, opt, pieces);
            return chat_format::tokenize(tok, pieces);
        }

        int argmax(long row) const
        {
            const float* p = logits.data() + row * cfg.vocab;
            return static_cast<int>(std::max_element(p, p + cfg.vocab) - p);
        }

        /*
            Les k tokens les plus probables d'une rangée de logits, du plus probable au moins probable, et leurs
            probabilités sur tout le vocabulaire (somme des k inférieure à 1 : c'est la masse que l'élève voit).
            À égalité de logit, le plus petit numéro passe devant, comme argmax, pour que tok[0] soit le token que
            la réponse a gardé.
        */
        void topk(long row, long k, std::vector<int>& tok, std::vector<float>& prob, std::vector<int>& ordre) const
        {
            const long V = cfg.vocab;
            const float* z = logits.data() + row * V;
            k = std::min(k, V);
            ordre.resize(static_cast<size_t>(V));
            for (long i = 0; i < V; ++i) ordre[static_cast<size_t>(i)] = static_cast<int>(i);
            const auto mieux = [z](int a, int b) { return z[a] > z[b] || (z[a] == z[b] && a < b); };
            std::nth_element(ordre.begin(), ordre.begin() + k - 1, ordre.end(), mieux);
            std::sort(ordre.begin(), ordre.begin() + k, mieux);
            double sum = 0;
            const float mx = z[ordre[0]];
            for (long i = 0; i < V; ++i) sum += std::exp(static_cast<double>(z[i] - mx));
            tok.resize(static_cast<size_t>(k));
            prob.resize(static_cast<size_t>(k));
            for (long j = 0; j < k; ++j)
            {
                tok[static_cast<size_t>(j)] = ordre[static_cast<size_t>(j)];
                prob[static_cast<size_t>(j)] =
                    static_cast<float>(std::exp(static_cast<double>(z[ordre[static_cast<size_t>(j)]] - mx)) / sum);
            }
        }
    };

    // Une réponse en cours d'écriture.
    struct place
    {
        int seq = -1;
        size_t question = 0;
        std::vector<int> prompt, reponse;
        int next = -1;
    };

    /*
        Écrit la réponse gloutonne de chaque question, sequences à la fois ; done(question, prompt, réponse) reçoit
        chacune dès qu'elle est finie (fin du modèle, ou max_new tokens).
    */
    template <typename F>
    void ecrire(maitre& m, const std::vector<demande>& questions, long max_new, long sequences, F done)
    {
        std::vector<place> places;
        size_t suivante = 0;
        auto remplir = [&]() {
            while (static_cast<long>(places.size()) < sequences && suivante < questions.size())
            {
                place p;
                p.question = suivante++;
                p.prompt = m.prompt(questions[p.question]);
                p.seq = m.rt->create_sequence();
                if (!m.rt->reserve_sequence(p.seq, static_cast<long>(p.prompt.size()) + max_new + 2))
                    throw std::runtime_error("atelier_maitre: no room for the keys and values");
                for (size_t i = 0; i < p.prompt.size(); i += 512)
                {
                    const long n = static_cast<long>(std::min<size_t>(512, p.prompt.size() - i));
                    forward_batch b;
                    b.tokens.assign(p.prompt.begin() + static_cast<long>(i), p.prompt.begin() + static_cast<long>(i) + n);
                    b.segments.push_back({ p.seq, 0, n });
                    b.logit_rows.push_back(n - 1);
                    m.rt->forward(b, m.logits);
                }
                p.next = m.argmax(0);
                places.push_back(std::move(p));
            }
        };
        remplir();
        while (!places.empty())
        {
            // Les réponses finies sortent : fin du modèle ou longueur atteinte.
            for (size_t i = 0; i < places.size();)
            {
                place& p = places[i];
                const bool fin = m.stop(p.next);
                if (fin || static_cast<long>(p.reponse.size()) >= max_new)
                {
                    if (fin) p.reponse.push_back(p.next);
                    done(p.question, p.prompt, p.reponse);
                    m.rt->release_sequence(p.seq);
                    places.erase(places.begin() + static_cast<long>(i));
                }
                else
                    ++i;
            }
            remplir();
            if (places.empty()) break;
            // Une étape : le token suivant de chaque réponse, toutes dans la même passe.
            forward_batch b;
            for (size_t i = 0; i < places.size(); ++i)
            {
                place& p = places[i];
                p.reponse.push_back(p.next);
                b.tokens.push_back(p.next);
                b.segments.push_back({ p.seq, static_cast<long>(i), 1 });
                b.logit_rows.push_back(static_cast<long>(i));
            }
            m.rt->forward(b, m.logits);
            for (size_t i = 0; i < places.size(); ++i) places[i].next = m.argmax(static_cast<long>(i));
        }
    }

    /*
        Rejoue une leçon dans le maître et remplit ses distributions : le prompt lu par tranches de 512 tokens sans
        rien demander, puis la réponse par tranches de 128, en demandant la distribution de chaque position qui
        prédit un token de la réponse (128 rangées au plus à la fois : une rangée pèse un vocabulaire entier).
    */
    double temps_passe = 0, temps_topk = 0;   // chronomètres du chantier X1, affichés à la fin

    void distributions_de(maitre& m, atelier::lecon& l, long k, std::vector<int>& ordre)
    {
        const long n = static_cast<long>(l.tokens.size());
        const long nr = n - l.prompt;
        l.k = k;
        l.dist_tok.assign(static_cast<size_t>(k * nr), 0);
        l.dist_p.assign(static_cast<size_t>(k * nr), 0.0f);
        const int seq = m.rt->create_sequence();
        if (!m.rt->reserve_sequence(seq, n + 2))
        {
            m.rt->release_sequence(seq);
            throw std::runtime_error("atelier_maitre: no room for the keys and values");
        }
        std::vector<int> tok;
        std::vector<float> prob;
        long done = 0;
        while (done < n)
        {
            // La première position qui prédit un token de la réponse est prompt - 1 : la tranche qui la précède
            // s'arrête juste avant elle, de sorte qu'une tranche ne demande jamais plus de 128 rangées.
            const long premiere = l.prompt - 1;
            /*
                Huit rangées par passe, comme une étape d'écriture : le projecteur du vocabulaire
                (cpu_runtime::product) tourne sur le processeur même quand les couches passent par le GPU, et il
                coûte une lecture de sa matrice par appel.  Une passe qui demande 128 ou 512 rangées paie donc tout
                d'un coup et va trois à six fois plus lentement qu'autant de passes de huit, mesuré sur ce modèle.
                ATELIER_ROWS rend le réglage pour le remesurer (quand le projecteur passera au GPU, chantier X9).
            */
            static const long par_passe = []() {
                const char* e = std::getenv("ATELIER_ROWS");
                const long v = e ? std::atol(e) : 8;
                return v > 0 ? v : 8;
            }();
            const long taille = done < premiere ? std::min<long>(512, premiere - done) : par_passe;
            const long pris = std::min(taille, n - done);
            forward_batch b;
            b.tokens.assign(l.tokens.begin() + done, l.tokens.begin() + done + pris);
            b.segments.push_back({ seq, 0, pris });
            std::vector<long> globales;
            for (long i = 0; i < pris; ++i)
            {
                const long g = done + i;
                if (g >= l.prompt - 1 && g + 1 < n)
                {
                    b.logit_rows.push_back(i);
                    globales.push_back(g);
                }
            }
            const auto ta = clock_type::now();
            m.rt->forward(b, m.logits);
            const auto tb = clock_type::now();
            temps_passe += std::chrono::duration<double>(tb - ta).count();
            for (size_t r = 0; r < globales.size(); ++r)
            {
                m.topk(static_cast<long>(r), k, tok, prob, ordre);
                const long j = globales[r] + 1 - l.prompt;   // le token de la réponse que cette position prédit
                std::copy(tok.begin(), tok.end(), l.dist_tok.begin() + j * k);
                std::copy(prob.begin(), prob.end(), l.dist_p.begin() + j * k);
            }
            temps_topk += std::chrono::duration<double>(clock_type::now() - tb).count();
            done += pris;
        }
        m.rt->release_sequence(seq);
    }

    std::vector<std::string> lignes(const char* path)
    {
        std::ifstream in(path);
        if (!in) throw std::runtime_error(std::string("cannot read ") + path);
        std::vector<std::string> out;
        for (std::string line; std::getline(in, line);)
        {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (!line.empty() && line[0] != '#') out.push_back(line);
        }
        return out;
    }

    // Une ligne de la liste du modèle, sans sa numérotation ni ses puces ; vide si elle n'est pas une question.
    std::string nettoyer(std::string s)
    {
        size_t i = 0;
        while (i < s.size() && (std::isdigit(static_cast<unsigned char>(s[i])) || s[i] == '.' || s[i] == ')'
               || s[i] == '-' || s[i] == '*' || s[i] == ' ' || s[i] == '\t'))
            ++i;
        s = s.substr(i);
        while (!s.empty() && (s.back() == ' ' || s.back() == '\r')) s.pop_back();
        if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2);
        // Une question ou une demande (« Écris… ») ; pas une ligne d'en-tête (« Voici les questions : »).
        if (s.size() < 20 || s.size() > 400 || s.back() == ':') return {};
        if (s.rfind("Voici", 0) == 0 || s.rfind("Here", 0) == 0 || s.rfind("Sure", 0) == 0) return {};
        if (s.find("**") != std::string::npos || s.find('\t') != std::string::npos) return {};
        return s;
    }
}

int main(int argc, char** argv)
{
    try
    {
        const std::string commande = argc > 1 ? argv[1] : "";
        if (commande == "trier" && argc == 4)
        {
            std::set<std::string> vues;
            long ecartees = 0;
            const std::vector<std::string> toutes = lignes(argv[2]);
            std::ofstream out(argv[3], std::ios::trunc);
            for (const std::string& q : toutes)
            {
                if (atelier::question_utile(q) && vues.insert(q).second) out << q << '\n';
                else { ++ecartees; std::fprintf(stderr, "dropped: %s\n", q.c_str()); }
            }
            if (!out.flush()) throw std::runtime_error(std::string("cannot write ") + argv[3]);
            std::printf("%zu questions kept, %ld dropped\n", vues.size(), ecartees);
            return 0;
        }
        if (argc < 5 || (commande != "questions" && commande != "reponses" && commande != "reponses-raisonnees"
                         && commande != "distributions"))
        {
            std::printf("usage: atelier_maitre questions grand.gguf themes.txt questions.txt [par_theme=10]\n"
                        "       atelier_maitre trier questions.txt gardees.txt\n"
                        "       atelier_maitre reponses grand.gguf questions.txt lecons.bin [tokens=400] [debut=0] [nombre=0]\n"
                        "       atelier_maitre reponses-raisonnees ... (the same, with the reasoning of the model open)\n"
                        "       atelier_maitre distributions grand.gguf lecons.bin lecons-dist.bin [k=16] [debut=0] [nombre=0]\n");
            return 2;
        }
        std::string why;
        const char* avec_gpu = std::getenv("ATELIER_GPU");
        std::unique_ptr<metal_device> gpu;
        if (!avec_gpu || std::string(avec_gpu) != "0")
        {
            gpu = metal_device::open(why);
            if (!gpu) { std::printf("no GPU: %s\n", why.c_str()); return 1; }
        }
        const char* coeurs = std::getenv("ATELIER_COEURS");
        const long voulus = coeurs ? std::atol(coeurs) : 0;
        const long tous = static_cast<long>(std::thread::hardware_concurrency());
        thread_pool pool(static_cast<int>(voulus > 0 ? std::min(voulus, tous) : tous));
        const long sequences = metal_device::max_tokens;
        const auto t0 = clock_type::now();

        if (commande == "questions")
        {
            const long par_theme = argc > 5 ? std::atol(argv[5]) : 10;
            maitre m(argv[2], pool, gpu.get(), 2048, sequences);
            std::vector<std::string> themes = lignes(argv[3]);
            std::vector<demande> demandes;
            for (const std::string& t : themes)
            {
                const bool en = t.rfind("[en] ", 0) == 0;
                const std::string sujet = en ? t.substr(5) : t;
                demandes.push_back({ "", "Write " + std::to_string(par_theme) + " varied and precise questions that a user "
                    "could ask an AI assistant about the following topic: " + sujet + ". Mix practical questions, "
                    "requests for explanations, small tasks (write, summarize, compare, fix, give examples) and "
                    "questions for beginners and for experts. Write them in " + (en ? "English" : "French")
                    + ", one per line, without numbering and without any other text. Each question must be complete on "
                      "its own line: a text or a piece of code to work on is quoted in the question itself, never replaced by "
                      "a placeholder.", json() });
            }
            std::ofstream out(argv[4], std::ios::trunc);
            long total = 0;
            ecrire(m, demandes, 900, sequences,
                [&](size_t q, const std::vector<int>&, const std::vector<int>& rep) {
                    std::vector<int> texte(rep);
                    if (!texte.empty() && m.stop(texte.back())) texte.pop_back();
                    const std::string s = m.tok.decode(texte);
                    size_t debut = 0;
                    while (debut < s.size())
                    {
                        size_t fin = s.find('\n', debut);
                        if (fin == std::string::npos) fin = s.size();
                        const std::string l = nettoyer(s.substr(debut, fin - debut));
                        if (!l.empty()) { out << l << '\n'; ++total; }
                        debut = fin + 1;
                    }
                    out.flush();
                    std::fprintf(stderr, "theme %zu/%zu: %ld questions so far\n", q + 1, themes.size(), total);
                });
            std::printf("%ld questions from %zu themes in %.0f s\n", total, themes.size(),
                        std::chrono::duration<double>(clock_type::now() - t0).count());
            return 0;
        }

        if (commande == "distributions")
        {
            const long k = argc > 5 ? std::atol(argv[5]) : 16;
            const long debut = argc > 6 ? std::atol(argv[6]) : 0;
            const long nombre = argc > 7 ? std::atol(argv[7]) : 0;
            if (k < 1) throw std::runtime_error("atelier_maitre: k must be at least 1");
            std::ifstream in(argv[3], std::ios::binary);
            if (!in) throw std::runtime_error(std::string("cannot read ") + argv[3]);
            // Les leçons sont lues une première fois pour connaître la plus longue : le maître dimensionne ses
            // clés et valeurs là-dessus.
            long plus_longue = 0, combien = 0;
            {
                atelier::lecon l;
                while (atelier::lire_lecon(in, l))
                {
                    plus_longue = std::max(plus_longue, static_cast<long>(l.tokens.size()));
                    ++combien;
                }
            }
            in.clear();
            in.seekg(0);
            std::fprintf(stderr, "%ld lessons, the longest holds %ld tokens\n", combien, plus_longue);
            maitre m(argv[2], pool, gpu.get(), plus_longue + 64, 1);
            std::ofstream out(argv[4], std::ios::binary | std::ios::app);
            if (!out) throw std::runtime_error(std::string("cannot write ") + argv[4]);
            std::vector<int> ordre;
            atelier::lecon l;
            long lues = 0, faites = 0, tokens = 0, deja = 0;
            double masse = 0;
            while (atelier::lire_lecon(in, l))
            {
                ++lues;
                if (lues <= debut) continue;
                if (nombre > 0 && faites >= nombre) break;
                ++faites;
                const long nr = static_cast<long>(l.tokens.size()) - l.prompt;
                if (nr <= 0 || l.prompt <= 0) continue;
                if (l.k > 0) ++deja;                      // déjà faite : recopiée telle quelle
                else distributions_de(m, l, k, ordre);
                atelier::ecrire_lecon(out, l);
                out.flush();
                tokens += nr;
                for (long j = 0; j < nr; ++j)
                {
                    double somme = 0;
                    for (long i = 0; i < l.k; ++i) somme += l.dist_p[static_cast<size_t>(j * l.k + i)];
                    masse += somme;
                }
                if (faites % 50 == 0)
                {
                    const double sec = std::chrono::duration<double>(clock_type::now() - t0).count();
                    std::fprintf(stderr, "%ld lessons, %ld answer tokens, %.0f tokens/s, top-%ld mass %.3f\n",
                                 faites, tokens, tokens / sec, k, masse / std::max<long>(1, tokens));
                }
            }
            const double sec = std::chrono::duration<double>(clock_type::now() - t0).count();
            std::printf("passes %.0f s, top-%ld %.0f s\n", temps_passe, k, temps_topk);
            std::printf("%ld lessons (%ld already done), %ld answer tokens in %.0f s (%.0f tokens/s); "
                        "the %ld kept tokens hold %.3f of the master's probability on average\n",
                        faites, deja, tokens, sec, tokens / sec, k, masse / std::max<long>(1, tokens));
            return 0;
        }

        const long max_new = argc > 5 ? std::atol(argv[5]) : 400;
        const long debut = argc > 6 ? std::atol(argv[6]) : 0;
        const long nombre = argc > 7 ? std::atol(argv[7]) : 0;
        const std::string source = argv[3];
        const bool en_json = source.size() > 6 && source.compare(source.size() - 6, 6, ".jsonl") == 0;
        std::vector<demande> questions;
        for (const std::string& ligne : lignes(argv[3]))
        {
            demande d;
            d.user = ligne;
            if (en_json)
            {
                if (!json::parse(ligne, d.origine) || !d.origine["user"].is_string())
                    throw std::runtime_error("atelier_maitre: a line of " + source + " is not a request");
                d.system = d.origine["system"].str();
                d.user = d.origine["user"].str();
            }
            questions.push_back(std::move(d));
        }
        if (debut > 0) questions.erase(questions.begin(), questions.begin() + std::min<long>(debut, static_cast<long>(questions.size())));
        if (nombre > 0 && nombre < static_cast<long>(questions.size())) questions.resize(static_cast<size_t>(nombre));
        // La place des clés et valeurs suit la plus longue demande ; un token du français tient plus de deux octets.
        size_t octets = 0;
        for (const demande& d : questions) octets = std::max(octets, d.system.size() + d.user.size());
        const long contexte = std::max<long>(2048, static_cast<long>(octets / 2) + 256) + max_new;
        maitre m(argv[2], pool, gpu.get(), contexte, sequences);
        m.raisonnement = commande == "reponses-raisonnees";
        if (m.raisonnement && !m.format->supports_reasoning())
            throw std::runtime_error("the model does not reason");
        std::ofstream out(argv[4], std::ios::binary | std::ios::app);
        if (!out) throw std::runtime_error(std::string("cannot write ") + argv[4]);
        std::ofstream textes;
        if (en_json)
        {
            textes.open(std::string(argv[4]) + ".jsonl", std::ios::app);
            if (!textes) throw std::runtime_error(std::string("cannot write ") + argv[4] + ".jsonl");
        }
        long faites = 0, tokens = 0;
        ecrire(m, questions, max_new, sequences,
            [&](size_t q, const std::vector<int>& prompt, const std::vector<int>& rep) {
                if (en_json)
                {
                    std::vector<int> texte(rep);
                    if (!texte.empty() && m.stop(texte.back())) texte.pop_back();
                    json j = questions[q].origine;
                    j["reponse"] = m.tok.decode(texte);
                    j["finie"] = texte.size() < rep.size();     // sinon, coupée à la longueur demandée
                    textes << j.dump() << '\n';
                    textes.flush();
                }
                atelier::lecon l;
                l.tokens = prompt;
                // La leçon garde le message système de Gulliver, sans les consignes données au maître seul.
                if (en_json && questions[q].origine["system_lecon"].is_string())
                {
                    demande d = questions[q];
                    d.system = d.origine["system_lecon"].str();
                    l.tokens = m.prompt(d);
                }
                l.prompt = static_cast<long>(l.tokens.size());
                l.tokens.insert(l.tokens.end(), rep.begin(), rep.end());
                atelier::ecrire_lecon(out, l);
                out.flush();
                ++faites;
                tokens += static_cast<long>(rep.size());
                if (faites % 50 == 0)
                {
                    const double s = std::chrono::duration<double>(clock_type::now() - t0).count();
                    std::fprintf(stderr, "%ld/%zu answers, %ld tokens, %.0f tokens/s\n", faites, questions.size(),
                                 tokens, tokens / s);
                }
            });
        const double s = std::chrono::duration<double>(clock_type::now() - t0).count();
        std::printf("%ld answers, %ld tokens written in %.0f s (%.0f tokens/s)\n", faites, tokens, s, tokens / s);
        return 0;
    }
    catch (const std::exception& e)
    {
        std::printf("atelier_maitre: %s\n", e.what());
        return 1;
    }
}
