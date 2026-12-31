// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_STATE_FEED_H_
#define GULLIVER_HOST_STATE_FEED_H_

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace gulliver
{
    class state_feed
    {
        /*!
            WHAT THIS OBJECT REPRESENTS
                L'état du service, poussé aux pages ouvertes du tableau de bord (l'idée de /api/state/stream de Basalt,
                https://github.com/jesdga95/basalt) : un seul fil prépare l'instantané chaque seconde, et dès que sa
                signature change (regardée toutes les 100 ms) ; toutes les pages lisent le même.  Une page lente saute
                des instantanés, elle n'en accumule pas.  Sans page, le fil dort.
        !*/
    public:
        // Les pages servies à la fois : chacune tient un fil du serveur.
        static constexpr int most = 8;

        // snapshot(tick) rend l'instantané en JSON, tick valant true une fois par seconde.
        state_feed(std::function<std::string(bool)> snapshot, std::function<std::string()> signature);
        ~state_feed();
        state_feed(const state_feed&) = delete;
        state_feed& operator=(const state_feed&) = delete;

        // Une page arrive : false si most pages écoutent déjà, ou si le service s'arrête.
        bool subscribe();
        void unsubscribe();
        // L'instantané qui suit seen, attendu au plus timeout ; nul si aucun n'est venu ou si le service s'arrête.
        std::shared_ptr<const std::string> next(uint64_t& seen, std::chrono::milliseconds timeout);
        void stop();

    private:
        void run();

        const std::function<std::string(bool)> snapshot_;
        const std::function<std::string()> signature_;
        std::mutex m_;
        std::condition_variable wake_, news_;
        int pages_ = 0;
        bool stop_ = false;
        uint64_t number_ = 0;
        std::shared_ptr<const std::string> last_;
        std::thread thread_;
    };
}

#endif // GULLIVER_HOST_STATE_FEED_H_
