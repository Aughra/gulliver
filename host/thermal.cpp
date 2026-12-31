// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

// La température de la puce du Mac (fork pour macOS, 2026-11-22) : voir thermal.h et macos/temperature.  Le relevé
// de la puce est en Swift (thermal.swift, Gulliver 7.42.0 ; avant : thermal.mm) ; la cadence, la charge du processeur
// et du GPU et l'historique restent ici, en C++.
#include "thermal.h"

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <mach/mach.h>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <mutex>
#include <sstream>
#include <thread>

extern "C" long gulliver_chip_sample(long* state, double* max_c, double* mean_c);

namespace gulliver
{
    namespace
    {
        chip_thermal sample()
        {
            static const char* const states[] = { "nominal", "fair", "serious", "critical" };
            chip_thermal t;
            long state = -1;
            t.sensors = static_cast<int>(gulliver_chip_sample(&state, &t.max_c, &t.mean_c));
            if (state >= 0 && state < 4) t.state = states[state];
            return t;
        }
    }

    chip_thermal read_chip_thermal()
    {
        static std::mutex m;
        static chip_thermal last;
        static std::chrono::steady_clock::time_point when;
        std::lock_guard<std::mutex> lock(m);
        const auto now = std::chrono::steady_clock::now();
        if (when.time_since_epoch().count() == 0 || now - when >= std::chrono::seconds(2))
        {
            last = sample();
            when = now;
        }
        return last;
    }

    namespace
    {
        std::mutex history_m;
        std::deque<thermal_sample> history;
        const size_t history_most = static_cast<size_t>(thermal_keep_minutes) * 60 / thermal_period;
        std::string history_file;   // vide : la mémoire seule
        size_t file_lines = 0;

        // Une ligne du fichier : « secondes max moyenne état processeur gpu », séparés par des tabulations.
        std::string sample_line(const thermal_sample& s)
        {
            char buf[160];
            std::snprintf(buf, sizeof(buf), "%lld\t%.2f\t%.2f\t%s\t%.1f\t%.1f\n", s.time, s.max_c, s.mean_c,
                s.state.empty() ? "-" : s.state.c_str(), s.cpu, s.gpu);
            return buf;
        }

        // Les relevés du fichier encore dans la fenêtre gardée ; le fichier est réécrit avec eux seuls.
        void load_history()
        {
            std::ifstream in(history_file);
            const long long since = static_cast<long long>(std::time(nullptr)) - 60LL * thermal_keep_minutes;
            std::string line;
            while (std::getline(in, line))
            {
                std::istringstream f(line);
                thermal_sample s;
                if (!(f >> s.time >> s.max_c >> s.mean_c >> s.state >> s.cpu >> s.gpu) || s.time < since) continue;
                if (s.state == "-") s.state.clear();
                history.push_back(s);
            }
            while (history.size() > history_most) history.pop_front();
            const std::string tmp = history_file + ".tmp";
            {
                std::ofstream out(tmp, std::ios::trunc);
                for (const auto& s : history) out << sample_line(s);
            }
            std::rename(tmp.c_str(), history_file.c_str());
            file_lines = history.size();
        }

        // Ajoute un relevé au fichier ; quand il a deux fois plus de lignes que la fenêtre, il est réécrit.
        void save_sample(const thermal_sample& s)
        {
            if (history_file.empty()) return;
            if (++file_lines > 2 * history_most)
            {
                const std::string tmp = history_file + ".tmp";
                {
                    std::ofstream out(tmp, std::ios::trunc);
                    for (const auto& h : history) out << sample_line(h);
                }
                std::rename(tmp.c_str(), history_file.c_str());
                file_lines = history.size();
                return;
            }
            std::ofstream(history_file, std::ios::app) << sample_line(s);
        }
    }

    namespace
    {
        // Les tics de tous les cœurs : occupés et total.
        void cpu_ticks(unsigned long long& busy, unsigned long long& total)
        {
            natural_t n = 0;
            processor_info_array_t info = nullptr;
            mach_msg_type_number_t count = 0;
            busy = total = 0;
            if (host_processor_info(mach_host_self(), PROCESSOR_CPU_LOAD_INFO, &n, &info, &count) != KERN_SUCCESS) return;
            for (natural_t i = 0; i < n; ++i)
            {
                const integer_t* t = info + i * CPU_STATE_MAX;
                const unsigned long long used = static_cast<unsigned long long>(t[CPU_STATE_USER])
                    + static_cast<unsigned long long>(t[CPU_STATE_SYSTEM]) + static_cast<unsigned long long>(t[CPU_STATE_NICE]);
                busy += used;
                total += used + static_cast<unsigned long long>(t[CPU_STATE_IDLE]);
            }
            vm_deallocate(mach_task_self(), reinterpret_cast<vm_address_t>(info), count * sizeof(integer_t));
        }

