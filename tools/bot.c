/* A robot that plays the rules of game.c on the Mac, many times, to check the balance.
   build/bot GAMES     prints how often each kind of commander wins */
#define HOST
#include <stdio.h>
#include "game.c"

u8 ui_col;
static u8 filebuf[2554], *landbits = filebuf + 2 + 640, verbose;
void ui_pic(u8 n) { if (n < 1 || n > PIC_PLANE) abort(); }
u8 ui_land(u8 x, u8 y) { if (x >= MAPW || y >= MAPH) { printf("land %d,%d\n", x, y); abort(); } return landbits[y * 5 + (x >> 3)] & (128 >> (x & 7)); }
void ui_spr(u8 n, int x, int y, u8 s, u8 c) { (void)n; (void)x; (void)y; (void)s; (void)c; }
void ui_sproff(u8 n) { (void)n; }
void ui_putc(char c) { if (verbose) putchar(c); }
void ui_print(const char *s) { if (verbose) fputs(s, stdout); }
void ui_num(int n) { if (verbose) printf("%d", n); }
void ui_at(u8 x, u8 y, u8 w, const char *s, u8 col, u8 rev) { (void)x; (void)w; (void)col; (void)rev; if (verbose && y == 21) printf("[%d.%d] %s\n", G.t / 2, G.t % 2 * 5, s); }
char ui_key(void) { return ' '; }
void ui_sfx(u8 n) { (void)n; }
void bot_toolong(const char *s) { static char seen[4000]; if (!strstr(seen, s)) { strcat(seen, s); fprintf(stderr, "TOO LONG (%d): %s\n", (int)strlen(s), s); } }

