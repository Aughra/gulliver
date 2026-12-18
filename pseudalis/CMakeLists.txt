# Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
# License: Boost Software License   See LICENSE.txt for the full license.
#
# Pseudalis, l'anonymisation de Gulliver : la protection des données personnelles des documents, pour macOS sur
# Apple Silicon seulement.  Née de dlib/privacy, elle ne lit plus rien de dlib depuis Pseudalis 4.0.9 : son moteur porte sa
# propre copie (engine/), ses tests gardent l'empreinte des résultats de dlib (tests/empreinte.h), et le reste
# vient de macOS (SQLite, zlib, CommonCrypto, Security).
#
# Une partie de la construction de Gulliver depuis Pseudalis 4.0.11 (une seule construction, demande de l'humain du
# 2026-12-02) : Gulliver l'inclut par add_subdirectory, et ses cibles portent toutes « pseudalis » dans leur nom.
#
#   cmake -S . -B build/macos-gulliver -G Ninja -DCMAKE_BUILD_TYPE=Release
#
# Elle bâtit le moteur, <build>/bin/lib/libgulliver-pseudalis.dylib, que le service de Gulliver charge, ses tests
# (<build>/tests/test_pseudalis_*) et ses outils (<build>/tools/pseudalis_*).

if (CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
   message(FATAL_ERROR "Pseudalis is part of the build of Gulliver: cmake -S .")
endif()

# Pseudalis porte la version de Gulliver depuis 8.0.0 (common/version.h) : plus de project() à elle.

# Les cadriciels que Gulliver lie à tous ses programmes (Metal, Accelerate...) ne servent à aucun de Pseudalis :
# son moteur reste lié comme avant la fusion des constructions.
set_property(DIRECTORY PROPERTY LINK_LIBRARIES "")

# Les modèles du détecteur : l'en-tête qu'écrit l'exemple slm_document_anonymizer_ex de dlib (« embed », après un
# entraînement), copié dans engine/modeles (3.3) ; le remplacer par celui d'un nouvel entraînement.
set(PSEUDALIS_MODELS_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/engine/modeles/slm_document_anonymizer_ex.h" CACHE FILEPATH
   "Header of the models compiled into the engines (slm_document_anonymizer_ex embed)")
if (NOT EXISTS "${PSEUDALIS_MODELS_HEADER}")
   message(FATAL_ERROR "No models header at ${PSEUDALIS_MODELS_HEADER}: set PSEUDALIS_MODELS_HEADER")
endif()

# Le build du moteur, nouveau à chaque configuration de l'arbre de build : psd_build() le donne avec la version,
# et Gulliver l'écrit dans le journal de Pseudalis au démarrage (le chargeur vérifie la version de l'interface).
string(TIMESTAMP PSEUDALIS_BUILD_TIME "%Y%m%d%H%M%S" UTC)
string(RANDOM LENGTH 8 ALPHABET "0123456789abcdef" PSEUDALIS_BUILD_RANDOM)
set(PSEUDALIS_BUILD_STAMP "${PSEUDALIS_BUILD_TIME}-${PSEUDALIS_BUILD_RANDOM}")
set(PSEUDALIS_GENERATED ${CMAKE_BINARY_DIR}/generated/pseudalis)
configure_file(cmake/build_stamp.h.in ${PSEUDALIS_GENERATED}/build_stamp.h @ONLY)

# Depuis 4.0.7 (phase 2 de la fusion, étape 2.7), le moteur ne compile plus une ligne de dlib.
set(PSEUDALIS_ENGINE_SOURCES engine/engine.cpp engine/archives.cpp engine/engine_api.cpp)
set(PSEUDALIS_ENGINE_DEFINITIONS PSEUDALIS_ENGINE_BUILD "PSEUDALIS_MODELS_HEADER=\"${PSEUDALIS_MODELS_HEADER}\"")

# Le moteur, en bibliothèque à part (3.7.0) : lib/libgulliver-pseudalis.dylib, à côté du service qui la charge.  Ses
# symboles restent cachés, sauf les fonctions psd_* de engine_api.h.  Sans dlib depuis 4.0.7.
function(pseudalis_engine target dir)
   add_library(${target} SHARED ${ARGN} ${PSEUDALIS_ENGINE_SOURCES})
   target_include_directories(${target} PRIVATE ${PSEUDALIS_GENERATED})
   target_compile_definitions(${target} PRIVATE ${PSEUDALIS_ENGINE_DEFINITIONS})
   target_compile_options(${target} PRIVATE ${GULLIVER_WARNINGS})
   target_link_libraries(${target} PRIVATE Threads::Threads z)
   set_target_properties(${target} PROPERTIES CXX_VISIBILITY_PRESET hidden C_VISIBILITY_PRESET hidden
      VISIBILITY_INLINES_HIDDEN ON LIBRARY_OUTPUT_DIRECTORY ${dir} OUTPUT_NAME gulliver-pseudalis)
endfunction()
pseudalis_engine(pseudalis-engine ${CMAKE_BINARY_DIR}/bin/lib)

# Ce que Pseudalis garde à lui autour du code commun de Gulliver (4.1.0, common/commun.h) : son journal et son
# dossier de données.  Le JSON, le journal, la plate-forme, les erreurs à montrer et le chiffrement sont ceux de
# Gulliver (gulliver_common, host/crypto.cpp) ; le service de Gulliver et les tests de Pseudalis prennent ce code.
add_library(pseudalis_common STATIC common/commun.cpp)
target_compile_options(pseudalis_common PRIVATE ${GULLIVER_WARNINGS})
target_link_libraries(pseudalis_common PUBLIC gulliver_common)
set(PSEUDALIS_GULLIVER_CRYPTO ${CMAKE_CURRENT_SOURCE_DIR}/../host/crypto.cpp)

# Place un programme de Pseudalis avec ceux de Gulliver : tests/ ou tools/.
function(pseudalis_program target dir)
   target_compile_options(${target} PRIVATE ${GULLIVER_WARNINGS})
   set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${dir})
