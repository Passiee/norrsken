/* NORRSKEN - a game for the Atari ST. */
#include "data.h"
#ifdef WEB
#include "../web/web.h"
#else
#define REG8(a)  (*(volatile u8 *)(a))
#define REG16(a) (*(volatile u16 *)(a))
#define PSG(r, v) do { REG8(0xffff8800) = (r); REG8(0xffff8802) = (v); } while (0)
#define IDLE                                    /* the interrupts run while we spin */
#define HALF(x) ((x) & 1)                       /* left half of a 16-pixel word comes first in memory */
static inline s16 divs(long a, s16 b) { __asm__("divs.w %1,%0" : "+d"(a) : "d"(b) : "cc"); return a; }
#endif
#ifdef TEST
#define NOINL __attribute__((noinline))
#else
#define NOINL
#endif
#ifdef AUTOPLAY                                 /* autopilot plays the real game (for recording videos) */
#define AUTO 1
#else
#define AUTO 0
#endif
#define ABS(v) ((v) < 0 ? -(v) : (v))

extern void con_print(const char *), irq_install(void), irq_remove(void);
extern long file_load(const char *, void *, long), file_save(const char *, const void *, long), get_rez(void);
extern u8 *phys_base(void);
extern void draw_layers(u8 *, const u16 *, const u16 *), wipe(u8 *, long, long);
extern void blit(const void *, u8 *, long, long, long, long);
extern volatile u16 vbl_count;
extern const u16 *volatile raster_ptr;

void *memset(void *d, int c, unsigned long n) { u8 *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, unsigned long n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }

/* slow 32-bit division gcc may ask for; divs() is the fast hardware one */
static u32 udivmod(u32 a, u32 b, u32 *rem)
{
    u32 q = 0, r = 0; s16 i;
    for (i = 0; i < 32; i++) { r = (r << 1) | (a >> 31); a <<= 1; q <<= 1; if (r >= b) { r -= b; q |= 1; } }
    *rem = r; return q;
}
long __divsi3(long a, long b) { u32 r, q = udivmod(ABS(a), ABS(b), &r); return (a ^ b) < 0 ? -(long)q : (long)q; }
long __modsi3(long a, long b) { u32 r; udivmod(ABS(a), ABS(b), &r); return a < 0 ? -(long)r : (long)r; }

/* ================================================================ sound */
enum { FX_NONE, FX_SHOT, FX_HIT, FX_BOOM, FX_PICK, FX_DIE };
static const u8 fx_len[] = { 0, 6, 5, 18, 20, 50 };
static volatile u8 fx, fx_t, music_on;
static s16 m_tick, m_row, m_pat, l_note, l_age, b_age, d_age, d_kind;

static void sfx(u8 n) { if (!fx || n >= fx) { fx = 0; fx_t = 0; fx = n; } }

static void music_reset(s16 pat) { m_pat = pat; m_tick = 0; m_row = 0; l_note = 0; b_age = d_age = 99; l_age = 0; }

NOINL static void sound_tick(void)
{
    s16 va = 0, vb = 0, vc = 0, noise = -1, mix = 0x38;     /* three tones, no noise */
    s16 pa = 0, pb = 0, pc = 0;
    if (music_on) {
        const u8 *ch = chords + (m_pat * 4 + (m_row >> 3)) * 3;
        s16 arp = m_tick & 3;
        if (m_tick == 0) {
            u8 n = lead[(m_pat << 5) + m_row];
            if (n) { l_note = n; l_age = 0; }
            if ((m_row & 3) != 1) b_age = 0;                /* galloping bass */
            if ((m_row & 7) == 4) { d_age = 0; d_kind = 1; }
            else if (!(m_row & 1)) { d_age = 0; d_kind = 0; }
        }
        pa = periods[ch[0] + ((m_row & 3) == 2 ? 12 : 0)];
        va = 13 - b_age; if (va < 0) va = 0;
        if (l_note) {
            pb = periods[l_note];
            if (l_age > 10) pb += sintab[(l_age * 20) & 255] >> 6;
            vb = 13 - (l_age >> 3); if (vb < 5) vb = 5;
        }
        pc = periods[ch[0] + 24 + (arp == 1 ? ch[1] : arp == 2 ? ch[2] : arp == 3 ? 12 : 0)];
        vc = 8 - (m_tick >> 1);
        if (d_kind ? d_age < 7 : d_age < 2) {
            noise = d_kind ? 10 : 2; mix &= ~0x20;
            vc = d_kind ? 12 - d_age : 7;
        }
        l_age++; b_age++; d_age++;
        if (++m_tick == 6) { m_tick = 0; if (++m_row == 32) { m_row = 0; if (++m_pat == NPAT) m_pat = 0; } }
    }
    if (fx) {                                               /* effects borrow channel C */
        s16 t = fx_t++;
        mix |= 0x24;
        switch (fx) {
        case FX_SHOT: mix &= ~4; pc = 90 + t * 45; vc = 11 - t; break;
        case FX_HIT:  mix &= ~0x24; pc = 300 - t * 30; noise = 4; vc = 12 - t; break;
        case FX_BOOM: mix &= ~0x20; noise = 8 + t; vc = 15 - (t * 3 >> 2); break;
        case FX_PICK: mix &= ~4; pc = periods[50 + (t >> 2) * 4]; vc = 13 - (t & 3); break;
        case FX_DIE:  mix &= ~0x24; pc = 200 + t * 30; noise = 10 + (t >> 2); vc = 15 - (t >> 2); break;
        }
        if (fx_t >= fx_len[fx]) fx = 0;
    }
    PSG(0, pa); PSG(1, pa >> 8); PSG(2, pb); PSG(3, pb >> 8); PSG(4, pc); PSG(5, pc >> 8);
    if (noise >= 0) PSG(6, noise);
    PSG(7, mix | 0xc0);
    PSG(8, va); PSG(9, vb); PSG(10, vc);
}

