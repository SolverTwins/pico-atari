/*
 * Atari 800XL and 130XE: the chips of the 5200 (core/antic.h, core/pokey.h),
 * with a PIA, 64 or 128 KB, the keyboard, cartridges, discs (.atr) and
 * programs (.xex). The discs go through the OS's own call for the serial bus
 * (SIOV), which is answered here at once, as in Atari800 and Altirra.
 * Needs the user's OS: /BIOS/a800xl.zip, or ATARIXL.ROM and ATARIBAS.ROM.
 */
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include "../core/machine.h"
#include "../core/gr_port.h"
#include "../core/pokey.h"
#include "../core/unzip.h"
const char hc_name[] = "pico-Atari800"; const char hc_extensions[] = ".xex .atr .car .rom .bin .com .exe .zip";
#include "../a5200/colors.c"
#define NPAGES 256
static const hc_host_t *H; static uint8_t *cart, *disk, *ext, *ram, *os, *basic; static uint32_t cartsize, disksize; static uint16_t pal[256]; static int lines = 262;
static int ctype, cmask, dirty, led, isxex; static uint32_t xpos;
#define MACHINE_FIELDS uint8_t pia[4], piactl[2], portb, cbank, con, boot; uint32_t xat; uint16_t xfirst; uint8_t xstarted, spk;
#include "../core/antic.h"
static const uint8_t *rp[NPAGES], *ra[NPAGES]; static uint8_t *wp[NPAGES]; /* what the 6502 reads, what ANTIC reads, what is written; NULL: a chip */
static uint32_t pads[2]; static uint8_t rows_[16]; static int16_t *au; static int nau;
static struct { uint16_t pc; uint8_t a, x, y, s, c, v, d, i; uint8_t nz_n, nz_z; uint8_t nmi, irq, jam; } r6;
static inline void irqs(void) { r6.irq = (uint8_t)((~S.pk.irqst & S.pk.irqen) != 0); }
static inline int cck(void) { return (int)(S.cyc - S.l0) * 2; }
static inline uint8_t GR_HOT(ard)(uint16_t a) { const uint8_t *p = ra[a >> 8]; return p ? p[a & 255] : 0xff; }