static struct { u8 plan, radar, cap, fire, aggr, strike, equip; } B;
u8 bot_ask(u8 id, u8 n)
{
    static const u8 calm[] = { 3, 3, 2, 1, 2, 1, 1, 2, 2 }, hard[] = { 1, 1, 1, 1, 3, 2, 1, 1, 1 };
    u8 a = B.aggr == 2 ? rnd(n) + 1 : B.aggr ? hard[id] : calm[id];
    if (verbose) printf("> %d\n", a);
    return a;
}
static void go(u8 x, u8 y) { G.nwp = G.wp = 0; G.wx[0] = x; G.wy[0] = y; G.nwp = 1; }
static void orders(void)
{
    static const u8 want[] = { 0, 0, 0, 1, 2, 0, 3, 9, 6, 8, 7 };
    u8 i, b = 0, bw = 0;
    G.radar = B.radar; G.cap = B.cap; G.fire = B.fire;
    G.speed = 1;
    if (B.strike) {
        for (i = 1; i < NU; ++i) {
            Unit *u = &G.u[i];
            if (!u->hp || u->seen < 2 || neutral(u) || u->type == T_SUB) continue;
            if (dist(G.x, G.y, MID(u->lx), MID(u->ly)) > REACH) continue;
            if (want[u->type] > bw && (B.strike == 2 || u->type == T_BASE || u->type == T_CARR || u->type == T_TROOP)) { bw = want[u->type]; b = i; }
        }
        if (b && ready() >= 8) launch(1, 24, b, G.u[b].lx, G.u[b].ly);
        else if (G.m == 2 && G.kage && ready() > 6 && !G.f[0].st) { u8 x = G.x / CELL + 6 + rnd(7); launch(0, 2, 0, x > 39 ? 39 : x, rnd(16)); }
    }
    if (G.m == 1 && (G.done || G.msl < 4) && G.wp == G.nwp && G.x > 8 * CELL) {
        const u8 *p = plan[1][B.plan]; u8 k = 0;
        while (p[k * 2]) ++k;
        for (G.nwp = G.wp = 0; k; ) { --k; G.wx[G.nwp] = p[k * 2]; G.wy[G.nwp++] = p[k * 2 + 1]; }
        G.wx[G.nwp] = 3; G.wy[G.nwp++] = 12;
    }
    if (G.m == 2 && G.wp == G.nwp && G.t > 60 && G.u[1].seen && !b) go(G.x / CELL > 14 ? 14 : 9, 9);
}
static u8 game(u8 m)
{
    u8 i;
    G.m = m;
    if (B.equip) {
        u8 money = mission[m][5], c = 15, tries;
        memset(G.eq, 0, NEQ); G.eq[0] = 1;
        for (tries = 0; tries < 60; ++tries) { i = rnd(NEQ); if (G.eq[i] < emax[i] && c + eprice[i] <= money) { ++G.eq[i]; c += eprice[i]; } }
    } else memcpy(G.eq, estaff[m], NEQ);
    begin();
    useplan(B.plan);
    halt = 1;
    while (!over) {
        if (halt || !(G.t & 7)) { halt = 0; orders(); }
        tick();
        scened = 0;
        if (G.x < 0 || G.x >= MAPW * CELL || G.y < 0 || G.y >= MAPH * CELL || G.jets > 48) { printf("BAD STATE\n"); abort(); }
    }
    return over;
}
static void check(void)
{
    u8 m, p, i, x, y; const u8 *s;
    for (m = 0; m < 3; ++m) {
        FILE *f; char n[40];
        snprintf(n, 40, "art/c64/m%d.map", m + 1);
        f = fopen(n, "rb"); if (!f || fread(filebuf, 1, 2554, f) != 2554) abort(); fclose(f);
        for (p = 0; p < 3; ++p) {
            for (x = mission[m][0], y = mission[m][1], s = plan[m][p]; *s; x = s[0], y = s[1], s += 2)
                if (!waterway(x, y, s[0], s[1])) printf("mission %d plan %d: land before %d,%d\n", m + 1, p + 1, s[0], s[1]);
        }
        for (i = 0; i < NU - 1; ++i) { s = setup[m][i]; if (s[0] && s[3] && !waterway(s[4], s[5], s[6], s[7])) printf("mission %d unit %d: land on its way\n", m + 1, i + 1); }
        for (i = 0, p = 0; i < NEQ; ++i) p += estaff[m][i] * eprice[i];
        if (p > mission[m][5]) printf("mission %d: staff advice costs %d\n", m + 1, p);
    }
}
static void maps(u8 m) { char n[40]; FILE *f; snprintf(n, 40, "art/c64/m%d.map", m + 1); f = fopen(n, "rb"); if (!f || fread(filebuf, 1, 2554, f) != 2554) abort(); fclose(f); }
int main(int c, char **v)
{
    int n = c > 1 ? atoi(v[1]) : 300, i, k;
    static const struct { const char *name; u8 m; u8 b[7]; } who[] = {
        /*                          plan radar cap fire aggr strike equip */
        { "1 strait, calm",       0, { 0, 1, 1, 0, 0, 0, 0 } }, { "1 strait, silent",      0, { 0, 0, 1, 0, 0, 0, 0 } },
        { "1 open sea, calm",     0, { 1, 1, 1, 0, 0, 0, 0 } }, { "1 open sea, silent",    0, { 1, 0, 1, 0, 0, 0, 0 } },
        { "1 islands, calm",      0, { 2, 1, 1, 0, 0, 0, 0 } }, { "1 strait, war first",   0, { 0, 1, 1, 1, 1, 2, 0 } },
        { "1 open sea, war first",0, { 1, 1, 1, 1, 1, 2, 0 } }, { "1 fire at all",         0, { 0, 1, 1, 2, 1, 0, 0 } },
        { "1 random answers",     0, { 0, 1, 1, 1, 2, 0, 1 } },
        { "2 middle, radar",      1, { 0, 1, 1, 1, 1, 1, 0 } }, { "2 middle, silent",      1, { 0, 0, 1, 1, 0, 1, 0 } },
        { "2 north, silent",      1, { 1, 0, 1, 1, 0, 1, 0 } }, { "2 south, silent",       1, { 2, 0, 1, 1, 0, 1, 0 } },
        { "2 south, radar, all",  1, { 2, 1, 2, 1, 1, 2, 0 } }, { "2 never attack",        1, { 0, 0, 1, 1, 0, 0, 0 } },
        { "2 random answers",     1, { 0, 0, 1, 1, 2, 1, 1 } },
        { "3 head on, radar",     2, { 0, 1, 1, 1, 1, 1, 0 } }, { "3 head on, silent",     2, { 0, 0, 1, 1, 0, 1, 0 } },
        { "3 north, silent",      2, { 1, 0, 1, 1, 0, 1, 0 } }, { "3 south, silent",       2, { 2, 0, 1, 1, 0, 1, 0 } },
        { "3 south, no patrol",   2, { 2, 0, 0, 1, 0, 1, 0 } }, { "3 never attack",        2, { 0, 0, 1, 1, 0, 0, 0 } },
        { "3 random answers",     2, { 0, 0, 1, 1, 2, 1, 1 } } };
    check();
    if (c > 2) { verbose = 1; k = atoi(v[2]); srand(n); memcpy(&B, who[k].b, 7); maps(who[k].m); game(who[k].m); printf("\nover %d score %d hp %d t %d\n", over, finalscore(), G.hp, G.t); return 0; }
    printf("%-24s  win  sunk time tank fired land | score  hp jets-  war\n", "");
    for (k = 0; k < (int)(sizeof who / sizeof *who); ++k) {
        int o[8] = { 0 }, sc = 0, hp = 0, jl = 0, w = 0;
        memcpy(&B, who[k].b, 7); maps(who[k].m);
        for (i = 0; i < n; ++i) { srand(i * 7919 + 13); rand(); ++o[game(who[k].m)]; sc += finalscore(); hp += G.hp; jl += G.lostjets; w += G.war; }
#define PC(x) ((x) * 100 / n)
        printf("%-24s %3d%% %4d %4d %4d %5d %4d | %5d %3d %5d %3d%%\n", who[k].name, PC(o[1]), PC(o[2]), PC(o[3]), PC(o[4]), PC(o[5]), PC(o[6]), sc / n, hp / n, jl / n, PC(w));
    }
    return 0;
}
