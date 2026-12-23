// Copyright (C) 2026 Cydral Technology (cydraltechnology@gmail.com)
// License: Boost Software License   See LICENSE.txt for the full license.

#include "model_file.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <utility>

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../common/gguf_dequantize.h"

namespace gulliver
{

    mapped_file::mapped_file(const std::string& utf8_path) : mapped_file(std::vector<std::string>{ utf8_path }) {}

    mapped_file::mapped_file(const std::vector<std::string>& utf8_paths)
    {
        struct descriptor
        {
            int fd = -1;
            ~descriptor() { if (fd >= 0) ::close(fd); }
        };
        if (utf8_paths.empty()) throw std::runtime_error("no file to map");
        std::vector<descriptor> files(utf8_paths.size());
        const uint64_t page = static_cast<uint64_t>(sysconf(_SC_PAGESIZE));
        uint64_t total = 0;
        for (size_t i = 0; i < files.size(); ++i)
        {
            const std::string& path = utf8_paths[i];
            files[i].fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
            if (files[i].fd < 0) throw std::runtime_error("cannot open " + path + ": " + std::strerror(errno));
            struct stat st;
            if (fstat(files[i].fd, &st) != 0 || st.st_size <= 0)
                throw std::runtime_error("cannot read the size of " + path);
            const uint64_t start = (total + page - 1) / page * page;
            parts_.push_back({ start, static_cast<uint64_t>(st.st_size) });
            total = start + static_cast<uint64_t>(st.st_size);
        }
        // Un seul fichier se mappe directement ; plusieurs, par-dessus une plage réservée d'abord.
        void* p = files.size() == 1
            ? mmap(nullptr, static_cast<size_t>(total), PROT_READ, MAP_PRIVATE, files[0].fd, 0)
            : mmap(nullptr, static_cast<size_t>(total), PROT_READ, MAP_PRIVATE | MAP_ANON, -1, 0);
        if (p == MAP_FAILED)
            throw std::runtime_error("cannot map " + utf8_paths[0] + ": " + std::strerror(errno));
        if (files.size() > 1)
            for (size_t i = 0; i < files.size(); ++i)
                if (mmap(static_cast<uint8_t*>(p) + parts_[i].offset, static_cast<size_t>(parts_[i].size), PROT_READ,
                    MAP_PRIVATE | MAP_FIXED, files[i].fd, 0) == MAP_FAILED)
                {
                    const std::string why = std::strerror(errno);
                    munmap(p, static_cast<size_t>(total));
                    throw std::runtime_error("cannot map " + utf8_paths[i] + ": " + why);
                }
        data_ = static_cast<const uint8_t*>(p);
        size_ = total;
    }

    mapped_file::~mapped_file()
    {
        if (data_) munmap(const_cast<uint8_t*>(data_), static_cast<size_t>(size_));
    }

    void mapped_file::prefetch(uint64_t offset, uint64_t length) const
    {
        if (!data_ || offset >= size_) return;
        if (offset + length > size_) length = size_ - offset;
        const uint64_t page = static_cast<uint64_t>(sysconf(_SC_PAGESIZE));
        const uint64_t start = offset / page * page;
        madvise(const_cast<uint8_t*>(data_) + start, static_cast<size_t>(offset + length - start), MADV_WILLNEED);
    }

    std::vector<std::string> model_parts(const std::string& utf8_path)
    {
        // « -00001-of-00002.gguf » : 20 caractères, écrits par llama.cpp et repris par ceux qui publient.
        const size_t length = 20;
        auto digits = [&](size_t at) {
            long v = 0;
            for (size_t i = at; i < at + 5; ++i)
            {
                if (utf8_path[i] < '0' || utf8_path[i] > '9') return -1L;
                v = v * 10 + (utf8_path[i] - '0');
            }
            return v;
        };
        if (utf8_path.size() <= length) return { utf8_path };
        const size_t at = utf8_path.size() - length;
        if (utf8_path[at] != '-' || utf8_path.compare(at + 6, 4, "-of-") != 0
            || utf8_path.compare(at + 15, 5, ".gguf") != 0)
            return { utf8_path };
        const long number = digits(at + 1), count = digits(at + 10);
        if (number < 0 || count < 0) return { utf8_path };
        if (count < 1 || count > 999 || number < 1 || number > count)
            throw std::runtime_error("the name of " + utf8_path + " gives an impossible part number");
        if (number != 1)
            throw std::runtime_error("this file is part " + std::to_string(number) + " of " + std::to_string(count)
                + " of a model: open its first part");
        std::vector<std::string> parts;
        for (long i = 1; i <= count; ++i)
        {
            std::string n = std::to_string(i);
            n.insert(0, 5 - n.size(), '0');
            parts.push_back(utf8_path.substr(0, at + 1) + n + utf8_path.substr(at + 6));
        }
        return parts;
    }