/* ================================================================ C half of the interrupts + input */
static volatile u8 keys[128], joy, last_key;
static s16 aur_theme, aur_frame, aur_tick;

void vbl_c(void)
{
    if (++aur_tick >= 4) { aur_tick = 0; if (++aur_frame >= AUR_FRAMES) aur_frame = 0; }
    raster_ptr = aurora + (aur_theme * AUR_FRAMES + aur_frame) * AUR_LINES;
    sound_tick();
}

void ikbd_byte(int b)
{
    static u8 skip, isjoy;
    if (skip) { if (--skip == 0 && isjoy) joy = b; return; }
    if (b >= 0xf6) { isjoy = b == 0xff; skip = b >= 0xfe ? 1 : b >= 0xf8 ? 2 : b == 0xf6 ? 7 : b == 0xf7 ? 5 : b == 0xfc ? 6 : 2; return; }
    keys[b & 127] = !(b & 128);
    if (!(b & 128)) last_key = b;
}
static void ikbd_send(u8 b) { while (!(REG8(0xfffffc00) & 2)) ; REG8(0xfffffc02) = b; }

#define UP 1
#define DOWN 2
#define LEFT 4
#define RIGHT 8
#define FIRE 128
static u8 read_input(void)
{
    u8 i = joy;
    if (keys[0x48]) i |= UP;
    if (keys[0x50]) i |= DOWN;
    if (keys[0x4b]) i |= LEFT;
    if (keys[0x4d]) i |= RIGHT;
    if (keys[0x39]) i |= FIRE;
    return i;
}

/* ================================================================ screen */
#define FLOOR 184                       /* the status panel starts here */
#define LAYTOP 136                      /* the landscape is redrawn every frame from here */
#define SHW 53                          /* words per line in the pre-shifted layers */
typedef struct { u8 *p; s16 cols, rows; } Dirty;
static u8 screens[32000 + 256];           /* the other buffer is TOS's own screen */
static u8 *scr[2], *back;
static s16 cur, ytab[200];
static Dirty dirty[2][48]; static s16 ndirty[2];
#define NSTAR 18
static struct { s16 x, y, v; } star[NSTAR];
static u16 *starp[2][NSTAR];
static u16 far_sh[16][48 * SHW], near_sh[16][24 * SHW];
static u16 farx, nearx, seed = 4711;

static u16 rnd(void) { seed = seed * 25173u + 13849u; return seed >> 4; }

typedef struct { s16 cols, h, row, size; u8 *d; } Spr;
static Spr spr[NSPR];
static u8 pool[POOL_SIZE];

static void prep_sprites(void)
{
    u8 *p = pool; s16 i, s, y, c, k;
    for (i = 0; i < NSPR; i++) {
        const SprSrc *q = &spr_src[i]; Spr *o = &spr[i]; s16 w = q->w;
        o->cols = w + 1; o->h = q->h; o->row = (w + 1) * 12; o->size = o->row * q->h; o->d = p;
        for (s = 0; s < 16; s += (i == S_BOSS ? 2 : 1)) {
            const u16 *src = q->d;
            for (y = 0; y < q->h; y++, src += w * 5)
                for (c = 0; c <= w; c++) {
                    u16 *d = (u16 *)p;
                    for (k = 0; k < 5; k++) {
                        u16 a = c ? src[(c - 1) * 5 + k] : (k ? 0 : 0xffff);
                        u16 b = c < w ? src[c * 5 + k] : (k ? 0 : 0xffff);
                        u16 v = (((u32)a << 16) | b) >> s;
                        if (!k) *d++ = v;
                        *d++ = v;
                    }
                    p += 12;
                }
        }
    }
}
static void prep_layer(const u16 *src, u16 *d, s16 h)
{
    s16 s, y, x;
    for (s = 0; s < 16; s++)
        for (y = 0; y < h; y++) {
            const u16 *r = src + y * 32;
            for (x = 0; x < SHW; x++) *d++ = ((((u32)r[x & 31]) << 16) | r[(x + 1) & 31]) >> (16 - s);
        }
}

static void mark(u8 *p, s16 y, s16 cols, s16 rows)
{
    Dirty *d;
    if (y + rows > LAYTOP) rows = LAYTOP - y;
    if (rows <= 0 || ndirty[cur] >= 48) return;
    d = &dirty[cur][ndirty[cur]++]; d->p = p; d->cols = cols; d->rows = rows;
}
static void draw(s16 id, s16 x, s16 y)
{
    const Spr *s = &spr[id]; const u8 *src; u8 *dst;
    s16 h = s->h, cx = x >> 4, c0 = 0, c1 = s->cols, n, sh = x & 15;
    if (id == S_BOSS) sh >>= 1;
    src = s->d + (long)sh * s->size;
    if (y < 0) { src += -y * s->row; h += y; y = 0; }
    if (y + h > FLOOR) h = FLOOR - y;
    if (h <= 0) return;
    if (cx < 0) c0 = -cx;
    if (cx + c1 > 20) c1 = 20 - cx;
    n = c1 - c0; if (n <= 0) return;
    dst = back + ytab[y] + (cx + c0) * 8;
    if (y < LAYTOP) {
        /* list full => don't draw, or garbage would stay on screen */
        if (ndirty[cur] >= 48) return;
        mark(dst, y, n, h);
    }
    blit(src + c0 * 12, dst, n, h, (s->cols - n) * 12, 160 - n * 8);
}

