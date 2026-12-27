#include <cstdio>
#include <cstring>
#include <cmath>
extern "C" { void orig_start(void*, void*, unsigned); void orig_render(void*, void*, unsigned, int*, const int*, const unsigned*);
             void port_start(void*, void*, unsigned); void port_render(void*, void*, unsigned, int*, const int*, unsigned); }
int main() {
    const int F = 0x7fffffff;
    const int sets[6][8] = {{858993459, 858993459, F/2, 646464646, 0, 0, F, 0}, {F, F, F, F, F, F, 0, F}, {0, 0, 0, 0, 0x40000000, 0x40000000, F/2, F/2},
                            {F/4, F/6*5, F/4*3, F/5, F, F, F/10, F}, {F/2, F/2, F/2, F/2, 0x40000000, F, F/3, F/3}, {F/3, F, F, 0, F, 0x40000000, 0, F}};
    long blocks = 0, differing = 0;
    for (auto& p : sets) {
        alignas(8) unsigned char ov[2][256] = {}, pv[2][256] = {}, os[256] = {}, ps[256] = {};
        const int notes[10] = {36, 36, 48, 39, 36, 43, 46, 24, 60, 36};
        for (int n = 0; n < 10; ++n) {
            const unsigned v = n & 1, owner = v + 1;
            const unsigned inc = (unsigned)(440.0 * std::pow(2.0, (notes[n] - 69) / 12.0) / 44100.0 * 4294967296.0);
            unsigned pitch[64]; for (auto& x : pitch) x = inc;
            orig_start(ov[v], os, owner); port_start(pv[v], ps, owner);
            for (int b = 0; b < 40; ++b) {
                int a[64], c[64];
                orig_render(ov[v], os, owner, a, p, pitch);
                port_render(pv[v], ps, owner, c, p, inc);
                ++blocks; if (std::memcmp(a, c, sizeof a)) ++differing;
            }
        }
    }
    std::printf("%ld blocks compared, %ld differ\n", blocks, differing);
    return differing != 0;
}
