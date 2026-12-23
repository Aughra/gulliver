// Les formats des poids GGUF pour les noyaux Metal (fork pour macOS) : huit valeurs d'un bloc développées en floats.
// Placé par CMakeLists.txt en tête de metal_kernels.metal et de metal_kernels_nax.metal, qui les partagent (une seule
// copie à tenir).
#include <metal_stdlib>
using namespace metal;

// Les valeurs v0 à v0 + 7 du bloc blk développées dans y (fork pour macOS) : les noyaux dequant_* et les
// produits groupés des experts (mm_id) les partagent.  Blocs de 256 valeurs pour Q4_K, Q5_K et Q6_K, de 32 pour
// Q8_0 et Q5_0 ; v0 est un multiple de 8.
static inline void dq8_q4_K(device const uchar* blk, uint v0, thread float* y)
{
    const uint j = v0 / 64, high = (v0 % 64) / 32, l0 = v0 % 32, sub = v0 / 32;
    device const uchar* sc = blk + 4;
    float scale, minimum;
    if (sub < 4)
    {
        scale = sc[sub] & 63;
        minimum = sc[sub + 4] & 63;
    }
    else
    {
        scale = (sc[sub + 4] & 0xF) | ((sc[sub - 4] >> 6) << 4);
        minimum = (sc[sub + 4] >> 4) | ((sc[sub] >> 6) << 4);
    }
    const half2 dd = *(device const half2*)blk;
    const float d = float(dd.x) * scale, m = float(dd.y) * minimum;
    device const uchar* qs = blk + 16 + j * 32 + l0;
    for (uint i = 0; i < 8; ++i)
    {
        const uint q = high ? qs[i] >> 4 : qs[i] & 0xF;
        y[i] = d * float(q) - m;
    }
}

static inline void dq8_q6_K(device const uchar* blk, uint v0, thread float* y)
{
    const uint n = v0 / 128, w = v0 % 128, quarter = w / 32, l0 = w % 32;
    device const uchar* ql = blk + n * 64 + (quarter & 1) * 32 + l0;
    device const uchar* qh = blk + 128 + n * 32 + l0;
    device const char* sc = (device const char*)(blk + 192) + n * 8;
    const float d = float(*(device const half*)(blk + 208));
    for (uint i = 0; i < 8; ++i)
    {
        const uint l = l0 + i;
        const uint low = quarter < 2 ? ql[i] & 0xF : ql[i] >> 4;
        const uint up = (qh[i] >> (2 * quarter)) & 3;
        y[i] = d * float(sc[l / 16 + 2 * quarter]) * float(int(low | (up << 4)) - 32);
    }
}

// Q5_K : comme Q4_K, avec le cinquième bit de qh ; blocs de 176 octets.
static inline void dq8_q5_K(device const uchar* blk, uint v0, thread float* y)
{
    const uint j = v0 / 64, high = (v0 % 64) / 32, l0 = v0 % 32, sub = v0 / 32;
    device const uchar* sc = blk + 4;
    float scale, minimum;
    if (sub < 4)
    {
        scale = sc[sub] & 63;
        minimum = sc[sub + 4] & 63;
    }
    else
    {
        scale = (sc[sub + 4] & 0xF) | ((sc[sub - 4] >> 6) << 4);
        minimum = (sc[sub + 4] >> 4) | ((sc[sub] >> 6) << 4);
    }
    const half2 dd = *(device const half2*)blk;
    const float d = float(dd.x) * scale, m = float(dd.y) * minimum;
    device const uchar* qh = blk + 16 + l0;
    device const uchar* qs = blk + 48 + j * 32 + l0;
    const uint bit = 2 * j + high;
    for (uint i = 0; i < 8; ++i)
    {
        const uint q = (high ? qs[i] >> 4 : qs[i] & 0xF) | (((qh[i] >> bit) & 1) << 4);
        y[i] = d * float(q) - m;
    }
}

static inline void dq8_q8_0(device const uchar* blk, uint v0, thread float* y)
{
    const float d = float(*(device const half*)blk);
    device const char* q = (device const char*)(blk + 2) + v0;
    for (uint i = 0; i < 8; ++i) y[i] = d * float(q[i]);
}

static inline void dq8_q5_0(device const uchar* blk, uint v0, thread float* y)
{
    const float d = float(*(device const half*)blk);
    const uint qh = uint(blk[2]) | (uint(blk[3]) << 8) | (uint(blk[4]) << 16) | (uint(blk[5]) << 24);
    device const uchar* qs = blk + 6;
    for (uint i = 0; i < 8; ++i)
    {
        const uint j = v0 + i;
        const uint nib = j < 16 ? qs[j] & 0xF : qs[j - 16] >> 4;
        y[i] = d * float(int(nib | (((qh >> j) & 1) << 4)) - 16);
    }
}