/* one character. Colour c1 for the top half, c2 for the bottom half, background bg */
static void glyph(u8 *d, char ch, s16 c1, s16 c2, s16 bg)
{
    const u8 *f = font + (ch - 32) * 8; s16 p, half;
    for (half = 0; half < 2; half++, f += 4, d += 640, c1 = c2)
        for (p = 0; p < 4; p++) {
            u8 *q = d + p * 2, a = (c1 >> p) & 1, b = (bg >> p) & 1;
            if (a == b) { b = -b; q[0] = b; q[160] = b; q[320] = b; q[480] = b; }
            else { b = -b; q[0] = f[0] ^ b; q[160] = f[1] ^ b; q[320] = f[2] ^ b; q[480] = f[3] ^ b; }
        }
}
static void text(u8 *base, s16 x, s16 y, const char *s, s16 c1, s16 c2, s16 bg)
{
    for (; *s; s++, x++) glyph(base + ytab[y] + (x >> 1) * 8 + HALF(x), *s, c1, c2, bg);
}
/* status panel: only draw characters that changed since last time in this buffer */
static u16 hudc[2][80];
static void htext(s16 x, s16 y, const char *s, s16 c1, s16 c2)
{
    u16 *c = hudc[cur] + (y == 192 ? 40 : 0) + x;
    for (; *s; s++, x++, c++) {
        u16 k = (*s << 8) | (c1 << 4) | c2;
        if (*c != k) { *c = k; glyph(back + ytab[y] + (x >> 1) * 8 + HALF(x), *s, c1, c2, 2); }
    }
}
static void text2(s16 x, s16 y, const char *s, s16 c1, s16 c2) { text(scr[0], x, y, s, c1, c2, 0); text(scr[1], x, y, s, c1, c2, 0); }
static s16 slen(const char *s) { s16 n = 0; while (*s++) n++; return n; }
static void banner(s16 y, const char *s, s16 c1, s16 c2)
{
    s16 n = (slen(s) + 1) & ~1, x = ((40 - n) >> 1) & ~1;
    mark(back + ytab[y] + x * 4, y, n >> 1, 8);
    text(back, x, y, s, c1, c2, 0);
}

static void set_scr(u8 *p) { REG8(0xffff8201) = (u32)p >> 16; REG8(0xffff8203) = (u32)p >> 8; }
static u16 last_vbl;
NOINL static s16 flip(void)                   /* show the finished frame, return elapsed 1/50 s ticks */
{
    s16 n;
    set_scr(back);
    { u16 v = vbl_count; while (vbl_count == v) IDLE; }
    n = vbl_count - last_vbl; last_vbl += n;
    cur ^= 1; back = scr[cur];
    return n > 4 ? 4 : n;
}
static void clear_all(void)
{
    s16 i;
    for (i = 0; i < 2; i++) { wipe(scr[i], 20, 200); ndirty[i] = 0; memset(starp[i], 0, sizeof starp[i]); }
}
NOINL static void begin_frame(void)
{
    s16 i; Dirty *d = dirty[cur];
    for (i = ndirty[cur]; i > 0; i--, d++) wipe(d->p, d->cols, d->rows);
    ndirty[cur] = 0;
    for (i = 0; i < NSTAR; i++) if (starp[cur][i]) *starp[cur][i] = 0;
    draw_layers(back + LAYTOP * 160, far_sh[(farx >> 2) & 15] + ((farx >> 6) & 31), near_sh[nearx & 15] + ((nearx >> 4) & 31));
}
NOINL static void draw_stars(void)
{
    s16 i;
    for (i = 0; i < NSTAR; i++) {
        u16 *p = (u16 *)(back + ytab[star[i].y] + ((star[i].x >> 6) << 3) + 6);
        *p |= 0x8000 >> ((star[i].x >> 2) & 15); starp[cur][i] = p;
    }
}
NOINL static void scroll(void)
{
    s16 i;
    farx += 2; nearx += 2;
    for (i = 0; i < NSTAR; i++) if ((star[i].x -= star[i].v) < 0) { star[i].x += 1280; star[i].y = 4 + rnd() % 126; }
}

/* ================================================================ the game */
#define NEN 10
#define NSH 8
#define NEB 12
#define NEX 8
typedef struct { s16 on, x, y, vx, vy, hp, t, base, spr, flash; } Obj;   /* x,y in 1/8 pixels */
static Obj en[NEN], sh[NSH], eb[NEB], ex[NEX], pick, bosso;
#define LAST_LEVEL 5
static s16 won;
static s16 px, py, inv, lives, weapon, cool, level, demo, dead_t;
static s16 w_no, w_left, w_type, w_timer, w_gap, w_y, w_size, w_kills, drops, msg_t, anim, boss_max;
static u8 score[6], hi[6] = { 0, 1, 0, 0, 0, 0 }, newhi;
static u8 hud[2];
static char msg[24];
enum { E_SAUCER, E_CRYSTAL, E_DIVER, E_GUNNER };
static const s16 e_h[] = { 15, 15, 11, 15 }, e_w[] = { 30, 14, 15, 30 };
static const u8 e_pts[] = { 5, 10, 10, 15 };        /* points / 10 */

