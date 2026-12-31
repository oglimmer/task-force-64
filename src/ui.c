/* The Commodore 64 part: screen, keyboard, sound, disk. */
#include <stdlib.h>
#include <string.h>
#include <c64.h>
#include <cbm.h>
#include <peekpoke.h>
#include "ui.h"

#define SCREEN ((u8 *)0xC400)
#define COLOR  ((u8 *)0xD800)
#define LOADED 0xE000

u8 ui_col = C_LGREY;

extern u8 gfx_mode, gfx_bg;   /* gfx.s */
extern unsigned int rc_src, rc_dst, rc_len;
void gfx_init(void);
void gfx_copy(void);
void gfx_ram(void);

static u8 tile[640], land[80];
static u8 curpic, top;
static u8 cx, cy, wlen;
static char word[41];
static u8 wcol[41];
static u8 hot;
static const unsigned int rowofs[25] = {
    0, 40, 80, 120, 160, 200, 240, 280, 320, 360, 400, 440, 480, 520, 560,
    600, 640, 680, 720, 760, 800, 840, 880, 920, 960
};

static u8 sc(u8 c)            /* PETSCII -> screen code */
{
    if (c >= 0xC0) return c & 0x7F;
    if (c >= 0x40 && c < 0x60) return c & 0x1F;
    return c;
}

void ui_wait(u8 f) { while (f--) waitvsync(); }

static void sid_off(void) { memset((void *)0xD400, 0, 24); SID.amp = 15; }

static void cleartext(u8 from)
{
    top = from;
    memset(SCREEN + rowofs[top], 32, 1000 - rowofs[top]);
    memset(COLOR + rowofs[top], C_LGREY, 1000 - rowofs[top]);
    cx = 0; cy = top; wlen = 0; hot = 0;
}

void ui_init(void)
{
    VIC.bordercolor = C_BLACK;
    VIC.bgcolor0 = C_BLACK;
    VIC.bgcolor1 = C_LBLUE;   /* shallow water */
    VIC.bgcolor2 = C_YELLOW;  /* beach */
    gfx_bg = C_BLUE;
    POKE(657, 128);           /* no SHIFT + C= switch */
    POKE(650, 128);           /* all keys repeat */
    sid_off();
    memset(SCREEN, 32, 1000);
    gfx_init();
    cleartext(0);
}

void ui_pic(u8 n)
{
    static char name[4] = "p00";
    VIC.spr_ena = 0;
    if (gfx_mode != 1 || n != curpic) {
        gfx_mode = 0;
        ui_wait(2);
        memset(SCREEN, 32, 400);
        if (n != curpic) {
            curpic = 0;
            cleartext(10);
            name[1] = '0' + n / 10;
            name[2] = '0' + n % 10;
            if (cbm_load(name, 8, (void *)LOADED) != 4000) return;
        }
        gfx_copy();
        curpic = n;
        gfx_mode = 1;
    }
    cleartext(10);
}

u8 ui_loadmap(u8 n)
{
    static char name[3] = "m0";
    name[1] = '0' + n;
    gfx_mode = 0;
    ui_wait(2);
    curpic = 0;
    if (cbm_load(name, 8, (void *)LOADED) != 2552) return 0;
    rc_src = LOADED; rc_dst = (unsigned int)tile; rc_len = 640; gfx_ram();
    rc_src = LOADED + 640; rc_dst = (unsigned int)land; rc_len = 80; gfx_ram();
    rc_src = LOADED + 720; rc_dst = 0xD000 + 0x5B * 8; rc_len = 1320; gfx_ram();
    rc_src = LOADED + 2040; rc_dst = 0xC800; rc_len = 512; gfx_ram();
    return 1;
}

u8 ui_land(u8 x, u8 y)
{
    static const u8 bit[8] = { 128, 64, 32, 16, 8, 4, 2, 1 };
    return land[y * 5 + (x >> 3)] & bit[x & 7];
}

void ui_tiles(void)
{
    memcpy(SCREEN, tile, 640);
    memset(COLOR, 8 + C_GREEN, 640);
}

void ui_map(void)
{
    VIC.spr_ena = 0;
    gfx_mode = 0;
    ui_wait(2);
    ui_tiles();
    cleartext(16);
    gfx_mode = 2;
}

void ui_cell(u8 x, u8 y, u8 code, u8 col)
{
    static unsigned int o;
    o = rowofs[y] + x;
    SCREEN[o] = code;
    COLOR[o] = col;
}

void ui_sea(u8 night)
{
    gfx_bg = night ? C_BLACK : C_BLUE;
    VIC.bgcolor1 = night ? C_BLUE : C_LBLUE;
    VIC.bgcolor2 = night ? C_GREY : C_YELLOW;
}

