// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Le tri des questions que le maître de l'atelier a écrites (2026-12-23).  Une question doit se comprendre seule : sont
    écartées celles qui renvoient à un texte absent (« corrige ce code : [code fourni] »), et les lignes d'un exemple de
    code ou de configuration, que le découpage par lignes prenait pour des questions.
*/

#ifndef GULLIVER_ATELIER_QUESTIONS_H_
#define GULLIVER_ATELIER_QUESTIONS_H_

#include <cctype>
#include <string>

namespace atelier
{
    inline bool commence_par(const std::string& s, const char* debut) { return s.rfind(debut, 0) == 0; }

    inline bool finit_par(const std::string& s, const std::string& fin)
    {
        return s.size() >= fin.size() && s.compare(s.size() - fin.size(), fin.size(), fin) == 0;
    }

    // Un renvoi à compléter, « [texte à corriger] » : des crochets qui s'ouvrent sur une lettre (une date de journal, non).
    inline bool a_completer(const std::string& s)
    {
        for (size_t i = s.find('['); i != std::string::npos; i = s.find('[', i + 1))
            if (i + 1 < s.size() && s.find(']', i) != std::string::npos
                && (std::isalpha(static_cast<unsigned char>(s[i + 1])) || static_cast<unsigned char>(s[i + 1]) >= 0x80))
                return true;
        return false;
    }

    inline bool question_utile(const std::string& s)
    {
        if (s.empty() || std::islower(static_cast<unsigned char>(s[0])) || a_completer(s)) return false;
        for (const char* debut : { "#", "Utilisateur", "Assistant", "User" })   // un morceau d'exemple
            if (commence_par(s, debut)) return false;
        bool phrase = false;
        for (const char* fin : { "?", ".", "!", "»", "\"", ")" }) phrase = phrase || finit_par(s, fin);
        if (!phrase) return false;
        int mots = 1;
        for (char c : s) mots += c == ' ';
        if (mots < 4) return false;

        // « Corrige ce code … » sans rien citer : le code manque.
        bool retouche = false;
        for (const char* debut : { "Corrige", "Fixe", "Tradui", "Résume", "Améliore", "Reformule" })
            retouche = retouche || commence_par(s, debut);
        bool renvoi = false;
        for (const char* mot : { " ce ", " cet ", " cette ", " ces ", " suivant", "ci-dessous", "ci-joint" })
            renvoi = renvoi || s.find(mot) != std::string::npos;
        const bool cite = s.find("«") != std::string::npos || s.find('"') != std::string::npos
            || s.find('`') != std::string::npos || s.find(": ") != std::string::npos;
        bool absent = retouche && renvoi;
        for (const char* mot : { " ce code", " ce texte", " cette réponse", " ce script", " ce passage" })
            absent = absent || s.find(mot) != std::string::npos;
        return !absent || cite;
    }
}

#endif
