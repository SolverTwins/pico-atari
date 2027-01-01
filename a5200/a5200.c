/*
 * Atari 5200: ANTIC and GTIA line by line (the colours and objects changed in
 * the middle of a line take effect where they are), POKEY, the analogue
 * controllers and their keypads. Uses /BIOS/5200.rom when it is there and a
 * small one of its own (bios.c) when it is not.
 */
#include <string.h>
#include <stdlib.h>
#include "../core/machine.h"
#include "../core/gr_port.h"
#include "../core/pokey.h"
const char hc_name[] = "pico-Atari5200"; const char hc_extensions[] = ".a52 .bin .car .zip";
extern const unsigned char a52_colors[768]; void a52_bios(uint8_t *b);
static const hc_host_t *H; static uint8_t *rom, *cart, bios[2048]; static uint32_t romsize; static uint16_t pal[256]; static uint8_t *ram;
#define MACHINE_FIELDS
#include "../core/antic.h"
static uint32_t pads[2]; static uint8_t rows_[2]; static int16_t *au; static int nau; static int s_draw, kind; static int px[2], py[2];


/* --- the bus ------------------------------------------------------------------------------------------ */
static uint8_t GR_HOT(crd)(uint16_t a) /* the cartridge, 4000 to bfff */
{
    a -= 0x4000;
    switch (kind)
    {
    case 1: return cart[a & (romsize - 1)]; /* 4, 8, 16 KB, seen everywhere */
    case 2: return a < 0x4000 ? cart[a & 0x1fff] : cart[0x2000 + (a & 0x1fff)]; /* two chips of 8 KB */
    case 4: if (a < 0x1000) { if (a >= 0xff6 && a <= 0xff9) S.bank[0] = (uint8_t)(a - 0xff6); return cart[S.bank[0] * 0x1000 + a]; } if (a < 0x2000) { a &= 0xfff; if (a >= 0xff6 && a <= 0xff9) S.bank[1] = (uint8_t)(a - 0xff6); return cart[0x4000 + S.bank[1] * 0x1000 + a]; } if (a >= 0x4000) return cart[0x8000 + (a & 0x1fff)]; return 0xff; /* Bounty Bob */
    default: return cart[a & 0x7fff];
    }
}
static inline uint8_t GR_HOT(ard)(uint16_t a) { if (a < 0x4000) return ram[a]; if (a < 0xc000) return crd(a); if (a >= 0xf800) return bios[a & 0x7ff]; return 0xff; }

static struct { uint16_t pc; uint8_t a, x, y, s, c, v, d, i; uint8_t nz_n, nz_z; uint8_t nmi, irq, jam; } r6;
static inline void irqs(void) { r6.irq = (uint8_t)((~S.pk.irqst & S.pk.irqen) != 0); }
static inline int cck(void) { return (int)(S.cyc - S.l0) * 2; }
static uint8_t io_r(uint16_t a)
{
    if (a < 0xd000)
    {
        a &= 31; gtia_to(cck());
        if (a < 4) return S.mpf[a]; if (a < 8) return S.ppf[a & 3]; if (a < 12) return S.mpl[a & 3]; if (a < 16) return S.ppl[a & 3];
        if (a < 20) return S.trig[a & 3]; if (a == 20) return 0x0f; if (a == 31) return (uint8_t)(~S.consol & 15); return 0x0f;
    }
    if (a >= 0xd400 && a < 0xd600)
    {
        switch (a & 15) { case 0x0b: { int l = S.line; if (S.cyc - S.l0 >= 110) l++; return (uint8_t)((l >= 262 ? 0 : l) >> 1); } case 0x0f: return S.nmist | 0x1f; } return 0xff;
    }
    if (a >= 0xe800 && a < 0xf000) { const uint32_t c = S.pk.cyc; S.pk.cyc += S.cyc - S.l0; const uint8_t v = pokey_r(&S.pk, a); S.pk.cyc = c; return v; }
    return 0xff;
}
static void GR_HOT(io_w)(uint16_t a, uint8_t d)
{
    if (a < 0xc000) return;
    if (a < 0xd000)
    {
        a &= 31; const int c = cck();
        if (a < 8) { gtia_to(c + 5); S.hpos[a] = d; } else if (a < 13) { gtia_to(c + 5); S.size[a - 8] = d; } else if (a < 18) { gtia_to(c + 3); S.graf[a - 13] = d; }
        else if (a < 22) { gtia_to(c + 1); S.colpm[a - 18] = d & 0xfe; } else if (a < 26) { gtia_to(c + 1); S.colpf[a - 22] = d & 0xfe; } else if (a == 26) { gtia_to(c + 1); S.colbk = d & 0xfe; }
        else if (a == 27) { gtia_to(c + 1); S.prior = d; } else if (a == 28) S.vdelay = d; else if (a == 29) S.gractl = d;
        else if (a == 30) { gtia_to(c); memset(S.mpf, 0, 16); } else S.consol = d; return;
    }
    if (a >= 0xd400 && a < 0xd600)
    {
        switch (a & 15)
        {
        case 0: S.dmactl = d; break; case 1: S.chactl = d; break; case 2: S.dl = (uint16_t)((S.dl & 0xff00) | d); break; case 3: S.dl = (uint16_t)((S.dl & 0xff) | d << 8); break;
        case 4: S.hscrol = d & 15; break; case 5: S.vscrol = d & 15; break; case 7: S.pmbase = d; break; case 9: S.chbase = d; break; case 10: S.wsync = 1; break; case 14: S.nmien = d; break; case 15: S.nmist = 0; break;
        }
        return;
    }
    if (a >= 0xe800 && a < 0xf000) { const uint32_t c = S.pk.cyc; S.pk.cyc += S.cyc - S.l0; pokey_w(&S.pk, a, d); S.pk.cyc = c; irqs(); }
}
#define R6_DECLARED
#define A6502_HOT(f) GR_HOT(f)
static inline uint8_t RD(uint16_t a) { S.cyc++; if (a < 0x4000) return ram[a]; if (a < 0xc000) return kind == 3 ? cart[a - 0x4000] : crd(a); if (a >= 0xf800) return bios[a & 0x7ff]; return io_r(a); }
static inline void WR(uint16_t a, uint8_t d) { S.cyc++; if (a < 0x4000) ram[a] = d; else io_w(a, d); }
#include "../core/a6502.h"

