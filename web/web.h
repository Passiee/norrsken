/* Web build: the Atari hardware registers become plain memory, see web/platform.c. */
extern u8 hw[65536], psg[16];
extern void wait_vbl(void) __attribute__((import_module("env"), import_name("wait_vbl")));
#define REG8(a)  (hw[(a) & 0xffff])
#define REG16(a) (*(u16 *)&hw[(a) & 0xffff])
#define PSG(r, v) (psg[r] = (v))
#define IDLE     wait_vbl()
#define HALF(x) (~(x) & 1)                      /* little-endian: left half of a word comes second */
static inline s16 divs(long a, s16 b) { long q = a / b; return q == (s16)q ? q : a; }   /* like divs.w on overflow */
