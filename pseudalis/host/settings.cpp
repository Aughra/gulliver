// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
#include "settings.h"

#include <cctype>

#include "../common/commun.h"
#include "../common/commun.h"

namespace gulliver::pseudalis
{
    namespace
    {
        bool known_language(const std::string& l)
        {
            return l == "auto" || l == "en" || l == "fr";
        }
    }

    bool valid_drive_letter(const std::string& letter)
    {
        if (letter.size() != 1) return false;
        const char c = static_cast<char>(std::toupper(static_cast<unsigned char>(letter[0])));
        return c == 'A' || c == 'B' || (c >= 'D' && c <= 'Z');
    }

    json host_settings::to_json() const
    {
        json j = json::object();
        j["port"] = port;
        j["language"] = language;
        j["drive_letter"] = drive_letter;
        j["date_order"] = date_order;
        j["sensitivity"] = sensitivity;
        j["gulliver"] = gulliver;
        j["max_file_mb"] = max_file_mb;
        j["removed_days"] = removed_days;
        j["history_mb"] = history_mb;
        j["tags"] = tags;
        j["trust_authority"] = trust_authority;
        j["lan"] = lan;
        j["lan_port"] = lan_port;
        // Le lieu de la publication n'apparaît que lorsqu'il diffère de celui du build.
        j["proxy"] = proxy;
        return j;
    }

    host_settings host_settings::from_json(const json& j)
    {
        host_settings d, s;
        const long long port = j["port"].as_int(d.port);
        s.port = port >= 1024 && port <= 65535 ? static_cast<int>(port) : d.port;
        s.language = known_language(j["language"].str(d.language)) ? j["language"].str(d.language) : d.language;
        // La lettre du lecteur, en majuscule.
        std::string letter = j["drive_letter"].str(d.drive_letter);
        if (!letter.empty() && !valid_drive_letter(letter)) letter = d.drive_letter;
        if (!letter.empty())
            letter = std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(letter[0]))));
        s.drive_letter = letter;
        s.date_order = j["date_order"].str(d.date_order) == "mdy" ? "mdy" : "dmy";
        const long long level = j["sensitivity"].as_int(d.sensitivity);
        s.sensitivity = level >= 1 && level <= 3 ? static_cast<int>(level) : d.sensitivity;
        s.gulliver = j["gulliver"].str(d.gulliver) == "off" ? "off" : "auto";
        const long long mb = j["max_file_mb"].as_int(d.max_file_mb);
        s.max_file_mb = mb >= 1 && mb <= 2048 ? static_cast<int>(mb) : d.max_file_mb;
        /*
            Les originaux ne perdent rien à une valeur que le service ne peut pas lire : des jours hors
            de leur plage les gardent sans limite de temps, un espace hors de sa plage prend le plus
            grand.  Un fichier écrit par une version antérieure à 1.0.2 ne contient pas d'espace : les
            originaux prennent le plus grand, et les 30 jours qui étaient la valeur par défaut
            deviennent les 45 de cette version.
        */
        const bool earlier = !j.contains("history_mb");
        const long long days = j["removed_days"].as_int(d.removed_days);
        s.removed_days = days >= 0 && days <= max_removed_days ? static_cast<int>(days) : 0;
        if (earlier && s.removed_days == 30) s.removed_days = d.removed_days;
        const long long space = earlier ? max_history_mb : j["history_mb"].as_int(max_history_mb);
        s.history_mb = space >= 1 && space <= max_history_mb ? static_cast<int>(space) : max_history_mb;
        // L'espace contient au moins le plus gros fichier.
        if (s.history_mb < s.max_file_mb) s.history_mb = s.max_file_mb;
        // Plus de tags (fork pour macOS, 2.3.0) : des pseudonymes sans retour, quel que soit le fichier.
        s.tags = false;
        s.trust_authority = j["trust_authority"].as_bool(d.trust_authority);
        s.lan = j["lan"].as_bool(d.lan);
        const long long lan_port = j["lan_port"].as_int(d.lan_port);
        s.lan_port = lan_port >= 1024 && lan_port <= 65535 && lan_port != s.port ? static_cast<int>(lan_port) : d.lan_port;
        if (s.lan_port == s.port) s.lan_port = s.port == 65535 ? 65534 : s.port + 1;
        s.proxy = j["proxy"].str(d.proxy);
        return s;
    }

    settings_store::settings_store(const std::string& path) : path_(path)
    {
        std::string text;
        json j;
        if (read_file(path_, text, 1u << 20))
        {
            if (json::parse(text, j) && j.is_object())
            {
                s_ = host_settings::from_json(j);
                return;
            }
            /*
                Les valeurs par défaut remplacent un fichier endommagé, mis de côté, sauf pour la durée
                et l'espace des originaux : sans limite de temps et le plus grand espace, pour qu'aucun
                ne parte avant qu'un administrateur les définisse de nouveau.
            */
            log_error("settings: " + path_ + " is not valid JSON, kept as settings.json.invalid; the defaults "
                      "replace it, the originals kept meanwhile");
            rename_file(path_, path_ + ".invalid");
            s_.removed_days = 0;
            s_.history_mb = host_settings::max_history_mb;
        }
        else if (file_exists(path_))
        {
            // Un fichier qui ne peut pas être lu reste tel quel : les valeurs par défaut servent entre-temps,
            // aucun original ne part.
            log_error("settings: " + path_ + " cannot be read, the defaults serve meanwhile");
            s_.removed_days = 0;
            s_.history_mb = host_settings::max_history_mb;
            return;
        }
        write(s_);
    }

    host_settings settings_store::get() const
    {
        std::lock_guard<std::mutex> lock(m_);
        return s_;
    }

    bool settings_store::set(const host_settings& s)
    {
        // Le fichier est écrit hors du verrou que prend get(), dans l'ordre des changements.
        std::lock_guard<std::mutex> order(write_m_);
        {
            std::lock_guard<std::mutex> lock(m_);
            s_ = s;
        }
        return write(s);
    }

    bool settings_store::update(const std::function<void(host_settings&)>& change, host_settings& result)
    {
        std::lock_guard<std::mutex> order(write_m_);
        {
            std::lock_guard<std::mutex> lock(m_);
            change(s_);
            result = s_;
        }
        if (write(result)) return true;
        log_error("settings: cannot write " + path_);
        return false;
    }

    bool settings_store::write(const host_settings& s)
    {
        return write_file_atomic(path_, s.to_json().dump_formatted(2) + "\n");
    }
}