void ui_spr(u8 n, int x, int y, u8 shape, u8 col)
{
    static u8 b;
    b = 1 << n;
    x += 12;                  /* 24 for the border - 12 for the half sprite */
    y += 40;
    if (x < 0 || y < 0) { ui_sproff(n); return; }
    VIC.spr_pos[n].x = x;
    VIC.spr_pos[n].y = y;
    if (x > 255) VIC.spr_hi_x |= b; else VIC.spr_hi_x &= ~b;
    SCREEN[0x3F8 + n] = 32 + shape;
    VIC.spr_color[n] = col;
    VIC.spr_ena |= b;
}

void ui_sproff(u8 n) { VIC.spr_ena &= ~(1 << n); }

char ui_poll(void)
{
    static char k;
    k = cbm_k_getin();
    if ((u8)k >= 0xC1 && (u8)k <= 0xDA) k &= 0x7F;     /* SHIFT + letter */
    return k;
}

static void flush(void);
char ui_key(void)
{
    static char k;
    flush();
    while (!(k = ui_poll())) ;
    return k;
}

void ui_seed(void) { srand(PEEK(0xA2) + (PEEK(0xA1) << 8) + PEEK(0xD012)); }

/* ---------- text ---------- */
static void newline(void)
{
    static u8 r;
    cx = 0;
    if (cy < 24) { ++cy; return; }
    for (r = top; r < 24; ++r) {
        memcpy(SCREEN + rowofs[r], SCREEN + rowofs[r + 1], 40);
        memcpy(COLOR + rowofs[r], COLOR + rowofs[r + 1], 40);
    }
    memset(SCREEN + 960, 32, 40);
}

static void rawput(u8 code, u8 col)
{
    static unsigned int o;
    if (cx == 40) newline();
    o = rowofs[cy] + cx;
    SCREEN[o] = code;
    COLOR[o] = col;
    ++cx;
}

static void flush(void)
{
    static u8 i;
    if (!wlen) return;
    if (cx + wlen > 40) newline();
    for (i = 0; i < wlen; ++i) rawput(word[i], wcol[i]);
    wlen = 0;
}

void ui_putc(char c)
{
    if (c == '\n') { flush(); newline(); return; }
    if (c == ' ') { flush(); if (cx && cx < 40) rawput(32, ui_col); return; }
    word[wlen] = sc(c);
    wcol[wlen] = hot ? C_YELLOW : ui_col;
    if (++wlen == 40) flush();
}

void ui_print(const char *s)
{
    static char c;
    while ((c = *s++) != 0) {
        if (c == '~') hot ^= 1; else ui_putc(c);
    }
}

void ui_num(int n)
{
    static char b[8];
    static u8 i;
    if (n < 0) { ui_putc('-'); n = -n; }
    i = 7;
    b[7] = 0;
    do { b[--i] = '0' + n % 10; n /= 10; } while (n);
    ui_print(b + i);
}

void ui_at(u8 x, u8 y, u8 w, const char *s, u8 col, u8 rev)
{
    static u8 *p, *q;
    static u8 r, c, h;
    p = SCREEN + rowofs[y] + x;
    q = COLOR + rowofs[y] + x;
    r = rev ? 0x80 : 0;
    h = 0;
    while (w) {
        c = *s;
        if (c) ++s; else c = ' ';
        if (c == '~') { h ^= 1; continue; }
        *p++ = sc(c) | r;
        *q++ = h ? C_YELLOW : col;
        --w;
    }
}

/* ---------- sound ---------- */
static void tone(unsigned int f, u8 wave, u8 t)
{
    SID.v3.ad = 0x0A;
    SID.v3.sr = 0x00;
    SID.v3.pw = 0x0800;
    SID.v3.freq = f;
    SID.v3.ctrl = wave;
    SID.v3.ctrl = wave | 1;
    ui_wait(t);
    SID.v3.ctrl = wave;
}

void ui_sfx(u8 n)
{
    static u8 i;
    switch (n) {
    case SFX_CLICK: tone(12000, 0x10, 1); break;
    case SFX_BEEP: tone(14000, 0x10, 4); tone(18000, 0x10, 5); break;
    case SFX_ALARM: for (i = 0; i < 4; ++i) { tone(6500, 0x20, 7); tone(4900, 0x20, 7); } break;
    case SFX_JET: for (i = 0; i < 12; ++i) tone(3000 + i * 2200, 0x80, 2); break;
    case SFX_BOOM: for (i = 0; i < 9; ++i) tone(3600 - i * 380, 0x80, 3); break;
    case SFX_SONAR: tone(21000, 0x10, 18); tone(21000, 0x10, 12); break;
    case SFX_GOOD: tone(8583, 0x10, 6); tone(10814, 0x10, 6);
                   tone(12860, 0x10, 6); tone(17167, 0x10, 12); break;
    case SFX_BAD: for (i = 0; i < 6; ++i) tone(4300 - i * 550, 0x20, 8); break;
    }
}