static void add_score(s16 tens)
{
    s16 i;
    while (tens >= 100) { tens -= 100; score[2]++; }
    while (tens >= 10) { tens -= 10; score[3]++; }
    score[4] += tens;
    for (i = 5; i > 0; i--) while (score[i] > 9) { score[i] -= 10; score[i - 1]++; }
    if (score[0] > 9) score[0] = 9;
    if (!demo) for (i = 0; i < 6; i++) {
        if (score[i] > hi[i]) { memcpy(hi, score, 6); newhi = 1; break; }
        if (score[i] < hi[i]) break;
    }
    hud[0] = hud[1] = 1;
}
static void digits(char *o, const u8 *d) { s16 i; for (i = 0; i < 6; i++) o[i] = '0' + d[i]; o[6] = 0; }

NOINL static void draw_hud(void)
{
    char b[16]; s16 i;
    htext(1, 184, "SCORE", 9, 9); digits(b, score); htext(7, 184, b, 7, 13);
    htext(1, 192, "HIGH  ", 9, 9); digits(b, hi); htext(8, 192, b, 8, 9);
    for (i = 0; i < 5; i++) b[i] = i < lives ? '#' : ' ';
    b[5] = 0; htext(34, 184, b, 11, 11);
    if (bosso.on) {
        s16 n = (bosso.hp * 8 + boss_max - 1) / boss_max;
        for (i = 0; i < 8; i++) b[i] = i < n ? '=' : '-';
        b[8] = 0; htext(17, 184, "MOTHERSHIP", 15, 15); htext(18, 192, b, 12, 11);
    } else {
        htext(17, 184, " LEVEL ", 9, 9); b[0] = '0' + level / 10; b[1] = '0' + level % 10; b[2] = 0;
        htext(24, 184, b, 7, 13); htext(26, 184, " ", 2, 2); htext(18, 192, "        ", 2, 2);
    }
    htext(29, 192, "  BUNS", 9, 9);
    for (i = 0; i < 3; i++) b[i] = i < weapon ? '+' : '-';
    b[3] = 0; htext(36, 192, b, 13, 12);
}
static void say(const char *s) { s16 i = 0; while ((msg[i] = s[i])) i++; msg_t = 100; }

static void boom(s16 x, s16 y)
{
    s16 i; for (i = 0; i < NEX; i++) if (!ex[i].on) { ex[i].on = 1; ex[i].x = x; ex[i].y = y; ex[i].t = 0; return; }
}
static void fire_eb(s16 x, s16 y, s16 vx, s16 vy)
{
    s16 i; for (i = 0; i < NEB; i++) if (!eb[i].on) { eb[i].on = 1; eb[i].x = x; eb[i].y = y; eb[i].vx = vx; eb[i].vy = vy; return; }
}
static void aim(s16 x, s16 y, s16 spd, s16 spread)  /* aimed shot at the moose */
{
    s16 dx = ((px + 16) << 3) - x, dy = ((py + 10) << 3) - y, m = ABS(dx) > ABS(dy) ? ABS(dx) : ABS(dy);
    if (m < 8) m = 8;
    fire_eb(x, y, divs((long)dx * spd, m), divs((long)dy * spd, m) + spread);
}
static void start_level(void)
{
    static char t[] = "LEVEL 00";
    w_no = 0; w_left = 0; w_timer = 110; bosso.on = 0;
    t[6] = '0' + level / 10; t[7] = '0' + level % 10; say(t);
    aur_theme = (level - 1) % 3; hud[0] = hud[1] = 1;
}
static void new_game(s16 d)
{
    s16 i;
    demo = d; memset(en, 0, sizeof en); memset(sh, 0, sizeof sh); memset(eb, 0, sizeof eb); memset(ex, 0, sizeof ex);
    memset(&pick, 0, sizeof pick); memset(score, 0, 6);
    px = 40; py = 70; inv = 100; lives = 3; weapon = 1; cool = 0; level = 1; drops = 0; dead_t = 0; newhi = 0; won = 0;
    for (i = 0; i < 2; i++) wipe(scr[i] + FLOOR * 160, 20, 16);
    clear_all(); memset(hudc, 0, sizeof hudc);
    for (i = 0; i < 2; i++) { s16 n; u16 *p = (u16 *)(scr[i] + FLOOR * 160); for (n = 0; n < 320; n++, p += 4) p[1] = 0xffff; }
    start_level();
}
static void spawn(void)
{
    s16 i; Obj *e;
    for (i = 0; i < NEN; i++) if (!en[i].on) break;
    if (i == NEN) return;
    e = &en[i]; memset(e, 0, sizeof *e);
    e->on = 1; e->spr = w_type; e->x = 330 << 3; e->base = w_y; e->hp = 1;
    e->vx = -(12 + (level > 6 ? 6 : level));
    e->t = (w_size - w_left) * 6;
    switch (w_type) {
    case E_SAUCER: e->vy = 24 + (w_no & 1) * 14; e->t = 0; break;
    case E_CRYSTAL: e->base = 10 + rnd() % 140; e->hp = 3; e->vx = -(7 + (rnd() & 7)); break;
    case E_DIVER: e->base = 10 + rnd() % 140; e->vx = -8; break;
    case E_GUNNER: e->hp = 2; e->vy = 12; e->vx = -9; break;
    }
    e->y = e->base << 3;
}
static void waves(void)
{
    s16 i;
    if (w_timer > 0) { w_timer--; return; }
    if (w_left > 0) { spawn(); w_left--; w_timer = w_left ? w_gap : 110 - (level > 6 ? 60 : level * 10); return; }
    if (bosso.on) return;
    if (w_no == 7) {
        for (i = 0; i < NEN; i++) if (en[i].on) return;     /* wait for the rest to leave */
        memset(&bosso, 0, sizeof bosso);
        bosso.on = 1; bosso.x = 330 << 3; bosso.y = 50 << 3; bosso.hp = boss_max = 30 + level * 12;
        say("THE MOTHERSHIP!"); hud[0] = hud[1] = 1; return;
    }
    w_no++;
    w_type = w_no == 1 ? E_SAUCER : w_no == 2 ? E_CRYSTAL : w_no == 3 ? E_DIVER : w_no == 4 ? E_GUNNER : rnd() & 3;
    w_size = w_left = w_type == E_GUNNER ? 3 + (level > 1) : w_type == E_SAUCER ? 6 : 5 + (level > 2);
    w_gap = w_type == E_SAUCER ? 22 : w_type == E_GUNNER ? 50 : 34;
    w_y = 45 + rnd() % 75; w_kills = 0;
}
static void hurt(void)
{
    if (inv || dead_t || won) return;
    sfx(FX_DIE); boom(px << 3, py << 3); boom((px + 14) << 3, (py + 6) << 3);
    if (weapon > 1) weapon--;
#ifndef GOD
    lives--;
#endif
    inv = 120; hud[0] = hud[1] = 1;
    if (lives <= 0) { dead_t = 1; boom((px + 8) << 3, (py - 6) << 3); }
}
static s16 hit(s16 ax, s16 ay, s16 aw, s16 ah, s16 bx, s16 by, s16 bw, s16 bh)
{ return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah; }

