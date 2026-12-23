// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#include "agent_tools.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>

#include <CoreFoundation/CoreFoundation.h>
#include <unicode/uchar.h>
#include <unicode/ustring.h>

namespace gulliver
{
    namespace
    {
        typedef std::u16string text16;

        // ---- Textes, comme en JavaScript --------------------------------------------------------------------------

        // Un octet qui ne commence aucune suite valable devient U+FFFD.
        text16 wide(const std::string& s)
        {
            text16 out;
            out.reserve(s.size());
            for (size_t i = 0; i < s.size();)
            {
                const unsigned char c = static_cast<unsigned char>(s[i]);
                const size_t n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
                uint32_t cp = n == 1 ? c : n == 2 ? c & 0x1f : n == 3 ? c & 0x0f : c & 0x07;
                bool valid = n != 0 && i + n <= s.size();
                for (size_t k = 1; valid && k < n; ++k)
                {
                    const unsigned char d = static_cast<unsigned char>(s[i + k]);
                    valid = (d & 0xc0) == 0x80;
                    cp = (cp << 6) | (d & 0x3f);
                }
                if (!valid || cp > 0x10ffff) { out.push_back(u'\xfffd'); ++i; continue; }
                i += n;
                if (cp < 0x10000) { out.push_back(static_cast<char16_t>(cp)); continue; }
                cp -= 0x10000;
                out.push_back(static_cast<char16_t>(0xd800 + (cp >> 10)));
                out.push_back(static_cast<char16_t>(0xdc00 + (cp & 0x3ff)));
            }
            return out;
        }

        // Le point de code à la position i, et ses unités ; une moitié de paire seule est rendue telle quelle.
        uint32_t point_at(const text16& s, size_t i, size_t& units)
        {
            units = 1;
            const uint32_t c = s[i];
            if (c < 0xd800 || c > 0xdbff || i + 1 >= s.size() || s[i + 1] < 0xdc00 || s[i + 1] > 0xdfff) return c;
            units = 2;
            return 0x10000 + ((c - 0xd800) << 10) + (s[i + 1] - 0xdc00u);
        }

        // Une moitié de paire seule (une tranche qui coupe un emoji, comme slice) devient U+FFFD.
        std::string narrow(const text16& s)
        {
            std::string out;
            out.reserve(s.size());
            const auto put = [&out](uint32_t b) { out.push_back(static_cast<char>(b)); };
            for (size_t i = 0, n = 1; i < s.size(); i += n)
            {
                uint32_t c = point_at(s, i, n);
                if (c >= 0xd800 && c <= 0xdfff) c = 0xfffd;
                if (c < 0x80) put(c);
                else if (c < 0x800) { put(0xc0 | (c >> 6)); put(0x80 | (c & 0x3f)); }
                else if (c < 0x10000) { put(0xe0 | (c >> 12)); put(0x80 | ((c >> 6) & 0x3f)); put(0x80 | (c & 0x3f)); }
                else
                {
                    put(0xf0 | (c >> 18)); put(0x80 | ((c >> 12) & 0x3f));
                    put(0x80 | ((c >> 6) & 0x3f)); put(0x80 | (c & 0x3f));
                }
            }
            return out;
        }