/* ---------- title ---------- */
/* Note table, PAL. 0 = rest. Index 1 = A2, one step per half tone. */
static const unsigned int notes[] = {
    0, 1873, 1984, 2102, 2227, 2360, 2500, 2649, 2806, 2973, 3150, 3337, 3535,
    3746, 3968, 4204, 4454, 4719, 5000, 5297, 5612, 5946, 6299, 6674, 7071,
    7491, 7937, 8409, 8909, 9438, 10000, 10594, 11224, 11892, 12599, 13348, 14142
};
/* a march in D minor */
static const u8 lead[64] = {
    18,0,18,18, 25,0,0,23, 21,0,20,21, 18,0,0,0,
    16,0,16,16, 23,0,0,21, 20,0,18,20, 16,0,0,0,
    14,0,18,0,  21,0,26,0, 25,0,23,21, 23,0,25,0,
    21,0,20,18, 20,0,17,0, 18,0,18,18, 18,0,0,0
};
static const u8 bass[8][4] = {
    {6,13,6,13}, {6,13,9,13}, {4,11,4,11}, {4,11,8,11},
    {2,9,2,9}, {4,11,8,11}, {1,8,5,8}, {6,13,6,6}
};
static const u8 drum[8] = { 1, 0, 1, 1, 1, 0, 1, 0 };
static const char logo[2][5][38] = {
  { "XXX XXX XXX X X   XXX XXX XXX XXX XXX",
    " X  X X X   X X   X   X X X X X   X",
    " X  XXX XXX XX    XX  X X XX  X   XX",
    " X  X X   X X X   X   X X X X X   X",
    " X  X X XXX X X   X   XXX X X XXX XXX" },
  { "XXXX X  X", "X    X  X", "XXXX XXXX", "X  X    X", "XXXX    X" }
};
static const u8 glow[16] = { 6, 6, 14, 14, 3, 3, 1, 1, 1, 3, 3, 14, 14, 6, 6, 6 };

static void drawlogo(u8 l, u8 x, u8 y)
{
    static u8 r, c;
    for (r = 0; r < 5; ++r)
        for (c = 0; logo[l][r][c]; ++c)
            if (logo[l][r][c] != ' ') SCREEN[rowofs[y + r] + x + c] = 160;
}

void ui_title(void)
{
    static u8 step, tick, i, n, phase;
    static char k;
    ui_pic(PIC_TITLE);
    drawlogo(0, 1, 11);
    drawlogo(1, 15, 17);
    ui_at(0, 23, 40, L("     you command the carrier group", "     du führst die Trägergruppe"), C_LGREY, 0);
    ui_at(0, 24, 40, L("             ~N~ new mission", "            ~N~ neuer Einsatz"), C_WHITE, 0);
    SID.v1.ad = 0x0A; SID.v1.sr = 0x00; SID.v1.pw = 0x0600;
    SID.v2.ad = 0x09; SID.v2.sr = 0x00;
    SID.v3.ad = 0x05; SID.v3.sr = 0x00;
    SID.amp = 15;
    step = tick = phase = 0;
    for (;;) {
        k = ui_poll();
        if (k == 'n' || k == ' ' || k == K_RETURN) break;
        waitvsync();
        if (tick == 0) {
            n = lead[step & 63];
            if (n) { SID.v1.freq = notes[n]; SID.v1.ctrl = 0x40; SID.v1.ctrl = 0x41; }
            SID.v2.freq = notes[bass[(step >> 3) & 7][(step >> 1) & 3]];
            SID.v2.ctrl = 0x10; SID.v2.ctrl = 0x11;
            if (drum[step & 7]) {
                SID.v3.freq = (step & 7) == 4 ? 14000 : 6000;
                SID.v3.ctrl = 0x80; SID.v3.ctrl = 0x81;
            }
            ++step;
        }
        if (++tick == 9) tick = 0;
        if (!(tick & 3)) {
            ++phase;
            for (i = 0; i < 11; ++i)
                memset(COLOR + rowofs[11 + i], glow[(phase - i) & 15], 40);
        }
    }
    sid_off();
    cleartext(10);
}

/* ---------- disk ---------- */
u8 ui_save(const char *name, void *p, unsigned int len)
{
    static char cmd[20], b[4];
    static u8 ok;
    strcpy(cmd, "s0:");
    strcat(cmd, name);
    if (cbm_open(15, 8, 15, cmd)) { cbm_close(15); return 0; }
    cbm_close(15);
    if (cbm_save(name, 8, p, len)) return 0;
    if (cbm_open(15, 8, 15, "")) { cbm_close(15); return 0; }
    ok = cbm_read(15, b, 2) == 2 && b[0] == '0' && b[1] == '0';
    cbm_close(15);
    return ok;
}

u8 ui_load(const char *name, void *p, unsigned int len)
{
    return cbm_load(name, 8, p) == len;
}