/* --- the memory ------------------------------------------------------------------------------------------ */
enum { C_NONE, C_8, C_16, C_XEGS, C_SXEGS, C_MAX8, C_OSS, C_OSS43, C_WILL, C_EXP, C_DIA, C_MEGA, C_BOB, C_DB32, C_BLIZ, C_RIGHT, C_PHX, C_SDX, C_TURBO, C_ATRAX, C_ADA };
#include "carts.h"
static void setr(int a, int n, const uint8_t *p) { for (int i = 0; i < n; i++) rp[a + i] = ra[a + i] = p ? p + i * 256 : NULL; }
static void setw(int a, int n, uint8_t *p) { for (int i = 0; i < n; i++) wp[a + i] = p ? p + i * 256 : NULL; }
static uint8_t none[256], sink[256];
static void pages(void)
{
    const uint8_t pb = S.portb; const int osr = pb & 1, bas = !(pb & 2), self = !(pb & 0x80) && osr;
    for (int i = 0; i < 256; i++) { rp[i] = ra[i] = ram + i * 256; wp[i] = ram + i * 256; }
    if (ext) { uint8_t *b = ext + (pb >> 2 & 3) * 0x4000; if (!(pb & 0x10)) for (int i = 0; i < 64; i++) { rp[0x40 + i] = b + i * 256; wp[0x40 + i] = b + i * 256; } if (!(pb & 0x20)) for (int i = 0; i < 64; i++) ra[0x40 + i] = b + i * 256; }
    if (osr) { setr(0xc0, 16, os); setr(0xd8, 40, os + 0x1800); setw(0xc0, 16, NULL); setw(0xd8, 40, NULL); for (int i = 0xc0; i < 0x100; i++) if (i < 0xd0 || i >= 0xd8) wp[i] = sink; }
    if (self && (!ext || (pb & 0x10))) { setr(0x50, 8, os + 0x1000); for (int i = 0x50; i < 0x58; i++) wp[i] = sink; }
    const uint8_t *lo = NULL, *hi = NULL; static const uint8_t *q[4]; memset(q, 0, sizeof q); const uint8_t k = S.cbank;
#define B8(n) (cart + (uint32_t)(n) * 0x2000)
    switch (ctype)
    {
    case C_8: hi = cart; break; case C_PHX: if (!k) hi = cart; break; case C_SDX: case C_TURBO: case C_ATRAX: case C_ADA: if (k != 0xff) hi = B8(k & cmask); break; case C_RIGHT: lo = cart; break; case C_16: lo = cart; hi = B8(1); break;
    case C_XEGS: lo = B8(k & cmask); hi = cart + cartsize - 0x2000; break; case C_SXEGS: if (!(k & 0x80)) { lo = B8(k & cmask); hi = cart + cartsize - 0x2000; } break;
    case C_MAX8: case C_WILL: if (k != 0xff) hi = B8(k & cmask); break; case C_EXP: case C_DIA: if (k != 0xff) hi = B8(k & cmask); break;
    case C_MEGA: if (!(k & 0x80)) { lo = B8((k & cmask) * 2); hi = B8((k & cmask) * 2 + 1); } break; case C_BLIZ: if (!k) { lo = cart; hi = B8(1); } break;
    case C_DB32: lo = B8(k & 3); hi = B8(3); break;
    case C_OSS: if (k < 4) { q[0] = cart + (k == 0 ? 0 : k == 1 ? 0x1000 : k == 2 ? 0x2000 : 0x2000); q[1] = cart + 0x3000; } break; case C_OSS43: if (k < 4) { q[0] = cart + (uint32_t)(k == 3 ? 1 : k == 1 ? 1 : k == 2 ? 2 : 0) * 0x1000; q[1] = cart + 0x3000; } break;
    case C_BOB: hi = cart + 0x8000; break;
    }
    if (lo) { setr(0x80, 32, lo); for (int i = 0x80; i < 0xa0; i++) wp[i] = sink; }
    if (q[0]) { setr(0xa0, 16, q[0]); setr(0xb0, 16, q[1]); } else if (hi) setr(0xa0, 32, hi); else if (bas) setr(0xa0, 32, basic);
    if (hi || q[0] || bas) for (int i = 0xa0; i < 0xc0; i++) wp[i] = sink;
    if (ctype == C_BOB) { setr(0x80, 16, cart + (S.cbank & 3) * 0x1000); setr(0x90, 16, cart + 0x4000 + (S.cbank >> 4 & 3) * 0x1000); rp[0x8f] = rp[0x9f] = NULL; for (int i = 0x80; i < 0xa0; i++) wp[i] = sink; }
    setr(0xd0, 8, NULL); setw(0xd0, 8, NULL);
    if (isxex) for (int i = 0; i < 1; i++) rp[0xd5] = NULL;
}
static void bank(uint8_t k) { if (k != S.cbank) { S.cbank = k; pages(); } }
static uint8_t cart_io(uint16_t a, int w, uint8_t d)
{
    a &= 255;
    switch (ctype)
    {
    case C_XEGS: case C_SXEGS: case C_MEGA: if (w) bank(d); break; case C_MAX8: bank(a & 0x80 ? 0xff : (uint8_t)a); break; case C_BLIZ: if (w) bank(1); break; case C_PHX: bank(1); break; case C_ADA: bank((uint8_t)((S.cbank + 1) & cmask)); break; case C_TURBO: bank(a & 16 ? 0xff : a & 15); break; case C_ATRAX: if (w) bank(d & 0x80 ? 0xff : d & 15); break;
    case C_SDX: if ((a & 0xe0) == 0xe0) bank(a & 8 ? 0xff : (uint8_t)(7 - (a & 7) + (!(a & 16) && cmask > 7 ? 8 : 0))); break; case C_DB32: bank(a & 3); break;
    case C_WILL: if (!(a & 0xf0)) bank(a & 8 ? 0xff : a & 7); break; case C_EXP: if ((a & 0xf0) == 0x70) bank(a & 8 ? 0xff : 7 - (a & 7)); break; case C_DIA: if ((a & 0xf0) == 0xd0) bank(a & 8 ? 0xff : 7 - (a & 7)); break;
    case C_OSS: bank(a & 8 ? 0xff : (a & 9) == 0 ? 1 : (a & 9) == 1 ? 3 : 0); break; case C_OSS43: bank(a & 8 ? 0xff : a & 1 ? 1 : 2); break;
    }
    return 0xff;
}

