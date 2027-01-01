/*
 * ANTIC and GTIA line by line: the colours and objects changed in the middle
 * of a line take effect where they are. For the 5200 and the computers.
 * Included by the machine, after H, pal[] and MACHINE_FIELDS (its own part of
 * the state); then, after its ard() (what ANTIC reads), with ANTIC_LINES.
 */
#ifndef ANTIC_LINES
static struct
{
    uint32_t cyc, l0; int line; uint8_t wsync; pokey_t pk;
    /* ANTIC */
    uint8_t dmactl, chactl, hscrol, vscrol, pmbase, chbase, nmien, nmist, ir, dctr, rows, blank, vson, done; uint16_t dl, ms;
    /* GTIA */
    uint8_t hpos[8], size[5], graf[5], colpm[4], colpf[4], colbk, prior, vdelay, gractl, consol, trig[4]; uint8_t mpf[4], ppf[4], mpl[4], ppl[4];
    uint8_t bank[2]; int drawn; MACHINE_FIELDS
} S;
static uint8_t names[64], an[228 + 32]; /* what ANTIC says of each colour clock: 0 background, 4..7 a playfield, 8|bits a high resolution pair */
static uint8_t pmask[228 + 40]; static uint16_t out[320]; static uint8_t hires;

/* --- GTIA: from colour clock a to b ------------------------------------------------------------ */
static void GR_HOT(gtia_to)(int b)
{
    int a = S.drawn; if (b > 228) b = 228; if (b <= a) return; S.drawn = b; if (S.line < 8 || S.line >= 248) return;
    memset(pmask + a, 0, (size_t)(b - a)); int any = 0;
    for (int k = 0; k < 4; k++) if (S.graf[k]) { const int sz = (S.size[k] & 3) == 1 ? 2 : (S.size[k] & 3) == 3 ? 4 : 1, x0 = S.hpos[k]; if (x0 >= b || x0 + 8 * sz <= a) continue; for (int i = 0; i < 8; i++) if (S.graf[k] & (0x80 >> i)) for (int q = 0; q < sz; q++) { const int x = x0 + i * sz + q; if (x >= a && x < b) pmask[x] |= 1 << k; } any = 1; }
    if (S.graf[4]) for (int k = 0; k < 4; k++) { const int m = S.graf[4] >> (2 * k) & 3; if (!m) continue; const int s = S.size[4] >> (2 * k) & 3, sz = s == 1 ? 2 : s == 3 ? 4 : 1, x0 = S.hpos[4 + k]; for (int i = 0; i < 2; i++) if (m & (2 >> i)) for (int q = 0; q < sz; q++) { const int x = x0 + i * sz + q; if (x >= a && x < b) pmask[x] |= 16 << k; } any = 1; }
    const uint8_t pr = S.prior; const int gm = pr >> 6, x0 = a < 48 ? 48 : a, x1 = b > 208 ? 208 : b;
    uint16_t c[9]; c[0] = pal[S.colbk]; for (int i = 0; i < 4; i++) c[4 + i] = pal[S.colpf[i]];
    if (gm)
    {
        static const uint8_t ten[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 8, 8, 8, 4, 5, 6, 7};
        for (int x = x0; x < x1; x++)
        {
            const int e = x & ~1; const uint8_t p0 = an[e], p1 = an[e + 1]; const int v = ((p0 & 8 ? p0 & 3 : p0 & 4 ? p0 & 3 : 0) << 2) | (p1 & 8 ? p1 & 3 : p1 & 4 ? p1 & 3 : 0); uint8_t col;
            if (gm == 1) col = (uint8_t)((S.colbk & 0xf0) | v); else if (gm == 3) col = v ? (uint8_t)((S.colbk & 15) | v << 4) : (uint8_t)(S.colbk & 0xf0); else { const int t = ten[v]; col = t < 4 ? S.colpm[t] : t < 8 ? S.colpf[t - 4] : S.colbk; }
            const uint8_t m = pmask[x]; if (m & 15) { const int k = m & 1 ? 0 : m & 2 ? 1 : m & 4 ? 2 : 3; if (!(pr & 8) || k < 2) col = S.colpm[k]; }
            out[2 * (x - 48)] = out[2 * (x - 48) + 1] = pal[col];
        }
    }
    else
    {
        const uint16_t bg2 = c[6], fg2 = pal[(S.colpf[2] & 0xf0) | (S.colpf[1] & 15)]; uint16_t *o = out + 2 * (x0 - 48);
        for (int x = x0; x < x1; x++, o += 2)
        {
            const uint8_t p = an[x]; const uint8_t m = any ? pmask[x] : 0;
            if (!m) { if (p & 8) { o[0] = p & 2 ? fg2 : bg2; o[1] = p & 1 ? fg2 : bg2; } else o[0] = o[1] = c[p]; continue; }
            /* objects: PF3 when the missiles are the fifth player */
            uint8_t pl = m & 15, mi = m >> 4, fifth = 0; if (pr & 16) { fifth = mi != 0; } else pl |= mi;
            const int pf = p & 8 ? 2 : p & 4 ? p & 3 : -1; int pw, use;
            const int p01 = pl & 3, p23 = pl & 12, f01 = pf == 0 || pf == 1, f23 = pf == 2 || pf == 3 || fifth;
            /* the four orders of PRIOR */
            if (pr & 1) use = p01 || p23; else if (pr & 2) use = p01 || (p23 && !(pf >= 0 || fifth)); else if (pr & 4) use = (p01 || p23) && !(pf >= 0 || fifth); else if (pr & 8) use = (p01 || p23) && !f01 && (p01 || !f23); else use = p01 || p23;
            if ((pr & 15) == 2 && !p01) use = p23 && !(pf >= 0 || fifth);
            if (use)
            {
                if (p01) { pw = S.colpm[pl & 1 ? 0 : 1]; if ((pr & 32) && (pl & 3) == 3) pw = S.colpm[0] | S.colpm[1]; } else { pw = S.colpm[pl & 4 ? 2 : 3]; if ((pr & 32) && (pl & 12) == 12) pw = S.colpm[2] | S.colpm[3]; }
                const uint16_t q = pal[pw]; if (p & 8) { const uint16_t f = pal[(pw & 0xf0) | (S.colpf[1] & 15)]; o[0] = p & 2 ? f : q; o[1] = p & 1 ? f : q; } else o[0] = o[1] = q;
            }
            else if (fifth && (pf < 0 || !(pr & 15) || (pr & 15) != 8 || !f01)) o[0] = o[1] = c[7];
            else if (p & 8) { o[0] = p & 2 ? fg2 : bg2; o[1] = p & 1 ? fg2 : bg2; } else o[0] = o[1] = c[p];
        }
    }
    if (any) for (int x = a < 34 ? 34 : a; x < b && x < 222; x++)
    {
        const uint8_t m = pmask[x]; if (!m) continue; const uint8_t p = an[x]; int f = -1; if (p & 8) { if (p & 3) f = 2; } else if (p & 4) f = p & 3; if (gm) f = -1;
        for (int k = 0; k < 4; k++) { if (m >> k & 1) { if (f >= 0) S.ppf[k] |= 1 << f; S.ppl[k] |= m & 15 & ~(1 << k); } if (m >> (4 + k) & 1) { if (f >= 0) S.mpf[k] |= 1 << f; S.mpl[k] |= m & 15; } }
    }
}

