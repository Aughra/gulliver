// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.
// Le pont TLS des connexions sortantes, par Network.framework (fork pour macOS) : le client C++ de tls_client.h, la
// prise d'écoute du pont, la lecture des autorités et le registre des ponts.  Le relais et le TLS sont en Swift
// (tls_client.swift, Gulliver 7.43.0 ; avant : tls_client.mm).

#include <httplib.h>

#include "tls_client.h"

#include <cstring>
#include <map>
#include <mutex>

#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "crypto.h"
#include "tls_gate.h"
#include "../common/platform.h"

extern "C"
{
    void* gulliver_bridge_create(int listen_fd, const char* host, long port, const char* address, const char* anchors,
        long anchors_size, const char* proxy_host, long proxy_port, const char* proxy_user,
        const char* proxy_password, long connect_seconds);
    long gulliver_bridge_failure(void* bridge);
    void gulliver_bridge_shut(void* bridge);
    void gulliver_bridge_release(void* bridge);
}

namespace gulliver
{
    namespace
    {
        enum class failure { none, connection, handshake, certificate, hostname };

        /*
            Les certificats d'un fichier PEM, en DER, mis bout à bout pour le pont (pour chacun, sa longueur sur 8
            octets petit-boutistes, puis ses octets) ; count reçoit leur nombre.
        */
        std::string read_anchors(const std::string& path, int& count)
        {
            count = 0;
            std::string pem;
            if (!read_file(path, pem)) return std::string();
            std::string out;
            const std::string begin = "-----BEGIN CERTIFICATE-----", end = "-----END CERTIFICATE-----";
            for (size_t a = pem.find(begin); a != std::string::npos; a = pem.find(begin, a + 1))
            {
                const size_t b = pem.find(end, a);
                if (b == std::string::npos) break;
                const std::string der = base64_decode(pem.substr(a + begin.size(), b - a - begin.size()));
                // Un certificat que macOS ne lit pas est laissé de côté, comme avant.
                CFDataRef data = CFDataCreate(nullptr, reinterpret_cast<const UInt8*>(der.data()),
                    static_cast<CFIndex>(der.size()));
                SecCertificateRef cert = data ? SecCertificateCreateWithData(nullptr, data) : nullptr;
                if (data) CFRelease(data);
                if (!cert) continue;
                CFRelease(cert);
                uint64_t n = der.size();
                for (int k = 0; k < 8; ++k) out += static_cast<char>((n >> (8 * k)) & 0xff);
                out += der;
                ++count;
            }
            return out;
        }
    }

    struct tls_bridge
    {
        void* bridge = nullptr;
        std::string path;

        ~tls_bridge()
        {
            shut();
            if (bridge) gulliver_bridge_release(bridge);
        }

        void shut()
        {
            if (bridge) gulliver_bridge_shut(bridge);
            if (!path.empty())
            {
                remove_private_socket(path);
                path.clear();
            }
        }

        bool start(const tls_route& route, const std::string& anchors, std::string& error)
        {
            path = private_socket_path("client.sock");
            if (path.empty())
            {
                error = "the private socket of the TLS client cannot be created";
                return false;
            }
            const int listen_fd = socket(AF_UNIX, SOCK_STREAM, 0);
            sockaddr_un a{};
            a.sun_family = AF_UNIX;
            std::memcpy(a.sun_path, path.c_str(), path.size() + 1);
            if (listen_fd < 0 || bind(listen_fd, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0
                || ::listen(listen_fd, 16) != 0)
            {
                if (listen_fd >= 0) ::close(listen_fd);
                remove_private_socket(path);
                path.clear();
                error = "the private socket of the TLS client cannot be opened";
                return false;
            }
            fcntl(listen_fd, F_SETFL, fcntl(listen_fd, F_GETFL) | O_NONBLOCK);
            // Le pont accepte sur la prise, et la ferme quand il s'arrête.
            bridge = gulliver_bridge_create(listen_fd, route.host.c_str(), route.port, route.address.c_str(),
                anchors.data(), static_cast<long>(anchors.size()), route.proxy_host.c_str(), route.proxy_port,
                route.proxy_user.c_str(), route.proxy_password.c_str(), route.connect_seconds);
            return true;
        }
    };

    namespace
    {
        // Le pont de chaque client de https_client(), pour tls_error().
        std::mutex registry_m;
        std::map<const httplib::Client*, std::weak_ptr<tls_bridge>> registry;
    }

    std::shared_ptr<httplib::Client> https_client(const tls_route& route, std::string& error)
    {
        std::string anchors;
        if (!route.ca_path.empty())
        {
            int count = 0;
            anchors = read_anchors(route.ca_path, count);
            if (count == 0)
            {
                error = "the certificate authority " + route.ca_path + " cannot be read";
                return nullptr;
            }
        }
        auto bridge = std::make_shared<tls_bridge>();
        if (!bridge->start(route, anchors, error)) return nullptr;
        auto* raw = new httplib::Client(bridge->path, 1);
        raw->set_address_family(AF_UNIX);
        {
            std::lock_guard<std::mutex> lock(registry_m);
            registry[raw] = bridge;
        }
        return std::shared_ptr<httplib::Client>(raw, [bridge](httplib::Client* c) {
            {
                std::lock_guard<std::mutex> lock(registry_m);
                registry.erase(c);
            }
            delete c;
            bridge->shut();
        });
    }

    httplib::Error tls_error(const httplib::Client& c, httplib::Error e)
    {
        if (e == httplib::Error::Success) return e;
        std::shared_ptr<tls_bridge> bridge;
        {
            std::lock_guard<std::mutex> lock(registry_m);
            const auto it = registry.find(&c);
            if (it != registry.end()) bridge = it->second.lock();
        }
        if (!bridge || !bridge->bridge) return e;
        switch (static_cast<failure>(gulliver_bridge_failure(bridge->bridge)))
        {
        case failure::certificate: return httplib::Error::SSLServerVerification;
        case failure::hostname: return httplib::Error::SSLServerHostnameVerification;
        case failure::handshake: return httplib::Error::SSLConnection;
        case failure::connection: return httplib::Error::Connection;
        default: return e;
        }
    }
}