/* --- the chips --------------------------------------------------------------------------------------------- */
static uint8_t joy(void) { uint8_t v = 0; for (int k = 0; k < 2; k++) { const uint32_t p = pads[k]; v |= (uint8_t)(((p & HC_UP ? 1 : 0) | (p & HC_DOWN ? 2 : 0) | (p & HC_LEFT ? 4 : 0) | (p & HC_RIGHT ? 8 : 0)) << (4 * k)); } return (uint8_t)~v; }
static uint8_t io_r(uint16_t a)
{
    switch (a >> 8)
    {
    case 0xd0:
        a &= 31; gtia_to(cck()); if (a < 4) return S.mpf[a]; if (a < 8) return S.ppf[a & 3]; if (a < 12) return S.mpl[a & 3]; if (a < 16) return S.ppl[a & 3];
        if (a < 20) return a == 19 ? (ctype != C_NONE) : a == 18 ? 1 : S.trig[a & 3]; if (a == 20) return lines == 262 ? 0x0f : 0x01; if (a == 31) return (uint8_t)(7 & ~S.con); return 0x0f;
    case 0xd2: { const uint32_t c = S.pk.cyc; S.pk.cyc += S.cyc - S.l0; const uint8_t v = pokey_r(&S.pk, a); S.pk.cyc = c; return v; }
    case 0xd3: switch (a & 3) { case 0: return S.piactl[0] & 4 ? (uint8_t)((S.pia[0] & S.pia[2]) | (joy() & ~S.pia[2])) : S.pia[2]; case 1: return S.piactl[1] & 4 ? (uint8_t)((S.pia[1] & S.pia[3]) | ~S.pia[3]) : S.pia[3]; default: return S.piactl[a & 1] & 0x3f; }
    case 0xd4: switch (a & 15) { case 0x0b: { int l = S.line; if (S.cyc - S.l0 >= 110) l++; return (uint8_t)((l >= lines ? 0 : l) >> 1); } case 0x0f: return S.nmist | 0x1f; } return 0xff;
    case 0xd5: if (isxex && a == 0xd5f0) return 0x02; return cart_io(a, 0, 0xff);
    case 0x8f: case 0x9f: if (ctype == C_BOB) { const int n = a >> 12 & 1; const uint8_t v = cart[(n ? 0x4000 : 0) + (S.cbank >> (4 * n) & 3) * 0x1000 + (a & 0xfff)]; if ((a & 0xfff) >= 0xff6 && (a & 0xfff) <= 0xff9) bank((uint8_t)((S.cbank & ~(3 << (4 * n))) | ((a & 15) - 6) << (4 * n))); return v; } return 0xff;
    }
    return 0xff;
}
static void GR_HOT(io_w)(uint16_t a, uint8_t d)
{
    switch (a >> 8)
    {
    case 0xd0:
    {
        a &= 31; const int c = cck();
        if (a < 8) { gtia_to(c + 5); S.hpos[a] = d; } else if (a < 13) { gtia_to(c + 5); S.size[a - 8] = d; } else if (a < 18) { gtia_to(c + 3); S.graf[a - 13] = d; }
        else if (a < 22) { gtia_to(c + 1); S.colpm[a - 18] = d & 0xfe; } else if (a < 26) { gtia_to(c + 1); S.colpf[a - 22] = d & 0xfe; } else if (a == 26) { gtia_to(c + 1); S.colbk = d & 0xfe; }
        else if (a == 27) { gtia_to(c + 1); S.prior = d; } else if (a == 28) S.vdelay = d; else if (a == 29) S.gractl = d;
        else if (a == 30) { gtia_to(c); memset(S.mpf, 0, 16); } else { S.consol = d; S.spk = d >> 3 & 1; } return;
    }
    case 0xd2: { const uint32_t c = S.pk.cyc; S.pk.cyc += S.cyc - S.l0; pokey_w(&S.pk, a, d); S.pk.cyc = c; irqs(); return; }
    case 0xd3: switch (a & 3) { case 0: if (S.piactl[0] & 4) S.pia[0] = d; else S.pia[2] = d; break; case 1: if (S.piactl[1] & 4) S.pia[1] = d; else S.pia[3] = d; { const uint8_t b = (uint8_t)((S.pia[1] & S.pia[3]) | ~S.pia[3]); if (b != S.portb) { S.portb = b; pages(); } } break; default: S.piactl[a & 1] = d; } return;
    case 0xd4:
        switch (a & 15)
        {
        case 0: S.dmactl = d; break; case 1: S.chactl = d; break; case 2: S.dl = (uint16_t)((S.dl & 0xff00) | d); break; case 3: S.dl = (uint16_t)((S.dl & 0xff) | d << 8); break;
        case 4: S.hscrol = d & 15; break; case 5: S.vscrol = d & 15; break; case 7: S.pmbase = d; break; case 9: S.chbase = d; break; case 10: S.wsync = 1; break; case 14: S.nmien = d; break; case 15: S.nmist = 0; break;
        }
        return;
    case 0xd5: cart_io(a, 1, d); return;
    }
}
#define R6_DECLARED
#define A6502_HOT(f) GR_HOT(f)
static inline uint8_t RD(uint16_t a) { S.cyc++; const uint8_t *p = rp[a >> 8]; return p ? p[a & 255] : io_r(a); }
static inline void WR(uint16_t a, uint8_t d) { S.cyc++; uint8_t *p = wp[a >> 8]; if (p) p[a & 255] = d; else io_w(a, d); }
#include "../core/a6502.h"
#define ANTIC_LINES lines
#include "../core/antic.h"

