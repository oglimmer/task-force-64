/* Screen, keyboard, sound and disk. ui.c is for the C64, tools/bot.c for tests on the Mac. */
#ifndef UI_H
#define UI_H

/* L("English", "German"). Umlauts are changed by tools/umlauts.py before the build. */
#ifdef DE
#define L(e, d) d
#else
#define L(e, d) e
#endif

#ifdef __CC65__
/* our own letters: a" o" u" ss A" O" U" (see gfx.s) */
#pragma charmap(0xE1, 0xE1)
#pragma charmap(0xE2, 0xE2)
#pragma charmap(0xE3, 0xE3)
#pragma charmap(0xE4, 0xE4)
#pragma charmap(0xE5, 0xE5)
#pragma charmap(0xE6, 0xE6)
#pragma charmap(0xE7, 0xE7)
#endif

typedef unsigned char u8;

#define C_BLACK 0
#define C_WHITE 1
#define C_RED 2
#define C_CYAN 3
#define C_PURPLE 4
#define C_GREEN 5
#define C_BLUE 6
#define C_YELLOW 7      /* only for keys: the web page makes yellow keys clickable */
#define C_ORANGE 8
#define C_LRED 10
#define C_DGREY 11
#define C_GREY 12
#define C_LGREEN 13
#define C_LBLUE 14
#define C_LGREY 15

enum { SFX_BEEP, SFX_ALARM, SFX_JET, SFX_BOOM, SFX_SONAR, SFX_GOOD, SFX_BAD, SFX_CLICK };

#define K_DOWN 0x11
#define K_UP 0x91
#define K_RIGHT 0x1D
#define K_LEFT 0x9D
#define K_DEL 0x14
#define K_RETURN 0x0D

enum { PIC_TITLE = 1, PIC_M1, PIC_M2, PIC_M3, PIC_PORT, PIC_LAUNCH, PIC_STRIKE, PIC_RAID,
       PIC_SUB, PIC_BOATS, PIC_HIT, PIC_WIN, PIC_LOSE, PIC_SOS, PIC_BRIDGE, PIC_BASE, PIC_PLANE,
       PIC_TITLE2 };            /* the lower part of the title page */

/* sprites and their shapes */
enum { S_CURSOR, S_OWN, S_FL0, S_FL1, S_RAID, S_BOOM };
enum { SH_CURSOR, SH_SHIPR, SH_SHIPL, SH_JETR, SH_JETL, SH_BOOM };

#define MAPW 40
#define MAPH 16

extern u8 ui_col;             /* text colour */
void ui_init(void);
void ui_pic(u8 n);            /* picture on top, empty text below */
void ui_map(void);            /* sea map on top, empty text below */
u8 ui_loadmap(u8 n);          /* 1 = ok */
u8 ui_land(u8 x, u8 y);
void ui_tiles(void);          /* draw the empty map */
void ui_cell(u8 x, u8 y, u8 code, u8 col);
void ui_sea(u8 night);
void ui_spr(u8 n, int x, int y, u8 shape, u8 col);   /* x,y = centre in map pixels */
void ui_sproff(u8 n);
void ui_putc(char c);
void ui_print(const char *s); /* ~ switches yellow on and off */
void ui_num(int n);
void ui_at(u8 x, u8 y, u8 w, const char *s, u8 col, u8 rev);
char ui_key(void);
char ui_poll(void);
void ui_wait(u8 frames);
void ui_seed(void);
void ui_sfx(u8 n);
void ui_title(void);
u8 ui_save(const char *name, void *p, unsigned int len);
u8 ui_load(const char *name, void *p, unsigned int len);
#endif
