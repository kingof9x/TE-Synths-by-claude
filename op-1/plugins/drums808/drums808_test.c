/* Host test of 808 drums: `python3 build.py check drums808` (ASan + UBSan). With "render": screen frames as JSON. */
#include "harness/plugin_test.h"
extern const op1_engine_t ENGINE_drums808;
extern const op1_screen_t SCREEN_drums808;
extern volatile uint8_t dk_last;
extern volatile uint32_t dk_hits;
#define ENGINE ENGINE_drums808
#define SCREEN SCREEN_drums808
#define DKT_SHOTS 8
#include "../../common/drumkit_test.h"

int main(int argc, char **argv)
{
    static const char *labels[DKT_SHOTS] = { "kick", "snare: left stick down", "open hat: plate lifted", "cowbell", "claves", "low tom", "high conga",
                                             "cymbal, all knobs max" };
    static const int keys[DKT_SHOTS] = { 0, 2, 9, 13, 15, 6, 16, 11 };
    return dkt_run(argc, argv, labels, keys);
}
