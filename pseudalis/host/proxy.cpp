// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

// L'adresse d'un proxy, sortie de http_fetch.cpp (Pseudalis 3.8.0) : les réglages la vérifient sans les téléchargements.

#include "proxy.h"

#include <cctype>
#include <cstdlib>

namespace gulliver::pseudalis
{
    namespace
    {
        std::string lower(std::string s)
        {
            for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return s;
        }

        std::string percent_decode(const std::string& s)
        {
            std::string out;
            for (size_t i = 0; i < s.size(); ++i)
            {
                if (s[i] == '%' && i + 2 < s.size() && std::isxdigit(static_cast<unsigned char>(s[i + 1]))
                    && std::isxdigit(static_cast<unsigned char>(s[i + 2])))
                {
                    out += static_cast<char>(std::stoi(s.substr(i + 1, 2), nullptr, 16));
                    i += 2;
                }
                else
                {
                    out += s[i];
                }
            }
            return out;
        }

    }

    // [http://][user[:password]@]host[:port][/]
    bool parse_proxy(std::string text, proxy_address& p)
    {
        p = proxy_address();
        const size_t scheme = text.find("://");
        if (scheme != std::string::npos)
        {
            if (lower(text.substr(0, scheme)) != "http") return false;
            text = text.substr(scheme + 3);
        }
        while (!text.empty() && text.back() == '/') text.pop_back();
        const size_t at = text.rfind('@');
        if (at != std::string::npos)
        {
            const std::string credentials = text.substr(0, at);
            text = text.substr(at + 1);
            const size_t colon = credentials.find(':');
            p.user = percent_decode(credentials.substr(0, colon));
            if (colon != std::string::npos) p.password = percent_decode(credentials.substr(colon + 1));
        }
        p.port = 80;
        const size_t colon = text.rfind(':');
        if (colon != std::string::npos && text.find(']', colon) == std::string::npos)
        {
            const std::string port = text.substr(colon + 1);
            if (port.empty() || port.size() > 5 || port.find_first_not_of("0123456789") != std::string::npos)
                return false;
            p.port = std::atoi(port.c_str());
            text = text.substr(0, colon);
        }
        if (text.size() > 2 && text.front() == '[' && text.back() == ']') text = text.substr(1, text.size() - 2);
        p.host = text;
        if (p.host.empty() || p.port <= 0 || p.port > 65535) return false;
        for (char c : p.host)
            if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == ':' || c == '_'))
                return false;
        return true;
    }

    bool valid_proxy_setting(const std::string& setting)
    {
        proxy_address p;
        return setting.empty() || setting == "none" || (setting.size() <= 512 && parse_proxy(setting, p));
    }
}
