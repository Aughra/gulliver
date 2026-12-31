// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_COMMON_LOG_H_
#define GULLIVER_COMMON_LOG_H_

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <sstream>
#include <string>

#include "json.h"

namespace gulliver
{

    enum class log_level { debug = 0, info = 1, warning = 2, error = 3 };

    // Le message, sans la partie requête de chaque adresse qu'il cite : une requête peut porter une clé.
    std::string without_queries(const std::string& message);

    class log_file
    {
        /*!
            WHAT THIS OBJECT REPRESENTS
                Le journal d'un programme : des lignes avec leur heure et leur gravité, écrites
                dans un fichier renommé avec le suffixe ".1" quand il atteint sa taille limite,
                si bien que deux fichiers au plus sont gardés.  Les dernières lignes restent
                aussi en mémoire, pour les fenêtres qui les affichent.  instance() est celui de
                Gulliver ; Pseudalis, ouvert dans le même service, tient le sien
                (pseudalis/common/commun.h), dans son propre dossier.
        !*/
    public:
        log_file() {}
        static log_file& instance();

        void open(const std::string& path, uint64_t max_bytes = 4u << 20);
        void set_console(bool on) { console_ = on; }
        void set_level(log_level l) { level_ = l; }

        void write(log_level level, const std::string& message);
        std::deque<std::string> recent() const;
        /*!
            ensures
                - Attend au plus timeout une ligne après la ligne seen, puis rend dans lines celles encore en mémoire et
                  avance seen ; lost reçoit le nombre de lignes déjà oubliées entre-temps.
        !*/
        void since(uint64_t& seen, std::chrono::milliseconds timeout, std::deque<std::string>& lines, uint64_t& lost) const;

    private:
        log_file(const log_file&) = delete;
        log_file& operator=(const log_file&) = delete;
        mutable std::mutex m_;
        std::string path_;
        uint64_t max_bytes_ = 4u << 20;
        bool console_ = false;
        log_level level_ = log_level::info;
        std::deque<std::string> recent_;
        uint64_t written_ = 0;   // les lignes écrites depuis le démarrage
        mutable std::condition_variable news_;
    };

    inline void log_debug(const std::string& m) { log_file::instance().write(log_level::debug, m); }
    inline void log_info(const std::string& m) { log_file::instance().write(log_level::info, m); }
    inline void log_warning(const std::string& m) { log_file::instance().write(log_level::warning, m); }
    inline void log_error(const std::string& m) { log_file::instance().write(log_level::error, m); }

}

#endif // GULLIVER_COMMON_LOG_H_