        // Le \s de JavaScript.
        bool space16(char16_t c)
        {
            return (c >= 9 && c <= 13) || c == ' ' || c == 0xa0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200a)
                || c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f || c == 0x3000 || c == 0xfeff;
        }
        bool digit16(char16_t c) { return c >= '0' && c <= '9'; }
        bool letter16(char16_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
        bool word16(char16_t c) { return letter16(c) || digit16(c); }

        text16 trimmed(const text16& s)
        {
            size_t a = 0, b = s.size();
            while (a < b && space16(s[a])) ++a;
            while (b > a && space16(s[b - 1])) --b;
            return s.substr(a, b - a);
        }

        // Les suites d'espaces en un seul.
        text16 collapsed(const text16& s)
        {
            text16 out;
            for (size_t i = 0; i < s.size(); ++i)
                if (!space16(s[i])) out.push_back(s[i]);
                else if (i == 0 || !space16(s[i - 1])) out.push_back(u' ');
            return out;
        }

        // toLowerCase() : la casse d'Unicode, sans langue.
        text16 lower(const text16& s)
        {
            if (s.empty()) return s;
            text16 out(s.size() * 3, u'\0');
            UErrorCode error = U_ZERO_ERROR;
            const int32_t n = u_strToLower(reinterpret_cast<UChar*>(out.data()), static_cast<int32_t>(out.size()),
                reinterpret_cast<const UChar*>(s.data()), static_cast<int32_t>(s.size()), "", &error);
            if (U_FAILURE(error)) return s;
            out.resize(static_cast<size_t>(n));
            return out;
        }

        // ---- Valeurs JSON lues comme JavaScript les convertit ------------------------------------------------------

        // String(v).
        std::string js_number(double v)
        {
            if (std::isnan(v)) return "NaN";
            if (std::isinf(v)) return v < 0 ? "-Infinity" : "Infinity";
            if (v == 0) return "0";
            char buffer[64];
            const auto end = std::to_chars(buffer, buffer + sizeof buffer, std::fabs(v), std::chars_format::scientific).ptr;
            const std::string s(buffer, end);
            const size_t e = s.find('e');
            std::string digits;
            for (size_t i = 0; i < e; ++i) if (s[i] != '.') digits.push_back(s[i]);
            const int n = std::atoi(s.c_str() + e + 1) + 1;   // la place de la virgule
            const int k = static_cast<int>(digits.size());
            std::string out;
            if (k <= n && n <= 21) out = digits + std::string(static_cast<size_t>(n - k), '0');
            else if (0 < n && n <= 21) out = digits.substr(0, static_cast<size_t>(n)) + "." + digits.substr(static_cast<size_t>(n));
            else if (-6 < n && n <= 0) out = "0." + std::string(static_cast<size_t>(-n), '0') + digits;
            else
            {
                out = digits.substr(0, 1);
                if (k > 1) out += "." + digits.substr(1);
                out += n > 0 ? "e+" : "e-";
                out += std::to_string(std::abs(n - 1));
            }
            return (v < 0 ? "-" : "") + out;
        }

        // +v.toPrecision(15) : quinze chiffres, une moitié exacte arrondie vers le haut (printf arrondit au pair).
        double fifteen_digits(double v)
        {
            if (v == 0 || !std::isfinite(v)) return v;
            std::vector<char> buffer(900);
            std::snprintf(buffer.data(), buffer.size(), "%.800e", std::fabs(v));
            std::string s(buffer.data());
            const size_t e = s.find('e');
            std::string digits = s.substr(0, 1) + s.substr(2, 14);
            int exponent = std::atoi(s.c_str() + e + 1);
            if (s[16] >= '5')
            {
                int i = 14;
                while (i >= 0 && digits[static_cast<size_t>(i)] == '9') digits[static_cast<size_t>(i--)] = '0';
                if (i >= 0) ++digits[static_cast<size_t>(i)];
                else { digits = "1" + digits.substr(0, 14); ++exponent; }
            }
            const double r = std::strtod((digits.substr(0, 1) + "." + digits.substr(1) + "e" + std::to_string(exponent)).c_str(),
                nullptr);
            return v < 0 ? -r : r;
        }

        // Un argument absent n'est pas null : JavaScript l'écrit « undefined ».
        struct argument
        {
            bool present = false;
            json value;
        };

        argument argument_of(const json& args, const char* key)
        {
            argument a;
            a.present = args.contains(key);
            if (a.present) a.value = args[key];
            return a;
        }

        std::string js_string(const json& v, bool inside = false)
        {
            switch (v.type())
            {
                case json::kind::null_value: return inside ? "" : "null";
                case json::kind::boolean_value: return v.as_bool() ? "true" : "false";
                case json::kind::number_value: return js_number(v.as_double());
                case json::kind::string_value: return v.as_string();
                case json::kind::object_value: return "[object Object]";
                case json::kind::array_value: break;
            }
            std::string out;
            for (size_t i = 0; i < v.elements().size(); ++i) out += (i ? "," : "") + js_string(v.elements()[i], true);
            return out;
        }
        std::string js_string(const argument& a) { return a.present ? js_string(a.value) : "undefined"; }

        bool truthy(const argument& a)
        {
            if (!a.present || a.value.is_null()) return false;
            if (a.value.is_bool()) return a.value.as_bool();
            if (a.value.is_number()) return a.value.as_double() != 0;
            return !a.value.is_string() || !a.value.as_string().empty();
        }
        // String(a || '').
        std::string string_or_empty(const argument& a) { return truthy(a) ? js_string(a.value) : std::string(); }

        // Number(v), pour les écritures décimales : un modèle écrit souvent un nombre entre guillemets.
        double js_to_number(const argument& a)
        {
            const double nan = std::numeric_limits<double>::quiet_NaN();
            if (!a.present || a.value.is_object()) return nan;
            if (a.value.is_null()) return 0;
            if (a.value.is_bool()) return a.value.as_bool() ? 1 : 0;
            if (a.value.is_number()) return a.value.as_double();
            const std::string s = narrow(trimmed(wide(js_string(a.value))));
            if (s.empty()) return 0;
            if (s.find_first_not_of("0123456789+-.eE") != std::string::npos) return nan;
            char* end = nullptr;
            const double v = std::strtod(s.c_str(), &end);
            return *end ? nan : v;
        }

        // v | 0.
        int32_t to_int32(double v)
        {
            if (!std::isfinite(v)) return 0;
            const double m = std::fmod(std::trunc(v), 4294967296.0);
            return static_cast<int32_t>(static_cast<uint32_t>(static_cast<int64_t>(m)));
        }

        // Une valeur en un texte où deux valeurs que JSON.stringify écrit pareil sont pareilles.
        void canonical(const json& v, std::string& out)
        {
            if (v.is_number()) out += js_number(v.as_double());
            else if (v.is_array())
            {
                out += '[';
                for (const json& e : v.elements()) { canonical(e, out); out += ','; }
                out += ']';
            }
            else if (v.is_object())
            {
                out += '{';
                for (const auto& m : v.items()) { out += json(m.first).dump() + ":"; canonical(m.second, out); out += ','; }
                out += '}';
            }
            else out += v.dump();
        }

        // ---- Le garde-fou ------------------------------------------------------------------------------------------

        bool search_tool(const std::string& name)
        {
            return name == "web_search" || name == "search_documents" || name == "search_discussions";
        }

        std::set<text16> word_set(const char* list)
        {
            std::set<text16> out;
            text16 word;
            for (const char* p = list;; ++p)
            {
                if (*p != ' ' && *p) { word.push_back(static_cast<char16_t>(*p)); continue; }
                if (!word.empty()) out.insert(word);
                word.clear();
                if (!*p) return out;
            }
        }

        /*
            Les mots qui ne disent rien du sujet d'une recherche.  Les lettres seules restent, puisqu'elles nomment des
            choses (vitamine D, plan B) ; les articles et prépositions élidés (l', d', qu', dell') partent avec leur
            apostrophe.
        */
        const std::set<text16>& common_words()
        {
            static const std::set<text16> words = word_set("an and are as at be by for from how in is it of on the to what "
                "when where which who why with au aux ce ces dans de des du en est et la le les ou par pour que quel quelle "
                "quels quelles qui sur un une am auf das dem den der die ein eine einem einen einer fur im ist mit oder und "
                "vom von was wie zu zum zur al alla che come con da dei del della delle di gli il lo nel nella per quale su "
                "uno como cual el las los para por una unas unos");
            return words;
        }

        // La longueur d'une élision à la position i (« qu' », « dell’ »), ou 0.
        size_t elision_at(const text16& s, size_t i)
        {
            static const std::set<text16> elided = word_set("c d j l m n qu s t all dall dell nell sull");
            size_t k = i;
            while (k < s.size() && k - i < 5 && s[k] >= 'a' && s[k] <= 'z') ++k;
            if (k >= s.size() || (s[k] != '\'' && s[k] != 0x2019) || !elided.count(s.substr(i, k - i))) return 0;
            return k + 1 - i;
        }

        std::set<text16> search_words(const std::string& query)
        {
            text16 s = lower(wide(query));
            if (!s.empty())
            {
                CFMutableStringRef m = CFStringCreateMutable(nullptr, 0);
                CFStringAppendCharacters(m, reinterpret_cast<const UniChar*>(s.data()), static_cast<CFIndex>(s.size()));
                CFStringNormalize(m, kCFStringNormalizationFormD);
                s.assign(static_cast<size_t>(CFStringGetLength(m)), u'\0');
                CFStringGetCharacters(m, CFRangeMake(0, CFStringGetLength(m)), reinterpret_cast<UniChar*>(s.data()));
                CFRelease(m);
            }
            std::erase_if(s, [](char16_t c) { return c >= 0x300 && c <= 0x36f; });
            // Une élision compte au début du texte ou après ce qui n'est pas une lettre, que la recherche consomme.
            text16 plain;
            for (size_t i = 0; i < s.size();)
            {
                if (const size_t n = i == 0 ? elision_at(s, 0) : 0) { plain += u' '; i += n; continue; }
                if (!(s[i] >= 'a' && s[i] <= 'z'))
                    if (const size_t n = elision_at(s, i + 1)) { plain += s[i]; plain += u' '; i += 1 + n; continue; }
                plain += s[i++];
            }
            std::set<text16> out;
            text16 word;
            const auto flush = [&] {
                const bool hole = word.size() >= 3 && word.find_first_not_of(u'x') == text16::npos;
                if (!word.empty() && !hole && !common_words().count(word)) out.insert(word);
                word.clear();
            };
            const uint32_t kept = U_GC_L_MASK | U_GC_M_MASK | U_GC_N_MASK;
            for (size_t i = 0, n = 1; i < plain.size(); i += n)
            {
                const uint32_t c = point_at(plain, i, n);
                if (U_GET_GC_MASK(static_cast<UChar32>(c)) & kept) word.append(plain, i, n);
                else flush();
            }
            flush();
            return out;
        }

        // Si deux recherches portent sur un même sujet : les mots de l'une contiennent ceux de l'autre, au moins la
        // moitié des siens.
        bool same_words(const std::set<text16>& a, const std::set<text16>& b)
        {
            const auto& small = a.size() <= b.size() ? a : b;
            const auto& large = a.size() <= b.size() ? b : a;
            return std::includes(large.begin(), large.end(), small.begin(), small.end()) && 2 * small.size() >= large.size();
        }

        std::string query_of(const std::string& arguments)
        {
            json args;
            return json::parse(arguments, args) ? args["query"].str() : std::string();
        }

        // Le texte d'un appel qui le compare aux autres : son outil et ses arguments, leurs clés dans l'ordre, une
        // recherche sans sa casse ni ses espaces en trop.
        std::string call_key(const agent_past_call& call)
        {
            json args;
            if (!json::parse(call.arguments.empty() ? "{}" : call.arguments, args)) return call.name + " " + call.arguments;
            std::string out = call.name + " ";
            if (!args.is_object()) { canonical(args, out); return out; }
            std::map<std::string, const json*> sorted;
            for (const auto& m : args.items()) sorted[m.first] = &m.second;
            out += '{';
            for (const auto& m : sorted)
            {
                out += json(m.first).dump() + ":";
                if (m.first == "query" && m.second->is_string())
                    out += json(narrow(trimmed(collapsed(lower(wide(m.second->as_string())))))).dump();
                else canonical(*m.second, out);
                out += ',';
            }
            return out + '}';
        }

        /*
            Pourquoi un appel ne s'exécute pas ("repeat", "budget"), ou "".  Un appel qui a échoué s'exécute une fois de
            plus.  Une recherche ne s'exécute pas quand ses mots contiennent ceux de deux recherches antérieures de son
            outil, ou sont contenus par eux, ni au-delà du budget.
        */
        std::string refusal(const agent_request& r)
        {
            struct past { bool ok, retried, seen; };
            std::map<std::string, past> calls;
            std::vector<const agent_past_call*> searches;
            for (const agent_past_call& c : r.calls)
            {
                const std::string key = call_key(c);
                calls[key] = past{ c.ok, calls.count(key) != 0, c.seen };
                if (c.name == r.name) searches.push_back(&c);
            }
            const auto earlier = calls.find(call_key({ r.name, r.arguments }));
            const bool known = earlier != calls.end();
            if (known && (earlier->second.ok || earlier->second.retried) && earlier->second.seen) return "repeat";
            if (!search_tool(r.name)) return "";
            if (searches.size() >= agent_search_budget) return "budget";
            // Une recherche qui a échoué, ou dont le résultat a quitté la requête, s'exécute.
            if (known) return "";
            const std::set<text16> words = search_words(query_of(r.arguments));
            int same = 0;
            for (const agent_past_call* c : searches) same += same_words(search_words(query_of(c->arguments)), words);
            return same >= 2 ? "repeat" : "";
        }

        // Demande au modèle de répondre avec ce qu'il a : un petit modèle invente sinon des identifiants.
        std::string refusal_text(const std::string& reason)
        {
            return (reason == "budget"
                ? "Not run: this answer has run its " + std::to_string(agent_search_budget) + " searches."
                : std::string("Not run: this call repeats earlier calls of this answer, whose results are above."))
                + " Answer the user now with the results above, and take from them the identifiers, names and dates you give. "
                  "When they do not hold what was asked, say so, then answer with what they hold that comes closest, and with "
                  "what you know only when you are sure of it, saying that it may be out of date.";
        }

        // ---- La calculatrice ---------------------------------------------------------------------------------------

        /*
            Une expression dans la notation que lit la calculatrice : les signes × · ÷ − deviennent * / -, les groupes de
            milliers écrits avec des espaces se rejoignent ("2 340"), une virgule entre deux chiffres hors des arguments
            d'une fonction est une virgule décimale ("17,5"), et le mot qui suit un pourcentage ("17,5 % de 2 340")
            devient un produit.
        */
        text16 normalized(const std::string& expression)
        {
            const text16 raw = wide(expression);
            text16 s;
            for (size_t i = 0; i < raw.size(); ++i)
            {
                const char16_t c = raw[i];
                if (c == '*' && i + 1 < raw.size() && raw[i + 1] == '*') { s += u'^'; ++i; }
                else if (c == 0xd7 || c == 0xb7) s += u'*';
                else if (c == 0xf7) s += u'/';
                else if (c == 0x2212 || c == 0x2013) s += u'-';
                else if (c == 0xa0 || c == 0x2009 || c == 0x202f) s += u' ';
                else s += c;
            }
            static const std::set<text16> of = word_set("of de du des von vom der di del della dello dei delle");
            text16 t;
            for (size_t i = 0; i < s.size(); ++i)
            {
                t += s[i];
                if (s[i] != '%') continue;
                size_t a = i + 1;
                while (a < s.size() && space16(s[a])) ++a;
                size_t b = a, n = 1;
                while (b < s.size() && letter16(s[b]) && s[b] != '_') ++b;
                if (b < s.size() && (s[b] == '_' || (U_GET_GC_MASK(static_cast<UChar32>(point_at(s, b, n))) & (U_GC_L_MASK | U_GC_N_MASK))))
                    continue;
                if (of.count(lower(s.substr(a, b - a)))) { t += u'*'; i = b - 1; }
            }
            s.clear();
            const auto digit = [&t](size_t i) { return i < t.size() && digit16(t[i]); };
            for (size_t i = 0; i < t.size(); ++i)
                if (!(t[i] == ' ' && i > 0 && digit(i - 1) && digit(i + 1) && digit(i + 2) && digit(i + 3) && !digit(i + 4)))
                    s += t[i];
            text16 out;
            std::vector<bool> functions;   // pour chaque parenthèse ouverte, vrai quand elle ouvre des arguments
            for (size_t k = 0; k < s.size(); ++k)
            {
                const char16_t c = s[k];
                if (c == '(')
                {
                    size_t e = out.size();
                    while (e > 0 && space16(out[e - 1])) --e;
                    bool named = false;
                    while (e > 0 && word16(out[e - 1])) named = letter16(out[--e]) || named;
                    functions.push_back(named);
                }
                else if (c == ')') { if (!functions.empty()) functions.pop_back(); }
                else if (c == ',' && (functions.empty() || !functions.back()) && !out.empty() && digit16(out.back())
                    && k + 1 < s.size() && digit16(s[k + 1]))
                {
                    out += u'.';
                    continue;
                }
                out += c;
            }
            return out;
        }

        double js_pow(double x, double y)
        {
            if (std::isnan(y) || (std::isinf(y) && std::fabs(x) == 1)) return std::numeric_limits<double>::quiet_NaN();
            return std::pow(x, y);
        }

        /*
            De l'arithmétique par une descente récursive sur les nombres, les opérateurs et les fonctions.  Un % après une
            valeur est un pourcentage, sauf si une valeur le suit, ce qui en fait le reste d'une division.  La profondeur
            est bornée : mille parenthèses videraient la pile du service.
        */
        class calculator
        {
        public:
            explicit calculator(const std::string& expression) : s(normalized(expression)) {}

            double value()
            {
                const double v = sum();
                space();
                if (i < s.size()) fail("unexpected \"" + narrow(s.substr(i, 1)) + "\"");
                return v;
            }

        private:
            static constexpr int max_depth = 200;
            const text16 s;
            size_t i = 0;
            int depth = 0;

            char16_t at(size_t k) const { return k < s.size() ? s[k] : u'\0'; }
            bool is(char c) const { return i < s.size() && s[i] == static_cast<char16_t>(c); }
            void space() { while (i < s.size() && space16(s[i])) ++i; }
            [[noreturn]] void fail(const std::string& m) const
            {
                throw std::runtime_error(m + " at position " + std::to_string(i));
            }

            double number()
            {
                const size_t start = i;
                while (digit16(at(i))) ++i;
                if (at(i) == '.' && (i > start || digit16(at(i + 1)))) { ++i; while (digit16(at(i))) ++i; }
                if (i > start && (at(i) == 'e' || at(i) == 'E'))
                {
                    size_t k = i + 1;
                    if (at(k) == '+' || at(k) == '-') ++k;
                    if (digit16(at(k))) { while (digit16(at(k))) ++k; i = k; }
                }
                if (i == start) fail("number expected");
                return std::strtod(narrow(s.substr(start, i - start)).c_str(), nullptr);
            }

            double call(const std::string& name, const std::vector<double>& a) const
            {
                typedef double (*unary)(double);
                static const std::map<std::string, unary> functions = {
                    { "sqrt", std::sqrt }, { "cbrt", std::cbrt }, { "abs", std::fabs }, { "exp", std::exp }, { "ln", std::log },
                    { "log", std::log10 }, { "log10", std::log10 }, { "log2", std::log2 }, { "sin", std::sin },
                    { "cos", std::cos }, { "tan", std::tan }, { "asin", std::asin }, { "acos", std::acos },
                    { "atan", std::atan }, { "floor", std::floor }, { "ceil", std::ceil },
                    // Math.round : la moitié monte toujours.
                    { "round", [](double v) { const double f = std::floor(v); return v - f >= 0.5 ? f + 1 : f; } },
                    { "sign", [](double v) { return v > 0 ? 1.0 : v < 0 ? -1.0 : v; } } };
                const double nan = std::numeric_limits<double>::quiet_NaN();
                if (name == "min" || name == "max")
                {
                    const bool least = name == "min";
                    double v = least ? std::numeric_limits<double>::infinity() : -std::numeric_limits<double>::infinity();
                    for (const double x : a)
                    {
                        if (std::isnan(x)) return nan;
                        if (least ? x < v : x > v) v = x;
                    }
                    return v;
                }
                if (name == "pow") return a.size() < 2 ? nan : js_pow(a[0], a[1]);
                const auto f = functions.find(name);
                if (f == functions.end()) fail("unknown function " + name);
                return a.empty() ? nan : f->second(a[0]);
            }

            double primary()
            {
                space();
                if (is('('))
                {
                    ++i;
                    const double v = sum();
                    space();
                    if (!is(')')) fail("\")\" expected");
                    ++i;
                    return v;
                }
                if (is('-')) { ++i; return -power(); }
                if (is('+')) { ++i; return power(); }
                if (!letter16(at(i))) return number();
                std::string name;
                while (word16(at(i))) name.push_back(static_cast<char>(s[i++]));
                for (char& c : name) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
                space();
                if (is('('))
                {
                    ++i;
                    std::vector<double> args;
                    space();
                    if (!is(')'))
                        for (;;)
                        {
                            args.push_back(sum());
                            space();
                            if (!is(',') && !is(';')) break;
                            ++i;
                        }
                    if (!is(')')) fail("\")\" expected");
                    ++i;
                    return call(name, args);
                }
                if (name == "pi") return M_PI;
                if (name == "e") return M_E;
                if (name == "tau") return 2 * M_PI;
                fail("unknown name " + name);
            }

            // Vrai quand le % à la position est suivi de rien, d'un opérateur ou d'une parenthèse fermante.
            bool percentage() const
            {
                if (!is('%')) return false;
                size_t j = i + 1;
                while (j < s.size() && space16(s[j])) ++j;
                return j >= s.size() || text16(u")+-*/^%,;!").find(s[j]) != text16::npos;
            }

            double postfix()
            {
                double v = primary();
                for (;;)
                {
                    space();
                    if (is('!'))
                    {
                        ++i;
                        if (v < 0 || v > 170 || v != std::floor(v)) fail("factorial of a non-integer");
                        double f = 1;
                        for (int k = 2; k <= v; ++k) f *= k;
                        v = f;
                    }
                    else if (percentage()) { ++i; v /= 100; }
                    else return v;
                }
            }

            double power()
            {
                if (++depth > max_depth) fail("too many nested operations");
                double v = postfix();
                space();
                if (is('^')) { ++i; v = js_pow(v, power()); }
                --depth;
                return v;
            }

            bool modulo() const
            {
                return (at(i) | 32) == 'm' && (at(i + 1) | 32) == 'o' && (at(i + 2) | 32) == 'd' && !word16(at(i + 3));
            }

            double product()
            {
                double v = power();
                for (;;)
                {
                    space();
                    if (is('*')) { ++i; v *= power(); }
                    else if (is('/')) { ++i; v /= power(); }
                    else if (is('%')) { ++i; v = std::fmod(v, power()); }
                    else if (modulo()) { i += 3; v = std::fmod(v, power()); }
                    else return v;
                }
            }

            double sum()
            {
                double v = product();
                for (;;)
                {
                    space();
                    if (is('+')) { ++i; v += product(); }
                    else if (is('-')) { ++i; v -= product(); }
                    else return v;
                }
            }
        };

        // ---- Les documents -----------------------------------------------------------------------------------------

        struct part
        {
            text16 title;
            size_t start = 0, end = 0;
        };

        // Les parties d'un texte : ses lignes "## " (pages, diapositives, feuilles, sections), chacune avec les
        // caractères qu'elle couvre.  Un texte sans de telles lignes forme une seule partie.
        std::vector<part> outline(const text16& text)
        {
            const auto line_end = [](char16_t c) { return c == '\n' || c == '\r' || c == 0x2028 || c == 0x2029; };
            std::vector<part> parts;
            for (size_t i = 0; i < text.size(); ++i)
            {
                size_t e = i;
                while (e < text.size() && !line_end(text[e])) ++e;
                if (e - i > 3 && text.compare(i, 3, u"## ") == 0) parts.push_back({ trimmed(text.substr(i + 3, e - i - 3)), i, 0 });
                i = e;
            }
            if (parts.empty() || !trimmed(text.substr(0, parts[0].start)).empty()) parts.insert(parts.begin(), part{});
            for (size_t i = 0; i < parts.size(); ++i) parts[i].end = i + 1 < parts.size() ? parts[i + 1].start : text.size();
            return parts;
        }

        // Le texte d'une partie nommée comme outline la nomme, ou par le début ou un morceau de son titre.
        bool part_text(const text16& text, const std::string& name, text16& out)
        {
            const text16 wanted = collapsed(lower(trimmed(wide(name))));
            if (wanted.empty()) return false;
            const part* found[3] = {};
            const std::vector<part> parts = outline(text);
            for (const part& p : parts)
            {
                if (p.title.empty()) continue;
                const text16 title = lower(p.title);
                text16 head = title.substr(0, title.find(u':'));
                const text16 hidden = u" (hidden)";
                if (const size_t at = head.find(hidden); at != text16::npos) head.erase(at, hidden.size());
                if (!found[0] && (title == wanted || head == wanted)) found[0] = &p;
                if (!found[1] && title.starts_with(wanted)) found[1] = &p;
                if (!found[2] && title.find(wanted) != text16::npos) found[2] = &p;
            }
            for (const part* p : found)
                if (p) { out = trimmed(text.substr(p->start, p->end - p->start)); return true; }
            return false;
        }

        int document_by_name(const std::vector<agent_document>& documents, const std::string& name)
        {
            const text16 wanted = lower(wide(name));
            int holds = -1;
            for (size_t i = 0; i < documents.size(); ++i)
            {
                const text16 d = lower(wide(documents[i].name));
                if (d == wanted) return static_cast<int>(i);
                if (holds < 0 && d.find(wanted) != text16::npos) holds = static_cast<int>(i);
            }
            return holds;
        }

        agent_reply document_tool(const agent_request& r, const json& args)
        {
            agent_reply out;
            const argument name = argument_of(args, "name");
            const int found = document_by_name(r.documents, string_or_empty(name));
            if (found < 0)
            {
                out.text = "No document named \"" + js_string(name) + "\". Documents: ";
                for (size_t i = 0; i < r.documents.size(); ++i) out.text += (i ? ", " : "") + r.documents[i].name;
                return out;
            }
            const agent_document& d = r.documents[static_cast<size_t>(found)];
            if (!d.has_text) { out.status = "document"; out.document = found; return out; }
            text16 source = wide(d.text);
            if (r.name == "document_outline")
            {
                const std::vector<part> parts = outline(source);
                out.ok = true;
                out.text = "[" + d.name + ", " + std::to_string(source.size()) + " characters, " + std::to_string(parts.size())
                    + " parts]";
                for (const part& p : parts)
                    out.text += "\n" + (p.title.empty() ? "(beginning)" : narrow(p.title)) + ": " + std::to_string(p.end - p.start)
                        + " characters";
                return out;
            }
            std::string label = d.name;
            const argument wanted = argument_of(args, "part");
            if (truthy(wanted))
            {
                text16 piece;
                if (!part_text(source, js_string(wanted), piece))
                {
                    std::string names;
                    int count = 0;
                    for (const part& p : outline(source))
                        if (!p.title.empty() && count < 60) names += (count++ ? ", " : "") + narrow(p.title);
                    out.text = "No part \"" + js_string(wanted) + "\" in " + d.name + ". Parts: " + (count ? names : "none");
                    return out;
                }
                source = piece;
                label += ", " + js_string(wanted);
            }
            const size_t offset = static_cast<size_t>(std::max(0, to_int32(js_to_number(argument_of(args, "offset")))));
            const argument asked = argument_of(args, "length");
            double length = truthy(asked) ? js_to_number(asked) : 6000;
            // Une longueur illisible ("all") prend la valeur par défaut ; la page rendait un texte vide.
            if (std::isnan(length)) length = 6000;
            length = std::min(std::max(length, 100.0), 20000.0);
            const text16 piece = offset < source.size() ? source.substr(offset, static_cast<size_t>(length)) : text16();
            out.ok = true;
            out.text = "[" + label + ", characters " + std::to_string(offset) + " to " + std::to_string(offset + piece.size())
                + " of " + std::to_string(source.size()) + "]\n" + narrow(piece);
            return out;
        }
    }

