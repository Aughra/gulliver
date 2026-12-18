// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef PSD_SERIALISATION_H_
#define PSD_SERIALISATION_H_

/*
    La lecture des modèles compilés dans le moteur, écrits par dlib/serialize.h (phase 2 de la fusion, étapes 2.5 et
    2.6) : le moteur ne fait que les lire, il ne les écrit jamais.  Le format est celui de dlib, octet pour octet :

      - un entier : un octet de contrôle (taille sur les 4 bits du bas, 1 à 8 ; signe sur le bit du haut pour un
        entier signé), puis ses octets, du plus faible au plus fort ;
      - une chaîne : sa longueur (entier non signé), puis ses octets ;
      - un booléen : le caractère '1' ou '0' ;
      - un flottant : sa mantisse (entier signé sur 64 bits) et son exposant (entier signé sur 16 bits), valeur
        mantisse * 2^exposant, l'exposant 32000, 32001 ou 32002 disant +inf, -inf ou NaN (dlib/float_details.h) ;
        l'ancien format texte de dlib n'est pas lu (aucun modèle du moteur ne s'en sert) ;
      - une matrice : ses lignes et ses colonnes (entiers signés, négatifs dans le format récent), puis ses
        éléments ligne après ligne.

    Les messages d'erreur reprennent ceux de dlib.
*/

#include <cmath>
#include <cstdint>
#include <istream>
#include <limits>
#include <string>
#include <vector>

#include "error.h"

namespace psd
{
    class serialization_error : public error
    {
    public:
        explicit serialization_error(const std::string& message) : error(message) {}
    };

    namespace serialisation
    {
        // Les octets d'un entier : rend false si le flux finit avant, ou si la taille est hors de 1..max.
        inline bool read_int_bytes(std::istream& in, unsigned char control, unsigned max, std::uint64_t& value)
        {
            const unsigned size = control;
            if (size == 0 || size > max) return false;
            unsigned char buf[8];
            if (in.rdbuf()->sgetn(reinterpret_cast<char*>(buf), size) != static_cast<std::streamsize>(size))
            {
                in.setstate(std::ios::badbit);
                return false;
            }
            value = 0;
            for (unsigned i = size; i-- > 0;) value = (value << 8) | buf[i];
            return true;
        }

        inline int next_control(std::istream& in)
        {
            const int ch = in.rdbuf()->sbumpc();
            if (ch == std::char_traits<char>::eof()) in.setstate(std::ios::badbit);
            return ch;
        }

    template <typename T>
    void read_unsigned(std::istream& in, T& item, const char* type)
    {
        static_assert(!std::numeric_limits<T>::is_signed && sizeof(T) <= 8);
        std::uint64_t v = 0;
        const int ch = serialisation::next_control(in);
        if (ch == std::char_traits<char>::eof() ||
            !serialisation::read_int_bytes(in, static_cast<unsigned char>(ch) & 0x8F, sizeof(T), v))
            throw serialization_error("Error deserializing object of type " + std::string(type));
        item = static_cast<T>(v);
    }

    template <typename T>
    void read_signed(std::istream& in, T& item, const char* type)
    {
        static_assert(std::numeric_limits<T>::is_signed && sizeof(T) <= 8);
        std::uint64_t v = 0;
        const int ch = serialisation::next_control(in);
        if (ch == std::char_traits<char>::eof() ||
            !serialisation::read_int_bytes(in, static_cast<unsigned char>(ch) & 0x0F, sizeof(T), v))
            throw serialization_error("Error deserializing object of type " + std::string(type));
        // Comme dlib : la valeur lue dans le type, puis son opposé si le bit de signe est mis.
        T value = static_cast<T>(v);
        if (static_cast<unsigned char>(ch) & 0x80) value = static_cast<T>(value * -1);
        item = value;
    }

    inline void deserialize(unsigned long& item, std::istream& in) { read_unsigned(in, item, "unsigned long"); }
    inline void deserialize(long& item, std::istream& in) { read_signed(in, item, "long"); }
    inline void deserialize(int& item, std::istream& in) { read_signed(in, item, "int"); }

    inline void deserialize(std::string& item, std::istream& in)
    {
        unsigned long size;
        try { deserialize(size, in); }
        catch (serialization_error& e)
        { throw serialization_error(e.info + "\n   while deserializing object of type std::string"); }
        item.resize(size);
        if (size != 0)
        {
            in.read(&item[0], static_cast<std::streamsize>(size));
            if (!in) throw serialization_error("Error deserializing object of type std::string");
        }
    }

    inline void deserialize(bool& item, std::istream& in)
    {
        const int ch = in.get();
        if (ch == '1') item = true;
        else if (ch == '0') item = false;
        else if (ch != std::char_traits<char>::eof()) throw serialization_error("Error deserializing object of type bool");
        else throw serialization_error("Error deserializing object of type bool");
    }

    // Un flottant du format binaire de dlib, rendu dans le type T comme le fait float_details::convert<T>().
    template <typename T>
    void read_floating_point(std::istream& in, T& item)
    {
        if ((in.rdbuf()->sgetc() & 0x70) != 0)
            throw serialization_error("Error deserializing a floating point number.");
        std::int64_t mantissa = 0;
        std::int16_t exponent = 0;
        try
        {
            read_signed(in, mantissa, "int64");
            read_signed(in, exponent, "short");
        }
        catch (serialization_error& e)
        { throw serialization_error(e.info + "\n   while deserializing a floating point number."); }
        constexpr std::int16_t is_inf = 32000, is_ninf = 32001;
        if (exponent < is_inf) item = std::ldexp(static_cast<T>(mantissa), exponent);
        else if (exponent == is_inf) item = std::numeric_limits<T>::infinity();
        else if (exponent == is_ninf) item = -std::numeric_limits<T>::infinity();
        else item = std::numeric_limits<T>::quiet_NaN();
    }

    inline void deserialize(float& item, std::istream& in) { read_floating_point(in, item); }

    // Une matrice colonne de flottants (dlib::matrix<float,0,1>), lue dans un vecteur.
    inline void read_float_column(std::istream& in, std::vector<float>& item)
    {
        try
        {
            long nr, nc;
            deserialize(nr, in);
            deserialize(nc, in);
            if (nr < 0 || nc < 0)
            {
                nr *= -1;
                nc *= -1;
            }
            if (nc != 1) throw serialization_error("Error while deserializing a dlib::matrix.  Invalid columns");
            item.resize(static_cast<std::size_t>(nr));
            for (float& v : item) deserialize(v, in);
        }
        catch (serialization_error& e)
        { throw serialization_error(e.info + "\n   while deserializing a dlib::matrix"); }
    }
    }
}

#endif // PSD_SERIALISATION_H_
