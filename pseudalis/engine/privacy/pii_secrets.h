// Copyright (C) 2026  papy cyber
#ifndef PSD_PII_SECRETS_H_
#define PSD_PII_SECRETS_H_

/*
    Les mots de passe, codes, clés et jetons d'un texte.

    Un secret n'a pas de forme à lui : c'est presque toujours ce qui l'entoure qui le désigne.  Trois
    lectures se complètent :
        - un libellé suivi de « : », de « = » ou de « est » ("Mot de passe : …", api_key=…) ;
        - une forme reconnaissable partout (préfixe d'un fournisseur, JWT, bloc de clé privée) ;
        - une place réservée au secret (en-tête Authorization, « nom:secret@hôte »).
    Un libellé fort (mot de passe) masque la valeur qui le suit, sauf si c'est un mot qui n'en est pas
    une (« oublié », « requis ») ; un libellé faible (jeton, code, clé) demande une valeur qui ressemble
    à un secret, car ces mots ont d'autres sens.
*/

#include <algorithm>
#include <cstddef>
#include <sstream>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>
#include "pii_lexicons.h"
#include "unicode_text.h"

namespace psd
{
    namespace privacy_impl
    {

    // ------------------------------------------------------------------------------------

        enum class secret_label { none, blocked, weak, digits, strong, phrase };

        /* Les mots d'un libellé, en minuscules sans accents : "dbPassword", "DB_PASSWORD" et
           "db.password" donnent tous « db password ». */
        inline std::string secret_label_words(const std::string& raw)
        {
            const utf8_text t(raw);
            std::string split;
            for (std::size_t i = 0; i < t.size(); ++i)
            {
                const char32_t c = t.cps[i];
                if (c == '_' || c == '-' || c == '.' || c == '/' || is_space(c))
                {
                    split.push_back(' ');
                    continue;
                }
                const bool after_lower = i > 0 && is_letter(t.cps[i - 1]) && !is_upper(t.cps[i - 1]);
                const bool before_lower = i > 0 && is_upper(t.cps[i - 1]) && i + 1 < t.size() &&
                                          is_letter(t.cps[i + 1]) && !is_upper(t.cps[i + 1]);
                if (is_upper(c) && (after_lower || before_lower)) split.push_back(' ');
                utf8_append(split, c);
            }
            std::string key = fold_key(split);
            while (!key.empty() && key.back() == ' ') key.pop_back();
            return key;
        }

        inline secret_label classify_secret_label(const std::string& words)
        {
            static const std::vector<std::pair<std::string, secret_label>> phrases = {
                { "phrase de passe", secret_label::phrase }, { "phrase secrete", secret_label::phrase },
                { "phrase de recuperation", secret_label::phrase }, { "passphrase", secret_label::phrase },
                { "pass phrase", secret_label::phrase }, { "seed phrase", secret_label::phrase },
                { "recovery phrase", secret_label::phrase },
                { "mot de passe", secret_label::strong }, { "mdp", secret_label::strong },
                { "password", secret_label::strong }, { "passwd", secret_label::strong },
                { "pwd", secret_label::strong }, { "passcode", secret_label::strong },
                { "pin", secret_label::digits }, { "code secret", secret_label::digits },
                { "code confidentiel", secret_label::digits }, { "code d'acces", secret_label::digits },
                { "code acces", secret_label::digits }, { "access code", secret_label::digits },
                { "code d'entree", secret_label::digits }, { "digicode", secret_label::digits },
                { "code de deverrouillage", secret_label::digits }, { "code puk", secret_label::digits },
                { "puk", secret_label::digits }, { "cvv", secret_label::digits }, { "cvc", secret_label::digits },
                { "cryptogramme", secret_label::digits },
                { "cle api", secret_label::weak }, { "cle d'api", secret_label::weak },
                { "api key", secret_label::weak }, { "apikey", secret_label::weak },
                { "cle d'acces", secret_label::weak }, { "access key", secret_label::weak },
                { "cle secrete", secret_label::weak }, { "secret key", secret_label::weak },
                { "secretkey", secret_label::weak }, { "cle privee", secret_label::weak },
                { "private key", secret_label::weak }, { "cle de chiffrement", secret_label::weak },
                { "encryption key", secret_label::weak }, { "account key", secret_label::weak },
                { "shared access key", secret_label::weak }, { "cle wifi", secret_label::weak },
                { "cle wi fi", secret_label::weak }, { "code wifi", secret_label::weak },
                { "jeton", secret_label::weak }, { "token", secret_label::weak },
                { "accesstoken", secret_label::weak }, { "secret", secret_label::weak },
                { "clientsecret", secret_label::weak }, { "pass", secret_label::weak },
                { "session id", secret_label::weak }, { "sessionid", secret_label::weak },
                { "phpsessid", secret_label::weak }, { "jsessionid", secret_label::weak } };
            // Ces mots disent qu'on parle du secret sans le donner : « longueur du mot de passe : 12 ».
            static const std::unordered_set<std::string> about = make_word_set(
                "politique policy longueur length changement regle regles rule rules gestionnaire manager complexite "
                "duree expiration expires expiry ttl oubli oublie oubliee forgotten reinitialisation reinitialiser reset "
                "historique history question lien link procedure url uri endpoint file fichier path chemin type "
                "requis required invalide invalid incorrect min max minimum maximum limit limite count nombre usage "
                "indice hint age prix price format name nom sans aucun aucune without");
            const std::string padded = " " + words + " ";
            std::size_t best = std::string::npos, best_end = 0;
            secret_label kind = secret_label::none;
            for (const auto& p : phrases)
            {
                const std::size_t at = padded.rfind(" " + p.first + " ");
                if (at == std::string::npos) continue;
                const std::size_t end = at + 1 + p.first.size();
                // Le dernier du libellé, et le plus long de ceux qui finissent là.
                if (best == std::string::npos || end > best_end || (end == best_end && at < best))
                {
                    best = at;
                    best_end = end;
                    kind = p.second;
                }
            }
            if (kind == secret_label::none) return kind;
            std::istringstream after(padded.substr(best_end));
            std::string w;
            int count = 0;
            while (after >> w) ++count;
            if (count > 4) return secret_label::none;
            std::istringstream all(padded);
            while (all >> w)
                if (about.count(w)) return secret_label::blocked;
            return kind;
        }

