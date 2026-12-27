// acid-rain's own engine.cpp, unchanged, built with the Open-XY SDK's headers.
#include "engine.cpp"
extern "C" unsigned orig_voice_bytes() { return sizeof(acidrain::Voice); }
extern "C" void orig_start(void* v, void* s, unsigned owner) { acidrain::start(*(acidrain::Voice*)v, *(acidrain::Shared*)s, owner); }
extern "C" void orig_render(void* v, void* s, unsigned owner, int* out, const int* p, const unsigned* pitch) {
    acidrain::render(*(acidrain::Voice*)v, *(acidrain::Shared*)s, owner, out, p, pitch);
}