#else
/* --- ANTIC ------------------------------------------------------------------------------------------------ */
static const uint8_t hgt[16] = {0, 0, 8, 10, 8, 16, 8, 16, 8, 4, 4, 2, 1, 2, 1, 1}, nby[16] = {0, 0, 40, 40, 40, 40, 20, 20, 10, 10, 20, 20, 20, 40, 40, 40}; /* of a normal line */
static uint8_t msrd(void) { const uint8_t v = ard(S.ms); S.ms = (uint16_t)((S.ms & 0xf000) | ((S.ms + 1) & 0xfff)); return v; }
static uint8_t dlrd(void) { const uint8_t v = ard(S.dl); S.dl = (uint16_t)((S.dl & 0xfc00) | ((S.dl + 1) & 0x3ff)); return v; }
static int GR_HOT(antic_line)(void) /* prepares an[]; returns the cycles taken from the 6502 */
{
    int stolen = 9, first = 0; memset(an, 0, 228); hires = 0;
    if (S.line < 8 || S.line >= 248) { S.done = 1; S.rows = 0; return 9; }
    if (S.line == 8) { S.done = 0; S.rows = 0; S.vson = 0; }
    if (S.dctr >= S.rows || S.line == 8)
    {
        if (S.done || !(S.dmactl & 32)) { if (!S.done) { S.ir = 0; S.rows = 1; S.dctr = 0; S.blank = 1; } }
        else
        {
            S.ir = dlrd(); stolen++; first = 1; S.dctr = 0; S.blank = 0; const int m = S.ir & 15;
            if (m == 0) { S.rows = (uint8_t)(((S.ir >> 4) & 7) + 1); S.blank = 1; }
            else if (m == 1) { const uint8_t lo = dlrd(), hi = dlrd(); S.dl = (uint16_t)(hi << 8 | lo); stolen += 2; S.rows = 1; S.blank = 1; if (S.ir & 64) { S.done = 1; } }
            else { if (S.ir & 64) { const uint8_t lo = dlrd(), hi = dlrd(); S.ms = (uint16_t)(hi << 8 | lo); stolen += 2; } S.rows = hgt[m]; }
            const int vs = m > 1 && (S.ir & 32); if (vs && !S.vson) S.dctr = S.vscrol; else if (!vs && S.vson) S.rows = (uint8_t)(S.vscrol + 1); S.vson = (uint8_t)vs; if (S.dctr >= S.rows) S.rows = (uint8_t)(S.dctr + 1);
        }
    }
    const int m = S.ir & 15, row = S.dctr++; const int w = S.dmactl & 3; const int last = S.dctr >= S.rows;
    if (last && (S.ir & 128) && !(S.done && m != 1)) S.nmist |= 0x80; /* a DLI, taken when the line starts */
    if (S.done || S.blank || !w || m < 2) return stolen;
    /* the bytes of the line */
    const int hs = S.ir & 16 ? 1 : 0; int fw = w + (hs && w < 3); const int nb = nby[m] * (fw == 1 ? 4 : fw == 2 ? 5 : 6) / 5;
    if (first) { for (int i = 0; i < nb; i++) names[i] = msrd(); stolen += nb; }
    int x = fw == 1 ? 64 : fw == 2 ? 48 : 32; if (hs) x += S.hscrol; const int xl = w == 1 ? 64 : w == 2 ? 48 : 32, xr = 256 - xl; uint8_t *o = an; 
#define PUT(v) { if (x >= 0 && x < 228) o[x] = (uint8_t)(v); x++; }
    if (m < 8)
    {
        const int two = m == 5 || m == 7; int r = m == 3 ? row % 10 : (two ? row >> 1 : row) & 7; if (m < 6) stolen += nb; else stolen += nb; const uint16_t cb = (uint16_t)((m < 6 ? S.chbase & 0xfc : S.chbase & 0xfe) << 8); const uint8_t inv = S.chactl;
        for (int i = 0; i < nb; i++)
        {
            const uint8_t ch = names[i];
            if (m < 4)
            {
                int q = r, bl = 0; if (m == 3) { if ((ch & 0x60) == 0x60) { if (r < 2) bl = 1; else if (r >= 8) q = r - 8; } else if (r >= 8) bl = 1; } if (inv & 4) q = 7 - (q & 7);
                uint8_t g = bl ? 0 : ard((uint16_t)(cb + (ch & 127) * 8 + (q & 7))); if (ch & 128) { if (inv & 1) g = 0; if (inv & 2) g = (uint8_t)~g; }
                PUT(8 | g >> 6) PUT(8 | (g >> 4 & 3)) PUT(8 | (g >> 2 & 3)) PUT(8 | (g & 3))
            }
            else if (m < 6) { if (inv & 4) r = 7 - r; const uint8_t g = ard((uint16_t)(cb + (ch & 127) * 8 + r)); if (inv & 4) r = 7 - r; for (int k = 6; k >= 0; k -= 2) { const int c = g >> k & 3; PUT(c ? c == 3 && (ch & 128) ? 7 : 3 + c : 0) } }
            else { const uint8_t g = ard((uint16_t)(cb + (ch & 63) * 8 + (inv & 4 ? 7 - r : r))); const uint8_t c = (uint8_t)(4 | ch >> 6); for (int k = 7; k >= 0; k--) PUT(g >> k & 1 ? c : 0) }
        }
        if (m < 4) hires = 1;
    }
    else for (int i = 0; i < nb; i++)
    {
        const uint8_t g = names[i];
        switch (m)
        {
        case 8: for (int k = 6; k >= 0; k -= 2) { const int c = g >> k & 3; for (int q = 0; q < 4; q++) PUT(c ? 3 + c : 0) } break; case 9: for (int k = 7; k >= 0; k--) for (int q = 0; q < 2; q++) PUT(g >> k & 1 ? 4 : 0) break;
        case 10: for (int k = 6; k >= 0; k -= 2) { const int c = g >> k & 3; for (int q = 0; q < 2; q++) PUT(c ? 3 + c : 0) } break; case 11: case 12: for (int k = 7; k >= 0; k--) PUT(g >> k & 1 ? 4 : 0) break;
        case 13: case 14: for (int k = 6; k >= 0; k -= 2) { const int c = g >> k & 3; PUT(c ? 3 + c : 0) } break;
        default: PUT(8 | g >> 6) PUT(8 | (g >> 4 & 3)) PUT(8 | (g >> 2 & 3)) PUT(8 | (g & 3)) hires = 1;
        }
    }
    if (xl > 0) memset(an, 0, (size_t)xl); if (xr < 228) memset(an + xr, 0, (size_t)(228 - xr)); return stolen > 60 ? 60 : stolen;
}
static int GR_HOT(objects)(void)
{
    int n = 0; const int one = S.dmactl & 16, l = S.line; if (l < 8 || l >= 248) return 0;
    const uint16_t b = (uint16_t)((one ? S.pmbase & 0xf8 : S.pmbase & 0xfc) << 8);
    if (S.dmactl & 12) { n++; if (S.gractl & 1) { const uint8_t v = ard((uint16_t)(one ? b + 0x300 + l : b + 0x180 + (l >> 1))); if (one || (l & 1)) S.graf[4] = v; else { uint8_t k = 0; for (int i = 0; i < 4; i++) if (S.vdelay >> i & 1) k |= 3 << (2 * i); S.graf[4] = (uint8_t)((S.graf[4] & k) | (v & ~k)); } } }
    if (S.dmactl & 8) { n += 4; if (S.gractl & 2) for (int i = 0; i < 4; i++) if ((l & 1) || !(S.vdelay >> (4 + i) & 1)) S.graf[i] = ard((uint16_t)(one ? b + 0x400 + i * 256 + l : b + 0x200 + i * 128 + (l >> 1))); }
    return n;
}

#endif
