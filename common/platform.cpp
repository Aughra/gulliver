// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

#include "platform.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <mutex>
#include <random>
#include <sstream>
#include <thread>
#include <vector>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <mach-o/dyld.h>
#include <membership.h>
#include <sys/acl.h>
#include <sys/clonefile.h>

namespace gulliver
{


    std::string executable_path()
    {
        // macOS n'a pas de /proc : le chemin par lequel le programme a été lancé, puis sans ses liens.
        char buf[4096];
        uint32_t size = sizeof(buf);
        if (_NSGetExecutablePath(buf, &size) != 0) return std::string();
        char real[PATH_MAX];
        return realpath(buf, real) ? std::string(real) : std::string(buf);
    }

    std::string executable_dir()
    {
        return parent_path(executable_path());
    }

    namespace
    {
        // Le dossier que donne set_data_dir(), vide quand il n'y en a pas.
        std::mutex& data_dir_mutex()
        {
            static std::mutex m;
            return m;
        }

        std::string& data_dir_override()
        {
            static std::string folder;
            return folder;
        }
    }

    void set_data_dir(const std::string& p)
    {
        std::lock_guard<std::mutex> lock(data_dir_mutex());
        data_dir_override() = p;
    }

    std::string data_dir()
    {
        {
            std::lock_guard<std::mutex> lock(data_dir_mutex());
            if (!data_dir_override().empty()) return data_dir_override();
        }
        return data_dir_from("GULLIVER_HOME", "gulliver");
    }

    std::string data_dir_from(const char* variable, const char* name)
    {
        const char* home = std::getenv(variable);
        if (home && *home) return home;
        const char* h = std::getenv("HOME");
        return join_path(join_path(join_path(h ? h : "/tmp", ".local"), "share"), name);
    }

    std::string join_path(const std::string& a, const std::string& b)
    {
        if (a.empty()) return b;
        if (b.empty()) return a;
        const char sep = '/';
        if (a.back() == '/') return a + b;
        return a + sep + b;
    }

    std::string parent_path(const std::string& p)
    {
        const size_t pos = p.find_last_of("/\\");
        if (pos == std::string::npos) return std::string();
        if (pos == 0) return p.substr(0, 1);
        return p.substr(0, pos);
    }

    std::string file_name(const std::string& p)
    {
        const size_t pos = p.find_last_of("/\\");
        return pos == std::string::npos ? p : p.substr(pos + 1);
    }

    bool file_exists(const std::string& p)
    {
        struct stat st;
        return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
    }

    bool dir_exists(const std::string& p)
    {
        struct stat st;
        return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
    }

    bool make_dirs(const std::string& p)
    {
        if (p.empty() || dir_exists(p)) return true;
        const std::string parent = parent_path(p);
        if (!parent.empty() && parent != p && !make_dirs(parent)) return false;
        return mkdir(p.c_str(), 0755) == 0 || dir_exists(p);
    }

    uint64_t file_size(const std::string& p)
    {
        struct stat st;
        return stat(p.c_str(), &st) == 0 ? static_cast<uint64_t>(st.st_size) : 0;
    }

    bool file_being_written(const std::string& p)
    {
        struct stat st;
        return stat(p.c_str(), &st) == 0 && std::time(nullptr) - st.st_mtime < 30;
    }

    bool remove_file(const std::string& p)
    {
        return std::remove(p.c_str()) == 0;
    }

    bool rename_file(const std::string& from, const std::string& to)
    {
        return std::rename(from.c_str(), to.c_str()) == 0;
    }


    bool copy_file(const std::string& from, const std::string& to, const std::atomic<bool>* cancel)
    {
        bool ok = false;
        {
            std::ifstream in(from, std::ios::binary);
            std::ofstream out(to, std::ios::binary | std::ios::trunc);
            if (!in || !out) return false;
            std::vector<char> buf(1 << 20);
            ok = true;
            while (ok && in)
            {
                in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
                const std::streamsize n = in.gcount();
                ok = !(cancel && *cancel) && (n == 0 || static_cast<bool>(out.write(buf.data(), n)));
            }
            out.close();
            ok = ok && !in.bad() && static_cast<bool>(out);
        }
        if (!ok) std::remove(to.c_str());
        return ok;
    }

