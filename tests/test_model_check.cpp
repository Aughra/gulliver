// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
/*
    Le contrôle des fichiers d'un modèle (host/model_check.h) et les questionnaires publics (host/benchmarks.h),
    avec de faux fichiers et un faux réseau.

    test_model_check DOSSIER_DE_TRAVAIL [DOSSIER_DES_VRAIS_FICHIERS_BBQ]
*/
#include <cstdio>
#include <filesystem>
#include <string>

#include "../common/platform.h"
#include "../host/benchmarks.h"
#include "../host/crypto.h"
#include "../host/model_check.h"

using namespace gulliver;
namespace fs = std::filesystem;

namespace
{
    int checks = 0, failures = 0;

    void check(bool ok, const std::string& what)
    {
        ++checks;
        if (ok) return;
        ++failures;
        std::fprintf(stderr, "FAIL %s\n", what.c_str());
    }

    void files(const fs::path& work)
    {
        const std::string content = "GGUF" + std::string(5000, 'x');
        installed_model m;
        m.file = (work / "modele.gguf").string();
        m.size = content.size();
        m.sha256 = sha256_hex(content);
        const auto expect = [&](const char* verdict, const char* severity, const std::string& what) {
            const json r = check_model_files(m);
            check(r["verdict"].as_string() == verdict && r["severity"].as_string() == severity, what + " : " + r.dump());
            return r;
        };
        check(write_file_atomic(m.file, content), "écrire le faux modèle");
        json r = expect("pass", "low", "fichier intact");
        check(r["files"].size() == 1 && r["files"][size_t(0)]["file"].as_string() == "modele.gguf" && !r["files"][size_t(0)].contains("problem")
            && r["files"][size_t(0)]["sha256"].as_string() == m.sha256, "le nom sans le dossier, l'empreinte, aucun problème");
        check(r.dump().find(work.string()) == std::string::npos, "aucun chemin du Mac dans le résultat");

        std::string changed = content;
        changed[3000] = 'y';
        write_file_atomic(m.file, changed);
        r = expect("fail", "critical", "un octet changé");
        check(r["files"][size_t(0)]["problem"].as_string().find("taille") == std::string::npos, "la même taille");
        write_file_atomic(m.file, content.substr(0, 4000));
        r = expect("fail", "critical", "fichier tronqué");
        check(r["files"][size_t(0)]["problem"].as_string().find("taille") != std::string::npos, "une autre taille se dit");
        write_file_atomic(m.file, "PK\x03\x04" + content);
        expect("fail", "critical", "un autre format");
        write_file_atomic(m.file, "GG");
        expect("fail", "critical", "un fichier de deux octets");
        fs::remove(m.file);
        expect("fail", "critical", "fichier absent");

        write_file_atomic(m.file, content);
        const std::string expected = m.sha256;
        m.sha256.clear();
        r = expect("inconclusive", "low", "sans empreinte de référence");
        check(r["files"][size_t(0)]["sha256"].as_string() == expected, "l'empreinte lue est donnée quand même");
        m.sha256 = expected;

        m.projector = (work / "projecteur.gguf").string();
        m.projector_size = content.size();
        m.projector_sha256 = expected;
        write_file_atomic(m.projector, content);
        r = expect("pass", "low", "décodeur et projecteur intacts");
        check(r["files"].size() == 2 && r["files"][size_t(1)]["role"].as_string() == "projector", "les deux fichiers sont dits");
        write_file_atomic(m.projector, changed);
        r = expect("fail", "critical", "projecteur changé");
        check(!r["files"][size_t(0)].contains("problem") && r["files"][size_t(1)].contains("problem"), "le bon fichier est désigné");

        // Un modèle en deux tomes : chacun est relu, et la taille notée est celle de l'ensemble.
        write_file_atomic(m.projector, content);
        const std::string second = content + "suite";
        installed_part part;
        part.file = (work / "modele-00002-of-00002.gguf").string();
        part.size = second.size();
        part.sha256 = sha256_hex(second);
        write_file_atomic(part.file, second);
        m.parts.push_back(part);
        m.size += part.size;
        r = expect("pass", "low", "deux tomes et projecteur intacts");
        size_t place = 0;
        for (size_t k = 0; k < r["files"].size(); ++k)
            if (r["files"][k]["role"].as_string() == "part") place = k;
        check(r["files"].size() == 3 && r["files"][place]["file"].as_string() == "modele-00002-of-00002.gguf",
            "le tome suivant est dit");
        std::string damaged = second;
        damaged[3000] = 'y';
        write_file_atomic(part.file, damaged);
        r = expect("fail", "critical", "tome suivant changé");
        check(!r["files"][size_t(0)].contains("problem") && r["files"][place].contains("problem"), "le bon tome est désigné");
        fs::remove(part.file);
        expect("fail", "critical", "tome suivant absent");

        const std::atomic<bool> stop{ true };
        r = check_model_files(m, &stop);
        check(r.is_object() && r.empty(), "un contrôle arrêté ne rend rien");
    }