    // ---- L'interface -----------------------------------------------------------------------------------------------

    /*
        Sans les caractères qu'un nom de fichier ne peut pas contenir, 120 au plus, et terminé par ".txt" quand son
        extension est de celles que Windows ou macOS exécutent.  Les points et les espaces qui terminent un nom, que Windows
        supprime, sont supprimés d'abord, pour que l'extension vérifiée soit celle que le fichier garde.
    */
    std::string agent_file_name(const std::string& name)
    {
        static const std::set<text16> runnable = word_set("bat cmd com exe scr pif cpl msi msp msc ps1 psm1 psd1 ps1xml vbs vbe "
            "js jse wsf wsh hta jar lnk url reg inf scf appref-ms application gadget "
            "command tool sh zsh csh bash app pkg mpkg dmg scpt scptd applescript workflow terminal webloc inetloc fileloc "
            "prefpane osax kext plugin");
        const auto forbidden = [](char16_t c) { return c < 0x20 || c == 0x7f || text16(u"\\/:*?\"<>|").find(c) != text16::npos; };
        const text16 raw = wide(name);
        text16 out;
        for (size_t i = 0; i < raw.size(); ++i)
            if (!forbidden(raw[i])) out += raw[i];
            else if (i == 0 || !forbidden(raw[i - 1])) out += u'_';
        out = out.substr(0, 120);
        while (!out.empty() && (out.back() == '.' || out.back() == ' ')) out.pop_back();
        if (out.empty()) out = u"file.txt";
        const size_t dot = out.rfind(u'.');
        if (dot != text16::npos && runnable.count(lower(trimmed(out.substr(dot + 1))))) out += u".txt";
        return narrow(out);
    }