static void kill_en(Obj *e)
{
    boom((e->x) + ((e_w[e->spr] - 16) << 2), e->y); sfx(FX_BOOM); e->on = 0; add_score(e_pts[e->spr]);
    if (++w_kills == w_size && !pick.on) {      /* whole wave down: fika time! */
        pick.on = 1; pick.x = e->x; pick.y = e->y; pick.t = 0;
        pick.spr = (++drops % 4) == 0 ? S_COFFEE : S_BUN; add_score(10);
    }
}
static u8 robot(void)                           /* autopilot: predicts where shots will be and flies to a safe lane */
{
    static s16 lo[NEB + NEN], hi_[NEB + NEN], ta[NEB + NEN], tb[NEB + NEN];
    s16 i, k, n = 0, want = 60, bx = 999; u8 in = FIRE;
    if (bosso.on) want = (bosso.y >> 3) + 8;
    for (i = 0; i < NEN; i++) if (en[i].on) {
        s16 x = en[i].x >> 3, y = en[i].y >> 3;
        if (x > px + 34 && x < bx) { bx = x; want = y - 3; }
        if (x > px - 30 && x < px + 130) {
            s16 t = x > px + 28 ? divs((long)(px + 28 - x) << 3, en[i].vx) : 0;
            lo[n] = y - 23; hi_[n] = y + e_h[en[i].spr] + 3; ta[n] = t; tb[n++] = t + 30;
        }
    }
    if (pick.on && (pick.x >> 3) < 220) want = (pick.y >> 3) - 5;
    for (i = 0; i < NEB; i++) if (eb[i].on && eb[i].vx < 0) {
        s16 d1 = ((px + 28) << 3) - eb[i].x, d2 = ((px + 4) << 3) - eb[i].x, t1, t2, y1, y2;
        if (d2 > 0) continue;                   /* already past us */
        t1 = d1 < 0 ? divs(d1, eb[i].vx) : 0; t2 = divs(d2, eb[i].vx);
        if (t1 > 90) continue;
        y1 = (eb[i].y + eb[i].vy * t1) >> 3; y2 = (eb[i].y + eb[i].vy * t2) >> 3;
        if (y1 > y2) { s16 t = y1; y1 = y2; y2 = t; }
        lo[n] = y1 - 21; hi_[n] = y2 + 4; ta[n] = t1; tb[n++] = t2;
    }
    if (inv > 30) n = 0;
    for (k = 0; k < 160; k = k > 0 ? -k : 8 - k) {
        s16 c = want + k;
        if (c < 0 || c > 156) continue;
        for (i = 0; i < n; i++) {               /* where are we between ta and tb if we head for c now? */
            s16 a = ta[i] << 1, b = tb[i] << 1;
            if (c >= py) { a += py; if (a > c) a = c; b += py; if (b > c) b = c; }
            else { s16 t = py - a; if (t < c) t = c; a = py - b; if (a < c) a = c; b = t; }
            if (b > lo[i] && a < hi_[i]) break;
        }
        if (i == n) { want = c; break; }
    }
    if (want < py - 1) in |= UP; else if (want > py + 1) in |= DOWN;
    i = 44 + (sintab[anim >> 1 & 255] >> 2);    /* drift a little sideways too */
    if (px < i - 2) in |= RIGHT; else if (px > i + 2) in |= LEFT;
    return in;
}