/* --- the disc, and the programs on their own ------------------------------------------------------------------ */
static void poke(uint16_t a, uint8_t v) { uint8_t *p = wp[a >> 8]; if (p && p != sink) p[a & 255] = v; else if (!p) { const uint32_t c = S.cyc; io_w(a, v); S.cyc = c; } }
static uint8_t peek(uint16_t a) { const uint8_t *p = rp[a >> 8]; return p ? p[a & 255] : 0xff; }
static uint32_t sector(uint32_t n, int *len)
{
    const int ss = disk[4] | disk[5] << 8; if (!n) return 0; if (n <= 3) { *len = 128; return 16 + (n - 1) * 128; }
    *len = ss; const uint32_t at = ss == 128 ? 16 + (n - 1) * 128 : 16 + 384 + (n - 4) * (uint32_t)ss; return at + (uint32_t)ss <= disksize ? at : 0;
}
static void sio(void)
{
    const uint8_t dev = peek(0x300), cmd = peek(0x302); const uint16_t buf = (uint16_t)(peek(0x304) | peek(0x305) << 8), len = (uint16_t)(peek(0x308) | peek(0x309) << 8), aux = (uint16_t)(peek(0x30a) | peek(0x30b) << 8); int st = 138, n = 0;
    if (dev == 0x31 && peek(0x301) == 1 && (disk || isxex))
    {
        led = 12; st = 1;
        if (isxex)
        {
            static const uint8_t b[10] = {0, 1, 0, 7, 0xf0, 0xd5, 0x4c, 0xf0, 0xd5, 0}; /* a boot sector that calls back (loader()) */
            if (cmd == 'S' || cmd == 0xd3) { static const uint8_t q[4] = {0x10, 0xff, 1, 0}; for (int i = 0; i < 4; i++) poke((uint16_t)(buf + i), q[i]); } else if (cmd == 'R' || cmd == 0xd2) { for (int i = 0; i < 128; i++) poke((uint16_t)(buf + i), aux == 1 && i < 10 ? b[i] : 0); } else st = 139;
        }
        else switch (cmd & 0x7f)
        {
        case 'R': { const uint32_t at = sector(aux, &n); if (!at) { st = 139; break; } if (len < n) n = len; for (int i = 0; i < n; i++) poke((uint16_t)(buf + i), disk[at + (uint32_t)i]); S.cyc += 2000; break; }
        case 'P': case 'W': { const uint32_t at = sector(aux, &n); if (!at) { st = 139; break; } if (len < n) n = len; for (int i = 0; i < n; i++) disk[at + (uint32_t)i] = peek((uint16_t)(buf + i)); dirty = 1; break; }
        case 'S': { const int ss = disk[4] | disk[5] << 8; const uint8_t q[4] = {(uint8_t)(0x10 | (ss == 256 ? 0x20 : 0) | (disksize == 16 + 1040 * 128 ? 0x80 : 0)), 0xff, 0xe0, 0}; for (int i = 0; i < 4; i++) poke((uint16_t)(buf + i), q[i]); break; }
        case 'N': { const int ss = disk[4] | disk[5] << 8; const uint32_t ns = ss == 128 ? (disksize - 16) / 128 : 3 + (disksize - 400) / (uint32_t)(ss ? ss : 128); const uint8_t q[12] = {40, 1, 0, (uint8_t)(ns / 40), 0, (uint8_t)(ss == 256 ? 4 : 0), (uint8_t)(ss >> 8), (uint8_t)ss, 0xff, 0, 0, 0}; for (int i = 0; i < 12; i++) poke((uint16_t)(buf + i), q[i]); break; }
        case '!': case '"': memset(disk + 16, 0, disksize - 16); for (int i = 0; i < len; i++) poke((uint16_t)(buf + i), 0xff); dirty = 1; break;
        case 'O': break;
        default: st = 139;
        }
    }
    poke(0x303, (uint8_t)st); r6.y = (uint8_t)st; SETNZ(st); r6.c = 0; /* and back to who called */
    uint16_t l = ram[0x100 | ++r6.s]; l |= (uint16_t)(ram[0x100 | ++r6.s] << 8); r6.pc = (uint16_t)(l + 1);
}
/* the next pieces of a program; its own code (INITAD) may run between them */
static void loader(void)
{
    const uint8_t *p = disk; if (!S.xstarted) { S.xstarted = 1; S.xat = 0; S.xfirst = 0; poke(0x2e0, 0); poke(0x2e1, 0); poke(9, 1); poke(0x244, 0); led = 30; }
    while (S.xat + 4 <= disksize)
    {
        uint16_t a = (uint16_t)(p[S.xat] | p[S.xat + 1] << 8); if (a == 0xffff) { S.xat += 2; continue; }
        const uint16_t e = (uint16_t)(p[S.xat + 2] | p[S.xat + 3] << 8); S.xat += 4; if (e < a) break; if (!S.xfirst) S.xfirst = a; poke(0x2e2, 0); poke(0x2e3, 0);
        for (uint32_t i = a; i <= e && S.xat < disksize; i++) poke((uint16_t)i, p[S.xat++]);
        const uint16_t q = (uint16_t)(peek(0x2e2) | peek(0x2e3) << 8); if (q) { const uint16_t back = 0xd5f0 - 1; ram[0x100 | r6.s--] = back >> 8; ram[0x100 | r6.s--] = back & 255; r6.pc = q; return; }
    }
    uint16_t q = (uint16_t)(peek(0x2e0) | peek(0x2e1) << 8); if (!q) q = S.xfirst; if (!q) q = 0xe474; r6.pc = q;
}
static void GR_HOT(trap)(void) { r6.jam = 0; if (r6.pc == 0xe459 && (S.portb & 1)) { sio(); return; } if (r6.pc == 0xd5f0 && isxex) { loader(); return; } r6.jam = 1; }