    void model_file::add_tensors(const gulliver::gguf_reader& reader, uint64_t offset)
    {
        const uint64_t base = offset + reader.data_offset();
        tensors_.reserve(tensors_.size() + reader.tensors().size());
        for (const auto& t : reader.tensors())
        {
            tensor_view v;
            v.name = t.name;
            v.type = t.type;
            v.dims = t.dims;
            v.data = file_->data() + base + t.offset;
            v.nbytes = t.nbytes;
            if (!index_.emplace(v.name, tensors_.size()).second)
                throw std::runtime_error("two parts of the model hold the tensor " + v.name);
            tensors_.push_back(std::move(v));
        }
    }

    model_file::model_file(const std::string& utf8_path) : path_(utf8_path)
    {
        const std::vector<std::string> paths = model_parts(utf8_path);
        file_.reset(new mapped_file(paths));
        const std::vector<mapped_file::part>& parts = file_->parts();
        reader_.reset(new gulliver::gguf_reader(file_->data(), parts[0].size));
        const auto count = static_cast<int64_t>(paths.size());
        if (reader_->get_int("split.count", 1) > 1 && count == 1)
            throw std::runtime_error("this file is one part of a model whose name lost its part number");
        add_tensors(*reader_, 0);
        if (count == 1) return;
        const int64_t announced = reader_->get_int("split.tensors.count", -1);
        for (size_t i = 0; i < paths.size(); ++i)
        {
            // Le premier est déjà lu ; chaque partie dit son rang (depuis 0) et le nombre de parties.
            std::unique_ptr<gulliver::gguf_reader> next;
            if (i > 0) next.reset(new gulliver::gguf_reader(file_->data() + parts[i].offset, parts[i].size));
            const gulliver::gguf_reader& g = i > 0 ? *next : *reader_;
            if (g.get_int("split.no", -1) != static_cast<int64_t>(i) || g.get_int("split.count", -1) != count
                || g.get_int("split.tensors.count", -1) != announced)
                throw std::runtime_error("the part " + paths[i] + " does not belong with the others");
            if (i > 0) add_tensors(g, parts[i].offset);
        }
        if (static_cast<int64_t>(tensors_.size()) != announced)
            throw std::runtime_error("the parts of the model hold " + std::to_string(tensors_.size())
                + " tensors, expected " + std::to_string(announced));
    }

    const tensor_view* model_file::find(const std::string& name) const
    {
        auto it = index_.find(name);
        return it == index_.end() ? nullptr : &tensors_[it->second];
    }

    weight_matrix model_file::optional_matrix(const std::string& name, long rows, long cols) const
    {
        const tensor_view* t = find(name);
        if (!t) return weight_matrix();
        if (t->dims.empty() || static_cast<long>(t->dims[0]) != cols
            || static_cast<long>(t->elements() / t->dims[0]) != rows)
        {
            std::string shape;
            for (uint64_t d : t->dims) shape += (shape.empty() ? "" : "x") + std::to_string(d);
            throw std::runtime_error("tensor " + name + " has shape " + shape + ", expected "
                + std::to_string(cols) + "x" + std::to_string(rows));
        }
        if (!qk_supported(t->type))
            throw std::runtime_error("tensor " + name + " uses a quantization type this engine does not support ("
                + std::to_string(static_cast<unsigned>(t->type)) + ")");
        weight_matrix m;
        m.type = t->type;
        m.data = t->data;
        m.rows = rows;
        m.cols = cols;
        m.row_bytes = qk_row_bytes(t->type, cols);
        if (m.row_bytes * static_cast<size_t>(rows) != t->nbytes)
            throw std::runtime_error("tensor " + name + " does not hold whole rows");
        return m;
    }

