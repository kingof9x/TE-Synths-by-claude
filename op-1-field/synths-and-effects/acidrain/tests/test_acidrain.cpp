// Plays a 303 line through the engine as the unit would (one voice, mono), for each of the engine's sounds,
// writes the sound to WAV and the page to a list of shapes, and checks the sound is there and stays in range.
//   g++ -m32 -O2 -DOP1F_HOST -I<open-field>/module -Icommon acidrain/tests/test_acidrain.cpp -o test && ./test out/
#include "build_r6e_card.h"
#include "host/host.h"
#include "../acidrain.cpp"

extern "C" const Op1fCard op1f_card_clawd_acid_rain = Op1fCard();

static int knob_to_value(int knob, int low, int high) { return low + (int)((long long)knob * (high - low) / 32767); }

int main(int argc, char** argv) {
    std::string dir = argc > 1 ? argv[1] : ".";
    static_assert(sizeof(VoiceMemory) <= 512, "the recipe asks 512 bytes a voice");
    printf("voice memory: %u bytes\n", (unsigned)sizeof(VoiceMemory));
    const char* sounds[3] = {"rain", "squelch", "downpour"};
    const int kn[3][8] = {{13107, 13107, 16384, 9864, 0, 0, 32767, 8192}, {8323, 27852, 24575, 5767, 0, 6553, 22937, 6553},
                          {6062, 31129, 29490, 3178, 32767, 0, 6553, 11469}};
    const int high[8] = {32767, 32767, 32767, 32767, 32767, 32767, 32767, 32767};
    // A line: note (0 = rest), accent-ish velocity, held steps.
    const int line[16] = {36, 36, 48, 0, 39, 36, 0, 43, 36, 46, 0, 36, 48, 41, 0, 39};
    for (int s = 0; s < 3; ++s) {
        static unsigned char memory[512] __attribute__((aligned(4)));
        memset(memory, 0, sizeof memory);
        memset(&shared, 0, sizeof shared);
        int values[8];
        for (int i = 0; i < 8; ++i) host_values[0][i] = values[i] = knob_to_value(kn[s][i], 0, high[i]);
        std::vector<int> all;
        int out[128];
        const int blocks_per_step = 80;  // 16ths at about 129 bpm
        bool fresh = true;
        for (int bar = 0; bar < 4; ++bar)
            for (int st = 0; st < 16; ++st) {
                const int note = line[st];
                for (int b = 0; b < blocks_per_step; ++b) {
                    Op1fVoiceBlock blk = {52, 0, 0, 128, 88200, out, values, host_step(note ? note : 36), 80 << 24, 0, 0, 0, memory};
                    if (fresh) { blk.events |= OP1F_VOICE_FRESH; fresh = false; }
                    if (b == 0 && note) blk.events |= OP1F_VOICE_BEGINS;
                    if (b == 60 && st % 4 != 3) blk.events |= OP1F_VOICE_ENDS;     // every fourth note is held: a slide
                    if (note && st % 3 == 0) blk.velocity = 110 << 24;
                    acidrain_render(&blk);
                    for (int k = 0; k < 128; ++k) all.push_back(out[k]);
                }
            }
        HostStats st = host_stats(all);
        printf("%s: peak %.3f rms %.3f dc %.4f, %u notes seen\n", sounds[s], st.peak, st.rms, st.dc, notes_count);
        HOST_CHECK(st.rms > 0.15, "%s is loud (rms %.3f)", sounds[s], st.rms);
        HOST_CHECK(st.peak <= 1.0, "%s stays under full scale (peak %.3f)", sounds[s], st.peak);
        HOST_CHECK(std::fabs(st.dc) < 0.05, "%s has no DC offset (%.4f)", sounds[s], st.dc);
        host_write_wav((dir + "/acidrain_" + sounds[s] + ".wav").c_str(), all, 88200);
        // The page, part way through a note, with and without shift.
        for (int sh = 0; sh < 2; ++sh) {
            host_paint_file = fopen((dir + "/acidrain_" + sounds[s] + (sh ? "_shift" : "") + ".page").c_str(), "w");
            Op1fFrame fr = {40, 1, 1000u + (unsigned)s * 10u, 0, 0, (unsigned)sh, 0, &op1f_card_clawd_acid_rain, 0, (void*)1};
            acidrain_shown(0, OP1F_SHOWN_UP);
            page.seen_notes = notes_count - 3;  // three drops in the water
            acidrain_frame(&fr);
            fr.ms += 180;
            fclose(host_paint_file);
            host_paint_file = fopen((dir + "/acidrain_" + sounds[s] + (sh ? "_shift" : "") + ".page").c_str(), "w");
            acidrain_frame(&fr);
            fclose(host_paint_file);
            host_paint_file = 0;
        }
    }
    // Accents and slides come from the notes: a hard one is accented, one begun over a held one slides.
    {
        static unsigned char memory[512] __attribute__((aligned(4)));
        int values[8] = {13107, 13107, 16384, 9864, 0, 0, 32767, 8192}, out[128];
        memset(memory, 0, sizeof memory);
        memset(&shared, 0, sizeof shared);
        VoiceMemory* m = (VoiceMemory*)memory;
        const auto block = [&](int note, int velocity, unsigned events) {
            Op1fVoiceBlock blk = {52, 0, 0, 128, 88200, out, values, host_step(note), velocity << 24, events, 0, 0, memory};
            acidrain_render(&blk);
        };
        block(36, 80, OP1F_VOICE_FRESH | OP1F_VOICE_BEGINS);
        HOST_CHECK(!(m->voice.lane & acidrain::lane_accent), "velocity 80 is no accent");
        for (int b = 0; b < 60; ++b) block(36, 80, 0);
        const int envelope = (int)m->voice.envelope;
        block(48, 110, OP1F_VOICE_BEGINS);
        HOST_CHECK((m->voice.lane & 3) == 3 && m->voice.offset < 0 && m->voice.envelope < envelope, "a note over a held one slides, and velocity 110 is an accent");
        for (int b = 0; b < 300; ++b) block(48, 110, 0);
        HOST_CHECK(m->voice.offset > -(int)(host_step(48) / 50), "the slide arrives");
        block(48, 110, OP1F_VOICE_ENDS);
        block(43, 80, OP1F_VOICE_BEGINS);
        HOST_CHECK(m->voice.lane == 0 && m->voice.offset == 0, "a note after the one before was let go does not slide");
        block(41, 80, OP1F_VOICE_ENDS | OP1F_VOICE_BEGINS);
        HOST_CHECK(m->voice.lane == 0 && m->voice.offset == 0, "nor one that begins as the one before ends");
    }
    {
        Op1fFrame fr = {40, 1, 0, 0, 0, 0, 0, &op1f_card_clawd_acid_rain, 0, (void*)1};
        host_check_page(acidrain_frame, fr, 400, 900, "acidrain");
    }
    printf(host_failures ? "%d check(s) failed\n" : "all checks passed\n", host_failures);
    return host_failures ? 1 : 0;
}