        // Un intitulé de colonne qui n'est rien d'autre que le nom d'un secret.
        inline bool secret_column_label(const std::string& raw)
        {
            static const std::unordered_set<std::string> exact = make_phrase_set(
                "mot de passe|mdp|password|passwd|pwd|passphrase|phrase de passe|phrase secrete|user password|"
                "mot de passe wifi|mot de passe initial|mot de passe provisoire|nouveau mot de passe|"
                "ancien mot de passe|initial password|temporary password|password hash|code pin|pin|pin code|"
                "code secret|code confidentiel|code d'acces|digicode|cvv|cvc|puk|code puk|cle api|cle d'api|"
                "api key|apikey|cle secrete|secret key|cle privee|private key|access key|secret access key|"
                "client secret|jeton|jeton d'acces|token|access token|refresh token|api token|cle wifi");
            std::string key = secret_label_words(raw);
            while (!key.empty() && (key.back() == ':' || key.back() == '*' || key.back() == ' ')) key.pop_back();
            return exact.count(key) != 0;
        }

    // ------------------------------------------------------------------------------------

        struct secret_shape
        {
            std::size_t length = 0, digits = 0, letters = 0, symbols = 0;
            bool upper = false, lower = false, space = false;

            // Ce qu'aucun mot ordinaire n'est : lettres et chiffres mêlés, ou un signe rare.
            bool mixed() const
            {
                if (space) return false;
                return (length >= 6 && digits && letters) || (length >= 6 && symbols && (letters || digits)) ||
                       (length >= 20 && upper && lower) || (length >= 32);
            }
        };

        inline secret_shape shape_of_secret(const utf8_text& t, std::size_t b, std::size_t e)
        {
            secret_shape s;
            s.length = e - b;
            for (std::size_t k = b; k < e; ++k)
            {
                const char32_t c = t.cps[k];
                if (is_ascii_digit(c)) ++s.digits;
                else if (is_letter(c)) { ++s.letters; if (is_upper(c)) s.upper = true; else s.lower = true; }
                else if (is_space(c)) s.space = true;
                else if (c < 0x80 && std::string("!@#$%^&*+=?|~\\").find(static_cast<char>(c)) != std::string::npos)
                    ++s.symbols;
            }
            return s;
        }