NOINL static void step(u8 in)                         /* one logic step = 1/50 s */
{
    s16 i, j;
    anim++; scroll();
    if (msg_t) msg_t--;
    if (inv) inv--;
    if (!dead_t) {
        if (in & UP) py -= 2;
        if (in & DOWN) py += 2;
        if (in & LEFT) px -= 2;
        if (in & RIGHT) px += 2;
        if (py < 0) py = 0;
        if (py > 156) py = 156;
        if (px < 0) px = 0;
        if (px > 240) px = 240;
        if (cool) cool--;
        if ((in & FIRE) && !cool) {
            static const s8 vy[3][3] = { {0,0,0}, {-2,2,0}, {0,-9,9} };
            s16 n = weapon, k = 0;
            for (i = 0; i < NSH && k < n; i++) if (!sh[i].on) {
                sh[i].on = 1; sh[i].x = (px + 28) << 3; sh[i].y = (py + 9 + (n == 2 ? (k ? 4 : -4) : 0)) << 3; sh[i].vy = vy[n - 1][k++];
            }
            if (k) { cool = 9; sfx(FX_SHOT); }
        }
    } else dead_t++;
    if (won) won++; else waves();
    for (i = 0; i < NSH; i++) if (sh[i].on) { sh[i].x += 52; sh[i].y += sh[i].vy; if (sh[i].x > 318 << 3 || sh[i].y < 0) sh[i].on = 0; }
    for (i = 0; i < NEN; i++) {
        Obj *e = &en[i]; s16 x, y;
        if (!e->on) continue;
        e->t++; e->x += e->vx; if (e->flash) e->flash--;
        switch (e->spr) {
        case E_SAUCER: e->y = (e->base << 3) + ((sintab[(e->t * 3) & 255] * e->vy) >> 4); break;
        case E_CRYSTAL: e->y = (e->base << 3) + (sintab[(e->t * 2) & 255] >> 1); break;
        case E_DIVER:
            if (e->x < 285 << 3) { if (e->vx > -40) e->vx--; }
            else { if ((py << 3) + 40 > e->y) e->y += 8; else e->y -= 8; }
            break;
        case E_GUNNER:
            e->y = (e->base << 3) + ((sintab[(e->t) & 255] * e->vy) >> 4);
            if (e->t % 80 == 50 && e->x > 80 << 3) aim(e->x, e->y + 40, 14 + level, 0);
            break;
        }
        if (e->y < 0) e->y = 0;
        if (e->y > 164 << 3) e->y = 164 << 3;
        x = e->x >> 3; y = e->y >> 3;
        if (x < -34) { e->on = 0; continue; }
        if (x < 312) for (j = 0; j < NSH; j++) if (sh[j].on && sh[j].y > e->y - 24 && sh[j].y < e->y + 120 && hit(sh[j].x >> 3, sh[j].y >> 3, 13, 3, x, y, e_w[e->spr], e_h[e->spr])) {
            sh[j].on = 0;
            if (--e->hp <= 0) { kill_en(e); break; }
            e->flash = 4; sfx(FX_HIT);
        }
        if (e->on && !inv && !dead_t && hit(px + 8, py + 5, 20, 13, x + 2, y + 2, e_w[e->spr] - 4, e_h[e->spr] - 4)) { kill_en(e); hurt(); }
    }
    for (i = 0; i < NEB; i++) if (eb[i].on) {
        s16 x, y;
        eb[i].x += eb[i].vx; eb[i].y += eb[i].vy; x = eb[i].x >> 3; y = eb[i].y >> 3;
        if (x < -8 || x > 320 || y < -6 || y > 180) { eb[i].on = 0; continue; }
        if (!inv && !dead_t && hit(px + 9, py + 6, 18, 11, x + 1, y + 1, 5, 4)) { eb[i].on = 0; hurt(); }
    }
    for (i = 0; i < NEX; i++) if (ex[i].on && ++ex[i].t >= 20) ex[i].on = 0;
    if (pick.on) {
        pick.t++; pick.x -= 8; if (pick.x < -(16 << 3)) pick.on = 0;
        else if (!dead_t && hit(px, py, 32, 23, pick.x >> 3, pick.y >> 3, 15, 13)) {
            pick.on = 0; sfx(FX_PICK); add_score(25);
            if (pick.spr == S_COFFEE) { if (lives < 5) lives++; say("COFFEE! EXTRA LIFE"); }
            else if (weapon < 3) { weapon++; say(weapon == 3 ? "TRIPLE BUN!" : "CINNAMON BUN!"); }
            else add_score(50);
            hud[0] = hud[1] = 1;
        }
    }
    if (bosso.on) {
        Obj *b = &bosso; s16 x, y;
        b->t++;
        if (b->x > 244 << 3) b->x -= 8;
        b->y = (68 << 3) + sintab[b->t & 255] * 4;
        x = b->x >> 3; y = b->y >> 3;
        if (b->t > 90) {
            s16 r = 80 - (level > 5 ? 40 : level * 8);
            if (b->t % r == 0) { s16 k; for (k = -1; k < 2; k++) aim(b->x + 16, b->y + 160, 14 + level, k * 6); }
            if (b->t % 190 == 0) { s16 k; for (k = -2; k < 3; k++) fire_eb(b->x + 100, b->y + 200, -13, k * 5); }
        }
        for (j = 0; j < NSH; j++) if (sh[j].on && hit(sh[j].x >> 3, sh[j].y >> 3, 13, 3, x + 8, y + 3, 50, 32)) {
            sh[j].on = 0; hud[0] = hud[1] = 1;
            if (!(b->hp & 3)) boom(sh[j].x, sh[j].y - 40);
            sfx(FX_HIT);
            if (--b->hp <= 0) {
                for (i = 0; i < NEB; i++) eb[i].on = 0;
                for (i = 0; i < NEX; i++) { ex[i].on = 1; ex[i].t = -(i * 3); ex[i].x = b->x + ((rnd() % 48) << 3); ex[i].y = b->y + ((rnd() % 26) << 3); }
                b->on = 0; add_score(250); sfx(FX_DIE);
                if (level == LAST_LEVEL) won = 1; else { level++; start_level(); }
                break;
            }
        }
        if (b->on && hit(px + 8, py + 5, 20, 13, x + 6, y + 6, 52, 28)) hurt();
    }
}

