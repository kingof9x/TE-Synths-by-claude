#define acidrain acidport
#include "../../engine.h"
extern "C" void port_start(void* v, void* s, unsigned owner) { acidport::start(*(acidport::Voice*)v, *(acidport::Shared*)s, owner); }
extern "C" void port_render(void* v, void* s, unsigned owner, int* out, const int* p, unsigned inc) {
    acidport::render(*(acidport::Voice*)v, *(acidport::Shared*)s, owner, out, p, inc, false, false);
}