// Q5_1 (fork pour macOS, experts de Gemma 4 26B-A4B) : blocs de 24 octets, d puis m en demi-flottants, qh (32 bits),
// 16 octets de quartets, rangés comme Q5_0 ; valeur d * q + m, q de 0 à 31.
static inline void dq8_q5_1(device const uchar* blk, uint v0, thread float* y)
{
    const float d = float(*(device const half*)blk), m = float(*(device const half*)(blk + 2));
    const uint qh = uint(blk[4]) | (uint(blk[5]) << 8) | (uint(blk[6]) << 16) | (uint(blk[7]) << 24);
    device const uchar* qs = blk + 8;
    for (uint i = 0; i < 8; ++i)
    {
        const uint j = v0 + i;
        const uint nib = j < 16 ? qs[j] & 0xF : qs[j - 16] >> 4;
        y[i] = d * float(nib | (((qh >> j) & 1) << 4)) + m;
    }
}

// IQ4_XS (Gulliver 9.19.0) : blocs de 136 octets, d en demi-flottant, deux bits de poids fort par groupe de 32 valeurs
// (16 bits), quatre de poids faible (4 octets), puis 128 octets de quartets, chacun un rang dans la table ; valeur
// d * échelle du groupe (de -32 à 31) * table.
constant float iq4_values[16] = { -127, -104, -83, -65, -49, -35, -22, -10, 1, 13, 25, 38, 53, 69, 89, 113 };

static inline float iq4_xs_scale(device const uchar* blk, uint j)
{
    const uint high = uint(*(device const ushort*)(blk + 2));
    return float(int(((blk[4 + j / 2] >> (4 * (j % 2))) & 0xF) | (((high >> (2 * j)) & 3) << 4)) - 32);
}

static inline void dq8_iq4_xs(device const uchar* blk, uint v0, thread float* y)
{
    const uint j = v0 / 32, p = v0 % 32;
    const float s = float(*(device const half*)blk) * iq4_xs_scale(blk, j);
    device const uchar* qs = blk + 8 + 16 * j + p % 16;
    for (uint i = 0; i < 8; ++i) y[i] = s * iq4_values[p < 16 ? qs[i] & 0xF : qs[i] >> 4];
}

// Les formats des experts de Mistral 5 (Gulliver 9.23.0), comme common/gguf_dequantize.h, qui les décrit ; les nuanciers
// viennent de common/gguf_grids.h, placé devant ce fichier.

// Q2_K : blocs de 84 octets, 16 échelles et minimums sur 4 bits, 64 octets de valeurs sur 2 bits, puis d et dmin.
static inline void dq8_q2_K(device const uchar* blk, uint v0, thread float* y)
{
    const uint sc = blk[v0 / 16], shift = 2 * ((v0 % 128) / 32);
    const half2 dd = half2(*(device const half*)(blk + 80), *(device const half*)(blk + 82));
    const float d = float(dd.x) * float(sc & 0xF), m = float(dd.y) * float(sc >> 4);
    device const uchar* q = blk + 16 + 32 * (v0 / 128) + v0 % 32;
    for (uint i = 0; i < 8; ++i) y[i] = d * float((q[i] >> shift) & 3) - m;
}

// Q3_K : blocs de 110 octets, 32 octets de troisièmes bits, 64 de valeurs sur 2 bits, 12 d'échelles sur 6 bits, puis d.
static inline void dq8_q3_K(device const uchar* blk, uint v0, thread float* y)
{
    const uint sub = v0 / 16, quarter = (v0 % 128) / 32, bit = v0 / 32;
    const uint low = (blk[96 + sub % 8] >> (sub < 8 ? 0 : 4)) & 0xF, high = (blk[104 + sub % 4] >> (2 * (sub / 4))) & 3;
    const float d = float(*(device const half*)(blk + 108)) * float(int(low | (high << 4)) - 32);
    device const uchar* hm = blk + v0 % 32;
    device const uchar* q = blk + 32 + 32 * (v0 / 128) + v0 % 32;
    for (uint i = 0; i < 8; ++i)
        y[i] = d * float(int(((q[i] >> (2 * quarter)) & 3) | (((hm[i] >> bit) & 1) << 2)) - 4);
}

// Quatre valeurs d'une ligne de nuancier, avec leurs signes (un bit chacun).
static inline float4 grid_signed(uint row, uint signs)
{
    const float4 v = float4(as_type<uchar4>(row));
    return select(v, -v, (uint4(signs) & uint4(1, 2, 4, 8)) != 0u);
}

static inline void put8(thread float* y, float4 a, float4 b)
{
    for (uint i = 0; i < 4; ++i)
    {
        y[i] = a[i];
        y[i + 4] = b[i];
    }
}