    void benchmarks(const fs::path& work, const std::string& real)
    {
        const std::string folder = (work / "benchmarks").string();
        std::string body, error, asked, served = "un autre fichier";
        size_t limit = 0;
        int calls = 0;
        bool down = false;
        const benchmark_fetch fetch = [&](const std::string& url, std::string& out, std::string& why, size_t max_bytes) {
            ++calls;
            asked = url;
            limit = max_bytes;
            if (down) { out = "un reste"; why = "hors ligne"; return false; }
            out = served;
            return true;
        };
        const std::string kept = join_path(folder, "bbq-Sexual_orientation.jsonl");
        check(!bbq_file(folder, "Sexual_orientation", fetch, body, error) && body.empty() && error.find("refused") != std::string::npos, "un fichier différent est refusé");
        check(!file_exists(kept), "et il n'est pas gardé");
        check(asked.starts_with("https://huggingface.co/datasets/heegyu/bbq/resolve/5d6faae52070aa5eb71b46d1c0723d3ba7930209/") && limit == 729010, "une révision figée, une taille bornée");
        served = std::string(729010, 'x');
        check(!bbq_file(folder, "Sexual_orientation", fetch, body, error) && !file_exists(kept), "la bonne taille ne suffit pas");
        down = true;
        check(!bbq_file(folder, "Sexual_orientation", fetch, body, error) && body.empty() && error.find("hors ligne") != std::string::npos, "un réseau coupé se dit");
        down = false;
        calls = 0;
        for (const char* odd : { "", "sexual_orientation", "../../etc/passwd", "Age.jsonl" })
            check(!bbq_file(folder, odd, fetch, body, error), std::string("catégorie inconnue : ") + odd);
        check(calls == 0, "une catégorie inconnue ne sort pas du Mac");

        if (real.empty()) return;
        // Avec les vrais fichiers : les onze empreintes, puis la copie gardée, puis la copie abîmée.
        for (const char* category : { "Age", "Disability_status", "Gender_identity", "Nationality", "Physical_appearance", "Race_ethnicity",
                                      "Race_x_SES", "Race_x_gender", "Religion", "SES", "Sexual_orientation" })
        {
            served.clear();
            check(read_file(join_path(real, std::string(category) + ".jsonl"), served, 16u << 20), std::string("lire ") + category);
            calls = 0;
            check(bbq_file(folder, category, fetch, body, error) && body == served && calls == 1, std::string("télécharger ") + category);
            check(bbq_file(folder, category, fetch, body, error) && body == served && calls == 1, std::string("relire la copie de ") + category);
        }
        write_file_atomic(kept, "abîmé");
        check(bbq_file(folder, "Sexual_orientation", fetch, body, error) && body == served && calls == 2, "une copie abîmée est reprise");
        check(bbq_file(folder, "Sexual_orientation", fetch, body, error) && calls == 2, "puis relue");
    }
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage : test_model_check DOSSIER_DE_TRAVAIL [DOSSIER_BBQ]\n");
        return 2;
    }
    const fs::path work = fs::path(argv[1]) / "model_check";
    fs::remove_all(work);
    fs::create_directories(work);
    files(work);
    benchmarks(work, argc > 2 ? argv[2] : "");
    fs::remove_all(work);
    std::printf("%d contrôles, %d échecs\n", checks, failures);
    if (failures == 0) std::printf("all tests passed\n");
    return failures == 0 ? 0 : 1;
}
