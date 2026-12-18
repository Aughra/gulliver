// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_ATELIER_TAMPON_H_
#define GULLIVER_ATELIER_TAMPON_H_

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "../engine/metal_device.h"

/*
    Les tampons de l'atelier (chantier X9, étape 2) : des tableaux de flottants qui prennent leur mémoire au GPU.

    La mémoire du Mac est unifiée.  Un tampon Metal n'est donc pas « la mémoire du GPU » par opposition à celle du
    processeur : c'est la même, et contents() en donne une adresse processeur ordinaire.  Un tableau logé là se lit
    et s'écrit comme n'importe quel tableau de float, et les noyaux Metal le voient à la même place, sans une copie.
    C'est ce qui rend le portage de l'entraîneur possible : sans cela, chaque produit de matrices paierait l'aller
    et le retour de ses opérandes, et annulerait tout le gain.
*/
namespace atelier
{
    /*
        Le GPU de l'atelier, ouvert une seule fois et à la première demande, jamais si ATELIER_GPU=0.  Paresseux
        parce que metal_device::open compile les noyaux Metal : « atelier_eleve verifier », qui calcule en double et
        sert de juge de dernier recours, n'a pas à payer cela.  Renvoie null quand la machine n'a pas de GPU ou
        quand on l'a éteint : l'appelant se replie alors sur de la mémoire ordinaire.
    */
    inline gulliver::metal_device* gpu_atelier()
    {
        static std::unique_ptr<gulliver::metal_device> gpu = []() -> std::unique_ptr<gulliver::metal_device> {
            const char* e = std::getenv("ATELIER_GPU");
            if (e && *e == '0') return nullptr;
            std::string pourquoi;
            return gulliver::metal_device::open(pourquoi);
        }();
        return gpu.get();
    }

    /*
        Un tableau de T qui prend sa mémoire au GPU quand il peut, et de la mémoire ordinaire sinon.  Le GPU n'est
        demandé que pour des flottants simples — Metal n'a pas de double — et seulement si gpu_atelier() répond ;
        quand il refuse l'allocation (plus longue que max_buffer_bytes(), par exemple), le tampon se replie et le
        dit une fois, car un repli muet ferait disparaître tout le gain du chantier sans que rien ne le signale.

        Déplaçable mais non copiable : charger() renvoie ses poids par valeur, ce que le déplacement suffit à faire,
        tandis qu'une copie de plus d'un gigaoctet serait toujours une erreur — autant que le compilateur la refuse.
        Le metal_buffer est tenu par un pointeur partagé parce que metal_view garde son adresse et non sa valeur :
        un tampon déplacé laisserait sinon des vues pendantes derrière lui.
    */
    template <typename T>
    class tampon
    {
    public:
        tampon() = default;
        tampon(const tampon&) = delete;
        tampon& operator=(const tampon&) = delete;

        // Le déplacement d'un std::vector lui vole son stockage sans le réallouer : p_ reste donc valide, et la
        // source est remise à vide pour qu'elle ne garde pas un pointeur qui ne lui appartient plus.
        tampon(tampon&& o) noexcept
            : buffer_(std::move(o.buffer_)), secours_(std::move(o.secours_)), p_(o.p_), n_(o.n_), cap_(o.cap_)
        {
            o.p_ = nullptr;
            o.n_ = 0;
            o.cap_ = 0;
        }
        tampon& operator=(tampon&& o) noexcept
        {
            if (this != &o)
            {
                buffer_ = std::move(o.buffer_);
                secours_ = std::move(o.secours_);
                p_ = o.p_;
                n_ = o.n_;
                cap_ = o.cap_;
                o.p_ = nullptr;
                o.n_ = 0;
                o.cap_ = 0;
            }
            return *this;
        }

        /*
            n éléments, tous à v.  Une mémoire qui vient d'être prise est déjà à zéro — le GPU comme le système
            donnent des pages vierges — : pour v = 0, on ne réécrit donc pas le gigaoctet de zéros qu'on vient de
            recevoir, là où std::vector::assign en ferait un memset entier.
        */
        void assign(size_t n, T v)
        {
            const bool neuf = allouer(n);
            n_ = n;
            if (n == 0) return;
            if (!(neuf && v == T(0))) std::fill_n(p_, n, v);
        }

