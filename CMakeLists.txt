# Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
# License: Boost Software License   See LICENSE.txt for the full license.
#
# Gulliver : le service d'inférence local construit sur dlib, pour macOS sur Apple Silicon seulement.
#
#   cmake -S . -B build/macos-gulliver -G Ninja -DCMAKE_BUILD_TYPE=Release
#
# Chaque programme arrive dans <build>/bin et le moteur dans <build>/bin/engines ; l'application web
# est copiée dans <build>/bin/web.

cmake_minimum_required(VERSION 3.26)
# Swift (7.39.0) remplace l'Objective-C++ fichier par fichier ; CMake le compile avec Ninja.
project(gulliver VERSION 9.41.0 LANGUAGES C CXX OBJCXX Swift)
set(CMAKE_Swift_LANGUAGE_VERSION 6)

# La version est écrite à quatre endroits qui doivent concorder : project() ci-dessus, les numéros et
# le texte de common/version.h, que donnent le service et le moteur, et la description de
# l'interface.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/common/version.h" version_lines REGEX "^#define GULLIVER_VERSION")
set(version_numbers)
foreach (part MAJOR MINOR PATCH)
   string(REGEX MATCH "#define GULLIVER_VERSION_${part} +([0-9]+)" found "${version_lines}")
   list(APPEND version_numbers "${CMAKE_MATCH_1}")
endforeach()
string(REPLACE ";" "." version_numbers "${version_numbers}")
string(REGEX MATCH "#define GULLIVER_VERSION +\"([0-9.]+)\"" found "${version_lines}")
set(version_text "${CMAKE_MATCH_1}")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/web/openapi.json" openapi_text)
string(REGEX MATCH "\"version\" *: *\"([0-9.]+)\"" found "${openapi_text}")
set(openapi_version "${CMAKE_MATCH_1}")
if (NOT version_numbers STREQUAL PROJECT_VERSION OR NOT version_text STREQUAL PROJECT_VERSION OR
    NOT openapi_version STREQUAL PROJECT_VERSION)
   message(FATAL_ERROR "the version differs between project() (${PROJECT_VERSION}), the numbers of "
      "common/version.h (${version_numbers}), its text (${version_text}) and web/openapi.json "
      "(${openapi_version}): the four must agree")
endif()

option(GULLIVER_PROGRAMS "Build the service, the engine and the tools" ON)
option(GULLIVER_TESTS "Build the test programs" ON)

if (NOT APPLE OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|ARM64)$")
   message(FATAL_ERROR "Gulliver builds for macOS on Apple Silicon only (arm64).")
endif()

# C++23 (décision de l'humain, 2026-11-28 : « transforme en C++ 23 ») ; l'Objective-C++ suit le même standard.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
   set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Gulliver ne lit plus rien de dlib (fil rouge, morceau 3, 2026-11-20) : le code qu'il en a repris est
# dans common/ (lecture des GGUF), engine/ (tokenizer) et host/ (SQLite, ZIP), et la licence de dlib,
# sous laquelle ce code reste, dans resources/dlib-license.txt.

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(GULLIVER_ENGINE_DIR ${CMAKE_BINARY_DIR}/bin/engines)

# Place les exécutables d'une cible dans un dossier de l'arbre de build.
function(gulliver_output_dir target dir)
   set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${dir})
endfunction()

# Les bibliothèques d'autres projets vivent dans third_party/, copiées telles quelles de
# dlib/external (fil rouge, morceau 2) : le build de Gulliver ne construit plus dlib.
set(GULLIVER_THIRD_PARTY "${CMAKE_CURRENT_SOURCE_DIR}/third_party")
find_package(Threads REQUIRED)

# cpp-httplib (un seul en-tête), en HTTP seulement : le TLS du serveur et des connexions sortantes est fait
# par Network.framework (host/tls_gate.cpp, host/tls_client.cpp).
add_library(gulliver_httplib INTERFACE)
target_include_directories(gulliver_httplib INTERFACE ${GULLIVER_THIRD_PARTY}/httplib)
target_link_libraries(gulliver_httplib INTERFACE Threads::Threads
   "-framework CoreFoundation" "-framework Security")

# Pour le C, le C++ et l'Objective-C++ seulement : Swift lie les programmes qui prennent du code Swift, et son
# pilote ne connaît pas ces options (7.39.0).
set(GULLIVER_WARNINGS "$<$<COMPILE_LANGUAGE:C,CXX,OBJCXX>:-Wall;-Wextra;-Wno-unused-parameter;-Wno-missing-field-initializers>")
# Les produits des longues passes passent par Accelerate (engine/qkernels_accelerate.inc) ; le
# GPU par Metal (engine/metal_device.cpp, et ses appels à Metal en Swift, engine/metal_device.swift, depuis 7.45.0).
link_libraries("-framework Accelerate" "-framework Metal" "-framework MetalPerformanceShaders" "-framework Foundation"
   "-framework ImageIO" "-framework CoreGraphics" "-framework CoreFoundation" "-framework Security" "-framework Network")

# La source des noyaux Metal, intégrée au moteur sous forme d'une chaîne que macOS compile quand
# le moteur ouvre le GPU : le build n'a besoin d'aucun compilateur Metal.
# Les formats des poids (metal_formats.metal) en tête des deux sources Metal, qui les partagent.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/engine/metal_formats.metal" GULLIVER_METAL_FORMATS)
# Précédés des nuanciers, que le moteur lit aussi en C++ (9.23.0).
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/common/gguf_grids.h" GULLIVER_METAL_GRIDS)
string(PREPEND GULLIVER_METAL_FORMATS "${GULLIVER_METAL_GRIDS}")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/engine/metal_kernels.metal" GULLIVER_METAL_MAIN)
set(GULLIVER_METAL_SOURCE "${GULLIVER_METAL_FORMATS}${GULLIVER_METAL_MAIN}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/engine/metal_formats.metal")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/common/gguf_grids.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/engine/metal_kernels.metal")
configure_file(engine/metal_kernels.inc.in ${CMAKE_BINARY_DIR}/generated/metal_kernels.inc @ONLY)
# Les noyaux des accélérateurs neuronaux du M5 (Metal 4), compilés à part (metal_device::open()).
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/engine/metal_kernels_nax.metal" GULLIVER_METAL_NAX_MAIN)
set(GULLIVER_METAL_NAX_SOURCE "${GULLIVER_METAL_FORMATS}${GULLIVER_METAL_NAX_MAIN}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/engine/metal_kernels_nax.metal")
configure_file(engine/metal_kernels_nax.inc.in ${CMAKE_BINARY_DIR}/generated/metal_kernels_nax.inc @ONLY)
set_source_files_properties(engine/metal_device.cpp PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_BINARY_DIR}/generated")