    std::vector<std::string> list_dir(const std::string& p)
    {
        std::vector<std::string> out;
        DIR* d = opendir(p.c_str());
        if (!d) return out;
        while (dirent* e = readdir(d))
        {
            const std::string n = e->d_name;
            if (n != "." && n != "..") out.push_back(n);
        }
        closedir(d);
        return out;
    }

    bool remove_tree(const std::string& p)
    {
        if (is_link(p))
        {
            return unlink(p.c_str()) == 0;
        }
        if (file_exists(p)) return remove_file(p);
        if (!dir_exists(p)) return true;
        bool ok = true;
        for (const auto& n : list_dir(p)) ok = remove_tree(join_path(p, n)) && ok;
        return rmdir(p.c_str()) == 0 && ok;
    }


    bool is_link(const std::string& p)
    {
        struct stat st;
        return lstat(p.c_str(), &st) == 0 && S_ISLNK(st.st_mode);
    }

    std::string final_path(const std::string& p)
    {
        char* r = realpath(p.c_str(), nullptr);
        if (!r) return std::string();
        const std::string out = r;
        std::free(r);
        return out;
    }

    bool direct_path(const std::string& p)
    {
        std::string q = p;
        while (q.size() > 1 && q.back() == '/') q.pop_back();
        return !q.empty() && final_path(q) == q;
    }

    bool path_inside(const std::string& path, const std::string& folder)
    {
        std::string p = final_path(path);
        if (p.empty())
        {
            // Un fichier à venir : son dossier, liens résolus, et son nom.
            const std::string parent = final_path(parent_path(path));
            if (parent.empty()) return false;
            p = join_path(parent, file_name(path));
        }
        const std::string f = final_path(folder);
        if (f.empty() || p.size() < f.size()) return false;
        if (p.compare(0, f.size(), f) != 0) return false;
        return p.size() == f.size() || f.back() == '/' || p[f.size()] == '/';
    }

    namespace
    {
        std::string without_trailing_slashes(const std::string& path)
        {
            std::string out = path;
            while (out.size() > 1 && out.back() == '/') out.pop_back();
            return out;
        }

        bool trusted_owner(const struct stat& st)
        {
            return st.st_uid == geteuid() || st.st_uid == 0;
        }

        /*
            Vrai si p porte une ACL étendue de macOS dont une entrée « allow » laisse un autre compte que
            ce programme ou root écrire, ajouter ou supprimer une entrée, ou changer les attributs, les
            droits ou le propriétaire.  Une entrée « deny » ne fait que retirer des droits : elle est
            acceptée (le dossier personnel en porte une, « everyone deny delete »).  Une entrée dont le
            bénéficiaire est un groupe compte comme un autre compte.  Un système de fichiers sans ACL
            compte comme sans entrée ; une ACL illisible compte comme dangereuse.
        */
        bool acl_lets_others_write(const std::string& path)
        {
            errno = 0;
            acl_t acl = acl_get_link_np(path.c_str(), ACL_TYPE_EXTENDED);
            if (!acl) return !(errno == ENOENT || errno == ENOTSUP || errno == EOPNOTSUPP);
            static const acl_perm_t writes[] = { ACL_WRITE_DATA, ACL_APPEND_DATA, ACL_ADD_SUBDIRECTORY,
                ACL_DELETE, ACL_DELETE_CHILD, ACL_WRITE_ATTRIBUTES, ACL_WRITE_EXTATTRIBUTES,
                ACL_WRITE_SECURITY, ACL_CHANGE_OWNER };
            bool unsafe = false;
            acl_entry_t entry;
            for (int which = ACL_FIRST_ENTRY; !unsafe && acl_get_entry(acl, which, &entry) == 0;
                 which = ACL_NEXT_ENTRY)
            {
                acl_tag_t tag;
                acl_permset_t perms;
                if (acl_get_tag_type(entry, &tag) != 0 || acl_get_permset(entry, &perms) != 0)
                {
                    unsafe = true;
                    break;
                }
                if (tag != ACL_EXTENDED_ALLOW) continue;
                bool grants_write = false;
                for (const acl_perm_t perm : writes)
                    if (acl_get_perm_np(perms, perm) != 0) grants_write = true;
                if (!grants_write) continue;
                guid_t* who = static_cast<guid_t*>(acl_get_qualifier(entry));
                uid_t id = 0;
                int type = 0;
                const bool known = who && mbr_uuid_to_id(who->g_guid, &id, &type) == 0;
                if (who) acl_free(who);
                if (!(known && type == ID_TYPE_UID && (id == geteuid() || id == 0))) unsafe = true;
            }
            acl_free(acl);
            return unsafe;
        }