endfunction()


if (GULLIVER_TESTS)
   # Le moteur, compilé dans le test.
   add_executable(test_pseudalis_engine tests/test_pseudalis_engine.cpp ${PSEUDALIS_ENGINE_SOURCES})
   target_include_directories(test_pseudalis_engine PRIVATE ${PSEUDALIS_GENERATED})
   target_compile_definitions(test_pseudalis_engine PRIVATE ${PSEUDALIS_ENGINE_DEFINITIONS})
   target_link_libraries(test_pseudalis_engine PRIVATE Threads::Threads z)
   pseudalis_program(test_pseudalis_engine tests)
   # Le coffre, les clés, le magasin et les réglages du service.
   add_executable(test_pseudalis_host tests/test_pseudalis_host.cpp host/vault.cpp host/keys.cpp host/store.cpp
      ${PSEUDALIS_GULLIVER_CRYPTO} host/settings.cpp)
   target_include_directories(test_pseudalis_host PRIVATE ${PSEUDALIS_GENERATED})
   target_link_libraries(test_pseudalis_host PRIVATE pseudalis_common gulliver_sqlite "-framework Security" "-framework CoreFoundation")
   pseudalis_program(test_pseudalis_host tests)
   # Les primitives de chiffrement venues de macOS (3.5.0) : l'empreinte de leurs résultats, égale à celle de dlib et de
   # Mbed TLS sur les mêmes entrées (sans eux depuis la phase 3, tests/empreinte.h).
   add_executable(test_pseudalis_crypto tests/test_pseudalis_crypto.cpp host/keys.cpp
      ${PSEUDALIS_GULLIVER_CRYPTO})
   target_link_libraries(test_pseudalis_crypto PRIVATE pseudalis_common "-framework Security" "-framework CoreFoundation")
   pseudalis_program(test_pseudalis_crypto tests)
   # Les outils de texte copiés de dlib/privacy (3.6.0) : l'empreinte de leurs résultats, égale à celle de l'original
   # (sans dlib depuis la phase 3).
   add_executable(test_pseudalis_unicode tests/test_pseudalis_unicode.cpp)
   pseudalis_program(test_pseudalis_unicode tests)
   # Les petits outils du moteur (CommonCrypto, zlib, base64 réécrit) : l'empreinte de leurs résultats, égale à celle
   # de dlib sur les mêmes entrées (4.0.3, phase 2 ; sans dlib depuis la phase 3, tests/empreinte.h).
   add_executable(test_pseudalis_outils tests/test_pseudalis_outils.cpp)
   target_link_libraries(test_pseudalis_outils PRIVATE z)
   pseudalis_program(test_pseudalis_outils tests)
   # Les deux modèles appris du moteur (marqueur de séquences, modèle des passages) : l'empreinte de leurs passages,
   # égale à celle de dlib sur les mêmes textes, confiance au bit près (4.0.5, phase 2 ; sans dlib depuis la phase 3).
   add_executable(test_pseudalis_modeles tests/test_pseudalis_modeles.cpp)
   target_compile_definitions(test_pseudalis_modeles PRIVATE ${PSEUDALIS_ENGINE_DEFINITIONS})
   target_link_libraries(test_pseudalis_modeles PRIVATE z)
   pseudalis_program(test_pseudalis_modeles tests)
   # Les petits travaux de tools/test_macos.sh (3.4.0, à la place de ses commandes Python) : JSON, adresses,
   # archives ZIP écrites et lues avec la zlib de macOS, sans le code de Pseudalis qu'il vérifie.
   add_executable(pseudalis_essai tools/pseudalis_essai.cpp)
   target_link_libraries(pseudalis_essai PRIVATE z)
   pseudalis_program(pseudalis_essai tools)

   # Le juge de la phase 2 de la fusion (moteur sans dlib) : il fait passer les mêmes documents, avec la même clé, par
   # deux moteurs et compare leurs résultats octet pour octet.  Son moteur à lui (pseudalis-engine-juge, construit à la
   # demande, jamais livré) tire son hasard d'une suite figée, pour que deux versions donnent les mêmes octets.
   pseudalis_engine(pseudalis-engine-juge ${CMAKE_BINARY_DIR}/bin/lib/juge)
   set_target_properties(pseudalis-engine-juge PROPERTIES EXCLUDE_FROM_ALL ON)
   target_compile_definitions(pseudalis-engine-juge PRIVATE PSEUDALIS_JUDGE_BUILD)
   add_executable(pseudalis_juge tools/pseudalis_juge.cpp common/engine_loader.cpp)
   target_include_directories(pseudalis_juge PRIVATE ${PSEUDALIS_GENERATED})
   target_link_libraries(pseudalis_juge PRIVATE pseudalis_common)
   pseudalis_program(pseudalis_juge tools)
endif()