/* --- what main.cpp calls --------------------------------------------------------------------------------------- */
static const char *const n_mach[] = {"130XE", "800XL"}, *const n_tv[] = {"NTSC", "PAL"}, *const n_bas[] = {"Off", "On"}, *const n_pad[] = {"Joystick", "Paddles"};
const hc_option_t hc_options[] = {{"Machine", "128 KB or 64", 2, n_mach, 0, 1}, {"TV", "60 or 50 pictures a second", 2, n_tv, 0, 1}, {"BASIC", "Starts with BASIC inside", 2, n_bas, 0, 1}, {"Pad", "Plays as a joystick or as paddles", 2, n_pad, 0, 0}};
const int hc_noptions = 4; int hc_optval[4] = {0, 0, 0, 0};
#define K(n, name, hid) {name, n >> 3, n & 7, hid}
const hc_key_t hc_keylist[] = {
    K(0, "Start", 0x3b), K(1, "Select", 0x3c), K(2, "Option", 0x3d), K(3, "Reset", 0x3e), K(4, "Break", 0x48), K(5, "Help", 0x3f), K(6, "Esc", 0x29), K(7, "Space", 0x2c),
    K(8, "1", 0x1e), K(9, "2", 0x1f), K(10, "3", 0x20), K(11, "4", 0x21), K(12, "5", 0x22), K(13, "6", 0x23), K(14, "7", 0x24), K(15, "8", 0x25), K(16, "9", 0x26), K(17, "0", 0x27), K(18, "<", 0x49), K(19, ">", 0x4c), K(20, "Back", 0x2a),
    K(21, "Tab", 0x2b), K(22, "Q", 0x14), K(23, "W", 0x1a), K(24, "E", 0x08), K(25, "R", 0x15), K(26, "T", 0x17), K(27, "Y", 0x1c), K(28, "U", 0x18), K(29, "I", 0x0c), K(30, "O", 0x12), K(31, "P", 0x13), K(32, "-", 0x2d), K(33, "=", 0x2e), K(34, "Return", 0x28),
    K(35, "Ctrl", 0xe0), K(36, "A", 0x04), K(37, "S", 0x16), K(38, "D", 0x07), K(39, "F", 0x09), K(40, "G", 0x0a), K(41, "H", 0x0b), K(42, "J", 0x0d), K(43, "K", 0x0e), K(44, "L", 0x0f), K(45, ";", 0x33), K(46, "+", 0x34), K(47, "*", 0x31), K(48, "Caps", 0x39),
    K(49, "Shift", 0xe1), K(50, "Z", 0x1d), K(51, "X", 0x1b), K(52, "C", 0x06), K(53, "V", 0x19), K(54, "B", 0x05), K(55, "N", 0x11), K(56, "M", 0x10), K(57, ",", 0x36), K(58, ".", 0x37), K(59, "/", 0x38), K(60, "Inverse", 0x35)};
