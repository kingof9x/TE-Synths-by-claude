#pragma once
// The few pieces of the Open-XY SDK that acid-rain's voice uses, for the OP-1 Field.
// opxy::q31::multiply is Open-XY's (MIT, see NOTICE): one Blackfin+ instruction on the
// unit (the OP-1 Field's BF703 runs the same instruction set as the OP-XY's BF707), and a
// portable 64-bit product only when compiled for a computer (OP1F_HOST), never on the unit.
namespace opxy {
typedef int i32;
typedef unsigned int u32;
typedef long long i64;
// acid-rain renders 64 frames at 44,100 Hz a block: as long as the OP-1 Field's 128 at 88,200.
const unsigned block_frames = 64;
namespace q31 {
const i32 maximum = 2147483647;
inline i32 multiply(i32 a, i32 b) {
#if defined(__bfin__)
    i32 result;
    __asm__("%0 = %1 * %2 (T);" : "=d"(result) : "d"(a), "d"(b) : "ASTAT", "CC");
    return result;
#else
    const i64 product = static_cast<i64>(a) * b;
    const i64 scale = static_cast<i64>(1) << 31;
    i64 result = product / scale;
    if (product < 0 && product % scale != 0) --result;
    return result > maximum ? maximum : static_cast<i32>(result);
#endif
}
}  // namespace q31
}  // namespace opxy