# Les appels à Metal du moteur, en Swift (7.45.0, à la place de metal_device.mm) : une bibliothèque à part de celle du
# service, pour que la bibliothèque du moteur ne prenne rien du service (PDFKit, Network...).  Les programmes qui la
# prennent sont liés par le C++, avec le Swift de macOS.
# Sans la vérification d'exclusivité de Swift : chaque objet de commandes ne sert qu'à un fil à la fois, comme avant en
# Objective-C++, et cette vérification coûtait 0,5 % à la lecture d'un modèle à experts (mesure croisée du 2026-12-01).
execute_process(COMMAND xcrun --show-sdk-path OUTPUT_VARIABLE GULLIVER_SDK OUTPUT_STRIP_TRAILING_WHITESPACE)
add_library(gulliver_engine_swift STATIC engine/metal_device.swift)
set_target_properties(gulliver_engine_swift PROPERTIES Swift_MODULE_NAME GulliverEngineSwift POSITION_INDEPENDENT_CODE ON)
target_compile_options(gulliver_engine_swift PRIVATE -warnings-as-errors -enforce-exclusivity=unchecked)
target_link_options(gulliver_engine_swift INTERFACE "-L${GULLIVER_SDK}/usr/lib/swift" "-L/usr/lib/swift")
function(gulliver_engine_uses_swift target)
   target_link_libraries(${target} PRIVATE gulliver_engine_swift)
   set_target_properties(${target} PROPERTIES LINKER_LANGUAGE CXX)
endfunction()

# zlib, celle de macOS (SDK), pour les programmes et les décodeurs d'images du moteur.
find_package(ZLIB REQUIRED)

# Les images des requêtes sont décodées par ImageIO (engine/image_input.cpp) : plus de copies de
# libpng ni de libjpeg (fork pour macOS, 2026-11-20).

# Le moteur d'inférence.
set(GULLIVER_ENGINE_SOURCES
   engine/chat_format.cpp
   engine/cpu_runtime.cpp
   engine/cpu_qwen4.cpp engine/cpu_mistral5.cpp engine/cpu_olala.cpp
   engine/cpu_runtime_metal.cpp
   engine/engine.cpp
   engine/engine_api.cpp
   engine/image_input.cpp
   engine/metal_device.cpp
   engine/model_config.cpp
   engine/model_file.cpp
   engine/sampler.cpp
   engine/vision_encoder.cpp
   common/system_info.cpp)

# Les noyaux quantifiés (NEON, Accelerate), partagés par le moteur, les outils et les tests.
add_library(gulliver-kernels OBJECT engine/qkernels.cpp)
target_compile_options(gulliver-kernels PRIVATE ${GULLIVER_WARNINGS})
set_target_properties(gulliver-kernels PROPERTIES POSITION_INDEPENDENT_CODE ON
   C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)