// IQ3_XXS : blocs de 98 octets ; le mot de signes et d'échelle n'est aligné que sur 2 octets.
static inline void dq8_iq3_xxs(device const uchar* blk, uint v0, thread float* y)
{
    const uint g = v0 / 32, l = (v0 % 32) / 8;
    device const ushort* half_words = (device const ushort*)(blk + 66 + 4 * g);
    const uint w = uint(half_words[0]) | (uint(half_words[1]) << 16);
    const uint s7 = (w >> (7 * l)) & 127, signs = s7 | ((popcount(s7) & 1) << 7);
    const float d = 0.25f * float(*(device const half*)blk) * float(2 * (w >> 28) + 1);
    device const uchar* q = blk + 2 + v0 / 4;
    put8(y, d * grid_signed(gguf_iq3xxs_grid[q[0]], signs), d * grid_signed(gguf_iq3xxs_grid[q[1]], signs >> 4));
}

static inline void dq8_iq3_s(device const uchar* blk, uint v0, thread float* y)
{
    const uint g = v0 / 32, l = (v0 % 32) / 8, high = uint(blk[66 + g]) >> (2 * l), signs = blk[74 + v0 / 8];
    const float d = float(*(device const half*)blk) * float(2 * ((blk[106 + g / 2] >> (4 * (g % 2))) & 0xF) + 1);
    device const uchar* q = blk + 2 + v0 / 4;
    put8(y, d * grid_signed(gguf_iq3s_grid[q[0] | ((high & 1) << 8)], signs),
        d * grid_signed(gguf_iq3s_grid[q[1] | (((high >> 1) & 1) << 8)], signs >> 4));
}

static inline void dq8_iq2_s(device const uchar* blk, uint v0, thread float* y)
{
    const uint g = v0 / 32, l = (v0 % 32) / 8, high = (uint(blk[66 + g]) >> (2 * l)) & 3, signs = blk[34 + v0 / 8];
    const float d = 0.125f * float(*(device const half*)blk) * float(2 * ((blk[74 + g] >> (4 * (l / 2))) & 0xF) + 1);
    const uint2 row = as_type<uint2>(gguf_iq2s_grid[blk[2 + v0 / 8] | (high << 8)]);
    put8(y, d * grid_signed(row.x, signs), d * grid_signed(row.y, signs >> 4));
}

// MXFP4 : blocs de 32 valeurs en 17 octets, un exposant commun puis des quartets ; la table donne le double des valeurs,
// l'échelle leur moitié (un exposant sous 2 donnerait un nombre dénormalisé, que le GPU met à zéro).
constant float mxfp4_values[16] = { 0, 1, 2, 3, 4, 6, 8, 12, 0, -1, -2, -3, -4, -6, -8, -12 };

static inline void dq8_mxfp4(device const uchar* blk, uint v0, thread float* y)
{
    const uint e = blk[0];
    const float d = e < 2 ? 0.0f : as_type<float>((e - 1) << 23);
    device const uchar* q = blk + 1 + v0 % 16;
    for (uint i = 0; i < 8; ++i) y[i] = d * mxfp4_values[v0 < 16 ? q[i] & 0xF : q[i] >> 4];
}

// Les formats, pour les noyaux écrits une fois pour tous (values : valeurs d'un bloc, bytes : sa taille).
struct fmt_q4_K { enum { values = 256, bytes = 144 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_q4_K(b, v0, y); } };
struct fmt_q5_K { enum { values = 256, bytes = 176 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_q5_K(b, v0, y); } };
struct fmt_q6_K { enum { values = 256, bytes = 210 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_q6_K(b, v0, y); } };
struct fmt_q8_0 { enum { values = 32, bytes = 34 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_q8_0(b, v0, y); } };
struct fmt_q5_0 { enum { values = 32, bytes = 22 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_q5_0(b, v0, y); } };
struct fmt_q5_1 { enum { values = 32, bytes = 24 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_q5_1(b, v0, y); } };
struct fmt_iq4_xs { enum { values = 256, bytes = 136 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_iq4_xs(b, v0, y); } };
struct fmt_q2_K { enum { values = 256, bytes = 84 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_q2_K(b, v0, y); } };
struct fmt_q3_K { enum { values = 256, bytes = 110 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_q3_K(b, v0, y); } };
struct fmt_iq3_xxs { enum { values = 256, bytes = 98 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_iq3_xxs(b, v0, y); } };
struct fmt_iq3_s { enum { values = 256, bytes = 110 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_iq3_s(b, v0, y); } };
struct fmt_iq2_s { enum { values = 256, bytes = 82 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_iq2_s(b, v0, y); } };
struct fmt_mxfp4 { enum { values = 32, bytes = 17 }; static void dq8(device const uchar* b, uint v0, thread float* y) { dq8_mxfp4(b, v0, y); } };