NOINL static void draw_game(void)
{
    s16 i;
    static const u8 es[] = { S_SAUCER0, S_CRYSTAL, S_DIVER, S_GUNNER0 };
    begin_frame(); draw_stars();
    if (msg_t) banner(24, msg, 7, 13);
    if (bosso.on) draw(S_BOSS, bosso.x >> 3, bosso.y >> 3);
    if (pick.on) draw(pick.spr, pick.x >> 3, (pick.y >> 3) + (sintab[(pick.t * 5) & 255] >> 5));
    for (i = 0; i < NEN; i++) if (en[i].on && !(en[i].flash & 2)) {
        s16 s = es[en[i].spr];
        if (!(en[i].spr & 1) ? en[i].spr == E_SAUCER : en[i].spr == E_GUNNER) s += (anim >> 3) & 1;
        draw(s, en[i].x >> 3, en[i].y >> 3);
    }
    for (i = 0; i < NSH; i++) if (sh[i].on) draw(S_SHOT, sh[i].x >> 3, sh[i].y >> 3);
    if (!dead_t && !(inv & 4)) draw(S_MOOSE0 + ((anim >> 2) & 1), px, py);
    for (i = 0; i < NEX; i++) if (ex[i].on && ex[i].t >= 0) draw(S_EXPL0 + (ex[i].t / 5), ex[i].x >> 3, ex[i].y >> 3);
    for (i = 0; i < NEB; i++) if (eb[i].on) draw(S_EBUL, eb[i].x >> 3, eb[i].y >> 3);
    if (hud[cur]) { hud[cur] = 0; draw_hud(); }
}

#ifdef TEST
u16 perf[5];                                    /* histogram: frames that took 1,2,3.. VBLs */
#endif
/* returns 0 = game over, 1 = aborted, 2 = game completed */
static s16 play(s16 is_demo)
{
    s16 n = 1, i, paused = 0; u8 fire_was = 1;
    u16 t = 0;
    new_game(is_demo); last_key = 0;
    if (!is_demo) { music_on = 1; music_reset(0); }
    last_vbl = vbl_count;
    for (;;) {
        u8 in = read_input();
        if (last_key == 0x01) { last_key = 0; if (!is_demo) while (keys[1]) IDLE; return 1; }
        if (is_demo) {
            t += n;
            if ((in & FIRE) && !fire_was) return 1;
            fire_was = in & FIRE;
#ifndef TEST
            if (t > 1800) return 1;
#endif
        } else if (last_key == 0x19) {
            last_key = 0; paused = !paused; music_on = !paused; if (paused) say("PAUSED");
        }
        if (!paused) for (i = 0; i < n; i++) step(is_demo || AUTO ? robot() : in);
        if (dead_t > 110) return 0;
        if (won > 130) return 2;
        draw_game(); n = flip();
#ifdef TEST
        perf[n]++;
        { static u16 k; static u8 lv; if (level > lv) lv = level; if (!(++k & 127)) { char b[34]; s16 a, d; for (a = 0; a < 5; a++) { u16 v = a ? perf[a] : lv; b[a * 6 + 5] = ' '; for (d = 4; d >= 0; d--) { b[a * 6 + d] = '0' + v % 10; v /= 10; } } b[30] = 0; text(scr[0], 0, 192, b, 7, 7, 2); text(scr[1], 0, 192, b, 7, 7, 2); } }
#endif
    }
}

