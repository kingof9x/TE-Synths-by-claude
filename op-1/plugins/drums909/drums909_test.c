/* Host test of 909 drums: `python3 build.py check drums909` (ASan + UBSan). With "render": screen frames as JSON. */
#include "harness/plugin_test.h"
extern const op1_engine_t ENGINE_drums909;
extern const op1_screen_t SCREEN_drums909;
extern volatile uint8_t dk_last;
extern volatile uint32_t dk_hits;
#define ENGINE ENGINE_drums909
#define SCREEN SCREEN_drums909
#include "../../common/drumkit_test.h"

int main(int argc, char **argv)
{
    static const char *labels[4] = { "kick: the crowd jumps", "snare: the wall flashes", "open hat: lasers", "crash, all knobs max" };
    static const int keys[4] = { 0, 2, 9, 11 };
    return dkt_run(argc, argv, labels, keys);
}
