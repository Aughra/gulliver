// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
// Le portier TLS du serveur local, par Network.framework (fork pour macOS) : la classe C++ de tls_gate.h, dont le
// travail est fait en Swift (tls_gate.swift, Gulliver 7.43.0 ; avant : tls_gate.mm), et les dossiers privés des
// prises Unix.

#include "tls_gate.h"

#include <climits>
#include <cstring>

#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

extern "C"
{
    void* gulliver_gate_create(const void* identity, const void* chain);
    long gulliver_gate_listen(void* gate, const char* host, long port, const char* backend, long* code);
    void gulliver_gate_stop(void* gate);
    void gulliver_gate_release(void* gate);
}

namespace gulliver
{
    struct tls_gate::impl
    {
        void* gate = nullptr;
    };

    tls_gate::tls_gate(SecIdentityRef identity, CFArrayRef chain) : p_(new impl)
    {
        p_->gate = gulliver_gate_create(identity, chain);
    }

    tls_gate::~tls_gate()
    {
        stop();
        gulliver_gate_release(p_->gate);
    }

    bool tls_gate::listen(const std::string& host, int port, const std::string& backend_path, std::string& error)
    {
        long code = 0;
        const long r = gulliver_gate_listen(p_->gate, host.c_str(), port, backend_path.c_str(), &code);
        if (r == 1) return true;
        if (r == -1)
            error = "the identity of the server cannot be used for TLS";
        else if (r == -2)
            error = "the listener of " + host + ":" + std::to_string(port) + " cannot be created";
        else
            error = "the port " + std::to_string(port) + " of " + host + " cannot be opened"
                + (code ? std::string(" (") + std::strerror(static_cast<int>(code)) + ")" : std::string());
        return false;
    }

    void tls_gate::stop()
    {
        gulliver_gate_stop(p_->gate);
    }

    std::string private_socket_path(const std::string& name)
    {
        char tmp[PATH_MAX];
        if (confstr(_CS_DARWIN_USER_TEMP_DIR, tmp, sizeof(tmp)) == 0) return std::string();
        std::string dir = std::string(tmp) + "gulliver-XXXXXX";
        if (!mkdtemp(&dir[0])) return std::string();
        chmod(dir.c_str(), 0700);
        const std::string path = dir + "/" + name;
        if (path.size() >= sizeof(sockaddr_un{}.sun_path))
        {
            rmdir(dir.c_str());
            return std::string();
        }
        return path;
    }

    void remove_private_socket(const std::string& path)
    {
        if (path.empty()) return;
        unlink(path.c_str());
        const size_t slash = path.rfind('/');
        if (slash != std::string::npos) rmdir(path.substr(0, slash).c_str());
    }
}
