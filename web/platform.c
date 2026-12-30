/* Web version of src/start.S: the same drawing routines in C, plus the video chip and the YM2149 sound chip. */
#include "data.h"
#include "web.h"
#define EXPORT(n) __attribute__((export_name(#n)))
extern void game_main(void), save_hiscore(void), vbl_c(void), ikbd_byte(int);

u8 hw[65536] __attribute__((aligned(4))), psg[16];
volatile u16 vbl_count;
const u16 *volatile raster_ptr;
static u8 tos_screen[32000] __attribute__((aligned(256)));
static u32 asy[2048];                           /* stack space for asyncify */

void con_print(const char *s) { (void)s; }
long get_rez(void) { return 0; }
u8 *phys_base(void) { return tos_screen; }
void irq_install(void) {}
void irq_remove(void) {}

void draw_layers(u8 *dst, const u16 *far, const u16 *near)
{
    u16 *d = (u16 *)dst; int x, y;
    for (y = 0; y < 48; y++, far += 53, near += y > 24 ? 53 : 0)
        for (x = 0; x < 20; x++, d += 4) { d[0] = far[x]; d[1] = y < 24 ? 0 : near[x]; d[2] = d[3] = 0; }
}
void blit(const void *src, u8 *dst, long cols, long rows, long srcskip, long dstskip)
{
    const u32 *s = src; u32 *d; long c;
    for (; rows > 0; rows--) {
        for (c = 0, d = (u32 *)dst; c < cols; c++, s += 3, d += 2) { d[0] = (d[0] & s[0]) | s[1]; d[1] = (d[1] & s[0]) | s[2]; }
        s = (const u32 *)((const u8 *)s + srcskip); dst += cols * 8 + dstskip;
    }
}
void wipe(u8 *d, long cols, long rows)
{
    long i;
    for (; rows > 0; rows--, d += 160) for (i = 0; i < cols * 8; i++) d[i] = 0;
}

/* ---- video: 320x200 plus a bit of the border, one sky colour per two lines like timer B does */
#define W 352
#define H 232
#define TOP 11
static u32 fb[W * H];
u8 pix[320 * 200];                              /* colour numbers, used by the tests */
static u16 sky[AUR_LINES + 1];
static u8 *shown;
static u32 rgb(u16 c) { return 0xff000000u | (u32)((c & 7) * 34) << 16 | ((c >> 4) & 7) * 34 << 8 | ((c >> 8) & 7) * 34; }

static void render(void)
{
    int x, y, i; u32 pal[16], *o = fb;
    for (i = 0; i < 16; i++) pal[i] = rgb(REG16(0x8240 + i * 2));
    for (y = -TOP; y < H - TOP; y++) {
        const u16 *p = (const u16 *)(shown + y * 160);
        pal[0] = rgb(sky[y < 0 ? 0 : y >= 200 ? AUR_LINES : y >> 1]);
        for (x = 0; x < 16; x++) *o++ = pal[0];
        if (y < 0 || y >= 200 || !shown) for (x = 0; x < 320; x++) *o++ = pal[0];
        else for (x = 0; x < 320; x += 16, p += 4)
            for (i = 15; i >= 0; i--) {
                int c = (p[0] >> i & 1) | (p[1] >> i & 1) << 1 | (p[2] >> i & 1) << 2 | (p[3] >> i & 1) << 3;
                pix[y * 320 + x + 15 - i] = c; *o++ = pal[c];
            }
        for (x = 0; x < 16; x++) *o++ = pal[0];
    }
}

/* ---- YM2149, stepped at 2 MHz / 8 and averaged down to the output rate */
static float snd[4096];
static struct { u16 cnt[3], ncnt; u8 out[3], ndiv; u32 lfsr; float frac, dc; } ym = { .lfsr = 1 };
static const float vol[16] = { 0, .0078f, .0110f, .0156f, .0221f, .0312f, .0442f, .0625f, .0884f, .125f, .1768f, .25f, .3536f, .5f, .7071f, 1 };

static void ym_run(int n, float ticks)          /* n samples, ticks = chip steps per sample */
{
    int i, c, k; u16 per[3]; u16 np = psg[6] & 31; float amp[3];
    for (c = 0; c < 3; c++) { per[c] = psg[c * 2] | (psg[c * 2 + 1] & 15) << 8; if (!per[c]) per[c] = 1; amp[c] = vol[psg[8 + c] & 15]; }
    if (!np) np = 1;
    for (i = 0; i < n; i++) {
        float sum = 0;
        ym.frac += ticks; k = (int)ym.frac; ym.frac -= k;
        int m = k;
        while (m-- > 0) {
            if ((ym.ndiv ^= 1) && ++ym.ncnt >= np) { ym.ncnt = 0; ym.lfsr = (ym.lfsr >> 1) | ((ym.lfsr ^ (ym.lfsr >> 3)) & 1) << 16; }
            for (c = 0; c < 3; c++) {
                if (++ym.cnt[c] >= per[c]) { ym.cnt[c] = 0; ym.out[c] ^= 1; }
                if ((ym.out[c] | (psg[7] >> c & 1)) & ((ym.lfsr & 1) | (psg[7] >> (c + 3) & 1))) sum += amp[c];
            }
        }
        sum = k ? sum / k : 0;
        ym.dc += (sum - ym.dc) * .002f;         /* the ST's output is AC coupled */
        snd[i] = (sum - ym.dc) * .4f;
    }
}

/* ---- called from JavaScript */
EXPORT(start) void start(void)
{
    asy[0] = (u32)&asy[2]; asy[1] = (u32)(asy + 2048);
    hw[0xfc00] = 2;                             /* keyboard chip is always ready */
    game_main(); save_hiscore();
}
EXPORT(vbl) void vbl(int samples, float ticks)  /* one 1/50 s tick: what the VBL interrupt and the video chip do */
{
    int i; const u16 *r = raster_ptr;
    shown = (u8 *)((u32)REG8(0x8201) << 16 | (u32)REG8(0x8203) << 8);
    for (i = 0; r && i <= AUR_LINES; i++) sky[i] = r[i < AUR_LINES ? i : 0];
    if (r) { REG16(0x8240) = r[0]; vbl_c(); }
    vbl_count++;
    render(); ym_run(samples, ticks);
}
EXPORT(ikbd) void ikbd(int b) { ikbd_byte(b); }
EXPORT(framebuffer) u32 *framebuffer(void) { return fb; }
EXPORT(pixels) u8 *pixels(void) { return pix; }
EXPORT(sound) float *sound(void) { return snd; }
EXPORT(async_data) u32 *async_data(void) { return asy; }
EXPORT(registers) u8 *registers(void) { return psg; }
EXPORT(sky_colours) u16 *sky_colours(void) { return sky; }