        bool safe_directory_chain(const std::string& path)
        {
            std::string p = path;
            while (!p.empty())
            {
                struct stat st;
                if (lstat(p.c_str(), &st) != 0 || !S_ISDIR(st.st_mode) || !trusted_owner(st)
                    || acl_lets_others_write(p)) return false;
                const bool writable = (st.st_mode & (S_IWGRP | S_IWOTH)) != 0;
                if (writable && !(st.st_uid == 0 && (st.st_mode & S_ISVTX) != 0)) return false;
                const std::string parent = parent_path(p);
                if (parent.empty() || parent == p) break;
                p = parent;
            }
            return true;
        }

        bool safe_tree_entry(const std::string& path)
        {
            struct stat st;
            if (lstat(path.c_str(), &st) != 0 || S_ISLNK(st.st_mode) || !trusted_owner(st)
                || (st.st_mode & (S_IWGRP | S_IWOTH)) != 0 || acl_lets_others_write(path)) return false;
            if (S_ISDIR(st.st_mode))
            {
                DIR* dir = opendir(path.c_str());
                if (!dir) return false;
                bool safe = true;
                errno = 0;
                while (dirent* entry = readdir(dir))
                {
                    const std::string name = entry->d_name;
                    if (name != "." && name != ".." && !safe_tree_entry(join_path(path, name)))
                    {
                        safe = false;
                        break;
                    }
                    errno = 0;
                }
                safe = safe && errno == 0;
                closedir(dir);
                return safe;
            }
            return S_ISREG(st.st_mode);
        }
    }

    bool owned_by_system(const std::string& p)
    {
        const std::string path = without_trailing_slashes(p);
        struct stat st;
        if (path.empty() || lstat(path.c_str(), &st) != 0 || S_ISLNK(st.st_mode)) return false;
        const std::string actual = final_path(path);
        return !actual.empty() && safe_directory_chain(parent_path(actual))
            && lstat(actual.c_str(), &st) == 0 && trusted_owner(st) && !acl_lets_others_write(actual);
    }

    bool drive_keeps_permissions(const std::string& p, std::string& file_system)
    {
        file_system.clear();
        (void)p;
        return true;
    }

