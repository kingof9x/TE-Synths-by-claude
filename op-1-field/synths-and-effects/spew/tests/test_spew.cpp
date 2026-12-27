// spew on a PC, as the base would run it: checks its timing, mix, tails and limits, renders it over a loop
// (WAV) and films its page (lists of shapes that common/host/preview.py draws).
#include "build_r6e_card.h"
#include "host/fxtest.h"
#include "../spew.cpp"
#include "../../common/host/fxsends.h"

extern "C" const Op1fCard op1f_card_clawd_spew = Op1fCard();
static unsigned char memory[STATE_BYTES] __attribute__((aligned(4)));
static Stereo film_sound;

int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : ".";
    const auto always = [](unsigned) { return true; };
    printf("head: %u bytes, a line: %d frames (%.2f s)\n", (unsigned)sizeof(fxc_spew), (int)LINE, LINE / 44100.0);
    {   // mix 0: bit for bit
        Stereo s = fx_loop(120, 1, 0), dry = s;
        bool fresh = true;
        fx_run(spew_process, memory, s, FX_PERIOD_120, fresh, always, [](unsigned, int* v) { v[0] = 100; v[1] = 100; v[2] = FXC_RATE_SIXTEENTH; v[3] = 0; });
        HOST_CHECK(s.left == dry.left && s.right == dry.right, "at mix 0 the sound goes out bit for bit as it came");
    }
    {   // everything at its most, full scale in: no runaway; then switched off: the dry sound whole again and silence
        Stereo s = fx_silence(8);
        for (size_t i = 0; i < s.left.size(); ++i) s.left[i] = s.right[i] = (i / 45) % 2 ? 0x7fffffff : (int)0x80000000u;
        bool fresh = true;
        fx_run(spew_process, memory, s, FX_PERIOD_120, fresh, always, [](unsigned, int* v) { v[0] = 100; v[1] = 100; v[2] = FXC_RATE_SIXTEENTH; v[3] = 100; });
        HOST_CHECK(fx_peak(s.left) <= 1.0 && fx_peak(s.right) <= 1.0, "full scale in at the most chaos and feedback stays in range");
        const unsigned steps = ((fxc_spew*)memory)->steps;
        HOST_CHECK(steps >= 63 && steps <= 66, "8 s at 120 bpm at 1/16 is 64 steps (%u)", steps);
        Stereo tail = fx_loop(120, 2, 2), dry = tail;
        fx_run(spew_process, memory, tail, FX_PERIOD_120, fresh, [](unsigned) { return false; }, [](unsigned, int* v) { v[0] = 100; v[1] = 100; v[2] = FXC_RATE_SIXTEENTH; v[3] = 100; });
        bool rang = false, whole = true;
        for (size_t i = 0; i < 20000; ++i) if (tail.left[i] != dry.left[i]) rang = true;
        for (size_t i = 4 * 44100; i < tail.left.size(); ++i) if (tail.left[i] != dry.left[i] || tail.right[i] != dry.right[i]) whole = false;
        HOST_CHECK(rang, "switched off, what is in the loop rings out");
        HOST_CHECK(whole && fxc_spew_silent((fxc_spew*)memory), "and within 4 s the sound goes out as it came: nothing stuck, nothing leaking in");
    }
    {   // the fifteen rates: 16 beats at 120 bpm
        bool all = true;
        for (int k = 0; k < FXC_RATES; ++k) {
            const int want = 16 * 96 / fxc_rate_ticks[k];
            Stereo s = fx_silence(8);
            bool fresh = true;
            static int which;
            which = k;
            fx_run(spew_process, memory, s, FX_PERIOD_120, fresh, always, [](unsigned, int* v) { v[0] = 50; v[1] = 50; v[2] = which; v[3] = 100; });
            const int steps = (int)((fxc_spew*)memory)->steps;
            if (std::abs(steps - want) > 2 + want / 200) { all = false; printf("  rate %d: %d steps, not %d\n", k, steps, want); }
        }
        HOST_CHECK(all, "every rate steps as often as its name says, 1/1 to 1/128");
    }
    {   // the renders: played as a punch-in, on for bars 2 and 4
        const int set[3][2] = {{15, 50}, {50, 55}, {100, 100}};
        const char* name[3] = {"spew_low_chaos", "spew_loop", "spew_most"};
        for (int k = 0; k < 3; ++k) {
            Stereo s = fx_loop(120, 4, 4);
            bool fresh = true;
            static int which[2];
            which[0] = set[k][0]; which[1] = set[k][1];
            fx_run(spew_process, memory, s, FX_PERIOD_120, fresh, [](unsigned b) { return (b >= 1378 && b < 2756) || (b >= 4134 && b < 5512); },
                   [](unsigned, int* v) { v[0] = which[0]; v[1] = which[1]; v[2] = FXC_RATE_SIXTEENTH; v[3] = 100; });
            fx_write_wav(dir + "/" + name[k] + ".wav", s);
        }
    }
    {   // the page while the effect plays a beat: its defaults, more of everything, all at the most, then punched out
        static const int start[4] = {50, 55, FXC_RATE_SIXTEENTH, 100};
        static const int scenes[4][4] = {{50, 55, FXC_RATE_SIXTEENTH, 100}, {70, 80, 9, 100}, {100, 100, FXC_RATES - 1, 100}, {100, 100, 11, 100}};
        static bool fresh = true, on = true;
        static int most, bursts;
        spew_shown(0, OP1F_SHOWN_UP);
        film_sound = fx_loop(120, 8, 0);
        static const auto play = [](int k) {
            Stereo part;
            const size_t from = (size_t)k * 1764 / 64 * 64, to = (size_t)(k + 1) * 1764 / 64 * 64;
            part.left.assign(film_sound.left.begin() + from, film_sound.left.begin() + to);
            part.right.assign(film_sound.right.begin() + from, film_sound.right.begin() + to);
            fx_run(spew_process, memory, part, FX_PERIOD_120, fresh, [](unsigned) { return on; }, [](unsigned, int* v) { for (int i = 0; i < 4; ++i) v[i] = host_values[0][i]; });
        };
        for (int i = 0; i < 4; ++i) host_values[0][i] = start[i];
        fx_film(spew_frame, &op1f_card_clawd_spew, dir + "/spew_film", 100, 1000, [](int k) { play(k); });
        for (int e = 0; e < 4; ++e) {                          // paint calls counted over 12 s, every 40 ms
            for (int i = 0; i < 4; ++i) host_values[0][i] = scenes[e][i];
            most = 0; bursts = 0;
            for (int k = 0; k < 300; ++k) {
                play(k);
                Op1fFrame fr = {40, (unsigned)k, 5000 + (unsigned)(e * 300 + k) * 40u, 0, 0, 0, 0, &op1f_card_clawd_spew, 0, (void*)1};
                const int before = host_paint_calls;
                if (e == 2 && k >= 100 && k < 160) host_paint_file = fopen((dir + "/spew_most_" + std::to_string(k) + ".page").c_str(), "w");
                spew_frame(&fr);
                if (host_paint_file) { fclose(host_paint_file); host_paint_file = 0; }
                if (host_paint_calls - before > most) most = host_paint_calls - before;
                if (page.scene.tunnel.live && ss_tunnel_open(&page.scene)) ++bursts;
            }
            HOST_CHECK(most <= 900, "the page playing, set %d: a picture takes at most %d paint calls (900 allowed)", e, most);
            HOST_CHECK(bursts > 5, "set %d: a small Clawd's landing opens the tunnel (%d of 300 pictures)", e, bursts);
        }
        on = false;                                             // punched out: the mouth empties, nothing new comes
        for (int k = 0; k < 100; ++k) {
            play(k);
            Op1fFrame fr = {40, (unsigned)k, 53000 + (unsigned)k * 40u, 0, 0, 0, 0, &op1f_card_clawd_spew, 0, (void*)1};
            spew_shown(0, OP1F_SHOWN_UP | OP1F_SHOWN_OFF);
            spew_frame(&fr);
        }
        int flying = 0;
        for (int i = 0; i < PLACES; ++i) flying += page.parts[i].kind != SS_NONE;
        HOST_CHECK(flying == 0 && !ss_tunnel_open(&page.scene), "punched out, what flew has landed and the tunnel is shut");
        spew_shown(0, OP1F_SHOWN_UP);
        const int ends[3][4] = {{0, 0, 0, 0}, {100, 100, FXC_RATES - 1, 100}, {100, 0, 0, 50}};
        for (int e = 0; e < 3; ++e) {
            for (int i = 0; i < 4; ++i) host_values[0][i] = ends[e][i];
            Op1fFrame fr = {40, 1, 0, 0, 0, 0, 0, &op1f_card_clawd_spew, 0, (void*)1};
            host_check_page(spew_frame, fr, 200, 900, e == 0 ? "spew, knobs low" : e == 1 ? "spew, knobs high" : "spew, mixed");
        }
        spew_shown(0, OP1F_SHOWN_UP | OP1F_SHOWN_OFF);
        host_paint_file = fopen((dir + "/spew_off.page").c_str(), "w");
        Op1fFrame fr = {40, 1, 5000, 0, 0, 0, 0, &op1f_card_clawd_spew, 0, (void*)1};
        spew_frame(&fr);
        fclose(host_paint_file);
        host_paint_file = 0;
    }
    {   // the four sends
        static unsigned char other[STATE_BYTES] __attribute__((aligned(4)));
        static const int knobs[5] = {50, 55, 7, 100, 1};
        fx_check_sends(spew_process, memory, other, knobs);
        spew_shown(OP1F_PLACE_MASTER, OP1F_SHOWN_UP);
        fx_check_turns(spew_input, spew_frame, &op1f_card_clawd_spew);
        host_more[1] = 40; host_more[3] = 0;
        host_paint_file = fopen((dir + "/spew_shift.page").c_str(), "w");
        Op1fFrame fr = {40, 1, 5000, 0, 0, 1, 0, &op1f_card_clawd_spew, 0, (void*)1};
        fr.shift = 1;
        spew_frame(&fr);
        fclose(host_paint_file);
        host_paint_file = 0;
    }
    printf(host_failures ? "%d check(s) failed\n" : "all checks passed\n", host_failures);
    return host_failures ? 1 : 0;
}