# La bibliothèque du moteur, que le service charge depuis son dossier engines.
function(gulliver_engine variant)
   set(target gulliver-engine-${variant})
   add_library(${target} SHARED ${GULLIVER_ENGINE_SOURCES} $<TARGET_OBJECTS:gulliver-kernels> ${ARGN})
   target_compile_definitions(${target} PRIVATE GULLIVER_ENGINE_BUILD GULLIVER_ENGINE_VARIANT="${variant}")
   target_compile_options(${target} PRIVATE ${GULLIVER_WARNINGS})
   target_link_libraries(${target} PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
   gulliver_engine_uses_swift(${target})
   set_target_properties(${target} PROPERTIES
      C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON
      LIBRARY_OUTPUT_DIRECTORY ${GULLIVER_ENGINE_DIR})
endfunction()

if (GULLIVER_PROGRAMS)
   gulliver_engine(cpu)
endif()

if (GULLIVER_PROGRAMS)
   # SQLite et zlib sont ceux de macOS (fork, 2026-11-20 : plus de copie de SQLite).  L'enveloppe de
   # Gulliver (host/sqlite_db.h) ouvre la base en mode « serialized » et pose les réglages que la copie
   # avait à la compilation (host/store.cpp).
   add_library(gulliver_sqlite INTERFACE)
   target_link_libraries(gulliver_sqlite INTERFACE sqlite3)

   # Code partagé par le service et les outils.
   add_library(gulliver_common STATIC common/log.cpp common/platform.cpp common/system_info.cpp
      common/engine_loader.cpp)
   target_compile_options(gulliver_common PRIVATE ${GULLIVER_WARNINGS})
   target_link_libraries(gulliver_common PUBLIC Threads::Threads ${CMAKE_DL_LIBS})

   # Le code Swift de Gulliver (7.39.0, à la place de l'Objective-C++) : une bibliothèque, appelée par des fonctions C
   # (@_cdecl, host/swift_bridge.h).  Les programmes qui la prennent sont liés par le C++, avec le Swift de macOS
   # (/usr/lib/swift), que ses objets nomment eux-mêmes : rien n'est embarqué, et le lien reste sans avertissement.
   add_library(gulliver_swift STATIC host/js_text.swift host/titles.swift host/summary.swift host/memory.swift host/doc_extract_pdf.swift
      host/thermal.swift host/tls_relay.swift host/tls_gate.swift host/tls_client.swift
      bench/epreuve_core.swift)
   set_target_properties(gulliver_swift PROPERTIES Swift_MODULE_NAME GulliverSwift)
   # Les interfaces C qu'aucun en-tête public ne déclare (host/swift_c/module.modulemap).
   target_compile_options(gulliver_swift PRIVATE -I ${CMAKE_CURRENT_SOURCE_DIR}/host/swift_c)
   target_compile_options(gulliver_swift PRIVATE -warnings-as-errors)
   target_link_options(gulliver_swift INTERFACE "-L${GULLIVER_SDK}/usr/lib/swift" "-L/usr/lib/swift")
   function(gulliver_uses_swift target)
      target_link_libraries(${target} PRIVATE gulliver_swift)
      set_target_properties(${target} PROPERTIES LINKER_LANGUAGE CXX)
   endfunction()

   # Pseudalis, ouvert dans le service (7.37.0, fusion, docs/pseudalis/fusion-plan.md) : le code
   # de son service, compilé ici avec le cpp-httplib et le SQLite de Gulliver ; son moteur reste une bibliothèque
   # chargée par dlopen (lib/libgulliver-pseudalis.dylib).  Seul host/pseudalis.cpp inclut ce code.
   # Depuis 7.46.2, une seule construction : celle de Pseudalis (pseudalis/CMakeLists.txt, son moteur, ses tests et
   # ses outils) en fait partie, et son moteur se bâtit directement dans bin/lib.
   set(GULLIVER_PSEUDALIS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/pseudalis")
   add_subdirectory(pseudalis)
   add_library(gulliver_pseudalis STATIC
      ${GULLIVER_PSEUDALIS_DIR}/common/engine_loader.cpp ${GULLIVER_PSEUDALIS_DIR}/host/service.cpp
      ${GULLIVER_PSEUDALIS_DIR}/host/server.cpp ${GULLIVER_PSEUDALIS_DIR}/host/settings.cpp
      ${GULLIVER_PSEUDALIS_DIR}/host/store.cpp ${GULLIVER_PSEUDALIS_DIR}/host/vault.cpp
      ${GULLIVER_PSEUDALIS_DIR}/host/keys.cpp
      ${GULLIVER_PSEUDALIS_DIR}/host/drive_folders.cpp ${GULLIVER_PSEUDALIS_DIR}/host/proxy.cpp)
   target_compile_options(gulliver_pseudalis PRIVATE ${GULLIVER_WARNINGS})
   target_link_libraries(gulliver_pseudalis PUBLIC pseudalis_common gulliver_httplib gulliver_sqlite Threads::Threads ${CMAKE_DL_LIBS}
      "-framework Security")
   # Sa page, servie sous /pseudalis/ (un autre moteur se donne par PSEUDALIS_ENGINE, au démarrage).
   add_custom_target(gulliver-pseudalis-files ALL
      COMMAND ${CMAKE_COMMAND} -E copy_directory ${GULLIVER_PSEUDALIS_DIR}/web ${CMAKE_BINARY_DIR}/bin/web/pseudalis
      COMMENT "Copying the page of Pseudalis")
   add_dependencies(gulliver-pseudalis-files pseudalis-engine)

   # Le service.
   add_executable(gulliver-service host/pseudalis.cpp host/main.cpp host/service.cpp host/service_state.cpp host/state_feed.cpp host/request_book.cpp host/server.cpp host/settings.cpp host/store.cpp
      host/models.cpp host/approval_key.cpp host/engine_host.cpp host/http_fetch.cpp host/crypto.cpp host/accounts.cpp host/mailer.cpp
      host/certificates.cpp host/web_access.cpp host/hub.cpp host/carnet.cpp host/relay.cpp host/pseudonyms.cpp
      host/rag_engine.cpp host/external_library.cpp host/doc_extract.cpp host/doc_extract_pdf.cpp host/pdf_render.cpp host/highlight.cpp host/markdown.cpp host/content_guard.cpp host/text_search.cpp host/agent_tools.cpp host/spotlight.cpp host/titles.cpp host/summary.cpp host/prompt.cpp host/model_assess.cpp host/memory.cpp host/tls_gate.cpp
      host/tls_client.cpp host/thermal.cpp host/claude_brain.cpp host/campaigns.cpp host/campaign_report.cpp host/office_file.cpp host/benchmarks.cpp
      host/model_check.cpp $<TARGET_OBJECTS:gulliver-bench>)
   target_include_directories(gulliver-service PRIVATE ${CMAKE_BINARY_DIR}/generated)
   # Le carnet du portage lit les documents du dépôt où le service est construit (host/carnet.h).
   get_filename_component(GULLIVER_FORK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}" ABSOLUTE)
   target_compile_definitions(gulliver-service PRIVATE GULLIVER_FORK_ROOT_DEFAULT="${GULLIVER_FORK_ROOT}")
   # L'extraction du texte des PDF passe par PDFKit (host/doc_extract_pdf.swift) et le dessin des
   # pages par CoreGraphics (host/pdf_render.cpp) : deux cadriciels natifs de macOS, rien à
   # embarquer (PDFium abandonnée en 7.3.0).
   # La recherche par les mots dans les documents donnés (host/text_search.cpp) lit les catégories Unicode par
   # l'ICU de macOS.
   target_link_libraries(gulliver-service PRIVATE gulliver_pseudalis pseudalis_common gulliver_common gulliver_sqlite ZLIB::ZLIB gulliver_httplib
      "-framework CoreFoundation" icucore "-framework IOKit" "-framework PDFKit" "-framework Quartz")
   target_compile_options(gulliver-service PRIVATE ${GULLIVER_WARNINGS})
   gulliver_uses_swift(gulliver-service)

   # La préparation des modèles fournis avec Gulliver : vérifiés et convertis avec le code
   # du moteur, puis remis aux programmes de l'arbre.
   add_executable(gulliver-builtin tools/gulliver_builtin.cpp engine/chat_format.cpp engine/model_config.cpp
      engine/model_file.cpp $<TARGET_OBJECTS:gulliver-kernels> host/crypto.cpp)
   target_link_libraries(gulliver-builtin PRIVATE gulliver_common gulliver_httplib)
   target_compile_options(gulliver-builtin PRIVATE ${GULLIVER_WARNINGS})

   # La version de Gulliver aux quatre endroits que compare le build (7.16.0, à la place de bump_version.py).
   add_executable(bump_version tools/bump_version.cpp)
   target_compile_definitions(bump_version PRIVATE GULLIVER_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
   target_compile_options(bump_version PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(bump_version ${CMAKE_BINARY_DIR}/tools)
   # Les tables Unicode du tokenizer (engine/hf_unicode.h), refaites avec l'ICU de macOS (7.17.1, à la place
   # de make_unicode_table.py).
   add_executable(make_unicode_table tools/make_unicode_table.cpp)
   target_link_libraries(make_unicode_table PRIVATE icucore)
   target_compile_options(make_unicode_table PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(make_unicode_table ${CMAKE_BINARY_DIR}/tools)

   # Les modèles fournis avec Gulliver (resources/builtin_models.json) : téléchargés une fois dans
   # le cache (cmake/builtin_models.cmake), vérifiés et convertis par gulliver-builtin, puis
   # remis au dossier « models » des programmes de l'arbre.
   option(GULLIVER_BUILTIN_MODELS "Prepare the models that come with Gulliver" OFF)
   set(cache_default "$ENV{HOME}/Library/Caches/gulliver")
   set(GULLIVER_MODEL_CACHE "${cache_default}" CACHE PATH
      "Folder of the downloaded and converted models that come with Gulliver")
   set(GULLIVER_BUILTIN_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/resources/builtin_models.json" CACHE FILEPATH
      "Manifest of the models that come with Gulliver")
   if (GULLIVER_BUILTIN_MODELS)
      if (CMAKE_VERSION VERSION_LESS 3.19)
         message(FATAL_ERROR "the models that come with Gulliver need CMake 3.19 or later "
            "(-DGULLIVER_BUILTIN_MODELS=OFF builds without them)")
      endif()
      set(GULLIVER_BUILTIN_COMMAND $<TARGET_FILE:gulliver-builtin>)
      set(builtin_tool_target gulliver-builtin)
      set(GULLIVER_BUILTIN_STAMP ${CMAKE_BINARY_DIR}/bin/models/builtin.json)
      add_custom_command(OUTPUT ${GULLIVER_BUILTIN_STAMP}
         COMMAND ${CMAKE_COMMAND} -DMANIFEST=${GULLIVER_BUILTIN_MANIFEST} -DCACHE=${GULLIVER_MODEL_CACHE}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/builtin_models.cmake
         COMMAND ${GULLIVER_BUILTIN_COMMAND} --manifest ${GULLIVER_BUILTIN_MANIFEST} --cache ${GULLIVER_MODEL_CACHE}
            --models-out ${CMAKE_BINARY_DIR}/bin/models
         DEPENDS ${GULLIVER_BUILTIN_MANIFEST} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/builtin_models.cmake
            ${builtin_tool_target}
         COMMENT "Preparing the models that come with Gulliver"
         VERBATIM)
      add_custom_target(gulliver-builtin-models ALL DEPENDS ${GULLIVER_BUILTIN_STAMP})
   endif()

   # L'application web et la documentation de l'interface, à côté du service.
   add_custom_target(gulliver-web ALL
      COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/web ${CMAKE_BINARY_DIR}/bin/web
      COMMENT "Copying the web application")
   add_dependencies(gulliver-service gulliver-web)
   # Les sondes et les référentiels des campagnes d'évaluation (host/campaigns.h).
   add_custom_target(gulliver-probes ALL
      COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/bench/data ${CMAKE_BINARY_DIR}/bin/bench
      COMMENT "Copying the probes")
   add_dependencies(gulliver-service gulliver-probes)
   add_dependencies(gulliver-service gulliver-pseudalis-files)

   # Les textes des licences des composants du service, que montre la page « Composants et licences »
   # (fork pour macOS : l'installateur Windows de l'original les assemblait, cmake/payload.cmake).
   set(gulliver_licenses
      gulliver.txt     ${CMAKE_CURRENT_SOURCE_DIR}/resources/license.txt
      dlib.txt        ${CMAKE_CURRENT_SOURCE_DIR}/resources/dlib-license.txt
      cpp-httplib.txt ${GULLIVER_THIRD_PARTY}/httplib/LICENSE
      sqlite.txt      ${CMAKE_CURRENT_SOURCE_DIR}/resources/sqlite.txt)
   set(gulliver_license_commands)
   set(gulliver_license_sources)
   list(LENGTH gulliver_licenses gulliver_license_count)
   math(EXPR gulliver_license_last "${gulliver_license_count} - 1")
   foreach(i RANGE 0 ${gulliver_license_last} 2)
      math(EXPR j "${i} + 1")
      list(GET gulliver_licenses ${i} name)
      list(GET gulliver_licenses ${j} source)
      list(APPEND gulliver_license_sources ${source})
      list(APPEND gulliver_license_commands
         COMMAND ${CMAKE_COMMAND} -E copy_if_different ${source} ${CMAKE_BINARY_DIR}/bin/licenses/${name})
   endforeach()
   add_custom_target(gulliver-licenses ALL
      COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/bin/licenses
      ${gulliver_license_commands}
      DEPENDS ${gulliver_license_sources}
      COMMENT "Copying the license texts")
   add_dependencies(gulliver-service gulliver-licenses)

endif()

# Le banc des modèles en C++ (bench/, depuis 7.15.0, porté depuis l’outil d’évaluation d’origine : feuille de route, partie 4) : la note de cybersécurité
# (sondes, détecteurs, note, comparaison, couverture des référentiels) et le conseil de la semaine, dont le
# programme conseil (7.19.0, à la place de tools/conseil_modeles.py) sert la mesure du lundi.
if (GULLIVER_PROGRAMS)
   add_library(gulliver-bench OBJECT bench/probe_detectors.cpp bench/cyber_score.cpp bench/model_compare.cpp
      bench/coverage_matrix.cpp bench/probe_runner.cpp bench/conseil_core.cpp bench/retrait_core.cpp
      bench/brain_json.cpp
      bench/brain.cpp bench/evaluators.cpp)
   target_compile_options(gulliver-bench PRIVATE ${GULLIVER_WARNINGS})
   add_executable(conseil bench/conseil_main.cpp $<TARGET_OBJECTS:gulliver-bench>)
   target_compile_options(conseil PRIVATE ${GULLIVER_WARNINGS})
   # Le retrait du dernier du classement après la mesure du lundi (7.20.0, à la place de tools/retrait_modeles.py).
   add_executable(retrait_modeles bench/retrait_main.cpp $<TARGET_OBJECTS:gulliver-bench> host/crypto.cpp
      host/tls_client.cpp host/tls_gate.cpp)
   gulliver_uses_swift(retrait_modeles)
   target_link_libraries(retrait_modeles PRIVATE gulliver_common gulliver_httplib)
   target_compile_options(retrait_modeles PRIVATE ${GULLIVER_WARNINGS})
   # L'épreuve des 40 questions (7.21.0, à la place de tools/epreuve_modeles.py) : ses expressions passent par
   # NSRegularExpression (ICU), pour lire les accents et les majuscules comme l'outil Python ; en Swift depuis 7.44.0
   # (bench/epreuve_core.swift, dans gulliver_swift).
   add_library(gulliver-epreuve OBJECT bench/epreuve_core.cpp host/spotlight.cpp)
   target_compile_options(gulliver-epreuve PRIVATE ${GULLIVER_WARNINGS})
   add_executable(epreuve bench/epreuve_main.cpp $<TARGET_OBJECTS:gulliver-epreuve> $<TARGET_OBJECTS:gulliver-bench>)
   target_compile_definitions(epreuve PRIVATE GULLIVER_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
   target_link_libraries(epreuve PRIVATE gulliver_common)
   gulliver_uses_swift(epreuve)
   target_compile_options(epreuve PRIVATE ${GULLIVER_WARNINGS})

   # Les outils des agents du Mac et du test de la page, qui parlent au service ou à son facteur (7.20.0, à la
   # place de mail_admin.py, modeles_installes.py et page_test/session.py).  Le client HTTPS est celui du
   # service (TLS d'Apple), le faux facteur des tests est tools/faux_smtp.h.
   add_executable(mail_admin tools/mail_admin.cpp host/mailer.cpp host/certificates.cpp host/crypto.cpp)
   target_link_libraries(mail_admin PRIVATE gulliver_common gulliver_sqlite)
   target_compile_options(mail_admin PRIVATE ${GULLIVER_WARNINGS})
   add_executable(modeles_installes tools/modeles_installes.cpp host/crypto.cpp host/tls_client.cpp host/tls_gate.cpp)
   gulliver_uses_swift(modeles_installes)
   target_link_libraries(modeles_installes PRIVATE gulliver_common gulliver_httplib)
   target_compile_options(modeles_installes PRIVATE ${GULLIVER_WARNINGS})
   # Le pont MCP (9.16.0) : un assistant du Mac lance les outils d'évaluation par ce programme.
   add_executable(gulliver_mcp tools/gulliver_mcp.cpp host/mcp_server.cpp host/crypto.cpp host/tls_client.cpp host/tls_gate.cpp $<TARGET_OBJECTS:gulliver-bench>)
   gulliver_uses_swift(gulliver_mcp)
   target_link_libraries(gulliver_mcp PRIVATE gulliver_common gulliver_httplib)
   target_compile_options(gulliver_mcp PRIVATE ${GULLIVER_WARNINGS})
   # Les mesures « comme un utilisateur » sur un service d'essai (7.22.0, à la place de tools/bench_service.py).
   add_executable(bench_service tools/bench_service.cpp host/crypto.cpp host/tls_client.cpp host/tls_gate.cpp)
   gulliver_uses_swift(bench_service)
   target_link_libraries(bench_service PRIVATE gulliver_common gulliver_httplib)
   target_compile_options(bench_service PRIVATE ${GULLIVER_WARNINGS})
   # La justesse de la recherche dans les documents, sur un service d'essai (7.22.0, à la place de tools/test_rag.py) ;
   # la mesure du lundi s'en sert, d'où sa place dans bin/.
   # Depuis 9.3.0, --corpus lit des documents réels avec le même extract_text() que le service (d'où doc_extract,
   # son lecteur de PDF par PDFKit, et le ZIP des .docx).
   add_executable(test_rag tools/test_rag.cpp host/crypto.cpp host/tls_client.cpp host/tls_gate.cpp
      host/doc_extract.cpp host/doc_extract_pdf.cpp)
   gulliver_uses_swift(test_rag)
   target_link_libraries(test_rag PRIVATE gulliver_common gulliver_httplib ZLIB::ZLIB icucore "-framework PDFKit" "-framework Quartz" "-framework CoreFoundation")
   target_compile_options(test_rag PRIVATE ${GULLIVER_WARNINGS})
   # Le surveillant du Mac, lancé en continu par launchd (7.24.0, à la place de tools/surveillant.py) ; dans bin/, il
   # est parmi les programmes protégés.
   add_executable(surveillant tools/surveillant_main.cpp host/mailer.cpp host/certificates.cpp host/crypto.cpp)
   target_link_libraries(surveillant PRIVATE gulliver_common gulliver_sqlite)
   target_compile_options(surveillant PRIVATE ${GULLIVER_WARNINGS})
   # Les textes de Tortue Tech et de Robby copiés dans la bibliothèque (9.37.0) ; dans bin/, il est parmi les
   # programmes protégés du surveillant.
   add_executable(bibliotheque_externe tools/bibliotheque_externe.cpp host/external_library.cpp host/content_guard.cpp
      host/crypto.cpp host/tls_client.cpp host/tls_gate.cpp)
   gulliver_uses_swift(bibliotheque_externe)
   target_link_libraries(bibliotheque_externe PRIVATE gulliver_common gulliver_sqlite gulliver_httplib)
   target_compile_options(bibliotheque_externe PRIVATE ${GULLIVER_WARNINGS})
   # Une valeur d'un document JSON pour les scripts shell (7.24.0, à la place de leurs « python3 -c »).
   add_executable(json_get tools/json_get.cpp)
   target_link_libraries(json_get PRIVATE gulliver_common)
   target_compile_options(json_get PRIVATE ${GULLIVER_WARNINGS})
   # Les tableaux des comparaisons avec les autres moteurs et les débordements de registres des noyaux Metal (7.25.0,
   # à la place des programmes Python de bench_moteurs.sh, justesse_moteurs.sh et gpu_debordements.sh).
   # La vérification qu'une traduction n'a changé que des commentaires (7.25.0, à la place de
   # macos/outils/comment_check.py).
   add_executable(comment_check tools/comment_check.cpp)
   target_link_libraries(comment_check PRIVATE gulliver_common)
   target_compile_options(comment_check PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(comment_check ${CMAKE_BINARY_DIR}/tools)
   add_executable(tableaux tools/tableaux.cpp)
   target_compile_options(tableaux PRIVATE ${GULLIVER_WARNINGS})
   # En Swift depuis 7.44.0 : un programme à lui seul (@main, d'où -parse-as-library).
   add_executable(debordements tools/debordements.swift)
   target_compile_options(debordements PRIVATE -parse-as-library -warnings-as-errors)
   # La veille des modèles du lundi à 1 h (7.23.0, à la place de tools/modeles_semaine.py).
   add_executable(modeles_semaine tools/modeles_semaine.cpp host/mailer.cpp host/certificates.cpp host/crypto.cpp
      host/tls_client.cpp host/tls_gate.cpp)
   gulliver_uses_swift(modeles_semaine)
   target_link_libraries(modeles_semaine PRIVATE gulliver_common gulliver_sqlite gulliver_httplib)
   target_compile_options(modeles_semaine PRIVATE ${GULLIVER_WARNINGS})
   add_executable(page_session tools/page_test/page_session.cpp host/crypto.cpp host/tls_client.cpp host/tls_gate.cpp)
   gulliver_uses_swift(page_session)
   target_link_libraries(page_session PRIVATE gulliver_common gulliver_httplib)
   target_compile_options(page_session PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(page_session ${CMAKE_BINARY_DIR}/tools)
endif()

if (GULLIVER_TESTS AND GULLIVER_PROGRAMS)
   # Les fichiers que le service écrit dans son dossier de modèles et lit dans ses imports, les
   # téléchargements, les réglages, l'accès web et le relais, avec des serveurs locaux.
   add_executable(test_host tests/test_host.cpp host/models.cpp host/hub.cpp host/approval_key.cpp host/store.cpp host/http_fetch.cpp
      host/crypto.cpp host/settings.cpp host/web_access.cpp host/certificates.cpp host/relay.cpp host/rag_engine.cpp
      host/pseudonyms.cpp host/pdf_render.cpp host/highlight.cpp host/markdown.cpp host/content_guard.cpp host/accounts.cpp host/tls_client.cpp host/tls_gate.cpp)
   gulliver_uses_swift(test_host)
   target_include_directories(test_host PRIVATE ${CMAKE_BINARY_DIR}/generated)
   target_link_libraries(test_host PRIVATE gulliver_common gulliver_sqlite ZLIB::ZLIB gulliver_httplib)
   target_compile_options(test_host PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_host ${CMAKE_BINARY_DIR}/tests)
   # La bibliothèque externe (9.37.0) : son index et ce que son programme fait des textes.
   add_executable(test_external_library tests/test_external_library.cpp host/external_library.cpp host/content_guard.cpp)
   target_link_libraries(test_external_library PRIVATE gulliver_common gulliver_sqlite)
   target_compile_options(test_external_library PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_external_library ${CMAKE_BINARY_DIR}/tests)
   # La recherche par les mots dans des documents donnés (7.30.0), et sa comparaison à celle de la page.
   add_executable(test_text_search tests/test_text_search.cpp host/text_search.cpp)
   target_link_libraries(test_text_search PRIVATE gulliver_common icucore "-framework CoreFoundation")
   target_compile_options(test_text_search PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_text_search ${CMAKE_BINARY_DIR}/tests)
   # Les outils de l'agent exécutés par le service (9.32.0), et leur comparaison à ceux de l'ancienne page.
   add_executable(test_agent_tools tests/test_agent_tools.cpp host/agent_tools.cpp)
   target_link_libraries(test_agent_tools PRIVATE gulliver_common icucore "-framework CoreFoundation")
   target_compile_options(test_agent_tools PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_agent_tools ${CMAKE_BINARY_DIR}/tests)
   # Les balises des contenus donnés au modèle (7.31.0), et leur comparaison à celles de la page.
   add_executable(test_spotlight tests/test_spotlight.cpp host/spotlight.cpp)
   target_link_libraries(test_spotlight PRIVATE gulliver_common)
   target_compile_options(test_spotlight PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_spotlight ${CMAKE_BINARY_DIR}/tests)
   # Les titres des discussions préparés par le service (7.35.0).
   add_executable(test_titles tests/test_titles.cpp host/titles.cpp)
   target_link_libraries(test_titles PRIVATE gulliver_common)
   gulliver_uses_swift(test_titles)
   target_compile_options(test_titles PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_titles ${CMAKE_BINARY_DIR}/tests)
   # La décision de la boucle de l'agent (host/agent_loop.h).
   add_executable(test_agent_loop tests/test_agent_loop.cpp host/agent_loop.cpp host/titles.cpp)
   target_link_libraries(test_agent_loop PRIVATE gulliver_common)
   gulliver_uses_swift(test_agent_loop)
   target_compile_options(test_agent_loop PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_agent_loop ${CMAKE_BINARY_DIR}/tests)
   # Les règles de texte de la mémoire tenue par le service (7.36.0).
   add_executable(test_prompt tests/test_prompt.cpp host/prompt.cpp host/spotlight.cpp host/titles.cpp host/summary.cpp)
   target_link_libraries(test_prompt PRIVATE gulliver_common)
   gulliver_uses_swift(test_prompt)
   target_compile_options(test_prompt PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_prompt ${CMAKE_BINARY_DIR}/tests)

   add_executable(test_summary tests/test_summary.cpp host/summary.cpp host/titles.cpp)
   target_link_libraries(test_summary PRIVATE gulliver_common)
   gulliver_uses_swift(test_summary)
   target_compile_options(test_summary PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_summary ${CMAKE_BINARY_DIR}/tests)

   add_executable(test_memory tests/test_memory.cpp host/memory.cpp host/titles.cpp)
   target_link_libraries(test_memory PRIVATE gulliver_common)
   gulliver_uses_swift(test_memory)
   target_compile_options(test_memory PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_memory ${CMAKE_BINARY_DIR}/tests)
   # test_model_file : fichiers de modèle abîmés ; test_engine_api : l'interface C d'une bibliothèque de moteur.
   # perplexity_runtime : la justesse comparée à llama-perplexity (fork pour macOS).
   foreach (t test_qkernels test_runtime test_tokenizer engine_chat bench_runtime perplexity_runtime test_expert_uses test_model_file
         test_engine_api)
      if (t STREQUAL "engine_chat" OR t STREQUAL "test_engine_api")
         add_executable(${t} tests/${t}.cpp)
         target_link_libraries(${t} PRIVATE gulliver_common)
      else()
         add_executable(${t} tests/${t}.cpp engine/cpu_runtime.cpp engine/cpu_qwen4.cpp engine/cpu_mistral5.cpp engine/cpu_olala.cpp engine/cpu_runtime_metal.cpp engine/metal_device.cpp
            engine/model_config.cpp engine/model_file.cpp $<TARGET_OBJECTS:gulliver-kernels> common/system_info.cpp)
         target_link_libraries(${t} PRIVATE Threads::Threads)
         gulliver_engine_uses_swift(${t})
      endif()
      gulliver_output_dir(${t} ${CMAKE_BINARY_DIR}/tests)
   endforeach()
   # apprenti_runtime : ce qu'un petit modèle qui écrit d'avance les tokens d'un grand ferait gagner (2026-12-03).
   add_executable(apprenti_runtime tests/apprenti_runtime.cpp engine/chat_format.cpp engine/cpu_runtime.cpp engine/cpu_qwen4.cpp engine/cpu_mistral5.cpp engine/cpu_olala.cpp
      engine/cpu_runtime_metal.cpp engine/metal_device.cpp engine/model_config.cpp engine/model_file.cpp
      $<TARGET_OBJECTS:gulliver-kernels> common/system_info.cpp)
   target_link_libraries(apprenti_runtime PRIVATE gulliver_common Threads::Threads)
   gulliver_engine_uses_swift(apprenti_runtime)
   target_compile_options(apprenti_runtime PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(apprenti_runtime ${CMAKE_BINARY_DIR}/tests)
   # L'atelier, étape 1 : le grand modèle écrit les leçons de son apprenti (2026-12-04).  Dans bin/, sous la
   # protection du surveillant (calcul de plusieurs heures).
   add_executable(atelier_maitre atelier/maitre.cpp engine/chat_format.cpp engine/cpu_runtime.cpp engine/cpu_qwen4.cpp engine/cpu_mistral5.cpp engine/cpu_olala.cpp
      engine/cpu_runtime_metal.cpp engine/metal_device.cpp engine/model_config.cpp engine/model_file.cpp
      $<TARGET_OBJECTS:gulliver-kernels> common/system_info.cpp)
   target_link_libraries(atelier_maitre PRIVATE gulliver_common Threads::Threads)
   gulliver_engine_uses_swift(atelier_maitre)
   target_compile_options(atelier_maitre PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(atelier_maitre ${CMAKE_BINARY_DIR}/bin)
   # L'atelier, étape 2 : l'élève affiné sur les leçons du maître (2026-12-04), dans bin/ comme le maître.
   add_executable(atelier_eleve atelier/eleve.cpp engine/cpu_runtime.cpp engine/cpu_qwen4.cpp engine/cpu_mistral5.cpp engine/cpu_olala.cpp engine/cpu_runtime_metal.cpp
      engine/metal_device.cpp engine/model_config.cpp engine/model_file.cpp $<TARGET_OBJECTS:gulliver-kernels>
      common/system_info.cpp)
   target_link_libraries(atelier_eleve PRIVATE gulliver_common Threads::Threads "-framework Accelerate")
   gulliver_engine_uses_swift(atelier_eleve)
   target_compile_options(atelier_eleve PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(atelier_eleve ${CMAKE_BINARY_DIR}/bin)
   # Les leçons tirées du jeu Eux : demandes des conseillers et du maire, décisions jugées et triées (2026-12-23).
   add_executable(atelier_eux atelier/eux_main.cpp)
   target_link_libraries(atelier_eux PRIVATE gulliver_common Threads::Threads)
   target_compile_options(atelier_eux PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(atelier_eux ${CMAKE_BINARY_DIR}/bin)
   add_executable(test_atelier_eux tests/test_atelier_eux.cpp)
   target_link_libraries(test_atelier_eux PRIVATE gulliver_common Threads::Threads)
   target_compile_options(test_atelier_eux PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_atelier_eux ${CMAKE_BINARY_DIR}/tests)
   # Les leçons tirées de sources : extraits trouvés par les mots, dans la forme exacte des demandes de Gulliver (2026-12-24).
   set(ATELIER_SOURCES_DEPS host/prompt.cpp host/spotlight.cpp host/titles.cpp host/summary.cpp host/rag_engine.cpp)
   add_executable(atelier_sources atelier/sources_main.cpp ${ATELIER_SOURCES_DEPS} host/doc_extract.cpp host/doc_extract_pdf.cpp
      host/crypto.cpp)
   gulliver_uses_swift(atelier_sources)
   target_link_libraries(atelier_sources PRIVATE gulliver_common ZLIB::ZLIB icucore "-framework PDFKit" "-framework Quartz"
      "-framework CoreFoundation")
   target_compile_options(atelier_sources PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(atelier_sources ${CMAKE_BINARY_DIR}/bin)
   add_executable(test_atelier_sources tests/test_atelier_sources.cpp ${ATELIER_SOURCES_DEPS})
   gulliver_uses_swift(test_atelier_sources)
   target_link_libraries(test_atelier_sources PRIVATE gulliver_common icucore)
   target_compile_options(test_atelier_sources PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_atelier_sources ${CMAKE_BINARY_DIR}/tests)
   # Les noyaux Metal comparés au processeur, sur des données aléatoires (portage macOS).
   # Les tampons de l'atelier : un tableau de flottants dont la mémoire vient du GPU (chantier X9, étape 2).
   add_executable(test_atelier_tampon tests/test_atelier_tampon.cpp engine/metal_device.cpp
      $<TARGET_OBJECTS:gulliver-kernels>)
   target_compile_options(test_atelier_tampon PRIVATE ${GULLIVER_WARNINGS})
   target_link_libraries(test_atelier_tampon PRIVATE gulliver_common Threads::Threads "-framework Accelerate")
   gulliver_engine_uses_swift(test_atelier_tampon)
   gulliver_output_dir(test_atelier_tampon ${CMAKE_BINARY_DIR}/tests)
   # Un GGUF refait autour de matrices changées de format (Q4_K_M vers Q8_0), le reste recopié tel quel.
   add_executable(test_atelier_reecrire tests/test_atelier_reecrire.cpp engine/model_file.cpp
      $<TARGET_OBJECTS:gulliver-kernels>)
   target_compile_options(test_atelier_reecrire PRIVATE ${GULLIVER_WARNINGS})
   target_link_libraries(test_atelier_reecrire PRIVATE gulliver_common Threads::Threads "-framework Accelerate")
   gulliver_output_dir(test_atelier_reecrire ${CMAKE_BINARY_DIR}/tests)
   add_executable(test_metal tests/test_metal.cpp engine/metal_device.cpp $<TARGET_OBJECTS:gulliver-kernels>
      common/system_info.cpp)
   target_compile_options(test_metal PRIVATE ${GULLIVER_WARNINGS})
   target_link_libraries(test_metal PRIVATE Threads::Threads)
   gulliver_engine_uses_swift(test_metal)
   gulliver_output_dir(test_metal ${CMAKE_BINARY_DIR}/tests)
   # L'empreinte SHA-256 du moteur (CommonCrypto) et celle des images (fork pour macOS).
   add_executable(test_image_input tests/test_image_input.cpp engine/image_input.cpp)
   target_compile_options(test_image_input PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_image_input ${CMAKE_BINARY_DIR}/tests)
   # Le format de chat des agents : les prompts avec outils, et les appels d'outils relus.
   add_executable(test_chat_format tests/test_chat_format.cpp engine/chat_format.cpp)
   gulliver_output_dir(test_chat_format ${CMAKE_BINARY_DIR}/tests)
   # Les comptes sur un service d'essai, avec un faux facteur (7.18.0, à la place de tools/test_comptes.py).
   add_executable(test_comptes tests/test_comptes.cpp host/external_library.cpp host/crypto.cpp host/tls_client.cpp host/tls_gate.cpp)
   gulliver_uses_swift(test_comptes)
   target_link_libraries(test_comptes PRIVATE gulliver_common gulliver_sqlite gulliver_httplib)
   target_compile_options(test_comptes PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_comptes ${CMAKE_BINARY_DIR}/tests)
   # Le mail à l'administrateur (bin/mail_admin, 7.20.0), sur un faux dossier et un faux facteur.
   add_executable(test_mail_admin tests/test_mail_admin.cpp host/crypto.cpp)
   target_link_libraries(test_mail_admin PRIVATE gulliver_common gulliver_sqlite)
   target_compile_options(test_mail_admin PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_mail_admin ${CMAKE_BINARY_DIR}/tests)
   add_dependencies(test_mail_admin mail_admin)
   # Le surveillant, sur une demi-heure ramenée à 40 secondes et des « yes » (7.24.0, à la place de
   # tools/test_surveillant.py) ; environ une minute et trois cœurs, hors du test complet.
   add_executable(test_surveillant tests/test_surveillant.cpp host/mailer.cpp host/certificates.cpp host/crypto.cpp)
   target_link_libraries(test_surveillant PRIVATE gulliver_common gulliver_sqlite)
   target_compile_options(test_surveillant PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_surveillant ${CMAKE_BINARY_DIR}/tests)
   # La description de l'interface (web/openapi.json, écrite à la main depuis 7.16.0) contre les routes du service.
   add_executable(test_model_assess tests/test_model_assess.cpp host/model_assess.cpp)
   target_link_libraries(test_model_assess PRIVATE gulliver_common)
   target_compile_options(test_model_assess PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_model_assess ${CMAKE_BINARY_DIR}/tests)
   # Le flux du tableau de bord et le registre des demandes, sans service ; environ six secondes.
   add_executable(test_state_feed tests/test_state_feed.cpp host/state_feed.cpp host/request_book.cpp)
   target_link_libraries(test_state_feed PRIVATE gulliver_common Threads::Threads)
   target_compile_options(test_state_feed PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_state_feed ${CMAKE_BINARY_DIR}/tests)

   add_executable(test_openapi tests/test_openapi.cpp)
   target_compile_options(test_openapi PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_openapi ${CMAKE_BINARY_DIR}/tests)
   # Les tests du banc des modèles (bench/), chacun comparé à la sortie de l'outil Python d'origine sur des
   # données réelles (bench/tests/fixtures).
   foreach (t test_bench_detectors test_bench_score test_bench_compare test_bench_coverage test_bench_runner
         test_bench_conseil_core test_bench_conseil_cli test_bench_conseil_md test_bench_retrait test_bench_brain_json test_bench_brain test_bench_evaluators)
      add_executable(${t} tests/${t}.cpp $<TARGET_OBJECTS:gulliver-bench>)
      target_compile_options(${t} PRIVATE ${GULLIVER_WARNINGS})
      gulliver_output_dir(${t} ${CMAKE_BINARY_DIR}/tests)
   endforeach()
   # Le cerveau tenu par Claude, avec un faux programme `claude`.
   add_executable(test_claude_brain tests/test_claude_brain.cpp host/claude_brain.cpp $<TARGET_OBJECTS:gulliver-bench>)
   target_link_libraries(test_claude_brain PRIVATE gulliver_common)
   target_compile_options(test_claude_brain PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_claude_brain ${CMAKE_BINARY_DIR}/tests)
   # Les campagnes d'évaluation, avec un faux moteur et un faux cerveau.
   add_executable(test_campaigns tests/test_campaigns.cpp host/campaigns.cpp host/campaign_report.cpp host/store.cpp $<TARGET_OBJECTS:gulliver-bench>)
   target_link_libraries(test_campaigns PRIVATE gulliver_common gulliver_sqlite)
   target_compile_options(test_campaigns PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_campaigns ${CMAKE_BINARY_DIR}/tests)
   # Le contrôle des fichiers d'un modèle et les questionnaires publics, avec de faux fichiers et un faux réseau.
   add_executable(test_model_check tests/test_model_check.cpp host/model_check.cpp host/benchmarks.cpp host/crypto.cpp)
   target_link_libraries(test_model_check PRIVATE gulliver_common)
   target_compile_options(test_model_check PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_model_check ${CMAKE_BINARY_DIR}/tests)
   # Le pont MCP : le protocole avec un faux service, puis le vrai programme devant un dossier sans service.
   add_executable(test_mcp tests/test_mcp.cpp host/mcp_server.cpp $<TARGET_OBJECTS:gulliver-bench>)
   gulliver_uses_swift(test_mcp)
   target_link_libraries(test_mcp PRIVATE gulliver_common)
   target_compile_options(test_mcp PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_mcp ${CMAKE_BINARY_DIR}/tests)
   add_dependencies(test_mcp gulliver_mcp)
   # Le rapport d'une évaluation, sur un résultat fabriqué, en Markdown, en Word et en classeur.
   add_executable(test_campaign_report tests/test_campaign_report.cpp host/campaign_report.cpp host/office_file.cpp)
   target_link_libraries(test_campaign_report PRIVATE gulliver_common ZLIB::ZLIB)
   target_compile_options(test_campaign_report PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_campaign_report ${CMAKE_BINARY_DIR}/tests)
   add_executable(test_bench_epreuve tests/test_bench_epreuve.cpp $<TARGET_OBJECTS:gulliver-epreuve>)
   target_compile_definitions(test_bench_epreuve PRIVATE GULLIVER_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
   target_link_libraries(test_bench_epreuve PRIVATE gulliver_common)
   gulliver_uses_swift(test_bench_epreuve)
   target_compile_options(test_bench_epreuve PRIVATE ${GULLIVER_WARNINGS})
   gulliver_output_dir(test_bench_epreuve ${CMAKE_BINARY_DIR}/tests)
endif()