        // Ce qu'on écrit à la place d'un secret : « oublié », « null », « **** », « <à remplir> », « ${VAR} ».
        inline bool secret_non_value(const std::string& value)
        {
            static const std::unordered_set<std::string> words = make_word_set(
                "oublie oubliee forgotten aucun aucune none null nil undefined true false yes no oui non requis requise "
                "required obligatoire obligatoires invalide invalid incorrect incorrecte expire expired change modifie "
                "inconnu inconnue unknown vide empty n/a na nc todo tbd string str text varchar char bytes optional "
                "optionnel facultatif confidentiel confidentielle masque masked hidden redacted demander voir contactez "
                "contacter cf ne le la les il elle doit must use see ask utilisez choisissez saisissez entrez enter "
                "your votre vos au aux en sur a the this et ou or and si if bearer basic qui que quoi dont un une ce cela "
                "c'est on nous pour par avec dans it that which to for of in with");
            std::string key = fold_key(value);
            while (!key.empty() && (key.back() == '?' || key.back() == '!' || key.back() == '.' || key.back() == ',' ||
                                    key.back() == ';' || key.back() == ' '))
                key.pop_back();
            if (key.empty() || words.count(key)) return true;
            if (key[0] == '<' && key.back() == '>') return true;
            for (const char* opening : { "${", "$(", "{{", "%(", "[[", "process.env", "os.environ", "os.getenv",
                                         "getenv(", "env(" })
                if (key.compare(0, std::char_traits<char>::length(opening), opening) == 0) return true;
            // Un même caractère répété (« xxxx », « •••• ») ou de la ponctuation seule.
            const utf8_text t(value);
            bool same = t.size() >= 3, sign = true;
            for (std::size_t k = 0; k < t.size(); ++k)
            {
                if (t.cps[k] != t.cps[0]) same = false;
                if (is_letter(t.cps[k]) || is_ascii_digit(t.cps[k])) sign = false;
            }
            return sign || (same && !is_ascii_digit(t.cps[0]));
        }

    // ------------------------------------------------------------------------------------

        class secret_scanner
        {
        public:
            typedef std::pair<std::size_t, std::size_t> span;

            secret_scanner(const std::string& text, const utf8_text& t) : text_(text), t_(t), n_(t.size()) {}

            std::vector<span> run()
            {
                for (std::size_t i = 0; i < n_; ++i)
                {
                    const char32_t c = t_.cps[i];
                    if (c == ':' || c == 0xFF1A)
                    {
                        if (t_.at(i + 1) == '/' && t_.at(i + 2) == '/') url_credentials(i + 3);
                        else if (t_.at(i + 1) != ':' && (i == 0 || t_.cps[i - 1] != ':'))
                            after_label(i, t_.at(i + 1) == '=' ? i + 2 : i + 1, separator::colon);
                    }
                    else if (c == '=' && i > 0 && t_.at(i + 1) != '=' && !one_of(t_.cps[i - 1], "=!<>:"))
                        after_label(i, t_.at(i + 1) == '>' ? i + 2 : i + 1, separator::equal);
                    else if (c == '\t' || c == '|')
                        after_label(i, i + 1, separator::cell);
                    else if (c == '>')
                        after_label(i, i + 1, separator::element);
                    else if (c == ' ' && (word_at(i + 1, "est") || word_at(i + 1, "is")))
                        after_label(i, i + (t_.at(i + 1) == 'i' ? 3 : 4), separator::verb);
                    else if (c == '-' && word_at(i, "-----BEGIN"))
                        i = std::max(i, private_key(i));
                    else if (is_ascii_letter(c) && (i == 0 || !token_char(t_.cps[i - 1])))
                    {
                        known_shape(i);
                        scheme(i);
                    }
                }
                std::sort(found_.begin(), found_.end());
                std::vector<span> out;
                for (const span& s : found_)
                {
                    if (!out.empty() && s.first < out.back().second)
                        out.back().second = std::max(out.back().second, s.second);
                    else
                        out.push_back(s);
                }
                return out;
            }

        private:
            enum class separator { colon, equal, cell, element, verb };

            static bool one_of(char32_t c, const char* set)
            {
                for (; *set; ++set) if (c == static_cast<unsigned char>(*set)) return true;
                return false;
            }