static void put_logo(void)
{
    s16 i, y, x, p;
    for (i = 0; i < 2; i++) {
        const u16 *s = logo_src;
        for (y = 0; y < LOGO_H; y++) {
            u16 *d = (u16 *)(scr[i] + ytab[16 + y] + 8);
            for (x = 0; x < LOGO_W; x++) { s++; for (p = 0; p < 4; p++) *d++ = *s++; }
        }
    }
}
static void ground(void)
{
    s16 i, n;
    for (i = 0; i < 2; i++) { u16 *p = (u16 *)(scr[i] + FLOOR * 160); for (n = 0; n < 320; n++, p += 4) p[1] = 0xffff; }
}
/* title screen. 0 = start, 1 = quit, 2 = demo */
static s16 title(void)
{
    char b[8]; u8 was = 1; u16 t = 0; s16 i;
    clear_all(); ground(); put_logo();
    aur_theme = 0; last_key = 0;
    text2(8, 58, "SAVE THE NORTHERN LIGHTS!", 7, 8);
    text2(11, 74, "HIGH SCORE", 9, 9); digits(b, hi); text2(22, 74, b, 7, 13);
    for (i = 0; i < 2; i++) text(scr[i], 1, 188, "JOYSTICK/ARROWS+SPACE P PAUSE ESC QUIT", 9, 9, 2);
    if (!music_on) { music_on = 1; music_reset(4); }
    last_vbl = vbl_count;
    for (;;) {
        s16 n; u8 in = read_input();
        if (last_key == 0x01) return 1;
        if ((in & FIRE) && !was) { seed ^= vbl_count; return 0; }
        was = in & FIRE;
        begin_frame();
        if (t & 32) banner(92, " PRESS FIRE", 13, 12);
        { s16 x = (s16)((u16)(t + (t >> 1)) % 460u) - 60;
          draw(S_MOOSE0 + ((t >> 2) & 1), x, 116 + (sintab[(t * 3) & 255] >> 4));
          draw(S_SAUCER0 + ((t >> 3) & 1), x - 70, 118 + (sintab[(t * 4) & 255] >> 4)); }
        n = flip(); t += n; while (n--) scroll();
        if (t > 1000) return 2;
#ifdef HOLD
        if (t > 200) return 0;
#endif
    }
}
static void ending(void)
{
    static const s16 fx_x[6] = { 20, 270, 60, 230, 120, 180 };
    char b[8]; u8 was = 1; u16 t = 0; s16 i;
    clear_all(); ground(); put_logo();
    aur_theme = 0; last_key = 0;
    text2(6, 58, "THE NORTHERN LIGHTS ARE SAVED", 7, 13);
    text2(12, 74, "SCORE", 9, 9); digits(b, score); text2(20, 74, b, 7, 13);
    if (newhi) text2(12, 90, "NEW HIGH SCORE!", 13, 12);
    for (i = 0; i < 2; i++) text(scr[i], 7, 188, "TIME FOR COFFEE. WELL DONE!", 9, 9, 2);
    last_vbl = vbl_count;
    while (t < 1000) {
        s16 n; u8 in = read_input();
        if (t > 60 && (((in & FIRE) && !was) || last_key == 1)) break;
        was = in & FIRE;
        begin_frame();
        for (i = 0; i < 6; i++) { s16 a = ((t >> 2) + i * 7) % 42; if (a < 16) draw(S_EXPL0 + (a >> 2), fx_x[i], 104 + (i * 11 & 31)); }
        i = t < 300 ? (t >> 1) - 32 : 118;
        draw(S_COFFEE, i + 58, 124 + (sintab[(t * 3) & 255] >> 5));
        draw(S_BUN, i + 82, 126 + (sintab[(t * 3 + 60) & 255] >> 5));
        draw(S_MOOSE0 + ((t >> 2) & 1), i, 120 + (sintab[(t * 2) & 255] >> 4));
        n = flip(); t += n; while (n--) scroll();
    }
    last_key = 0;
}
static void game_over(void)
{
    u8 was = 1; u16 t = 0; last_key = 0;
    last_vbl = vbl_count;
    while (t < 400) {
        s16 n; u8 in = read_input();
        if (t > 40 && (((in & FIRE) && !was) || last_key == 1)) break;
        was = in & FIRE;
        begin_frame(); draw_stars();
        banner(50, "GAME OVER", 7, 13);
        if (newhi) banner(70, "NEW HIGH SCORE!", 13, 12);
        n = flip(); t += n; while (n--) scroll();
    }
}

#define HIFILE "NORRSKEN.HI"
static u8 hi_dirty;
void save_hiscore(void) { if (hi_dirty) file_save(HIFILE, hi, 6); }

void game_main(void)
{
    u16 oldpal[16]; u8 oh, om, orez, osync; s16 i; u8 t[6];
    if (get_rez() == 2) { con_print("NORRSKEN needs a colour monitor.\r\n"); return; }
    con_print("\033E\033fNORRSKEN\r\n\r\nLoading...\r\n");
    if (file_load(HIFILE, t, 6) == 6) { for (i = 0; i < 6 && t[i] <= 9; i++) ; if (i == 6) memcpy(hi, t, 6); }
    scr[0] = (u8 *)(((u32)screens + 255) & ~255UL); scr[1] = phys_base();
    for (i = 0; i < 200; i++) ytab[i] = i * 160;
    prep_sprites(); prep_layer(far_src, far_sh[0], 48); prep_layer(near_src, near_sh[0], 24);
    for (i = 0; i < NSTAR; i++) { star[i].x = rnd() % 1280; star[i].y = 4 + rnd() % 126; star[i].v = 1 + (i % 3); }
    oh = REG8(0xffff8201); om = REG8(0xffff8203); orez = REG8(0xffff8260); osync = REG8(0xffff820a);
    for (i = 0; i < 16; i++) oldpal[i] = REG16(0xffff8240 + i * 2);
    ikbd_send(0x12); ikbd_send(0x14);           /* mouse off, joystick on */
    raster_ptr = aurora;
    back = scr[0]; cur = 0;
    irq_install();
    { u16 v = vbl_count; while (v == vbl_count) IDLE; }
    for (i = 0; i < 16; i++) REG16(0xffff8240 + i * 2) = 0;
    set_scr(scr[1]); REG8(0xffff8260) = 0; REG8(0xffff820a) = 2;
    for (i = 1; i < 16; i++) REG16(0xffff8240 + i * 2) = palette[i];
#ifdef TEST
    seed = TEST;
    for (;;) play(1);
#endif
    for (;;) {
        s16 r = title();
        if (r == 1) break;
        if (r == 2) { play(1); continue; }
#ifdef AUTOPLAY
        seed = AUTOPLAY;
        for (i = 0; i < NSTAR; i++) { star[i].x = rnd() % 1280; star[i].y = 4 + rnd() % 126; }
        farx = nearx = 0; anim = 0;
#endif
        r = play(0);
        if (!r) game_over(); else if (r == 2) ending();
#ifdef HOLD
        for (;;) ;
#endif
        if (newhi) hi_dirty = 1;
#ifdef WEB
        save_hiscore();                         /* a browser tab can be closed at any time */
#endif
    }
    music_on = 0; clear_all(); irq_remove();
    PSG(7, 0xff); PSG(8, 0); PSG(9, 0); PSG(10, 0);
    ikbd_send(0x08);                            /* mouse back on */
    REG8(0xffff820a) = osync; REG8(0xffff8260) = orez; REG8(0xffff8201) = oh; REG8(0xffff8203) = om;
    for (i = 0; i < 16; i++) REG16(0xffff8240 + i * 2) = oldpal[i];
}