#define ANTIC_LINES 262
#include "../core/antic.h"

/* --- what main.cpp calls ------------------------------------------------------------------------------------- */
static const char *const n_stick[] = {"Slow", "Normal", "Fast"};
const hc_option_t hc_options[] = {{"Stick", "How far the pad pushes the analogue stick", 3, n_stick, 1, 0}}; const int hc_noptions = 1; int hc_optval[1] = {1};
const hc_key_t hc_keylist[] = {{"Start", 0, 0, 0x3a}, {"Pause", 0, 1, 0x3b}, {"Reset", 0, 2, 0x3c}, {"0", 0, 3, 0x27}, {"1", 0, 4, 0x1e}, {"2", 0, 5, 0x1f}, {"3", 0, 6, 0x20}, {"4", 0, 7, 0x21}, {"5", 1, 0, 0x22}, {"6", 1, 1, 0x23}, {"7", 1, 2, 0x24}, {"8", 1, 3, 0x25}, {"9", 1, 4, 0x26}, {"Star", 1, 5, 0x2d}, {"Hash", 1, 6, 0x2e}};
const int hc_nkeys = 15; const uint8_t hc_hid_shift = 0xff, hc_hid_ctrl = 0xff, hc_hid_graph = 0xff; const uint8_t hc_osk[] = {0, 1, 2, 0xff, 4, 5, 6, 0xff, 7, 8, 9, 0xff, 10, 11, 12, 0xff, 13, 3, 14, 0xff, 0xfe}; const uint8_t hc_osk_shift = 0xfd;
static const uint8_t code[15] = {0x39, 0x31, 0x29, 0x25, 0x3f, 0x3d, 0x3b, 0x37, 0x35, 0x33, 0x2f, 0x2d, 0x2b, 0x27, 0x23}; static int keyheld = -1; static uint8_t shheld;
void hc_init(const hc_host_t *h) { static hc_host_t c; c = *h; H = &c; pokey_init(); for (int i = 0; i < 256; i++) pal[i] = h->rgb(a52_colors[i * 3], a52_colors[i * 3 + 1], a52_colors[i * 3 + 2]); static uint8_t r[16384]; ram = r; }
void hc_reset(void) { memset(&S, 0, sizeof S); memset(ram, 0, 16384); pokey_reset(&S.pk); S.nmist = 0; memset(S.trig, 1, 4); S.bank[0] = S.bank[1] = 0; px[0] = px[1] = py[0] = py[1] = 114; keyheld = -1; shheld = 0; r6_reset(); }
const char *hc_start(const char *path, uint8_t *data, uint32_t size)
{
    uint32_t n = 0; int two = 0; cart = data; romsize = size; if (size > 16 && !memcmp(data, "CART", 4)) { cart += 16; romsize -= 16; two = data[7] == 6 ? 1 : data[7] == 16 ? -1 : 0; } if (romsize & 0xfff) romsize &= ~0xfffu;
    if (!romsize || romsize > 0x10000) return "Not an Atari 5200 cartridge";
    kind = romsize <= 8192 ? 1 : romsize == 32768 ? 3 : romsize == 40960 ? 4 : 3;
    if (romsize == 16384)
    { /* one chip or two? by where the program starts */
        if (!two) two = cart[0x3fff] < 0x80 ? 1 : -1; kind = two > 0 ? 2 : 1;
    }
    uint8_t *b = H->load("/BIOS/5200.rom", &n); if (b && n >= 2048) memcpy(bios, b, 2048); else a52_bios(bios); if (b) H->free(b);
    hc_reset(); return NULL;
}
void hc_stop(void) {}
int hc_fps(void) { return 60; }
static void inputs(void)
{
    static const int st[3] = {60, 85, 110}; const int e = st[hc_optval[0]];
    for (int k = 0; k < 2; k++)
    {
        const uint32_t p = pads[k]; const int tx = 114 + (p & HC_RIGHT ? e : 0) - (p & HC_LEFT ? e : 0), ty = 114 + (p & HC_DOWN ? e : 0) - (p & HC_UP ? e : 0);
        px[k] = tx; py[k] = ty; S.pk.pot[2 * k] = (uint8_t)px[k]; S.pk.pot[2 * k + 1] = (uint8_t)py[k]; S.trig[k] = p & HC_A ? 0 : 1;
    }
    const int sel = S.consol & 3, sh = sel < 2 && (pads[sel] & HC_B); S.pk.skstat |= 0x0c; if (sh) { S.pk.skstat &= ~8; if (!shheld && (S.pk.irqen & 0x80)) S.pk.irqst &= ~0x80; } shheld = (uint8_t)sh;
    int key = -1; if (sel == 0) for (int i = 0; i < 15; i++) if (rows_[i >> 3] >> (i & 7) & 1) { key = i; break; }
    if (key >= 0) { S.pk.skstat &= ~4; if (key != keyheld) { S.pk.kbcode = (uint8_t)(code[key] | (sh ? 0x40 : 0)); if (S.pk.irqen & 0x40) S.pk.irqst &= ~0x40; } } keyheld = key; irqs();
}
int GR_HOT(hc_frame)(int draw, int16_t *audio)
{
    static uint32_t ph; static int32_t sum; static int scy; au = audio; nau = 0; s_draw = draw; inputs();
    for (S.line = 0; S.line < 262; S.line++)
    {
        if (S.line == 248) { S.nmist = 0x40; if (S.nmien & 0x40) r6.nmi = 1; }
        S.nmist &= (uint8_t)~0x80; S.drawn = 0; const int stolen = antic_line() + objects(); if (S.nmist & 0x80) S.nmist = 0x80;
        const uint32_t end = S.l0 + 114; int dli = (S.nmist & 0x80) && (S.nmien & 0x80), spent = 0;
        while ((int32_t)(end - S.cyc) > 0)
        {
            const uint32_t at = S.cyc - S.l0;
            if (dli && at >= 8) { dli = 0; r6.nmi = 1; }
            if (!spent && at >= 20) { spent = 1; S.cyc += (uint32_t)stolen; if (S.cyc - S.l0 >= 114) break; }
            if (S.wsync) { S.wsync = 0; if (!spent) { spent = 1; } if (at < 104) { S.cyc = S.l0 + 104; } else { S.cyc = end + 104 < S.cyc ? S.cyc : end; S.wsync = at >= 104 ? 1 : 0; break; } continue; }
            r6_step(); if (r6.jam) { S.cyc = end; }
        }
        gtia_to(228); S.l0 = end;
        const int y = S.line - 8; if (y >= 0 && y < 240 && draw) memcpy(H->line(y), out, 640);
        const int t = pokey_run(&S.pk, 114, &sum); scy += 114; if (t & S.pk.irqen & 7) { S.pk.irqst &= (uint8_t)~(t & S.pk.irqen & 7); irqs(); }
        ph += 114 * 44100; if (ph >= 1789773) { const int32_t o = (int32_t)(((int64_t)sum * 500) / scy); sum = scy = 0; while (ph >= 1789773) { ph -= 1789773; if (nau < HC_MAX_SAMPLES) { au[2 * nau] = au[2 * nau + 1] = (int16_t)o; nau++; } } }
    }
    return nau;
}
void hc_canvas(int *w, int *h) { *w = 320; *h = 240; }
void hc_keys(const uint8_t r[16]) { rows_[0] = r[0]; rows_[1] = r[1]; }
void hc_pads(uint32_t a, uint32_t b) { pads[0] = a; pads[1] = b; }
int hc_typing(void) { return 0; } int hc_disk_dirty(void) { return 0; } void hc_disk_clean(void) {} const uint8_t *hc_disk(uint32_t *n) { *n = 0; return NULL; } const char *hc_insert(uint8_t *d, uint32_t n) { return "No drive"; } int hc_disk_led(void) { return 0; } uint8_t *hc_battery(uint32_t *n) { *n = 0; return NULL; }
int hc_state(hc_state_fn fn, void *ctx, int loading) { return fn(ctx, &S, sizeof S) && fn(ctx, &r6, sizeof r6) && fn(ctx, ram, 16384) && fn(ctx, names, sizeof names); }