    bool secure_folder(const std::string& p, std::string& error, bool check_content)
    {
        const std::string path = without_trailing_slashes(p);
        error.clear();
        if (path.empty() || path == "/" || !make_dirs(path))
        {
            error = "cannot create " + path;
            return false;
        }
        struct stat st;
        if (lstat(path.c_str(), &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != geteuid())
        {
            error = "the folder is not owned by this account: " + path;
            return false;
        }
        const std::string actual = final_path(path);
        if (actual.empty() || actual == "/" || !safe_directory_chain(parent_path(actual))
            || chmod(actual.c_str(), 0700) != 0)
        {
            error = "cannot restrict permissions on " + path;
            return false;
        }
        // Une ACL qui laisse un autre compte écrire est remplacée par une ACL vide, comme le fait
        // « chmod -N ».
        if (acl_lets_others_write(actual))
        {
            acl_t empty = acl_init(0);
            const bool cleared = empty && acl_set_link_np(actual.c_str(), ACL_TYPE_EXTENDED, empty) == 0;
            if (empty) acl_free(empty);
            if (!cleared || acl_lets_others_write(actual))
            {
                error = "cannot remove the access control list of " + path;
                return false;
            }
        }
        if (check_content && !safe_tree_entry(actual))
        {
            error = "the folder contains an entry with unsafe ownership or permissions: " + actual;
            return false;
        }
        return true;
    }

    bool folder_admin_only(const std::string& p)
    {
        const std::string path = without_trailing_slashes(p);
        struct stat st;
        if (path.empty() || lstat(path.c_str(), &st) != 0 || !S_ISDIR(st.st_mode) || S_ISLNK(st.st_mode)) return false;
        const std::string actual = final_path(path);
        return !actual.empty() && safe_directory_chain(parent_path(actual)) && safe_tree_entry(actual);
    }

    namespace
    {
        // Les entrées de path sous folder, ouvertes l'une dans l'autre sans suivre de lien.
        int open_link_free(const std::string& path, const std::string& folder, bool want_folder, std::string& why)
        {
            std::string base = folder.empty() ? std::string("/") : folder;
            while (base.size() > 1 && base.back() == '/') base.pop_back();
            std::string p = path;
            while (p.size() > 1 && p.back() == '/') p.pop_back();
            const size_t start = base == "/" ? 1 : base.size() + 1;
            if (p.size() <= start || p.compare(0, base.size(), base) != 0 || p[start - 1] != '/')
            {
                why = "invalid";
                return -1;
            }
            std::vector<std::string> names;
            for (size_t at = start; at <= p.size();)
            {
                size_t end = p.find('/', at);
                if (end == std::string::npos) end = p.size();
                const std::string name = p.substr(at, end - at);
                if (name.empty() || name == "." || name == "..")
                {
                    why = "invalid";
                    return -1;
                }
                names.push_back(name);
                at = end + 1;
            }
            int dir = ::open(base.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
            if (dir < 0)
            {
                why = "missing";
                return -1;
            }
            for (size_t i = 0; i < names.size(); ++i)
            {
                const bool file = !want_folder && i + 1 == names.size();
                // Un tube ou un périphérique s'ouvre sans attendre, puis échoue au test de fichier
                // ordinaire.
                const int flags = O_RDONLY | O_NOFOLLOW | O_CLOEXEC | (file ? O_NOCTTY | O_NONBLOCK : O_DIRECTORY);
                const int next = ::openat(dir, names[i].c_str(), flags);
                if (next < 0)
                {
                    struct stat st;
                    why = fstatat(dir, names[i].c_str(), &st, AT_SYMLINK_NOFOLLOW) != 0 ? "missing"
                        : S_ISLNK(st.st_mode) ? "link" : "invalid";
                    ::close(dir);
                    return -1;
                }
                ::close(dir);
                dir = next;
            }
            return dir;
        }
    }

    bool link_free_file::open(const std::string& path, const std::string& folder, std::string& why)
    {
        close();
        const int fd = open_link_free(path, folder, false, why);
        if (fd < 0) return false;
        struct stat st;
        if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode))
        {
            ::close(fd);
            why = "invalid";
            return false;
        }
        fd_ = fd;
        size_ = static_cast<uint64_t>(st.st_size);
        links_ = static_cast<uint32_t>(st.st_nlink);
        identity_ = std::to_string(static_cast<unsigned long long>(st.st_dev)) + ":"
            + std::to_string(static_cast<unsigned long long>(st.st_ino));
        return true;
    }

    bool link_free_file::is_open() const
    {
        return fd_ >= 0;
    }

    long long link_free_file::read(char* data, size_t n)
    {
        if (!is_open()) return -1;
        for (;;)
        {
            const ssize_t got = ::read(fd_, data, n);
            if (got < 0 && errno == EINTR) continue;
            return got < 0 ? -1 : static_cast<long long>(got);
        }
    }