        /*
            n éléments, sans toucher aux valeurs : la mémoire n'est reprise que si n dépasse la capacité déjà
            obtenue.  C'est ce qui permet de réemployer un tampon d'une leçon à l'autre sans demander au GPU une
            allocation par leçon — là où assign() dimensionne **et** remplit.  Ce qui dépasse la taille précédente
            vaut ce qu'il valait : à l'appelant d'écrire ce qu'il lira.
        */
        void dimensionner(size_t n)
        {
            allouer(n);
            n_ = n;
        }

        size_t size() const { return n_; }
        size_t capacite() const { return cap_; }
        bool empty() const { return n_ == 0; }
        T* data() { return p_; }
        const T* data() const { return p_; }
        T& operator[](size_t i) { return p_[i]; }
        const T& operator[](size_t i) const { return p_[i]; }
        T* begin() { return p_; }
        T* end() { return p_ + n_; }
        const T* begin() const { return p_; }
        const T* end() const { return p_ + n_; }

        // Vrai quand la mémoire vient du GPU, donc quand vue() donne un opérande de ses noyaux.
        bool sur_gpu() const { return buffer_ != nullptr; }

        /*
            L'opérande d'un noyau qui commence à l'élément i ; une vue invalide (tampon nul) hors du GPU.  Fabriquée
            à l'appel et jamais gardée dans l'objet : une vue gardée devrait être refaite à chaque déplacement,
            tandis que celle-ci est juste par construction.  Comme partout dans le moteur, elle ne doit pas
            survivre au tampon qu'elle désigne.
        */
        gulliver::metal_view vue(size_t i = 0) const
        {
            if (!buffer_) return gulliver::metal_view();
            return gulliver::metal_view(*buffer_, i * sizeof(T));
        }

    private:
        /*
            Prend la mémoire de n éléments quand la capacité ne suffit pas ; renvoie vrai quand elle vient d'être
            prise, donc qu'elle est encore tout à zéro.  Une capacité qui suffit est gardée telle quelle : c'est
            tout l'intérêt du réemploi.
        */
        bool allouer(size_t n)
        {
            if (n <= cap_) return false;
            buffer_.reset();
            secours_.clear();
            secours_.shrink_to_fit();
            p_ = nullptr;
            cap_ = 0;
            if (n == 0) return false;
            if constexpr (std::is_same_v<T, float>)
            {
                if (gulliver::metal_device* gpu = gpu_atelier())
                {
                    auto b = std::make_shared<gulliver::metal_buffer>(gpu->allocate(n * sizeof(T)));
                    if (b->valid())
                    {
                        buffer_ = std::move(b);
                        p_ = static_cast<T*>(buffer_->contents());
                        cap_ = n;
                        return true;
                    }
                    refus(n * sizeof(T));
                }
            }
            secours_.assign(n, T(0));   // std::vector::assign vient de la mettre à zéro
            p_ = secours_.data();
            cap_ = n;
            return true;
        }

        // Un seul message, quel que soit le nombre de refus : il informe sans noyer la sortie de l'entraînement.
        static void refus(size_t octets)
        {
            static bool dit = false;
            if (dit) return;
            dit = true;
            std::printf("atelier : le GPU refuse un tampon de %.0f Mio ; mémoire ordinaire pour celui-là et pour "
                        "les suivants qu'il refusera\n", static_cast<double>(octets) / (1024.0 * 1024.0));
            std::fflush(stdout);
        }

        std::shared_ptr<gulliver::metal_buffer> buffer_;   // la mémoire du GPU, quand il en a donné
        std::vector<T> secours_;                           // la mémoire ordinaire, sinon
        T* p_ = nullptr;                                   // l'une ou l'autre : le processeur ne voit que ce pointeur
        size_t n_ = 0;                                     // la taille demandée
        size_t cap_ = 0;                                   // celle obtenue, qui ne rend jamais la mémoire
    };
}

#endif // GULLIVER_ATELIER_TAMPON_H_