    agent_reply agent_call(const agent_request& r)
    {
        agent_reply out;
        // Un appel que le modèle a écrit deux fois dans l'étape, avant tout résultat, s'exécute une fois.
        const std::string key = call_key({ r.name, r.arguments });
        for (const agent_past_call& c : r.step)
            if (call_key(c) == key)
            {
                out.status = "duplicate";
                out.text = "Not run: this call is the same as an earlier call of this step, whose result is above.";
                return out;
            }
        if (const std::string reason = refusal(r); !reason.empty())
        {
            out.status = reason;
            out.text = refusal_text(reason);
            return out;
        }
        if (!r.offered)
        {
            out.text = "The tool " + r.name + " is not available in this answer.";
            return out;
        }
        const bool document = r.name == "document_outline" || r.name == "read_document";
        if (!document && r.name != "calculator" && r.name != "create_file")
        {
            out.status = "page";
            out.ok = true;
            return out;
        }
        json args = json::object();
        std::string error;
        if (!r.arguments.empty() && !json::parse(r.arguments, args, &error))
        {
            out.text = "The arguments are not valid JSON: " + error;
            return out;
        }
        if (document) return document_tool(r, args);
        if (r.name == "create_file")
        {
            out.ok = out.has_file = true;
            out.file_name = agent_file_name(string_or_empty(argument_of(args, "name")));
            out.file_content = string_or_empty(argument_of(args, "content"));
            out.text = "The file " + out.file_name + " (" + std::to_string(wide(out.file_content).size())
                + " characters) is offered to the user.";
            return out;
        }
        try
        {
            const double v = calculator(js_string(argument_of(args, "expression"))).value();
            out.ok = std::isfinite(v);
            out.text = out.ok ? js_number(fifteen_digits(v)) : "Not a finite number";
        }
        catch (const std::runtime_error& e)
        {
            out.text = std::string("Error: ") + e.what();
        }
        return out;
    }
}