const int hc_nkeys = 61; const uint8_t hc_hid_shift = 49 >> 3 << 4 | (49 & 7), hc_hid_ctrl = 35 >> 3 << 4 | (35 & 7), hc_hid_graph = 0xff; const uint8_t hc_osk_shift = 49;
const uint8_t hc_osk[] = {0, 1, 2, 3, 5, 4, 0xff, 6, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 20, 0xff, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 34, 0xff, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 48, 0xff, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 7, 0xff, 18, 19, 32, 33, 46, 47, 60, 0xff, 0xfe};
static const uint8_t code[61] = {0xff, 0xff, 0xff, 0xff, 0xff, 0x11, 0x1c, 0x21, 0x1f, 0x1e, 0x1a, 0x18, 0x1d, 0x1b, 0x33, 0x35, 0x30, 0x32, 0x36, 0x37, 0x34, 0x2c, 0x2f, 0x2e, 0x2a, 0x28, 0x2d, 0x2b, 0x0b, 0x0d, 0x08, 0x0a, 0x0e, 0x0f, 0x0c,
    0xff, 0x3f, 0x3e, 0x3a, 0x38, 0x3d, 0x39, 0x01, 0x05, 0x00, 0x02, 0x06, 0x07, 0x3c, 0xff, 0x17, 0x16, 0x12, 0x10, 0x15, 0x23, 0x25, 0x20, 0x22, 0x26, 0x27};