            static bool is_ascii_letter(char32_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

            static bool token_char(char32_t c)
            {
                return is_ascii_letter(c) || is_ascii_digit(c) || c == '_' || c == '-';
            }

            bool blank(std::size_t i) const { return is_space(t_.at(i)) && !is_line_break(t_.at(i)); }

            // Le texte exact `w` en i, suivi d'une espace si c'est un mot.
            bool word_at(std::size_t i, const char* w) const
            {
                for (; *w; ++w, ++i)
                    if (i >= n_ || t_.cps[i] != static_cast<unsigned char>(*w)) return false;
                return is_space(t_.at(i));
            }

            bool starts(std::size_t i, const std::string& w) const
            {
                for (char ch : w)
                    if (i >= n_ || t_.cps[i++] != static_cast<unsigned char>(ch)) return false;
                return true;
            }

            void keep(std::size_t b, std::size_t e)
            {
                if (e > b) found_.push_back(span(b, e));
            }

            // Le libellé qui finit avant p, sur la même ligne, et son début dans `start`.
            std::string label_before(std::size_t p, separator sep, std::size_t& start) const
            {
                while (p > 0 && (blank(p - 1) || one_of(t_.cps[p - 1], "*\"'`")) && t_.cps[p - 1] != '\t') --p;
                // « Mot de passe (wifi) : » : la parenthèse précise, elle ne nomme pas.
                if (p > 0 && t_.cps[p - 1] == ')')
                {
                    std::size_t q = p - 1;
                    while (q > 0 && p - q < 40 && t_.cps[q] != '(' && !is_line_break(t_.cps[q])) --q;
                    if (t_.cps[q] != '(') return std::string();
                    p = q;
                    while (p > 0 && blank(p - 1)) --p;
                }
                std::size_t s = p;
                while (s > 0 && p - s < 60)
                {
                    const char32_t c = t_.cps[s - 1];
                    if (is_line_break(c) || c == '\t') break;
                    if (!(is_letter(c) || is_ascii_digit(c) || is_space(c) || c == '_' || c == '-' || c == '.' ||
                          c == '/' || is_apostrophe(c)))
                        break;
                    --s;
                }
                start = s;
                if (sep == separator::element && (s == 0 || t_.cps[s - 1] != '<' || t_.at(s) == '/')) return std::string();
                return cp_substr(t_, text_, s, p);
            }

            void after_label(std::size_t at, std::size_t v, separator sep)
            {
                std::size_t start = at;
                const std::string raw = label_before(at, sep, start);
                if (raw.size() < 3) return;
                const secret_label kind = classify_secret_label(secret_label_words(raw));
                if (kind == secret_label::none) return;
                // Dans un tableau, la case d'à côté n'est la valeur que si le libellé ne dit rien d'autre.
                if (sep == separator::cell && !secret_column_label(raw)) return;
                if (t_.at(v) == '*' && t_.at(v + 1) == '*' && start >= 2 && t_.cps[start - 1] == '*') v += 2;
                while (v < n_ && blank(v)) ++v;
                bool next_line = false;
                if (v >= n_ || is_line_break(t_.cps[v]))
                {
                    if (sep != separator::colon || v >= n_) return;
                    if (t_.cps[v] == '\r' && t_.at(v + 1) == '\n') ++v;
                    ++v;
                    while (v < n_ && blank(v)) ++v;
                    if (v >= n_ || is_line_break(t_.cps[v])) return;
                    next_line = true;
                }
                std::size_t b = v, e = v;
                const bool quoted = quoted_value(b, e);
                if (!quoted)
                {
                    b = v;
                    e = kind == secret_label::phrase ? line_end(v) : bare_value(v, sep);
                    if (kind == secret_label::digits) e = grouped_digits(b, e);
                }
                if (e <= b) return;
                const std::string value = cp_substr(t_, text_, b, e);
                if (secret_non_value(value)) return;
                const secret_shape s = shape_of_secret(t_, b, e);
                const char32_t first = t_.cps[b];
                // Une adresse, un chemin ou un appel de fonction dit où est le secret, pas ce qu'il est.
                const bool place = value.find("://") != std::string::npos || first == '/' || first == '~' ||
                                   (sep == separator::equal && !quoted && call(b, e));
                bool ok = false;
                switch (kind)
                {
                    case secret_label::phrase:
                    case secret_label::strong:  ok = s.length >= 2 && !(sep == separator::equal && !quoted && call(b, e)); break;
                    case secret_label::digits:  ok = (s.digits >= 3 && s.length <= 24) || (s.mixed() && !place); break;
                    case secret_label::weak:    ok = (s.mixed() || (s.digits >= 4 && s.letters == 0)) && !place; break;
                    case secret_label::blocked: ok = s.mixed() && !place; break;
                    case secret_label::none:    break;
                }
                // Sans séparateur franc, seule une valeur qui a l'air d'un secret en est une.
                if (sep == separator::verb || sep == separator::cell || next_line)
                    ok = ok && (s.mixed() || s.digits >= 4 || (kind == secret_label::digits && s.digits >= 3));
                if (next_line && !quoted && kind != secret_label::phrase)
                {
                    std::size_t r = e;
                    while (r < n_ && blank(r)) ++r;
                    ok = ok && (r >= n_ || is_line_break(t_.cps[r]));
                }
                if (ok) keep(b, e);
            }

            std::size_t line_end(std::size_t v) const
            {
                std::size_t e = v;
                while (e < n_ && !is_line_break(t_.cps[e]) && t_.cps[e] != '\t' && t_.cps[e] != '|') ++e;
                while (e > v && is_space(t_.cps[e - 1])) --e;
                return e;
            }

            bool quoted_value(std::size_t& b, std::size_t& e) const
            {
                const char32_t open = t_.at(b);
                char32_t close = 0;
                if (open == '"' || open == '\'' || open == '`') close = open;
                else if (open == 0xAB) close = 0xBB;
                else if (open == 0x201C) close = 0x201D;
                if (!close) return false;
                std::size_t k = b + 1;
                while (k < n_ && t_.cps[k] != close && !is_line_break(t_.cps[k])) k += t_.cps[k] == '\\' ? 2 : 1;
                if (k >= n_ || t_.cps[k] != close) return false;
                e = k;
                ++b;
                while (b < e && is_space(t_.cps[b])) ++b;
                while (e > b && is_space(t_.cps[e - 1])) --e;
                return true;
            }

            std::size_t bare_value(std::size_t v, separator sep) const
            {
                std::size_t e = v;
                while (e < n_ && !is_space(t_.cps[e]) && !is_line_break(t_.cps[e]))
                {
                    const char32_t c = t_.cps[e];
                    if (sep == separator::element && c == '<') break;
                    if (sep == separator::cell && c == '|') break;
                    if (sep == separator::equal && c == '&') break;
                    // « Password=…;Server=… » : le champ suivant d'une chaîne de connexion.
                    if (sep == separator::equal && c == ';')
                    {
                        std::size_t q = e + 1;
                        while (q < n_ && q - e < 40 && (token_char(t_.cps[q]) || t_.cps[q] == ' ')) ++q;
                        if (q > e + 1 && t_.at(q) == '=') break;
                    }
                    ++e;
                }
                const std::size_t run = e;
                if (e > v && one_of(t_.cps[e - 1], ".,;")) --e;
                for (bool again = true; again && e > v; )
                {
                    again = false;
                    const char32_t c = t_.cps[e - 1];
                    const char32_t open = c == ')' ? '(' : c == ']' ? '[' : c == '}' ? '{' : 0;
                    if (open && std::find(t_.cps.begin() + v, t_.cps.begin() + e, open) == t_.cps.begin() + e)
                    {
                        --e;
                        again = true;
                    }
                }
                return e > v ? e : run;
            }

            // « 48 21 », « 123 456 » : un code écrit par groupes.
            std::size_t grouped_digits(std::size_t b, std::size_t e) const
            {
                std::size_t q = b;
                while (q < e && is_ascii_digit(t_.cps[q])) ++q;
                if (q != e || q == b) return e;
                while (t_.at(q) == ' ' && is_ascii_digit(t_.at(q + 1)) && q - b < 12)
                {
                    std::size_t r = q + 1;
                    while (r < n_ && is_ascii_digit(t_.cps[r])) ++r;
                    if (r < n_ && is_letter(t_.cps[r])) break;
                    q = r;
                }
                return q;
            }

            bool call(std::size_t b, std::size_t e) const
            {
                std::size_t q = b;
                while (q < e && (token_char(t_.cps[q]) || t_.cps[q] == '.')) ++q;
                return q > b && q < e && (t_.cps[q] == '(' || t_.cps[q] == '[');
            }

            // « postgres://nom:secret@hôte » : b est le début de ce qui suit « :// ».
            void url_credentials(std::size_t b)
            {
                std::size_t e = b, at = 0;
                while (e < n_ && !is_space(t_.cps[e]) && !one_of(t_.cps[e], "/?#\"'<>`"))
                {
                    if (t_.cps[e] == '@') at = e;
                    ++e;
                }
                if (!at) return;
                std::size_t c = b;
                while (c < at && t_.cps[c] != ':') ++c;
                if (c + 1 < at && !secret_non_value(cp_substr(t_, text_, c + 1, at))) keep(c + 1, at);
            }

            // « Bearer … » partout, « Basic … » derrière Authorization.
            void scheme(std::size_t i)
            {
                std::size_t b = i;
                if (word_at(i, "Bearer") || word_at(i, "bearer")) b = i + 7;
                else if (word_at(i, "Basic") || word_at(i, "Token"))
                {
                    std::size_t start = i, p = i;
                    while (p > 0 && blank(p - 1)) --p;
                    if (p == 0 || t_.cps[p - 1] != ':') return;
                    if (secret_label_words(label_before(p - 1, separator::colon, start)).find("authorization") ==
                        std::string::npos)
                        return;
                    b = i + 6;
                }
                else return;
                std::size_t e = b;
                while (e < n_ && (token_char(t_.cps[e]) || one_of(t_.cps[e], ".~+/="))) ++e;
                while (e > b && t_.cps[e - 1] == '.') --e;
                if (e - b >= 8 && shape_of_secret(t_, b, e).mixed()) keep(b, e);
            }

            void known_shape(std::size_t i)
            {
                struct prefix { const char* text; std::size_t least; };
                static const prefix prefixes[] = {
                    { "sk-", 20 }, { "sk_live_", 16 }, { "sk_test_", 16 }, { "pk_live_", 16 }, { "rk_live_", 16 },
                    { "ghp_", 30 }, { "gho_", 30 }, { "ghu_", 30 }, { "ghs_", 30 }, { "ghr_", 30 },
                    { "github_pat_", 30 }, { "glpat-", 20 }, { "xoxb-", 20 }, { "xoxp-", 20 }, { "xoxa-", 20 },
                    { "xoxr-", 20 }, { "xoxs-", 20 }, { "xapp-", 20 }, { "AKIA", 20 }, { "ASIA", 20 }, { "AIza", 35 },
                    { "hf_", 24 }, { "npm_", 30 }, { "SG.", 30 }, { "ya29.", 24 }, { "eyJ", 30 } };
                for (const prefix& p : prefixes)
                {
                    if (!starts(i, p.text)) continue;
                    const bool jwt = p.text[0] == 'e';
                    const bool dots = jwt || p.text[0] == 'S' || p.text[0] == 'y';
                    std::size_t e = i, parts = 0;
                    while (e < n_ && (token_char(t_.cps[e]) || (dots && t_.cps[e] == '.')))
                        if (t_.cps[e++] == '.') ++parts;
                    while (e > i && t_.cps[e - 1] == '.') { --e; --parts; }
                    if (e - i < p.least || !shape_of_secret(t_, i, e).digits || (jwt && parts < 2)) return;
                    // Les identifiants de clé d'AWS : vingt majuscules et chiffres, ni plus ni moins.
                    if (p.text[0] == 'A' && p.least == 20 && (e - i != 20 || shape_of_secret(t_, i, e).lower)) return;
                    keep(i, e);
                    return;
                }
            }

            /* Le contenu d'un bloc « -----BEGIN … PRIVATE KEY----- », ligne par ligne ; les lignes de début
               et de fin restent.  Renvoie la position où reprendre la lecture. */
            std::size_t private_key(std::size_t i)
            {
                std::size_t p = i + 10;
                while (p < n_ && p - i < 60 && t_.cps[p] != '-' && !is_line_break(t_.cps[p])) ++p;
                const std::string title = cp_substr(t_, text_, i, p);
                if (title.find("PRIVATE KEY") == std::string::npos || t_.at(p) != '-') return i;
                while (p < n_ && t_.cps[p] == '-') ++p;
                // La plus longue des clés tient en 16 000 caractères : une ligne de fin plus lointaine est d'un autre bloc.
                const std::size_t limit = std::min(n_, p + 16000);
                std::size_t end = p;
                while (end < limit && !starts(end, "-----END") && !starts(end, "-----BEGIN")) ++end;
                const bool closed = end < limit && starts(end, "-----END");
                while (p < end)
                {
                    std::size_t le = p;
                    while (le < end && !is_line_break(t_.cps[le])) ++le;
                    std::size_t b = p, e = le;
                    while (b < e && is_space(t_.cps[b])) ++b;
                    while (e > b && is_space(t_.cps[e - 1])) --e;
                    // Sans ligne de fin, la clé s'arrête à la première ligne qui n'en est plus une.
                    if (!closed && b < e)
                        for (std::size_t k = b; k < e; ++k)
                            if (is_space(t_.cps[k])) return p > i ? p - 1 : i;
                    keep(b, e);
                    p = le + 1;
                }
                return end > i ? end - 1 : i;
            }

            const std::string& text_;
            const utf8_text& t_;
            const std::size_t n_;
            std::vector<span> found_;
        };

    }
}

#endif // PSD_PII_SECRETS_H_
