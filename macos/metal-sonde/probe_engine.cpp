// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.
// Ce que la sonde Metal prend au moteur de Gulliver (voir probe_engine.h), repris de probe.mm.
#include "probe_engine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <random>
#include <string>
#include <vector>

#include <engine/model_file.h>
#include <engine/qkernels.h>
#include <engine/thread_pool.h>

using namespace gulliver;

namespace
{
    struct probe
    {
        model_file mf;
        std::vector<sonde_matrix> ms;
        std::mt19937 rng{ 1 };
        explicit probe(const char* path) : mf(path) {}
    };
}

extern "C" void* sonde_open(const char* path)
{
    auto* p = new probe(path);
    for (const auto& info : p->mf.reader().tensors())
    {
        const tensor_view* t = p->mf.find(info.name);
        if (!t || t->dims.size() != 2 || (t->type != ggml_type::Q4_K && t->type != ggml_type::Q6_K)) continue;
        sonde_matrix m;
        m.q4 = t->type == ggml_type::Q4_K;
        m.cols = (long)t->dims[0];
        m.rows = (long)t->dims[1];
        m.data = t->data;
        m.bytes = t->nbytes;
        m.layer = info.name.rfind("blk.", 0) == 0 ? atol(info.name.c_str() + 4) : 1000;
        p->ms.push_back(m);
    }
    std::sort(p->ms.begin(), p->ms.end(), [](const sonde_matrix& a, const sonde_matrix& b) { return a.layer < b.layer; });
    return p;
}

extern "C" long sonde_count(void* h)
{
    return (long)static_cast<probe*>(h)->ms.size();
}

extern "C" sonde_matrix sonde_get(void* h, long i)
{
    return static_cast<probe*>(h)->ms[(size_t)i];
}

extern "C" void sonde_fill_x(void* h, float* x, long n)
{
    std::normal_distribution<float> nd(0, 1);
    for (long i = 0; i < n; ++i) x[i] = nd(static_cast<probe*>(h)->rng);
}

extern "C" void sonde_check(void* h, const float* x, const float* const* ys, double* worst_gpu, double* worst_cpu)
{
    probe* p = static_cast<probe*>(h);
    long maxc = 0;
    for (auto& m : p->ms) maxc = std::max(maxc, m.cols);
    double worst = 0, worst_c = 0;
    std::vector<float> row(maxc);
    std::vector<uint8_t> act(qk_activation_row_bytes(act_format::q8_k, maxc));
    for (size_t i = 0; i < p->ms.size(); ++i)
    {
        const sonde_matrix& m = p->ms[i];
        const ggml_type type = m.q4 ? ggml_type::Q4_K : ggml_type::Q6_K;
        const float* y = ys[i];
        qk_quantize_row(qk_activation_format(type), x, act.data(), m.cols);
        for (int k = 0; k < 64; ++k)
        {
            const long r = (long)(p->rng() % m.rows);
            const size_t rb = qk_row_bytes(type, m.cols);
            qk_dequantize_row(type, m.data + rb * r, row.data(), m.cols);
            double ref = 0, mag = 0;
            for (long c = 0; c < m.cols; ++c) { ref += (double)row[c] * x[c]; mag += std::fabs((double)row[c] * x[c]); }
            worst = std::max(worst, std::fabs(y[r] - ref) / mag);
            const float cpu = qk_dot(type, m.data + rb * r, act.data(), m.cols);
            worst_c = std::max(worst_c, std::fabs(cpu - ref) / mag);
        }
    }
    *worst_gpu = worst;
    *worst_cpu = worst_c;
}

extern "C" double sonde_cpu(void* h, const float* x, int threads)
{
    probe* p = static_cast<probe*>(h);
    long maxr = 0;
    for (auto& m : p->ms) maxr = std::max(maxr, m.rows);
    thread_pool pool(threads);
    qk_scratch scratch;
    std::vector<float> y(maxr);
    std::vector<double> v;
    for (int it = 0; it < 8; ++it)
    {
        const auto t = std::chrono::steady_clock::now();
        for (auto& m : p->ms)
        {
            weight_matrix W;
            W.type = m.q4 ? ggml_type::Q4_K : ggml_type::Q6_K;
            W.data = m.data;
            W.rows = m.rows;
            W.cols = m.cols;
            W.row_bytes = qk_row_bytes(W.type, m.cols);
            qk_matmul(W, x, 1, m.cols, y.data(), m.rows, pool, scratch, false, qk_path::automatic);
        }
        v.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
    }
    std::sort(v.begin(), v.end());
    return v[4];
}