    weight_matrix model_file::matrix(const std::string& name, long rows, long cols) const
    {
        weight_matrix m = optional_matrix(name, rows, cols);
        if (!m.valid()) throw std::runtime_error("missing tensor " + name);
        return m;
    }

    weight_matrix model_file::expert_matrix(const std::string& name, long rows, long cols, long expert,
        long n_experts) const
    {
        const tensor_view* t = find(name);
        if (!t) throw std::runtime_error("missing tensor " + name);
        // Mistral 5 écrit une quatrième dimension, de 1.
        const bool stacked = t->dims.size() == 3 || (t->dims.size() == 4 && t->dims[3] == 1);
        if (!stacked || static_cast<long>(t->dims[0]) != cols || static_cast<long>(t->dims[1]) != rows
            || static_cast<long>(t->dims[2]) != n_experts)
            throw std::runtime_error("tensor " + name + " does not hold " + std::to_string(n_experts) + " experts of "
                + std::to_string(rows) + "x" + std::to_string(cols));
        if (!qk_supported(t->type))
            throw std::runtime_error("tensor " + name + " uses an unsupported quantization type");
        weight_matrix m;
        m.type = t->type;
        m.rows = rows;
        m.cols = cols;
        m.row_bytes = qk_row_bytes(t->type, cols);
        // Des lignes entières de blocs, comme pour une matrice, car les noyaux lisent row_bytes par ligne.
        if (expert < 0 || expert >= n_experts
            || m.row_bytes * static_cast<size_t>(rows) * static_cast<size_t>(n_experts) != t->nbytes)
            throw std::runtime_error("tensor " + name + " does not hold whole rows");
        m.data = t->data + static_cast<size_t>(expert) * m.row_bytes * static_cast<size_t>(rows);
        return m;
    }

    bool model_file::optional_floats(const std::string& name, size_t count, std::vector<float>& out) const
    {
        const tensor_view* t = find(name);
        if (!t) return false;
        if (t->elements() != count)
            throw std::runtime_error("tensor " + name + " holds " + std::to_string(t->elements())
                + " values, expected " + std::to_string(count));
        out.resize(count);
        const long block = static_cast<long>(gulliver::get_ggml_type_traits(t->type).block_size);
        if (count % static_cast<size_t>(block) != 0)
            throw std::runtime_error("tensor " + name + " is not block aligned");
        qk_dequantize_row(t->type, t->data, out.data(), static_cast<long>(count));
        return true;
    }

    std::vector<float> model_file::floats(const std::string& name, size_t count) const
    {
        std::vector<float> v;
        if (!optional_floats(name, count, v)) throw std::runtime_error("missing tensor " + name);
        return v;
    }

    void model_file::leave_on_disk(const std::string& name)
    {
        const auto it = index_.find(name);
        if (it == index_.end()) throw std::runtime_error("missing tensor " + name);
        if (std::find(on_disk_.begin(), on_disk_.end(), it->second) == on_disk_.end()) on_disk_.push_back(it->second);
    }

    uint64_t model_file::resident_bytes() const
    {
        uint64_t n = file_->size();
        for (size_t t : on_disk_) n -= tensors_[t].nbytes;
        return n;
    }

    void model_file::warm_up(bool) const
    {
        // Tout le mappage après les métadonnées, moins les tenseurs laissés sur le disque.
        std::vector<std::pair<uint64_t, uint64_t>> holes;
        for (size_t t : on_disk_)
        {
            const uint64_t start = static_cast<uint64_t>(tensors_[t].data - file_->data());
            holes.emplace_back(start, start + tensors_[t].nbytes);
        }
        std::sort(holes.begin(), holes.end());
        uint64_t at = reader_->data_offset();
        for (const auto& [start, end] : holes)
        {
            if (start > at) file_->prefetch(at, start - at);
            at = std::max(at, end);
        }
        if (at < file_->size()) file_->prefetch(at, file_->size() - at);
    }

}