static int keyheld = -1, brk, rst; static int pad_[4];
static uint8_t *from(const char *file, uint32_t want, uint32_t crc)
{
    uint32_t n = 0, m; uint8_t *b = H->load(file, &n); if (!b) return NULL; if (n == want) return b;
    hc_unzip_crc = crc; uint8_t *z = hc_unzip(H->alloc, H->free, b, n, &m); hc_unzip_crc = 0; H->free(b); if (z && m != want) { H->free(z); z = NULL; } return z;
}
void hc_init(const hc_host_t *h) { static hc_host_t c; c = *h; H = &c; pokey_init(); for (int i = 0; i < 256; i++) pal[i] = h->rgb(a52_colors[i * 3], a52_colors[i * 3 + 1], a52_colors[i * 3 + 2]); static uint8_t r[65536]; ram = r; }
void hc_reset(void)
{
    memset(&S, 0, sizeof S); memset(ram, 0, 65536); pokey_reset(&S.pk); S.pk.kbcode = 0xff; memset(S.trig, 1, 4); S.portb = 0xff; keyheld = -1; brk = rst = 0; lines = hc_optval[1] ? 312 : 262; for (int i = 0; i < 4; i++) pad_[i] = 114;
    S.cbank = (uint8_t)(ctype == C_OSS || ctype == C_OSS43 ? 1 : ctype == C_SXEGS || ctype == C_MEGA || ctype == C_WILL || ctype == C_EXP || ctype == C_DIA ? 0 : 0); S.boot = 200; pages(); r6_reset();
}
static uint32_t crc32(const uint8_t *p, uint32_t n) { uint32_t c = ~0u; while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xedb88320u : 0); } return ~c; }
static const char *put_cart(uint8_t *d, uint32_t n)
{
    int t = 0; if (n > 16 && !memcmp(d, "CART", 4)) { t = d[7]; d += 16; n -= 16; } cart = d; cartsize = n; cmask = (int)(n / 0x2000) - 1;
    switch (t)
    {
    case 1: ctype = C_8; break; case 2: ctype = C_16; break; case 3: case 45: ctype = C_OSS43; break; case 15: case 44: ctype = C_OSS; break; case 5: ctype = C_DB32; break; case 8: case 22: ctype = C_WILL; break; case 9: case 11: ctype = C_EXP; break; case 10: ctype = C_DIA; break;
    case 12: case 13: case 14: case 23: case 24: case 25: ctype = C_XEGS; break; case 26: case 27: case 28: case 29: case 30: case 31: case 32: ctype = C_MEGA; cmask >>= 1; break; case 33: case 34: case 35: case 36: case 37: case 38: ctype = C_SXEGS; break; case 40: ctype = C_BLIZ; break; case 41: case 42: ctype = C_MAX8; break; case 18: ctype = C_BOB; break; case 21: ctype = C_RIGHT; break;
    case 0:
        { const uint32_t c = crc32(d, n); for (unsigned i = 0; i < sizeof carts / sizeof *carts; i++) if (carts[i].crc == c) { ctype = carts[i].type; return NULL; } }
        if (n <= 8192) { ctype = C_8; if (n < 8192) { uint8_t *b = H->alloc(8192); if (!b) return "No memory"; memset(b, 0xff, 8192); for (uint32_t i = 0; i < 8192; i += n) memcpy(b + 8192 - n - i, d, n); cart = b; cartsize = 8192; } }
        else if (n == 16384) ctype = C_16; else if (n == 40960) ctype = C_BOB; else if (n & 0x1fff || n > 0x100000) return "Not an Atari cartridge";
        else { const uint8_t *e = d + n - 6; ctype = C_XEGS; /* the last 8 KB always there, unless only the first ones start */ if (!(e[2] == 0 && e[5] >= 0x80 && e[5] < 0xc0)) { const uint8_t *f = d + 0x1ffa; if (f[2] == 0 && f[5] >= 0xa0 && f[5] < 0xc0) ctype = n >= 131072 ? C_MAX8 : C_WILL; } }
        break;
    default: return "This kind of cartridge is not known";
    }
    return NULL;
}
/* a program: pieces with their addresses, to the end of the file; a cartridge may begin with ff ff too */
static int isprog(const uint8_t *d, uint32_t n)
{
    if (n < 7 || d[0] != 0xff || d[1] != 0xff) return 0; if (n & 0x1fff) return 1;
    for (uint32_t at = 0; at < n;) { if (at + 4 > n) return 0; if (d[at] == 0xff && d[at + 1] == 0xff) { at += 2; continue; } const int a = d[at] | d[at + 1] << 8, e = d[at + 2] | d[at + 3] << 8; if (e < a) return 0; at += 4 + (uint32_t)(e - a + 1); if (at > n) return 0; }
    return 1;
}
const char *hc_start(const char *path, uint8_t *data, uint32_t size)
{
    if (!os) { os = from("/BIOS/a800xl.zip", 16384, 0x1f9cd270); if (!os) os = from("/BIOS/ATARIXL.ROM", 16384, 0); if (!os) return "It needs a800xl.zip in /BIOS"; }
    if (os[0x2459] != 2)
    { /* the call for the serial bus comes here (trap()); the OS adds itself up when it starts */
        const int was = os[0x2459]; os[0x2459] = 2; uint16_t c = (uint16_t)(os[0x3ff8] | os[0x3ff9] << 8); c = (uint16_t)(c + 2 - was); os[0x3ff8] = (uint8_t)c; os[0x3ff9] = (uint8_t)(c >> 8);
    }
    if (!basic) { basic = from("/BIOS/a800xl.zip", 8192, 0x7d684184); if (!basic) basic = from("/BIOS/ATARIBAS.ROM", 8192, 0); if (!basic) { basic = H->alloc(8192); if (basic) memset(basic, 0xff, 8192); } }
    memset(none, 0xff, sizeof none); ctype = C_NONE; disk = cart = NULL; isxex = 0; dirty = 0; if (!ext) ext = H->alloc(65536); uint8_t *const e = ext; if (hc_optval[0]) ext = NULL; else memset(ext, 0, 65536);
    const char *why = NULL;
    if (size > 16 && data[0] == 0x96 && data[1] == 2) { disk = data; disksize = size; }
    else if (isprog(data, size)) { disk = data; disksize = size; isxex = 1; }
    else why = put_cart(data, size);
    if (why) { ext = e; return why; } hc_reset(); if (hc_optval[0]) { H->free(e); } return NULL;
}
void hc_stop(void) { if (ext) H->free(ext); if (os) H->free(os); if (basic) H->free(basic); ext = os = basic = NULL; }
int hc_fps(void) { return lines == 262 ? 60 : 50; }
static inline int held(int k) { return rows_[k >> 3] >> (k & 7) & 1; }
static void inputs(void)
{
    const int paddles = hc_optval[3];
    for (int k = 0; k < 2; k++)
    {
        const uint32_t p = pads[k]; if (paddles) { if (p & HC_LEFT) pad_[k] += 4; if (p & HC_RIGHT) pad_[k] -= 4; if (pad_[k] < 1) pad_[k] = 1; if (pad_[k] > 228) pad_[k] = 228; S.pk.pot[k] = (uint8_t)pad_[k]; S.trig[k] = 1; } else { S.trig[k] = p & HC_A ? 0 : 1; S.pk.pot[2 * k] = S.pk.pot[2 * k + 1] = 228; }
    }
    S.con = (uint8_t)((held(0) ? 1 : 0) | (held(1) ? 2 : 0) | (held(2) ? 4 : 0)); if (S.boot) { S.boot--; if (!hc_optval[2] && !(ctype != C_NONE)) S.con |= 4; }
    const int sh = held(49), ct = held(35); int key = -1; for (int i = 0; i < 61; i++) if (code[i] != 0xff && held(i)) { key = i; break; }
    S.pk.skstat |= 0x0c; if (sh) S.pk.skstat &= ~8;
    if (key >= 0) { S.pk.skstat &= ~4; if (key != keyheld) { S.pk.kbcode = (uint8_t)(code[key] | (sh ? 0x40 : 0) | (ct ? 0x80 : 0)); if (S.pk.irqen & 0x40) S.pk.irqst &= ~0x40; } } keyheld = key;
    if (held(4)) { if (!brk && (S.pk.irqen & 0x80)) S.pk.irqst &= ~0x80; brk = 1; } else brk = 0;
    if (held(3)) { if (!rst) { rst = 1; memset(S.pia, 0, 4); memset(S.piactl, 0, 2); S.portb = 0xff; S.nmien = 0; S.dmactl = 0; S.cbank = ctype == C_OSS || ctype == C_OSS43 ? 1 : 0; pages(); r6_reset(); } } else rst = 0;
    irqs();
}
int GR_HOT(hc_frame)(int draw, int16_t *audio)
{
    static uint32_t ph; static int32_t sum; static int scy; au = audio; nau = 0; inputs(); if (led) led--;
    const uint32_t clk = lines == 262 ? 1789773 : 1773447; const int fps = lines == 262 ? 60 : 50; (void)fps;
    for (S.line = 0; S.line < lines; S.line++)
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
            r6_step(); if (r6.jam) { trap(); if (r6.jam) S.cyc = end; }
        }
        gtia_to(228); S.l0 = end;
        const int y = S.line - 8; if (y >= 0 && y < 240 && draw) memcpy(H->line(y), out, 640);
        const int t = pokey_run(&S.pk, 114, &sum); scy += 114; sum += S.spk * 8 * 114; if (t & S.pk.irqen & 7) { S.pk.irqst &= (uint8_t)~(t & S.pk.irqen & 7); irqs(); }
        ph += 114 * 44100; if (ph >= clk) { const int32_t o = (int32_t)(((int64_t)sum * 450) / scy); sum = scy = 0; while (ph >= clk) { ph -= clk; if (nau < HC_MAX_SAMPLES) { au[2 * nau] = au[2 * nau + 1] = (int16_t)o; nau++; } } }
    }
    return nau;
}
void hc_canvas(int *w, int *h) { *w = 320; *h = 240; }
void hc_keys(const uint8_t r[16]) { memcpy(rows_, r, 16); }
void hc_pads(uint32_t a, uint32_t b) { pads[0] = a; pads[1] = b; }
int hc_typing(void) { return 0; } int hc_disk_dirty(void) { return dirty && !isxex; } void hc_disk_clean(void) { dirty = 0; } const uint8_t *hc_disk(uint32_t *n) { if (isxex || !disk) { *n = 0; return NULL; } *n = disksize; return disk; }
const char *hc_insert(uint8_t *d, uint32_t n) { if (n > 16 && d[0] == 0x96 && d[1] == 2) { disk = d; disksize = n; isxex = 0; dirty = 0; return NULL; } return "Not an .atr disc"; }
int hc_disk_led(void) { return led > 0; } uint8_t *hc_battery(uint32_t *n) { *n = 0; return NULL; }
int hc_state(hc_state_fn fn, void *ctx, int loading) { const int ok = fn(ctx, &S, sizeof S) && fn(ctx, &r6, sizeof r6) && fn(ctx, ram, 65536) && fn(ctx, names, sizeof names) && (!ext || fn(ctx, ext, 65536)); if (ok && loading) pages(); return ok; }
