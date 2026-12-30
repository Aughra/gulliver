// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
#ifndef GULLIVER_HOST_MODEL_ASSESS_H_
#define GULLIVER_HOST_MODEL_ASSESS_H_

/*
    L'avis sur un modèle pour ce Mac (morceau 12 de docs/inventaire-javascript.md), à l'identique de la page qui
    le calculait (assess de web/js/models.js) : « conseille », « possible », « deconseille » ou « inconnu »,
    avec sa raison en français, selon la mémoire du Mac, la taille du modèle, le GPU et la vitesse d'écriture
    estimée.  La liste des modèles (/gulliver/v1/models) le porte dans le champ « assessment » de chaque entrée.
*/

#include <cstdint>
#include <string>

#include "../common/json.h"

namespace gulliver
{
    // Un mélange d'experts : « -a3b » dans l'identifiant (un mot entier), ou « moe » dans l'architecture.
    bool model_is_moe(const std::string& id, const std::string& arch);

    // Les poids que prennent les noyaux Metal, d'après l'architecture et la quantification (onGpu de la page).
    bool model_on_gpu(const std::string& arch, const std::string& quantization, bool moe);

    // Une taille comme macOS l'affiche pour la mémoire, à la française : « 64 Go », « 23,5 Go ».
    std::string gib_text(double bytes);

    /*
        L'avis : {ram, bytes, moe, gpu, speed (null quand elle n'est pas estimée), level, reason, measured (les
        mesures du M2 d'où vient la vitesse : {bytes, gpu, cpu})}.  m est l'entrée
        de la liste des modèles (id, arch, quantization, size, total_size) ; ram la mémoire physique du Mac, 0
        quand elle est inconnue.
    */
    json assess_model(const json& m, uint64_t ram);

    /*
        Un modèle de bytes octets tient-il avec ceux déjà chargés (loaded octets, 0 pour un modèle seul) ?  Au plus
        70 % de la mémoire du Mac pour tous (48 Go sur 64), comme la mesure de la semaine (tools/bench_modeles.sh) : le
        GPU en accepte 81 %, mais la mémoire de travail des conversations, macOS et les autres programmes prennent le
        reste ; au-delà, le Mac écrit sa mémoire sur le disque et tout s'arrête presque (Mistral 5 à côté du modèle du
        service, 2026-12-23).  Une mémoire inconnue (ram à 0) ne refuse rien.
    */
    bool model_fits(uint64_t bytes, uint64_t loaded, uint64_t ram);
}

#endif  // GULLIVER_HOST_MODEL_ASSESS_H_