    bool link_free_file::seek(uint64_t offset)
    {
        if (!is_open()) return false;
        return lseek(fd_, static_cast<off_t>(offset), SEEK_SET) == static_cast<off_t>(offset);
    }

    bool link_free_file::clone_to(const std::string& to) const
    {
        return is_open() && fclonefileat(fd_, AT_FDCWD, to.c_str(), 0) == 0;
    }

    void link_free_file::close()
    {
        if (fd_ >= 0) ::close(fd_);
        fd_ = -1;
        size_ = 0;
        links_ = 0;
        identity_.clear();
    }

    bool read_file_link_free(const std::string& path, const std::string& folder, std::string& data,
        uint64_t max_bytes)
    {
        link_free_file f;
        std::string why;
        if (!f.open(path, folder, why) || f.size() > max_bytes) return false;
        data.resize(static_cast<size_t>(f.size()));
        size_t done = 0;
        while (done < data.size())
        {
            const long long n = f.read(&data[done], data.size() - done);
            if (n <= 0) return false;
            done += static_cast<size_t>(n);
        }
        return true;
    }

    bool link_free_folder(const std::string& path, const std::string& folder)
    {
        std::string why;
        const int fd = open_link_free(path, folder, true, why);
        if (fd < 0) return false;
        ::close(fd);
        return true;
    }

