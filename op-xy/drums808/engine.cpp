// 808 Drums: a synthesized drum kit in the 808's manner, 24 sounds on 24 keys.
// The sound is drumkit.h; this file hands it the kit's table (tables.h) and tells
// the OP-XY about the keys. Every key starts on its own sound with its four
// controls centred; any key can be given any of the 24 sounds (Shift + encoder 1).
#include "core.h"
#include "tables.h"

namespace drums808 {
using opxy::i32;
using opxy::u32;

inline void initialize(Voice& voice, Shared& shared, u32 owner) { drumkit::initialize(voice.drum, shared.kit, owner); voice.model = 0; }
inline void start(Voice& voice, Shared& shared, u32 owner) { drumkit::start(voice.drum, shared.kit, owner); }
inline void destroy(Voice& voice, Shared& shared, u32 owner) { drumkit::destroy(voice.drum, shared.kit, owner); }

// The key's tune, decay, tone and snap arrive as the first four words; the kit sets its own pitch.
inline void render(Voice& voice, Shared& shared, u32, opxy::Output output, opxy::Parameters parameters, opxy::Pitch) {
    i32 controls[4];
    for (unsigned i = 0; i < 4; ++i) controls[i] = parameters[i] < 0 ? 0 : parameters[i] >> 16;
    drumkit::render(voice.drum, shared.kit, sounds, sound_count, voice.model, sine_table, output, controls);
}
}

namespace drums808 {
// Keys 53..76 (F to E, two octaves) play sounds 0..23, every control at its centre.
void drum_defaults(u32 key, opxy::u8* model, opxy::u8* controls) {
    *model = static_cast<opxy::u8>(key >= 53 && key < 53 + sound_count ? key - 53 : 0);
    for (u32 i = 0; i < 8; ++i) controls[i] = 64;
}
void drum_select(Voice& voice, Shared&, u32, u32 model) { voice.model = model; }
const char* model_name(u32 model) { return model < sound_count ? sounds[model].name : ""; }
const char* parameter_name(u32, u32 slot) {
    static const char* const names[4] = {"tune", "decay", "tone", "snap"};
    return slot < 4 ? names[slot] : "";
}
u32 parameter_count(u32) { return 4; }
bool finished(const Voice& voice, const Shared&) { return drumkit::finished(voice.drum); }
}
