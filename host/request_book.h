// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_REQUEST_BOOK_H_
#define GULLIVER_HOST_REQUEST_BOOK_H_

#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>

#include "../common/json.h"

namespace gulliver
{
    // La dernière question d'une requête du moteur : son dernier message "user", ou son prompt.
    std::string last_question(const json& request);

    class request_book
    {
        /*!
            WHAT THIS OBJECT REPRESENTS
                Le registre des demandes faites au moteur, pour le tableau de bord et l'écran « Demandes »
                (web/tableau/) : celles en cours et les cent dernières finies, avec leurs textes, en mémoire
                seulement.  Les textes sont coupés à longest octets, une requête entière à request_most, et ses
                images et ses sons remplacés par leur taille.

            CONCURRENCE
                Toutes les fonctions s'appellent depuis n'importe quel fil.
        !*/
        struct entry;
        struct shelf;
    public:
        static constexpr size_t kept = 100, longest = 20000, request_most = 256 * 1024;

        class ticket
        {
            /*!
                WHAT THIS OBJECT REPRESENTS
                    Une demande en cours.  Détruit avant done() ou fail(), il la note interrompue : un client
                    parti n'a rien à déclarer.
            !*/
        public:
            ticket(std::shared_ptr<shelf> s, std::shared_ptr<entry> e) : shelf_(std::move(s)), entry_(std::move(e)) {}
            ~ticket();
            ticket(const ticket&) = delete;
            ticket& operator=(const ticket&) = delete;

            // Le numéro de la demande dans le moteur, qui la relie à ses statistiques.
            void engine_id(uint64_t id);
            // Un événement de la réponse (GULLIVER_EVENT_*) : ses textes et ses appels d'outils sont gardés.
            void event(int kind, const std::string& data);
            void done(const json& done);
            void fail(const std::string& code, const std::string& message);

        private:
            std::shared_ptr<shelf> shelf_;
            std::shared_ptr<entry> entry_;
        };

        request_book();

        // origin : "chat", "background", "evaluation" ou "api" ; request, la requête telle que le moteur la reçoit.
        std::shared_ptr<ticket> open(const std::string& model, const std::string& origin, bool from_private, const json& request);

        /*!
            ensures
                - list() rend {best, requests}, de la plus récente à la plus ancienne ; des nombres, le modèle,
                  l'origine et l'état ("active", "done", "error", "cancelled"), et avec texts le début de la question.
                - detail() rend une demande avec ses textes et sa requête, ou null.
                - revision() change à chaque demande qui commence ou finit.
        !*/
        json list(bool texts) const;
        json detail(long long id) const;
        uint64_t revision() const;
        // L'origine et le numéro, dans ce registre, de la demande id du moteur : {id, origin}, ou null.
        json of_engine(uint64_t id) const;

    private:
        std::shared_ptr<shelf> shelf_;
    };
}

#endif // GULLIVER_HOST_REQUEST_BOOK_H_