        // L'utilisation du GPU en %, que macOS publie dans les statistiques de l'IOAccelerator ; -1 sans elle.
        int gpu_use()
        {
            io_iterator_t it;
            if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching("IOAccelerator"), &it) != KERN_SUCCESS)
                return -1;
            int use = -1;
            io_object_t o;
            while ((o = IOIteratorNext(it)))
            {
                CFTypeRef stats = IORegistryEntryCreateCFProperty(o, CFSTR("PerformanceStatistics"), kCFAllocatorDefault, 0);
                if (stats && CFGetTypeID(stats) == CFDictionaryGetTypeID())
                {
                    const auto v = static_cast<CFNumberRef>(CFDictionaryGetValue(static_cast<CFDictionaryRef>(stats),
                        CFSTR("Device Utilization %")));
                    int x = 0;
                    if (v && CFNumberGetValue(v, kCFNumberIntType, &x) && x > use) use = x;
                }
                if (stats) CFRelease(stats);
                IOObjectRelease(o);
            }
            IOObjectRelease(it);
            return use;
        }
    }

    namespace
    {
        // Les octets lus sur tous les disques, que macOS compte dans les statistiques d'IOBlockStorageDriver.
        unsigned long long disk_bytes_read()
        {
            io_iterator_t it;
            if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching("IOBlockStorageDriver"), &it) != KERN_SUCCESS)
                return 0;
            unsigned long long total = 0;
            io_object_t o;
            while ((o = IOIteratorNext(it)))
            {
                CFTypeRef stats = IORegistryEntryCreateCFProperty(o, CFSTR("Statistics"), kCFAllocatorDefault, 0);
                if (stats && CFGetTypeID(stats) == CFDictionaryGetTypeID())
                {
                    const auto v = static_cast<CFNumberRef>(CFDictionaryGetValue(static_cast<CFDictionaryRef>(stats),
                        CFSTR("Bytes (Read)")));
                    long long x = 0;
                    if (v && CFNumberGetValue(v, kCFNumberLongLongType, &x) && x > 0) total += static_cast<unsigned long long>(x);
                }
                if (stats) CFRelease(stats);
                IOObjectRelease(o);
            }
            IOObjectRelease(it);
            return total;
        }

        // La demande et la réponse du pilote AppleSMC, dont Apple ne publie pas la forme (80 octets).
        struct smc_message
        {
            uint32_t key = 0;
            uint8_t version[8] = {};        // six octets et deux d'alignement
            uint8_t limits[16] = {};
            uint32_t size = 0, type = 0;
            uint8_t attributes[4] = {};     // un octet et trois d'alignement
            uint8_t result = 0, status = 0, command = 0;
            uint32_t index = 0;
            uint8_t bytes[32] = {};
        };
        static_assert(sizeof(smc_message) == 80);

        // La puissance de tout le Mac en watts (clé « PSTR », un float), sans droits d'administrateur ; -1 sans elle.
        double system_watts()
        {
            static const io_connect_t smc = [] {
                io_connect_t c = 0;
                const io_service_t s = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("AppleSMC"));
                if (!s) return io_connect_t(0);
                if (IOServiceOpen(s, mach_task_self(), 0, &c) != KERN_SUCCESS) c = 0;
                IOObjectRelease(s);
                return c;
            }();
            if (!smc) return -1;
            smc_message in, out;
            in.key = 'P' << 24 | 'S' << 16 | 'T' << 8 | 'R';
            in.size = 4;
            in.command = 5;     // lire une clé
            size_t n = sizeof(out);
            if (IOConnectCallStructMethod(smc, 2, &in, sizeof(in), &out, &n) != KERN_SUCCESS || out.result != 0) return -1;
            float watts = 0;
            std::memcpy(&watts, out.bytes, sizeof(watts));
            return watts > 0 && watts < 1000 ? watts : -1;
        }
    }

    machine_counters read_machine_counters()
    {
        machine_counters c;
        cpu_ticks(c.cpu_busy, c.cpu_total);
        c.disk_read = disk_bytes_read();
        c.gpu = gpu_use();
        c.watts = system_watts();
        return c;
    }

    void start_thermal_history(const std::string& file)
    {
        static std::once_flag once;
        std::call_once(once, [file] {
            if (!file.empty())
            {
                std::lock_guard<std::mutex> lock(history_m);
                history_file = file;
                load_history();
            }
            /*
                Un fil détaché pour la vie du service : toutes les dix secondes, l'utilisation du GPU ; toutes les
                thermal_period secondes (et dix secondes après le démarrage, pour un premier point), un relevé : la
                température du moment, la charge moyenne du processeur (ses compteurs de temps depuis le relevé
                précédent) et celle du GPU (la moyenne des lectures de la période).
            */
            std::thread([] {
                unsigned long long busy0 = 0, total0 = 0;
                cpu_ticks(busy0, total0);
                double gpu_sum = 0;
                int gpu_count = 0;
                auto last = std::chrono::steady_clock::now();
                bool first = true;
                for (;;)
                {
                    std::this_thread::sleep_for(std::chrono::seconds(10));
                    const int g = gpu_use();
                    if (g >= 0)
                    {
                        gpu_sum += g;
                        ++gpu_count;
                    }
                    const auto now = std::chrono::steady_clock::now();
                    if (!first && now - last < std::chrono::seconds(thermal_period)) continue;
                    first = false;
                    last = now;
                    unsigned long long busy = 0, total = 0;
                    cpu_ticks(busy, total);
                    const chip_thermal t = read_chip_thermal();
                    thermal_sample s;
                    s.time = static_cast<long long>(std::time(nullptr));
                    s.max_c = t.max_c;
                    s.mean_c = t.mean_c;
                    s.state = t.state;
                    if (total > total0) s.cpu = 100.0 * static_cast<double>(busy - busy0) / static_cast<double>(total - total0);
                    if (gpu_count > 0) s.gpu = gpu_sum / gpu_count;
                    busy0 = busy;
                    total0 = total;
                    gpu_sum = 0;
                    gpu_count = 0;
                    if (t.sensors == 0 && s.cpu < 0 && s.gpu < 0) continue;
                    std::lock_guard<std::mutex> lock(history_m);
                    history.push_back(s);
                    while (history.size() > history_most) history.pop_front();
                    save_sample(s);
                }
            }).detach();
        });
    }

    std::vector<thermal_sample> thermal_history(int minutes)
    {
        const long long since = static_cast<long long>(std::time(nullptr)) - 60LL * minutes;
        std::lock_guard<std::mutex> lock(history_m);
        std::vector<thermal_sample> out;
        for (const auto& s : history)
            if (s.time >= since) out.push_back(s);
        return out;
    }
}