    std::string file_identity(const std::string& p)
    {
        struct stat st;
        if (lstat(p.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return std::string();
        return std::to_string(static_cast<unsigned long long>(st.st_dev)) + ":"
            + std::to_string(static_cast<unsigned long long>(st.st_ino));
    }

    bool handle_at(int fd, const std::string& path)
    {
        struct stat a, b;
        return fstat(fd, &a) == 0 && lstat(path.c_str(), &b) == 0 && S_ISREG(b.st_mode) && a.st_dev == b.st_dev
            && a.st_ino == b.st_ino;
    }

    bool new_file::create(const std::string& path)
    {
        close();
        failed_ = false;
        const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
        if (fd < 0) return false;
        if (!handle_at(fd, path))
        {
            ::close(fd);
            return false;
        }
        fd_ = fd;
        return true;
    }

    bool new_file::write(const char* data, size_t n)
    {
        while (fd_ >= 0 && !failed_ && n > 0)
        {
            const ssize_t w = ::write(fd_, data, n);
            if (w < 0 && errno == EINTR) continue;
            if (w <= 0)
            {
                failed_ = true;
                break;
            }
            data += w;
            n -= static_cast<size_t>(w);
        }
        return fd_ >= 0 && !failed_;
    }

    bool new_file::close()
    {
        if (fd_ < 0) return false;
        const bool flushed = fsync(fd_) == 0;
        const bool closed = ::close(fd_) == 0;
        fd_ = -1;
        if (!closed) failed_ = true;
        const bool ok = flushed && !failed_;
        failed_ = false;
        return ok;
    }

    bool read_file(const std::string& p, std::string& data, uint64_t max_bytes)
    {
        std::ifstream in(p, std::ios::binary);
        if (!in) return false;
        in.seekg(0, std::ios::end);
        const std::streamoff size = in.tellg();
        if (size < 0 || static_cast<uint64_t>(size) > max_bytes) return false;
        in.seekg(0, std::ios::beg);
        data.resize(static_cast<size_t>(size));
        if (size > 0) in.read(&data[0], size);
        return static_cast<bool>(in);
    }

    bool write_file_atomic(const std::string& p, const std::string& data)
    {
        const std::string tmp = p + ".tmp-" + random_hex(8);
        // Les données sont écrites sur le disque, pas seulement dans le cache du système, avant le
        // renommage.
        bool ok = true;
        size_t done = 0;
        const int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
        if (fd < 0) return false;
        while (ok && done < data.size())
        {
            const ssize_t w = ::write(fd, data.data() + done, data.size() - done);
            if (w < 0 && errno == EINTR) continue;
            ok = w > 0;
            if (ok) done += static_cast<size_t>(w);
        }
        ok = ok && fsync(fd) == 0;
        ok = ::close(fd) == 0 && ok;
        if (!ok || !rename_file(tmp, p))
        {
            remove_file(tmp);
            return false;
        }
        // Le nouveau nom atteint le disque avec son dossier.
        const std::string folder = parent_path(p);
        const int dir = ::open(folder.empty() ? "." : folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (dir >= 0)
        {
            fsync(dir);
            ::close(dir);
        }
        return true;
    }

    bool write_file_restricted(const std::string& p, const std::string& data, bool interactive_readers)
    {
        const std::string tmp = p + ".tmp-" + random_hex(8);
        (void)interactive_readers;
        const int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (fd < 0) return false;
        size_t done = 0;
        while (done < data.size())
        {
            const ssize_t w = ::write(fd, data.data() + done, data.size() - done);
            if (w < 0 && errno == EINTR) continue;
            if (w <= 0) break;
            done += static_cast<size_t>(w);
        }
        const bool ok = done == data.size() && fsync(fd) == 0;
        ::close(fd);
        if (!ok || !rename_file(tmp, p))
        {
            remove_file(tmp);
            return false;
        }
        return true;
    }

    uint64_t free_disk_space(const std::string& p)
    {
        uint64_t available = 0;
        return free_disk_space(p, available) ? available : 0;
    }

    bool free_disk_space(const std::string& p, uint64_t& available)
    {
        available = 0;
        std::string dir = p;
        while (!dir.empty() && !dir_exists(dir)) dir = parent_path(dir);
        struct statvfs s;
        if (statvfs(dir.empty() ? "/" : dir.c_str(), &s) != 0) return false;
        available = static_cast<uint64_t>(s.f_bavail) * s.f_frsize;
        return true;
    }

    int64_t now_unix()
    {
        return static_cast<int64_t>(std::time(nullptr));
    }

    std::string iso_time(int64_t t)
    {
        const std::time_t tt = static_cast<std::time_t>(t);
        std::tm tm;
        gmtime_r(&tt, &tm);
        char buf[32];
        std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
        return buf;
    }

    int compare_versions(const std::string& a, const std::string& b)
    {
        std::istringstream sa(a), sb(b);
        for (int i = 0; i < 4; ++i)
        {
            long x = 0, y = 0;
            std::string pa, pb;
            if (std::getline(sa, pa, '.')) x = std::atol(pa.c_str());
            if (std::getline(sb, pb, '.')) y = std::atol(pb.c_str());
            if (x != y) return x < y ? -1 : 1;
        }
        return 0;
    }

    std::string random_hex(size_t n)
    {
        static const char* hex = "0123456789abcdef";
        std::string out;
        std::vector<unsigned char> bytes((n + 1) / 2);
        std::ifstream urandom("/dev/urandom", std::ios::binary);
        if (!urandom.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())))
        {
            std::random_device rd;
            for (auto& b : bytes) b = static_cast<unsigned char>(rd());
        }
        for (unsigned char b : bytes)
        {
            out += hex[b >> 4];
            out += hex[b & 15];
        }
        out.resize(n);
        return out;
    }


    int run_process(const std::string& program, const std::vector<std::string>& args, std::string* output,
        unsigned timeout_ms, const std::atomic<bool>* stop, const process_options* options)
    {
        const std::string* input = options ? options->input : nullptr;
        // Les attentes durent au plus un dixième de seconde, pour que stop termine le programme
        // aussitôt.
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
        auto remaining_ms = [&]() {
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
                deadline - std::chrono::steady_clock::now()).count();
            return left > 0 && !(stop && stop->load()) ? static_cast<int>(std::min<long long>(left, 100)) : 0;
        };
        int fds[2] = { -1, -1 }, ins[2] = { -1, -1 };
        if (output && pipe(fds) != 0) return -1;
        if (input && pipe(ins) != 0)
        {
            if (output)
            {
                close(fds[0]);
                close(fds[1]);
            }
            return -1;
        }
        /*
            Ce dont l'enfant a besoin est préparé avant le fork : entre le fork et le démarrage
            du programme, l'enfant d'un processus qui a des threads ne peut faire que des appels
            système, un verrou de l'allocateur étant peut-être tenu par un thread qui n'existe
            pas chez lui.
        */
        std::vector<char*> argv;
        argv.push_back(const_cast<char*>(program.c_str()));
        for (const auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);
        long max_fd = sysconf(_SC_OPEN_MAX);
        if (max_fd < 0 || max_fd > 65536) max_fd = 65536;
        const char* folder = options && !options->directory.empty() ? options->directory.c_str() : nullptr;
        const bool restricted = options && options->restricted;
        const size_t memory_limit = options ? options->memory_limit : 0;
        const pid_t pid = fork();
        if (pid < 0)
        {
            for (int fd : { fds[0], fds[1], ins[0], ins[1] })
                if (fd >= 0) close(fd);
            return -1;
        }
        if (pid == 0)
        {
            if (output)
            {
                dup2(fds[1], 1);
                dup2(fds[1], 2);
            }
            if (input) dup2(ins[0], 0);
            if (folder && chdir(folder) != 0) _exit(127);
            // Un enfant restreint est limité en mémoire, n'écrit aucun fichier et ne laisse aucun
            // fichier core.
            if (restricted)
            {
                rlimit limit;
                if (memory_limit)
                {
                    limit.rlim_cur = limit.rlim_max = static_cast<rlim_t>(memory_limit);
                    setrlimit(RLIMIT_AS, &limit);
                }
                limit.rlim_cur = limit.rlim_max = 0;
                setrlimit(RLIMIT_FSIZE, &limit);
                setrlimit(RLIMIT_CORE, &limit);
            }
            // L'enfant ne garde que ses flux standard.
            for (long fd = 3; fd < max_fd; ++fd) close(static_cast<int>(fd));
            execv(program.c_str(), argv.data());
            _exit(127);
        }
        // L'entrée part vers l'enfant depuis un thread, pour que sa sortie soit lue pendant ce temps.
        std::thread writer;
        if (input)
        {
            close(ins[0]);
            const int w = ins[1];
            writer = std::thread([w, input]() {
                size_t at = 0;
                while (at < input->size())
                {
                    const ssize_t n = write(w, input->data() + at, input->size() - at);
                    if (n < 0 && errno == EINTR) continue;
                    if (n <= 0) break;
                    at += static_cast<size_t>(n);
                }
                close(w);
            });
        }
        bool ended = false;
        if (output)
        {
            close(fds[1]);
            char buf[4096];
            for (;;)
            {
                pollfd p = { fds[0], POLLIN, 0 };
                const int wait = remaining_ms();
                if (wait == 0)
                {
                    ended = true;
                    break;
                }
                const int r = poll(&p, 1, wait);
                if (r < 0 && errno == EINTR) continue;
                if (r < 0) break;
                if (r == 0) continue;
                const ssize_t n = read(fds[0], buf, sizeof(buf));
                if (n < 0 && errno == EINTR) continue;
                if (n <= 0) break;
                output->append(buf, static_cast<size_t>(n));
            }
            close(fds[0]);
        }
        int status = 0;
        for (;;)
        {
            const pid_t r = waitpid(pid, &status, WNOHANG);
            if (r == pid) break;
            if (ended || remaining_ms() == 0)
            {
                kill(pid, SIGKILL);
                waitpid(pid, &status, 0);
                if (writer.joinable()) writer.join();
                return -1;
            }
            usleep(10000);
        }
        if (writer.joinable()) writer.join();
        return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    }

    void end_process(int code)
    {
        std::fflush(nullptr);
        _exit(code);
    }

}
