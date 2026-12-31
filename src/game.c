/* TASK FORCE 64 - command a carrier group on the Commodore 64 */
#include <stdlib.h>
#include <string.h>
#include "ui.h"
#include "world.h"
#ifdef HOST
u8 bot_ask(u8 id, u8 n);
void bot_toolong(const char *s);
#endif

#define CELL 128              /* one map cell in fine steps; 1 pixel = 16 steps */
#define MID(c) ((int)(c) * CELL + CELL / 2)
#define NEVER 99

typedef struct {
    u8 type, flags, speed, hp;
    u8 seen;                  /* 0 hidden, 1 contact, 2 identified */
    u8 age;                   /* ticks since we saw it */
    u8 lx, ly;                /* cell where we saw it */
    u8 met, cd, flee, leg, planes;
    int x, y;
    u8 ax, ay, bx, by;
} Unit;

typedef struct {
    u8 st;                    /* 0 none, 1 going out, 2 coming back, 3 rearming */
    u8 strike, n, unit, time;
    int x, y, tx, ty;
} Flight;

static struct {
    u8 m, t, end;             /* mission, time in half hours */
    u8 eq[NEQ];
    int x, y;
    u8 wx[NWP], wy[NWP], nwp, wp, wait;
    u8 speed, radar, cap, fire;
    u8 hp, jets, sam, msl, fuel, fuelpart, dest, cruis, tankers;
    u8 war, tension;
    u8 kx, ky, kage;          /* where the enemy thinks we are */
    int sx, sy;               /* storm */
    u8 fcd, crimes, done, events, kills;
    u8 lostjets, lostships;
    int bonus;
    Unit u[NU];
    Flight f[2];
    struct { u8 st, n, warned, dodge, src; int x, y, tx, ty; } r;
} G;

enum { O_NO, O_WIN, O_SUNK, O_TIME, O_TANKERS, O_FIRED, O_LANDED };
static u8 over;
static u8 halt;               /* 1 = stop the clock after this tick */
static u8 scened;             /* 1 = a picture was shown, draw the map again */
static unsigned int best[3];

/* ---------- small helpers ---------- */
static u8 rnd(u8 n) { return (u8)(((unsigned int)rand() >> 3) % n); }
static u8 pct(u8 p) { return rnd(100) < p; }
static u8 roll(u8 n, u8 p)    /* n tries with p % each */
{
    static u8 k;
    for (k = 0; n; --n) if (pct(p)) ++k;
    return k;
}
static u8 least(u8 a, u8 b) { return a < b ? a : b; }

/* distance in quarter cells */
static u8 dist(int x0, int y0, int x1, int y1)
{
    static int a, b;
    a = x0 > x1 ? x0 - x1 : x1 - x0;
    b = y0 > y1 ? y0 - y1 : y1 - y0;
    if (a < b) { x0 = a; a = b; b = x0; }
    a = (a + (b >> 2) + (b >> 3)) >> 5;
    return a > 255 ? 255 : a;
}
#define FAR(u) dist(G.x, G.y, (u)->x, (u)->y)
static u8 stormy(int x, int y) { return dist(x, y, G.sx, G.sy) <= 13; }
static u8 night(void) { static u8 h; h = (G.t + 12) % 48; return h >= 40 || h < 10; }
static u8 neutral(Unit *u) { return u->type <= T_MERCH; }
static u8 fixed(Unit *u) { return u->type >= T_BATT && u->type <= T_AIRF; }

/* ---------- text line builder ---------- */
static char lb[80];
static char *lp;
static void A(const char *s) { while (*s) *lp++ = *s++; *lp = 0; }
static void P(const char *s) { lp = lb; A(s); }
static void N(u8 n)
{
    if (n > 99) { *lp++ = '0' + n / 100; n %= 100; *lp++ = '0' + n / 10; }
    else if (n > 9) *lp++ = '0' + n / 10;
    *lp++ = '0' + n % 10; *lp = 0;
}
#ifndef HOST
static void N2(u8 n) { *lp++ = '0' + n / 10; *lp++ = '0' + n % 10; *lp = 0; }
#endif

/* ---------- message lines under the map (rows 18-21) ---------- */
static char logs[4][41];
static u8 logc[4];
static void drawlog(void)
{
    static u8 i;
    for (i = 0; i < 4; ++i) ui_at(0, 18 + i, 40, logs[i], logc[i], 0);
}
static void say(u8 col)       /* the text in lb */
{
    memmove(logs[0], logs[1], 3 * 41);
    memmove(logc, logc + 1, 3);
#ifdef HOST
    if (strlen(lb) > 40) bot_toolong(lb);
#endif
    lb[40] = 0;
    strcpy(logs[3], lb);
    logc[3] = col;
    if (!scened) drawlog();
}
static void tell(const char *s, u8 col) { P(s); say(col); }

/* ---------- pictures with text and choices ---------- */
static void scene(u8 pic, const char *title, u8 col)
{
    ui_pic(pic);
    scened = 1;
    ui_col = col;
    ui_print(title);
    ui_print("\n\n");
    ui_col = C_LGREY;
}
static void opt(char n, const char *s)
{
    ui_putc('\n');
    ui_print("~"); ui_putc(n); ui_print("~ ");
    ui_col = C_WHITE;
    ui_print(s);
    ui_col = C_LGREY;
}
/* id is for the test robot, n = number of choices */
static u8 ask(u8 id, u8 n)
{
#ifdef HOST
    ui_putc('\n');
    return bot_ask(id, n);
#else
    static char k;
    (void)id;
    for (;;) {
        k = ui_key();
        if (k >= '1' && k <= '0' + n) { ui_sfx(SFX_CLICK); ui_print("\n\n"); return k - '0'; }
    }
#endif
}
enum { Q_BOATS, Q_WAR, Q_SUB, Q_RAID, Q_SOS, Q_PILOT, Q_SAT, Q_PLANE, Q_RADIO };
static void anykey(void)
{
    ui_at(0, 24, 40, L("            ~SPACE~ to go on", "            ~LEER~ geht weiter"), C_DGREY, 0);
    ui_key();
}
static void line(const char *s, u8 col) { ui_col = col; ui_print(s); ui_putc('\n'); ui_col = C_LGREY; }
static void lbline(u8 col) { line(lb, col); }

/* ---------- our group ---------- */
static u8 flying(void) { return (G.f[0].st ? G.f[0].n : 0) + (G.f[1].st ? G.f[1].n : 0); }
static u8 home(void) { static u8 f; f = flying(); return G.jets > f ? G.jets - f : 0; }
static u8 capn(void)
{
    if (!G.cap || !G.fuel || G.hp < 30 || stormy(G.x, G.y)) return 0;
    return least(home(), G.cap * 4);
}
static u8 ready(void) { return home() - capn(); }
static void tense(signed char n)
{
    static int v;
    if (G.war) return;
    v = G.tension + n;
    G.tension = v < 0 ? 0 : v > 99 ? 99 : v;
}
static void war(void)
{
    if (G.war) return;
    G.war = 1;
    G.tension = 100;
    ui_sfx(SFX_ALARM);
    tell(L("WAR! Korvia opens fire on all our ships.", "KRIEG! Korvia greift uns überall an."), C_LRED);
    halt = 1;
}
/* what our eyes and radar reach, in quarter cells */
static u8 sight(void)
{
    static u8 s;
    s = G.radar ? 28 + (G.eq[E_AWACS] ? 6 + 4 * G.eq[E_AWACS] : 0) : 12 + 6 * G.eq[E_SUB];
    s += G.cap * 3;
    if (night() && !G.radar) s -= 4;
    if (stormy(G.x, G.y)) s >>= 1;
    return s;
}

static void killed(Unit *u)
{
    u->hp = 0;
    u->seen = 2;
    u->lx = u->x / CELL; u->ly = u->y / CELL;
    if (neutral(u)) return;
    ++G.kills;
    G.bonus += ut[u->type][5];
}
static u8 damage(Unit *u, u8 n)     /* 1 = destroyed */
{
    if (n < u->hp) { u->hp -= n; return 0; }
    killed(u);
    return 1;
}
static void crime(void)
{
    ++G.crimes;
    G.bonus -= 200;
    tense(40);
    ui_sfx(SFX_BAD);
    tell(L("We hit CIVILIANS! HQ is furious.", "Wir trafen ZIVILISTEN! HQ ist wütend."), C_LRED);
    halt = 1;
    if (G.crimes > 1) over = O_FIRED;
}

/* one missile or torpedo hits the group */
static void takehit(u8 torp)
{
    static u8 n;
    ui_sfx(SFX_BOOM);
    if (G.tankers && pct(42)) {
        --G.tankers;
        line(L("A tanker burns and sinks!", "Ein Tanker brennt und sinkt!"), C_LRED);
        return;
    }
    if (G.dest + G.cruis && pct(45)) {
        if (pct(55)) { line(L("An escort ship is hit, but it still fights.", "Ein Begleitschiff ist getroffen, kämpft aber weiter."), C_LRED); return; }
        ++G.lostships;
        if (G.dest && (!G.cruis || pct(60))) { --G.dest; line(L("A destroyer sinks!", "Ein Zerstörer sinkt!"), C_LRED); }
        else { --G.cruis; line(L("The cruiser sinks!", "Der Kreuzer sinkt!"), C_LRED); }
        n = 20 + 24 * G.dest + 48 * G.cruis;
        if (G.sam > n) G.sam = n;
        return;
    }
    n = torp ? 15 + rnd(11) : 7 + rnd(7);
    if (n >= G.hp) { G.hp = 0; over = O_SUNK; line(L("The carrier is hit. It is too much!", "Der Träger ist getroffen. Es ist zu viel!"), C_LRED); return; }
    G.hp -= n;
    P(L("The carrier is hit! It is at ", "Der Träger ist getroffen! Zustand ")); N(G.hp); A("%.");
    lbline(C_LRED);
    if (home() && pct(40)) {
        --G.jets; ++G.lostjets;
        line(L("One jet burns on the deck.", "Ein Jet brennt auf dem Deck."), C_LRED);
    }
}

/* the group defends itself. planes: they bring the missiles. how: 0 surprise, 1 normal, 2 all jets up.
   returns planes shot down */
static u8 defend(u8 planes, u8 m, u8 how)
{
    static u8 f, k, s, down;
    down = 0;
    if (planes) {
        f = capn();
        if (how == 2 && !stormy(G.x, G.y) && G.hp >= 30) { f = least(home(), 24); G.fuel -= least(G.fuel, 5); }
        if (f) {
            down = least(roll(f, 45), planes);
            k = least(roll(planes, 8), f);
            G.jets -= k; G.lostjets += k;
            planes -= down;
            P(""); N(f); A(L(" jets fight: ", " Jets kämpfen: ")); N(down); A(L(" enemies down, ", " Feinde weg, "));
            N(k); A(L(" of ours.", " eigene."));
            lbline(C_LGREEN);
        }
        m = planes + (planes >> 1);
    }
    if (m) {
        s = 4 + 5 * G.dest + 8 * G.cruis;
        if (!how) s >>= 1;
        s = least(s, G.sam); s = least(s, m + (m >> 1));
        k = least(roll(s, 60), m);
        G.sam -= s;
        P(""); N(m); A(L(" missiles come in. Our ships stop ", " Raketen im Anflug. Unsere Schiffe stoppen ")); N(k); A(".");
        lbline(C_WHITE);
        m -= k;
        m -= roll(m, 40 + 10 * G.eq[E_JAM]);
    }
    if (!m) { line(L("Nothing gets through. Well done!", "Nichts kommt durch. Gut gemacht!"), C_LGREEN); return down; }
    for (f = least(m, 6); f && !over; --f) takehit(0);
    return down;
}

/* ---------- moving ---------- */
static u8 advance(int *x, int *y, int tx, int ty, int sp)   /* 1 = we are there */
{
    static int dx, dy, a, b;
    dx = tx - *x; dy = ty - *y;
    a = dx < 0 ? -dx : dx; b = dy < 0 ? -dy : dy;
    a = a > b ? a + (b >> 2) + (b >> 3) : b + (a >> 2) + (a >> 3);
    if (a <= sp) { *x = tx; *y = ty; return 1; }
    *x += (int)((long)dx * sp / a);
    *y += (int)((long)dy * sp / a);
    return 0;
}
/* 1 = no land on the straight line between two cells */
static u8 waterway(u8 x0, u8 y0, u8 x1, u8 y1)
{
    static int dx, dy;
    static u8 n, i;
    /* in two steps: cc65 2.18 loses the sign of "(int)a - b" with bytes */
    dx = x1; dx -= x0; dy = y1; dy -= y0;
    n = 2 * (u8)(abs(dx) > abs(dy) ? abs(dx) : abs(dy));
    if (!n) return 1;
    for (i = 1; i <= n; ++i)
        if (ui_land((u8)((MID(x0) + dx * CELL / (int)n * (int)i) / CELL), (u8)((MID(y0) + dy * CELL / (int)n * (int)i) / CELL))) return 0;
    return 1;
}
static const u8 speeds[3] = { 43, 85, 128 };

/* ---------- planes on a mission ---------- */
#define REACH 56              /* quarter cells */
/* returns 0 = started, or a reason why not */
static const char *launch(u8 strike, u8 n, u8 unit, u8 cx, u8 cy)
{
    static Flight *f;
    f = G.f[0].st ? &G.f[1] : &G.f[0];
    if (f->st) return L("Two groups are out. No crew is free.", "Zwei Gruppen sind weg. Niemand ist frei.");
    if (stormy(G.x, G.y)) return L("No starts in a storm.", "Kein Start im Sturm.");
    if (G.hp < 30) return L("The flight deck is broken.", "Das Flugdeck ist kaputt.");
    if (strike) n = least(n, G.msl);
    if (strike && !n) return L("No strike missiles left.", "Keine Angriffsraketen mehr.");
    n = least(n, ready());
    if (!n) return L("No jets are ready.", "Keine Jets bereit.");
    if (G.fuel < n / 2 + 1) return L("Not enough jet fuel.", "Zu wenig Kerosin.");
    f->tx = MID(cx); f->ty = MID(cy);
    if (dist(G.x, G.y, f->tx, f->ty) > REACH) return L("Too far. Go closer.", "Zu weit. Fahr näher heran.");
    G.fuel -= n / 2 + 1;
    if (strike) G.msl -= n;
    f->st = 1; f->strike = strike; f->n = n; f->unit = unit;
    f->x = G.x; f->y = G.y;
    ui_sfx(SFX_JET);
    P(""); N(n); A(strike ? L(" jets start to attack.", " Jets starten zum Angriff.") : L(" jets start to look.", " Jets starten zum Aufklären."));
    say(C_LGREEN);
    return 0;
}
static void hitwords(Unit *u, u8 k)
{
    P(uname[u->type]); A(": "); N(k); A(k == 1 ? L(" hit", " Treffer") : L(" hits", " Treffer"));
    if (!u->hp) A(L(". Destroyed!", ". Zerstört!"));
}
static void strikehit(Flight *f)
{
    static Unit *u;
    static u8 k, a;
    u = &G.u[f->unit];
    f->st = 2;
    if (!u->hp || dist(f->x, f->y, u->x, u->y) > 12) {
        G.msl += f->n;
        tell(L("Jets: no target here. We come home.", "Jets: kein Ziel hier. Wir kommen heim."), C_LGREY);
        return;
    }
    u->seen = 2; u->age = 0;
    ui_spr(S_BOOM, u->x >> 4, u->y >> 4, SH_BOOM, C_WHITE);
    ui_sfx(SFX_BOOM);
    ui_sproff(S_BOOM);
    a = f->n;
    k = u->type == T_SUB ? 0 : roll(a, fixed(u) ? 36 : 42);
    if (neutral(u)) { damage(u, k); crime(); return; }
    war();
    scene(u->type == T_BASE || u->type == T_BATT || u->type == T_AIRF ? PIC_BASE : PIC_STRIKE,
          L("OUR JETS ATTACK", "UNSERE JETS GREIFEN AN"), C_WHITE);
    /* they shoot back, more if they knew that we are near */
    a = ut[u->type][3] * (G.kage < 12 ? 3 : 2) * (4 - G.eq[E_JAM]) / 4;
    a = roll(f->n, a);
    f->n -= a; G.jets -= a; G.lostjets += a;
    damage(u, k);
    hitwords(u, k); lbline(u->hp ? C_WHITE : C_LGREEN);
    if (u->hp) { P(L("It still has ", "Es hat noch ")); N(u->hp); A(L(" strength.", " Stärke.")); lbline(C_LGREY); }
    if (a) { P(L("We lose ", "Wir verlieren ")); N(a); A(L(" jets.", " Jets.")); lbline(C_LRED); }
    else line(L("All our jets come back.", "Alle unsere Jets kommen zurück."), C_LGREEN);
    if (!u->hp && u->type == T_BASE) line(L("The base is gone! Go home to the flag.", "Die Basis ist weg! Fahr heim zur Flagge."), C_WHITE);
    hitwords(u, k); say(C_WHITE);
    anykey();
    if (!f->n) f->st = 0;
}
static void flights(void)
{
    static u8 i, j;
    static Flight *f;
    static Unit *u;
    for (i = 0; i < 2 && !over; ++i) {
        f = &G.f[i];
        if (!f->st) continue;
        if (f->st == 3) { if (!--f->time) f->st = 0; continue; }
        if (f->st == 1) {
            /* jets follow a target that they can see */
            if (f->strike && dist(f->x, f->y, G.u[f->unit].x, G.u[f->unit].y) <= 14) { f->tx = G.u[f->unit].x; f->ty = G.u[f->unit].y; }
            if (advance(&f->x, &f->y, f->tx, f->ty, 380)) { if (f->strike) strikehit(f); else f->st = 2; }
        } else if (advance(&f->x, &f->y, G.x, G.y, 380)) {
            f->st = 3; f->time = f->strike ? 5 : 2;
            if (stormy(G.x, G.y) && pct(50)) {
                --f->n; --G.jets; ++G.lostjets;
                tell(L("A jet crashes at landing in the storm!", "Ein Jet stürzt im Sturm bei Landung ab!"), C_LRED);
                if (!f->n) f->st = 0;
            } else tell(L("Our jets are back on deck.", "Unsere Jets sind wieder an Deck."), C_LGREY);
        }
        if (!f->st || f->st == 3) continue;
        for (j = 0; j < NU; ++j) {
            u = &G.u[j];
            if (!u->hp || u->type == T_SUB || dist(f->x, f->y, u->x, u->y) > 14) continue;
            if (u->seen < 2) {
                P(L("Jets see: ", "Jets sehen: ")); A(uname[u->type]);
                say(neutral(u) ? C_LGREY : C_LRED);
                ui_sfx(SFX_BEEP);
                if (!neutral(u)) halt = 1;
            }
            u->seen = 2; u->age = 0; u->lx = u->x / CELL; u->ly = u->y / CELL;
        }
    }
}

/* ---------- meeting the enemy ---------- */
static u8 shipfire(Unit *u, u8 n)     /* our ships fire missiles; returns hits */
{
    static u8 k;
    n = least(n, G.msl);
    G.msl -= n;
    k = roll(n, 40);
    damage(u, k);
    G.fcd = 4;
    return k;
}
static void enemyfire(Unit *u, const char *title)
{
    u->cd = 8;
    if (u->planes) --u->planes;
    u->seen = 2; u->age = 0; u->lx = u->x / CELL; u->ly = u->y / CELL;
    ui_sfx(SFX_ALARM);
    scene(PIC_RAID, title, C_LRED);
    P(L("From: ", "Von: ")); A(uname[u->type]); A("."); lbline(C_LGREY);
    defend(0, ut[u->type][2] + rnd(3), 1);
    anykey();
    P(L("Under fire from: ", "Beschuss durch: ")); A(uname[u->type]); say(C_LRED);
    halt = 1;
}
static void shootout(Unit *u, u8 n)
{
    static u8 k;
    if (!G.msl) { line(L("We have no missiles left!", "Wir haben keine Raketen mehr!"), C_LRED); return; }
    ui_sfx(SFX_JET);
    k = shipfire(u, n);
    hitwords(u, k); lbline(C_LGREEN);
    hitwords(u, k); say(C_WHITE);
}
static void turnaway(Unit *u) { G.wait = 3; u->flee = 14; }
/* enemy ships are near for the first time */
static void meet(Unit *u)
{
    static u8 a;
    u->met = 1;
    u->seen = 2; u->age = 0;
    ui_sfx(SFX_BEEP);
    scene(PIC_BOATS, L("ENEMY SHIPS ARE NEAR", "FEINDLICHE SCHIFFE SIND NAHE"), C_LRED);
    ui_print(L("The ", "")); ui_print(uname[u->type]);
    if (!G.war) {
        ui_print(L(" of Korvia come straight at us. Their radar points at our tankers. What do we do?\n",
                   " aus Korvia kommen direkt auf uns zu. Ihr Radar zielt auf unsere Tanker. Was tun wir?\n"));
        opt('1', L("Fire first", "Zuerst schießen"));
        opt('2', L("Fire warning shots", "Warnschüsse abgeben"));
        opt('3', L("Turn away (costs time)", "Abdrehen (kostet Zeit)"));
        opt('4', L("Hold course", "Kurs halten"));
        a = ask(Q_BOATS, 4);
        if (a == 1) { shootout(u, 8); war(); }
        if (a == 2) {
            if (pct(60)) { line(L("They turn and run.", "Sie drehen ab und fliehen."), C_LGREEN); u->flee = 20; tense(6); }
            else if (pct(60)) { line(L("They stay, but do not fire.", "Sie bleiben, schießen aber nicht."), C_LGREY); tense(12); }
            else { line(L("They fire back!", "Sie schießen zurück!"), C_LRED); anykey(); war(); enemyfire(u, L("THEY SHOOT", "SIE SCHIESSEN")); return; }
        }
        if (a == 3) { line(L("We turn. They laugh, but nobody dies.", "Wir drehen ab. Sie lachen, aber niemand stirbt."), C_LGREY); turnaway(u); tense(-8); }
        if (a == 4) {
            if (pct(G.tension / 2 + 5)) { line(L("They open fire!", "Sie eröffnen das Feuer!"), C_LRED); anykey(); war(); enemyfire(u, L("THEY SHOOT", "SIE SCHIESSEN")); return; }
            line(L("They pass very close. Hearts beat fast.", "Sie fahren ganz nah vorbei. Herzen klopfen."), C_LGREY); tense(5);
        }
    } else {
        ui_print(L(" on our radar. We can strike first. What do we do?\n", " auf dem Radar. Wir können zuerst zuschlagen. Was tun wir?\n"));
        opt('1', L("Fire 8 missiles from our ships", "8 Raketen von den Schiffen"));
        opt('2', L("Send 12 jets", "12 Jets schicken"));
        opt('3', L("Go silent and turn away", "Funkstille und abdrehen"));
        opt('4', L("Hold course", "Kurs halten"));
        a = ask(Q_WAR, 4);
        if (a == 1) shootout(u, 8);
        if (a == 2) {
            const char *e = launch(1, 12, (u8)(u - G.u), u->x / CELL, u->y / CELL);
            if (e) line(e, C_LRED); else line(L("The jets are on their way.", "Die Jets sind unterwegs."), C_LGREEN);
        }
        if (a == 3) {
            G.radar = 0; G.wait = 3;
            if (pct(night() ? 75 : 50)) { u->flee = 14; G.kage = NEVER; line(L("They do not see us.", "Sie sehen uns nicht."), C_LGREEN); }
            else line(L("They follow us!", "Sie folgen uns!"), C_LRED);
        }
    }
    anykey();
    halt = 1;
}
static void hunt(Unit *u)     /* helicopters and destroyers against a submarine */
{
    static u8 p;
    p = 15 + 18 * G.eq[E_HELO] + 8 * G.dest;
    if (!G.speed) p += 10;
    G.fcd = 4;
    if (pct(least(p, 85))) { killed(u); P(L("Submarine destroyed!", "U-Boot zerstört!")); say(C_LGREEN); ui_sfx(SFX_BOOM); }
    else { u->seen = 0; u->flee = 5; P(L("The submarine escaped.", "Das U-Boot ist entkommen.")); say(C_LGREY); }
}
static void meetsub(Unit *u)
{
    static u8 a;
    u->met = 1;
    u->seen = 2; u->age = 0; u->lx = u->x / CELL; u->ly = u->y / CELL;
    ui_sfx(SFX_SONAR);
    scene(PIC_SUB, L("SONAR: SUBMARINE!", "SONAR: U-BOOT!"), C_CYAN);
    ui_print(G.war ? L("An enemy submarine is very close to us.\n", "Ein feindliches U-Boot ist ganz nah.\n")
                   : L("A submarine of Korvia follows us. It does not fire. There is no war yet.\n", "Ein U-Boot aus Korvia folgt uns. Es schießt nicht. Noch ist kein Krieg.\n"));
    opt('1', L("Attack it", "Angreifen"));
    opt('2', L("Run away at full speed", "Mit voller Kraft fliehen"));
    opt('3', L("Only watch it", "Nur beobachten"));
    a = ask(Q_SUB, 3);
    if (a == 1) { hunt(u); lbline(u->hp ? C_LGREY : C_LGREEN); if (!G.war) { tense(35); if (G.tension >= 70 || pct(40)) war(); } }
    if (a == 2) {
        if (pct(70)) { u->flee = 12; line(L("We are faster. It falls back.", "Wir sind schneller. Es fällt zurück."), C_LGREEN); }
        else line(L("It is still behind us!", "Es ist noch hinter uns!"), C_LRED);
        G.kage = least(G.kage, 2);       /* the noise is loud */
    }
    if (a == 3) line(L("We listen to every sound.", "Wir hören auf jedes Geräusch."), C_LGREY);
    anykey();
    halt = 1;
}
static void torpedoes(Unit *u)
{
    static u8 k;
    u->cd = 14;
    ui_sfx(SFX_ALARM);
    scene(PIC_SUB, L("TORPEDOES IN THE WATER!", "TORPEDOS IM WASSER!"), C_LRED);
    k = roll(2, 60 - 8 * G.eq[E_HELO] - 6 * G.dest - (G.speed == 2 ? 15 : 0));
    if (!k) line(L("Hard to port! They miss us.", "Hart backbord! Sie gehen vorbei."), C_LGREEN);
    while (k-- && !over) takehit(1);
    anykey();
    tell(L("A submarine attacked us.", "Ein U-Boot griff uns an."), C_LRED);
    u->seen = 2; u->age = 0; u->lx = u->x / CELL; u->ly = u->y / CELL;
    halt = 1;
}

/* ---------- enemy air raids ---------- */
static void raid(void)
{
    static u8 d, a, k;
    if (!G.r.st) return;
    d = dist(G.x, G.y, G.r.x, G.r.y);
    if (!G.r.warned && d <= (G.radar ? 40 + 12 * G.eq[E_AWACS] : 12 + 8 * G.eq[E_AWACS]) + G.cap * 4) {
        G.r.warned = 1;
        ui_sfx(SFX_ALARM);
        scene(PIC_BRIDGE, L("AIR RAID!", "LUFTANGRIFF!"), C_LRED);
        P(""); N(G.r.n); A(L(" enemy planes, ", " Feindflugzeuge, ")); N(d / 4 * 15); A(L(" miles away.", " Meilen weit weg.")); lbline(C_WHITE);
        opt('1', L("All jets up! (uses fuel)", "Alle Jets hoch! (kostet Sprit)"));
        opt('2', L("Patrol and ship missiles only", "Nur Patrouille und Schiffsraketen"));
        opt('3', L("Radar off, turn away and hide", "Radar aus, abdrehen, verstecken"));
        a = ask(Q_RAID, 3);
        if (a == 1) G.r.warned = 2;
        if (a == 3) { G.radar = 0; G.wait = 2; G.kage = NEVER; G.r.dodge = 35 + (night() ? 20 : 0) + (stormy(G.x, G.y) ? 30 : 0); }
        halt = 0;
    }
    if (!advance(&G.r.x, &G.r.y, G.r.tx, G.r.ty, 420)) return;
    G.r.st = 0;
    if (pct(G.r.dodge) || dist(G.x, G.y, G.r.tx, G.r.ty) > (G.radar ? 24 : 12)) {
        if (G.r.warned) { tell(L("Enemy planes search an empty sea.", "Feindflugzeuge suchen im leeren Meer."), C_LGREEN); halt = 1; }
        return;
    }
    G.kage = 0; G.kx = G.x / CELL; G.ky = G.y / CELL;
    scene(PIC_RAID, G.r.warned ? L("ENEMY PLANES ATTACK", "FEINDFLUGZEUGE GREIFEN AN") : L("SURPRISE! ENEMY PLANES!", "ÜBERFALL! FEINDFLUGZEUGE!"), C_LRED);
    k = defend(G.r.n, 0, G.r.warned);
    G.u[G.r.src].planes -= least(k, G.u[G.r.src].planes);
    anykey();
    if (G.hp < 50 && !over) { scene(PIC_HIT, L("THE CARRIER BURNS", "DER TRÄGER BRENNT"), C_LRED); line(L("The crew fights the fire. We need time for repairs.", "Die Mannschaft löscht. Wir brauchen Zeit für Reparaturen."), C_LGREY); anykey(); }
    tell(L("The air raid is over.", "Der Luftangriff ist vorbei."), C_WHITE);
    halt = 1;
}
static void startraid(Unit *u, u8 i)
{
    u->cd = 14 + rnd(10);
    G.r.st = 1; G.r.warned = 0; G.r.dodge = 0; G.r.src = i;
    G.r.n = least(u->planes, 4 + rnd(4) + 3 * G.m);
    if (u->hp * 2 < ut[u->type][4]) G.r.n = G.r.n / 2 + 1;
    G.r.x = u->x; G.r.y = u->y; G.r.tx = MID(G.kx); G.r.ty = MID(G.ky);
}

/* ---------- all other ships ---------- */
static const char *bearing(Unit *u)
{
    static const char *const name[8] = { L("E", "O"), L("SE", "SO"), L("S", "S"), L("SW", "SW"), L("W", "W"), L("NW", "NW"), L("N", "N"), L("NE", "NO") };
    static int dx, dy, a, b;
    dx = u->x - G.x; dy = u->y - G.y;
    a = abs(dx); b = abs(dy);
    if (a > 2 * b) return name[dx > 0 ? 0 : 4];
    if (b > 2 * a) return name[dy > 0 ? 2 : 6];
    if (dx > 0) return name[dy > 0 ? 1 : 7];
    return name[dy > 0 ? 3 : 5];
}
static void sail(Unit *u)
{
    static int tx, ty, ox, oy;
    static u8 hunts;
    if (!u->speed) return;
    hunts = 0;
    ox = u->x; oy = u->y;
    if (!u->flee && !(u->flags & F_ESC) && !neutral(u) && u->type != T_CARR && G.kage < 6 && (G.war || u->type != T_DEST)
        && dist(u->x, u->y, MID(G.kx), MID(G.ky)) <= 36) { tx = MID(G.kx); ty = MID(G.ky); hunts = 1; }
    else if (u->flee || !u->leg) { tx = MID(u->bx); ty = MID(u->by); }
    else { tx = MID(u->ax); ty = MID(u->ay); }
    if (advance(&u->x, &u->y, tx, ty, u->speed) && !hunts && !(u->flags & F_ONCE)) u->leg ^= 1;
    if (ui_land(u->x / CELL, u->y / CELL)) {
        /* slide along the coast */
        if (!ui_land(ox / CELL, u->y / CELL)) u->x = ox;
        else if (!ui_land(u->x / CELL, oy / CELL)) u->y = oy;
        else { u->x = ox; u->y = oy; if (!hunts) u->leg ^= 1; }
    }
}
static void units(void)
{
    static u8 i, d, s, own;
    static Unit *u;
    own = sight();
    for (i = 0; i < NU && !over; ++i) {
        u = &G.u[i];
        if (!u->hp) continue;
        if (u->cd) --u->cd;
        if (u->flee) --u->flee;
        sail(u);
        if (u->type == T_TROOP && u->x < MID(u->bx) + CELL) { over = O_LANDED; return; }
        d = FAR(u);

        /* do we see it? */
        if (u->age < 250) ++u->age;
        if (u->type == T_SUB) {
            s = 6 + 3 * G.eq[E_HELO] + 2 * G.dest;
            if (G.speed == 0) s += 4;
            if (G.speed == 2) s = 4;
            if (d <= s && pct(35)) {
                if (!u->met && !u->flee) meetsub(u);
                else if (!u->flee) { if (!u->seen) { tell(L("Sonar: submarine again!", "Sonar: wieder das U-Boot!"), C_LRED); halt = 1; } u->seen = 2; u->age = 0; u->lx = u->x / CELL; u->ly = u->y / CELL; }
            }
        } else if (d <= own && (u->seen || pct(65))) {
            if (!u->seen || (u->seen == 1 && d * 2 <= own)) {
                u->seen = d * 2 <= own || fixed(u) ? 2 : 1;
                P(u->seen == 2 ? L("New: ", "Neu: ") : L("Radar: ", "Radar: "));
                A(uname[u->seen == 2 ? u->type : 0]); A(", "); A(bearing(u)); A(", "); N(d / 4 * 15); A(L(" miles", " Meilen"));
                say(u->seen == 1 ? C_WHITE : neutral(u) ? C_LGREY : C_LRED);
                ui_sfx(SFX_BEEP);
                if (u->seen == 1 || !neutral(u)) halt = 1;
            }
            u->age = 0; u->lx = u->x / CELL; u->ly = u->y / CELL;
        }
        if (u->seen && u->age > 14 && !fixed(u)) u->seen = 0;
        if (u->met && d > 44) u->met = 0;
        if (neutral(u) || !u->hp || over) {
            /* our ships fire at everything, if the order says so */
            if (u->hp && !over && G.fire == 2 && u->seen == 1 && d <= 14 && !G.fcd && G.msl) { shipfire(u, 4); u->seen = 2; crime(); }
            continue;
        }

        /* does it see us? */
        s = u->type == T_SUB ? 14 : u->type == T_AIRF || u->type == T_CARR ? 24 : 16;
        if (G.radar) s += 14;
        if (G.speed == 2) s += 4;
        if (G.cap) s += 2;
        if (night()) s -= 4;
        if (stormy(G.x, G.y)) s >>= 1;
        s -= 2 * G.eq[E_JAM];
        if (d <= s && pct(40)) {
            if (G.kage > 20 && G.m) { tell(L("Enemy radio: they have found us!", "Feindfunk: Sie haben uns entdeckt!"), C_LRED); halt = 1; ui_sfx(SFX_BEEP); }
            G.kage = 0; G.kx = G.x / CELL; G.ky = G.y / CELL;
        }

        /* our orders to shoot */
        if (G.fire && u->seen && !G.fcd && d <= 14 && (G.war || G.fire == 2) && (u->seen == 2 || G.fire == 2)) {
            if (u->type == T_SUB) { if (d <= 10) { hunt(u); if (!G.war) war(); } }
            else if (G.msl) {
                s = shipfire(u, 4); hitwords(u, s); say(C_WHITE); ui_sfx(SFX_BOOM); war();
                u->seen = 2;
            }
            if (!u->hp) continue;
        }
        if (G.eq[E_SUB] && G.war && G.fire && !fixed(u) && u->type != T_SUB && d <= 14 && pct(12)) {
            damage(u, 2); P(L("Our submarine: ", "Unser U-Boot: ")); A(uname[u->type]); A(u->hp ? L(" hit!", " getroffen!") : L(" sunk!", " versenkt!")); say(C_LGREEN); ui_sfx(SFX_BOOM);
            if (!u->hp) continue;
        }

        /* first meeting */
        if ((u->type == T_BOATS || u->type == T_DEST) && d <= (G.war ? 18 : 10) && u->seen && !u->met && !u->flee) { meet(u); if (over || !u->hp) continue; }

        /* it attacks */
        if (u->cd || u->flee) continue;
        if (!G.war) {
            /* near their guns the mood gets worse */
            if (u->type == T_BATT && d <= 26) {
                if (pct(G.radar ? 70 : 45)) tense(1);
                if (G.fire == 2) tense(1);
                if (G.tension > 30 && pct(G.tension / 5)) { war(); enemyfire(u, L("MISSILES FROM THE COAST!", "RAKETEN VON DER KÜSTE!")); }
            }
            if (u->type == T_SUB && d <= 9 && pct(G.tension > 30 ? 6 : 3)) { war(); torpedoes(u); }
            continue;
        }
        if (u->type == T_SUB) { if (d <= 7 && pct(22)) torpedoes(u); }
        else if (u->type == T_AIRF || u->type == T_CARR) {
            if (!G.r.st && u->planes > 3 && G.kage <= 3 && d <= 112 && pct(45)) startraid(u, i);
        } else if (u->planes && d <= ut[u->type][1] * 4 && G.kage < 3 && pct(45)) enemyfire(u, L("MISSILES COMING IN!", "RAKETEN IM ANFLUG!"));
    }
}

/* ---------- things that happen ---------- */
static void event(void)
{
    static u8 n, a, i;
    static Unit *u;
    n = rnd(5);
    if (G.events & (1 << n)) return;
    if (n == 4 && (G.m || G.war)) return;
    G.events |= 1 << n;
    ui_sfx(SFX_BEEP);
    switch (n) {
    case 0:
        scene(PIC_SOS, L("S O S", "S O S"), C_LRED);
        ui_print(L("A small fishing boat sinks near us. Five people are on board.\n", "Ein kleines Fischerboot sinkt in der Nähe. Fünf Menschen sind an Bord.\n"));
        opt('1', L("Stop and help (2 hours)", "Anhalten und helfen (2 Stunden)"));
        opt('2', L("Send a helicopter", "Einen Hubschrauber schicken"));
        opt('3', L("Go on. The mission is first", "Weiter. Der Auftrag geht vor"));
        a = ask(Q_SOS, 3);
        if (a == 2 && !G.eq[E_HELO]) { line(L("We have no helicopters! We stop.", "Wir haben keine Hubschrauber! Wir halten an."), C_LGREY); a = 1; }
        if (a == 1) G.wait = 4;
        if (a < 3) { line(L("All five are safe. The world sees it.", "Alle fünf sind gerettet. Die Welt sieht es."), C_LGREEN); G.bonus += 50; tense(-10); }
        else { line(L("Nobody speaks on the bridge.", "Niemand spricht auf der Brücke."), C_LRED); G.bonus -= 40; }
        break;
    case 1:
        if (!home()) return;
        --G.jets; ++G.lostjets;
        scene(PIC_SOS, L("PILOT IN THE WATER", "PILOT IM WASSER"), C_LRED);
        ui_print(L("An engine failed. One jet is lost, the pilot swims in the sea.\n", "Ein Triebwerk fiel aus. Ein Jet ist weg, der Pilot schwimmt im Meer.\n"));
        opt('1', L("Search with all lights on (2 hours)", "Suchen, mit allen Lichtern (2 Stunden)"));
        opt('2', L("Go on silently", "Still weiterfahren"));
        a = ask(Q_PILOT, 2);
        if (a == 1) {
            G.wait = 4; G.kage = 0; G.kx = G.x / CELL; G.ky = G.y / CELL;
            if (pct(60 + 12 * G.eq[E_HELO])) { line(L("We have the pilot! The crew cheers.", "Wir haben den Piloten! Die Mannschaft jubelt."), C_LGREEN); G.bonus += 50; }
            else line(L("We find only a helmet.", "Wir finden nur einen Helm."), C_LGREY);
        } else { line(L("The crew will not forget this.", "Das vergisst die Mannschaft nicht."), C_LRED); G.bonus -= 50; }
        break;
    case 2:
        scene(PIC_BRIDGE, L("MESSAGE FROM HQ", "NACHRICHT VOM HQ"), C_CYAN);
        ui_print(L("Our satellite can take one picture. Which part of the map do you want?\n", "Unser Satellit kann ein Bild machen. Welchen Teil der Karte willst du?\n"));
        opt('1', L("The north", "Den Norden"));
        opt('2', L("The south", "Den Süden"));
        a = ask(Q_SAT, 2);
        for (i = n = 0; i < NU; ++i) {
            u = &G.u[i];
            if (!u->hp || u->type == T_SUB || (u->y < 8 * CELL) != (a == 1)) continue;
            u->seen = 2; u->age = 0; u->lx = u->x / CELL; u->ly = u->y / CELL; ++n;
        }
        P(""); N(n); A(L(" things are now on your map.", " Dinge sind jetzt auf deiner Karte.")); lbline(C_LGREEN);
        break;
    case 3:
        i = pct(35);          /* 1 = a spy */
        scene(PIC_PLANE, L("UNKNOWN PLANE", "UNBEKANNTES FLUGZEUG"), C_WHITE);
        ui_print(L("A big plane flies straight at us. It does not answer the radio.\n", "Ein großes Flugzeug fliegt direkt auf uns zu. Es antwortet nicht auf Funk.\n"));
        opt('1', L("Shoot it down", "Abschießen"));
        opt('2', L("Two jets take a look", "Zwei Jets sehen nach"));
        opt('3', L("Let it pass", "Vorbeifliegen lassen"));
        a = ask(Q_PLANE, 3);
        if (a == 2 && ready() < 2) { line(L("No jets are ready. We let it pass.", "Keine Jets bereit. Wir lassen es vorbei."), C_LGREY); a = 3; }
        if (a == 1) {
            if (G.sam) --G.sam;
            if (i) { line(L("It was a spy plane. Lucky shot!", "Es war ein Spion. Glück gehabt!"), C_LGREEN); G.bonus += 30; tense(20); }
            else { line(L("It was an airliner with 200 people.", "Es war ein Passagierflugzeug mit 200 Menschen."), C_LRED); crime(); G.bonus -= 100; }
        } else if (a == 2) {
            G.fuel -= least(G.fuel, 4);
            if (i) line(L("A spy plane! Our jets push it away.", "Ein Spion! Unsere Jets drängen ihn ab."), C_LGREEN);
            else line(L("Only an airliner with a broken radio.", "Nur ein Passagierflugzeug mit kaputtem Funk."), C_LGREEN);
            G.bonus += 20;
        } else if (i) { line(L("It was a spy plane. Now they know where we are.", "Es war ein Spion. Jetzt wissen sie, wo wir sind."), C_LRED); G.kage = 0; G.kx = G.x / CELL; G.ky = G.y / CELL; }
        else line(L("It flies on. All is well.", "Es fliegt weiter. Alles gut."), C_LGREY);
        break;
    case 4:
        scene(PIC_BRIDGE, L("RADIO FROM KORVIA", "FUNK AUS KORVIA"), C_LRED);
        ui_print(L("\"This is Admiral Drago. This is our sea. Turn back, or we use force!\"\n", "\"Hier Admiral Drago. Das ist unser Meer. Kehrt um, oder wir brauchen Gewalt!\"\n"));
        opt('1', L("\"The sea is free. Do not test us.\"", "\"Das Meer ist frei. Reizt uns nicht.\""));
        opt('2', L("\"We come in peace. Let us talk.\"", "\"Wir kommen in Frieden. Reden wir.\""));
        opt('3', L("Give no answer", "Nicht antworten"));
        a = ask(Q_RADIO, 3);
        if (a == 1) {
            if (pct(35)) { line(L("Drago is impressed. His boats go back.", "Drago ist beeindruckt. Seine Boote fahren zurück."), C_LGREEN); for (i = 0; i < NU; ++i) if (G.u[i].type == T_BOATS) G.u[i].flee = 24; }
            else { line(L("Drago shouts and ends the call.", "Drago schreit und legt auf."), C_LRED); tense(15); }
        }
        if (a == 2) {
            if (pct(65)) { line(L("The talk is long, but it helps.", "Das Gespräch ist lang, aber es hilft."), C_LGREEN); tense(-15); }
            else { line(L("He uses the radio to find our position.", "Er nutzt den Funk, um uns zu orten."), C_LRED); G.kage = 0; G.kx = G.x / CELL; G.ky = G.y / CELL; }
        }
        if (a == 3) { line(L("The radio is quiet again.", "Das Funkgerät schweigt wieder."), C_LGREY); tense(4); }
        break;
    }
    anykey();
    halt = 1;
}

/* ---------- half an hour ---------- */
static void tick(void)
{
    static u8 g;
    ++G.t;
    if (G.kage < NEVER) ++G.kage;
    if (G.fcd) --G.fcd;
    if (G.wait) --G.wait;
    else if (G.wp < G.nwp) {
        if (advance(&G.x, &G.y, MID(G.wx[G.wp]), MID(G.wy[G.wp]), speeds[G.speed]) && ++G.wp == G.nwp) {
            tell(L("End of the route. We need new orders.", "Ende der Route. Wir brauchen Befehle."), C_WHITE);
            halt = 1;
        }
    }
    G.sx += 14;
    if (G.sx > 43 * CELL) G.sx = -3 * CELL;
    g = G.fuel;
    G.fuelpart += capn();
    if (G.fuelpart >= 12) { G.fuelpart -= 12; if (G.fuel) --G.fuel; }
    if (g && !G.fuel) { tell(L("No jet fuel left! No patrol, no attack.", "Kein Kerosin mehr! Kein Flug möglich."), C_LRED); halt = 1; }
    if (G.hp < 100 && !(G.t & (G.eq[E_SUPPLY] ? 1 : 3))) ++G.hp;
    if (!(G.t & 7)) tense(-1);

    if (!G.war && G.t > 24 && rnd(250) < 2 + (G.tension > 40)) {
        ui_sfx(SFX_BEEP);
        scene(PIC_BRIDGE, L("BAD NEWS FROM HQ", "SCHLECHTE NACHRICHT VOM HQ"), C_LRED);
        line(L("The talks have failed. Korvia declares war. All its ships and planes now look for you.",
               "Die Gespräche sind gescheitert. Korvia erklärt den Krieg. Alle Schiffe und Flugzeuge suchen dich jetzt."), C_LGREY);
        anykey();
        war();
    }
    units();
    if (!over) raid();
    if (!over) flights();
    if (!over && !scened && !halt && G.t > 6 && pct(4)) event();
    if (over) return;

    if (G.m == 0) {
        if (dist(G.x, G.y, MID(mission[0][2]), MID(mission[0][3])) <= 5) over = G.tankers > 1 ? O_WIN : O_TANKERS;
        else if (G.tankers < 2) over = O_TANKERS;
    } else if (G.m == 1) {
        if (!G.done && !G.u[1].hp) { G.done = 1; tell(L("The base is destroyed. Go home!", "Die Basis ist zerstört. Fahr heim!"), C_LGREEN); halt = 1; }
        if (G.done && dist(G.x, G.y, MID(mission[1][2]), MID(mission[1][3])) <= 6) over = O_WIN;
    } else if (!G.u[1].hp) over = O_WIN;
    if (!over && G.t >= G.end) over = O_TIME;
    if (!over && G.t + 16 == G.end) { tell(L("HQ: Only 8 hours left. Hurry!", "HQ: Nur noch 8 Stunden. Beeilung!"), C_LRED); halt = 1; }
}

/* ---------- mission start ---------- */
static void begin(void)       /* G.m and G.eq are set */
{
    static u8 i, k;
    static Unit *u;
    static u8 e[NEQ];
    static const u8 *s;
    k = G.m;
    memcpy(e, G.eq, NEQ);
    memset(&G, 0, sizeof G);
    memcpy(G.eq, e, NEQ);
    G.m = k;
    s = mission[k];
    G.x = MID(s[0]); G.y = MID(s[1]);
    G.end = s[4]; G.war = s[6]; G.sx = MID(s[7]); G.sy = MID(s[8]);
    G.tension = G.war ? 100 : 25;
    G.speed = 1; G.radar = !G.war; G.cap = 1; G.fire = G.war;
    G.hp = 100;
    G.jets = 12 * e[E_SQUAD];
    G.dest = e[E_DEST]; G.cruis = e[E_CRUIS];
    G.sam = 20 + 24 * G.dest + 48 * G.cruis;
    G.msl = 16 + 12 * e[E_MSL];
    G.fuel = 100 + 80 * e[E_SUPPLY];
    G.tankers = k ? 0 : 4;
    G.kage = NEVER;
    for (i = 1; i < NU; ++i) {
        u = &G.u[i];
        s = setup[k][i - 1];
        if (!s[0] || !pct(s[0])) continue;
        u->type = s[1]; u->flags = s[2]; u->speed = s[3];
        u->ax = s[4]; u->ay = s[5]; u->bx = s[6]; u->by = s[7];
        u->hp = ut[s[1]][4];
        u->x = MID(u->ax); u->y = MID(u->ay);
        if (u->speed && !(u->flags & F_ESC)) {
            /* somewhere on its way */
            u->leg = rnd(2);
            advance(&u->x, &u->y, MID(u->bx), MID(u->by), rnd(24) * 64);
        }
        u->lx = u->ax; u->ly = u->ay;
        u->planes = u->type == T_AIRF ? 16 + 4 * k : u->type == T_CARR ? 44 : u->type == T_BASE ? 6 : 3;   /* planes, or how often it can shoot */
        if (u->flags & F_KNOWN) u->seen = 2;
    }
    memset(logs, 0, sizeof logs);
    over = halt = scened = 0;
}
static int finalscore(void)
{
    static int s;
    s = G.bonus + G.hp - 5 * G.lostjets - 50 * G.lostships;
    if (over == O_WIN) {
        s += 500 + (G.end - G.t);
        if (G.m == 0) s += 60 * G.tankers;
        s += 60 * G.m;
    }
    return s < 0 ? 0 : s;
}

#ifndef HOST
/* ================= screens for the player ================= */
static void opts(void) { ui_sfx(SFX_CLICK); }
static void status(void)
{
    static u8 h;
    h = (G.t + 12) % 48;
    P(L("Day ", "Tag ")); N((G.t + 12) / 48 + 1); A(" "); N2(h / 2); A(h & 1 ? ":30" : ":00");
    A(L(" Carrier ", " Träger ")); N(G.hp); A("% Jets "); N(ready()); A("/"); N(G.jets);
    A(" "); N((G.end - G.t) / 2); A("h");
    ui_at(0, 16, 40, lb, G.hp < 50 ? C_LRED : C_LGREY, 1);
    P("SAM "); N(G.sam); A(L(" Msl ", " Rak ")); N(G.msl); A(L(" Fuel ", " Sprit ")); N(G.fuel);
    if (G.m == 0) { A(L(" Tanker ", " Tank ")); N(G.tankers); }
    if (G.war) A(L(" WAR", " KRIEG")); else { A(L(" Risk ", " Lage ")); N(G.tension); }
    ui_at(0, 17, 40, lb, G.war || G.tension > 50 ? C_LRED : C_LGREEN, 1);
}
static const char *const sspeed[3] = { L("slow", "leise"), L("cruise", "Reise"), L("full", "voll") };
static const char *const sfire[3] = { L("hold", "nein"), L("enemies", "Feinde"), L("all", "alles") };
static void menu(void)
{
    ui_at(0, 22, 40, L("~SPACE~ go  ~R~ route  ~T~ attack  ~L~ look", "~LEER~ los  ~R~ Route  ~T~ Angriff  ~L~ spähen"), C_LGREY, 0);
    P(L("~S~ speed ", "~S~ Fahrt ")); A(sspeed[G.speed]); A(L("  ~E~ radar ", "  ~E~ Radar ")); A(G.radar ? L("on", "an") : L("off", "aus"));
    A(L("  ~C~ patrol ", "  ~C~ Patr. ")); N(G.cap * 4);
    ui_at(0, 23, 40, lb, C_LGREY, 0);
    P(L("~F~ fire: ", "~F~ Feuer: ")); A(sfire[G.fire]); A(L("  ~I~ info", "  ~I~ Info"));
    ui_at(0, 24, 40, lb, C_LGREY, 0);
}
static void running(void)
{
    ui_at(0, 22, 40, "", C_LGREY, 0);
    ui_at(0, 23, 40, L("         ~SPACE~ stops the clock", "         ~LEER~ hält die Uhr an"), C_LGREY, 0);
    ui_at(0, 24, 40, "", C_LGREY, 0);
}

static void dots(u8 x0, u8 y0, u8 x1, u8 y1)
{
    static int dx, dy;
    static u8 n, i;
    /* in two steps: cc65 2.18 loses the sign of "(int)a - b" with bytes */
    dx = x1; dx -= x0; dy = y1; dy -= y0;
    n = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    for (i = 1; i < n; ++i) ui_cell((MID(x0) + dx * CELL / (int)n * (int)i) / CELL, (MID(y0) + dy * CELL / (int)n * (int)i) / CELL, 0x63, C_WHITE);
    ui_cell(x1, y1, 0x65, C_WHITE);
}
static void drawroute(void)
{
    static u8 i, x, y;
    x = G.x / CELL; y = G.y / CELL;
    for (i = G.wp; i < G.nwp; ++i) { dots(x, y, G.wx[i], G.wy[i]); x = G.wx[i]; y = G.wy[i]; }
}
static void drawmap(void)
{
    static u8 i, x, y, c;
    static signed char sx, sy;
    static Unit *u;
    ui_tiles();
    sx = (G.sx + 4 * CELL) / CELL - 4; sy = G.sy / CELL;
    for (y = 0; y < 7; ++y)
        for (x = 0; x < 7; ++x) {
            static signed char a, b;
            if ((x == 0 || x == 6) && (y < 2 || y > 4)) continue;
            if ((y == 0 || y == 6) && (x < 2 || x > 4)) continue;
            a = sx + x - 3; b = sy + y - 3;
            if (a >= 0 && a < MAPW && b >= 0 && b < MAPH && !ui_land(a, b)) ui_cell(a, b, 0x64, C_CYAN);
        }
    drawroute();
    if (G.m != 1 || G.done) ui_cell(mission[G.m][2], mission[G.m][3], 0x62, C_WHITE);
    for (i = 0; i < NU; ++i) {
        u = &G.u[i];
        if (!u->type || !u->seen) continue;
        if (!u->hp) { ui_cell(u->lx, u->ly, 0x68, C_BLACK + (night() ? C_WHITE : 0)); continue; }
        if (u->seen == 1) c = u->age > 2 ? C_CYAN : C_YELLOW;
        else if (neutral(u)) c = u->age > 2 ? C_CYAN : C_WHITE;
        else c = u->age > 2 && !fixed(u) ? C_PURPLE : C_RED;
        ui_cell(u->lx, u->ly, u->seen == 1 ? 0x5E : ut[u->type][0], c);
    }
    ui_sea(night());
}

/* sprites: old and new places, in fine steps */
static int px[4], py[4], qx[4], qy[4];
static void places(int *x, int *y)
{
    static u8 i;
    x[0] = G.x; y[0] = G.y;
    for (i = 0; i < 2; ++i) { x[i + 1] = G.f[i].x; y[i + 1] = G.f[i].y; }
    x[3] = G.r.x; y[3] = G.r.y;
}
static u8 look[4];            /* 1 = looks to the left */
static void drawsprites(int *x, int *y)
{
    static u8 i;
    ui_spr(S_OWN, x[0] >> 4, y[0] >> 4, SH_SHIPR + look[0], C_WHITE);
    for (i = 0; i < 2; ++i)
        if (G.f[i].st == 1 || G.f[i].st == 2) ui_spr(S_FL0 + i, x[i + 1] >> 4, y[i + 1] >> 4, SH_JETR + look[i + 1], C_WHITE);
        else ui_sproff(S_FL0 + i);
    if (G.r.st && G.r.warned) ui_spr(S_RAID, x[3] >> 4, y[3] >> 4, SH_JETR + look[3], C_LRED);
    else ui_sproff(S_RAID);
}
static void fullmap(void)
{
    ui_map();
    scened = 0;
    drawmap();
    places(px, py);
    drawsprites(px, py);
    drawlog();
    status();
}
static void animate(void)     /* from px,py to the new places */
{
    static u8 i, k;
    places(qx, qy);
    for (i = 0; i < 4; ++i) {
        if (qx[i] < px[i]) look[i] = 1; else if (qx[i] > px[i]) look[i] = 0;
        qx[i] = (qx[i] - px[i]) / 8; qy[i] = (qy[i] - py[i]) / 8;
    }
    for (k = 0; k < 8; ++k) {
        for (i = 0; i < 4; ++i) { px[i] += qx[i]; py[i] += qy[i]; }
        ui_wait(1);
        drawsprites(px, py);
    }
}

/* the cursor on the map. returns the key that ended it */
static u8 cux, cuy;
static char cursor(void)
{
    static char k;
    static u8 i, n;
    for (;;) {
        ui_spr(S_CURSOR, cux * 8 + 5, cuy * 8 + 4, SH_CURSOR, C_YELLOW);
        k = ui_key();
        if ((k == K_UP || k == 'w') && cuy) --cuy;
        else if ((k == K_DOWN || k == 's') && cuy < MAPH - 1) ++cuy;
        else if ((k == K_LEFT || k == 'a') && cux) --cux;
        else if ((k == K_RIGHT || k == 'd') && cux < MAPW - 1) ++cux;
        else if (k == 'n') {
            for (i = 0; i < NU; ++i) {
                n = (n + 1) % NU;
                if (G.u[n].hp && G.u[n].seen) { cux = G.u[n].lx; cuy = G.u[n].ly; break; }
            }
        } else if (k == K_RETURN || k == ' ' || k == K_DEL) { ui_sproff(S_CURSOR); return k; }
    }
}
static void help(const char *a, const char *b)
{
    ui_at(0, 22, 40, a, C_WHITE, 0);
    ui_at(0, 23, 40, b, C_LGREY, 0);
    ui_at(0, 24, 40, L("~RETURN~ ok   ~SPACE~ done", "~RETURN~ ok   ~LEER~ fertig"), C_LGREY, 0);
}
static void plot(void)
{
    static u8 x, y, i;
    static char k;
    G.nwp = G.wp = 0;
    cux = G.x / CELL; cuy = G.y / CELL;
    for (;;) {
        drawmap();
        help(L("ROUTE: set points on the map.", "ROUTE: Setze Punkte auf die Karte."), L("cursor keys move   ~DEL~ last point away", "Cursor bewegt   ~DEL~ letzter Punkt weg"));
        k = cursor();
        if (k == ' ') break;
        if (k == K_DEL) { if (G.nwp) --G.nwp; continue; }
        i = G.nwp;
        if (i) { x = G.wx[i - 1]; y = G.wy[i - 1]; } else { x = G.x / CELL; y = G.y / CELL; }
        if (i == NWP) { tell(L("The route is full.", "Die Route ist voll."), C_LRED); continue; }
        if (!waterway(x, y, cux, cuy)) { tell(L("There is land in the way.", "Da ist Land im Weg."), C_LRED); ui_sfx(SFX_BAD); continue; }
        if (x == cux && y == cuy) continue;
        G.wx[i] = cux; G.wy[i] = cuy; ++G.nwp;
        opts();
    }
}
static u8 hours(void)         /* time for the route at cruise speed */
{
    static u8 i;
    static int x, y;
    static unsigned int d;
    d = 0; x = G.x; y = G.y;
    for (i = G.wp; i < G.nwp; ++i) { d += dist(x, y, MID(G.wx[i]), MID(G.wy[i])); x = MID(G.wx[i]); y = MID(G.wy[i]); }
    return (u8)(d * 3 / 16);
}
#endif

static void useplan(u8 n)
{
    static const u8 *p;
    p = plan[G.m][n];
    for (G.nwp = G.wp = 0; *p; p += 2) { G.wx[G.nwp] = p[0]; G.wy[G.nwp++] = p[1]; }
}

#ifndef HOST
static void chooseroute(void)
{
    static u8 i, n;
    static char k;
    n = 0;
    ui_map();
    scened = 0;
    for (;;) {
        useplan(n);
        drawmap();
        places(px, py); drawsprites(px, py);
        ui_at(0, 16, 40, L(" CHOOSE YOUR ROUTE", " WÄHLE DEINE ROUTE"), C_CYAN, 1);
        for (i = 0; i < 3; ++i) {
            P("~"); N(i + 1); A("~ "); A(pname[G.m][i]);
            ui_at(0, 18 + i, 40, lb, i == n ? C_WHITE : C_GREY, 0);
        }
        ui_at(0, 21, 40, L("~4~ Plot your own route", "~4~ Eigene Route setzen"), C_GREY, 0);
        P(L("About ", "Etwa ")); N(hours()); A(L(" hours at cruise speed.", " Stunden bei Reisetempo."));
        ui_at(0, 23, 40, lb, C_LGREY, 0);
        ui_at(0, 24, 40, L("~RETURN~ take this route", "~RETURN~ nimm diese Route"), C_LGREY, 0);
        k = ui_key();
        if (k >= '1' && k <= '3') { n = k - '1'; opts(); }
        if (k == '4') {
            for (i = 18; i < 25; ++i) ui_at(0, i, 40, "", 0, 0);
            plot();
            if (G.nwp) return;
        }
        if (k == K_RETURN) return;
    }
}

/* which contact is under the cursor? */
static u8 picktarget(void)
{
    static u8 i, b, d, bd;
    b = 0; bd = 7;
    for (i = 1; i < NU; ++i) {
        if (!G.u[i].hp || !G.u[i].seen) continue;
        d = dist(MID(cux), MID(cuy), MID(G.u[i].lx), MID(G.u[i].ly));
        if (d < bd) { bd = d; b = i; }
    }
    return b;
}
static void attack(void)
{
    static u8 b, n;
    static char k;
    static const char *e;
    cux = G.x / CELL; cuy = G.y / CELL;
    for (;;) {
        help(L("ATTACK: choose a target.", "ANGRIFF: Wähle ein Ziel."), L("cursor keys move   ~N~ next contact", "Cursor bewegt   ~N~ nächster Kontakt"));
        k = cursor();
        if (k != K_RETURN) return;
        b = picktarget();
        if (b) break;
        tell(L("There is no target.", "Da ist kein Ziel."), C_LRED);
    }
    P(L("Target: ", "Ziel: ")); A(uname[G.u[b].seen == 2 ? G.u[b].type : 0]);
    ui_at(0, 22, 40, lb, C_WHITE, 0);
    ui_at(0, 23, 40, L("~1~ 6 jets  ~2~ 12 jets  ~3~ 24 jets  ~4~ all", "~1~ 6 Jets  ~2~ 12 Jets  ~3~ 24 Jets  ~4~ alle"), C_LGREY, 0);
    ui_at(0, 24, 40, L("~SPACE~ stop", "~LEER~ Abbruch"), C_LGREY, 0);
    do k = ui_key(); while (k != ' ' && (k < '1' || k > '4'));
    if (k == ' ') return;
    n = k == '1' ? 6 : k == '2' ? 12 : k == '3' ? 24 : 48;
    e = launch(1, n, b, G.u[b].lx, G.u[b].ly);
    if (e) { tell(e, C_LRED); ui_sfx(SFX_BAD); }
}
static void scout(void)
{
    static const char *e;
    cux = G.x / CELL; cuy = G.y / CELL;
    help(L("LOOK: where do two jets fly?", "SPÄHEN: Wohin fliegen zwei Jets?"), L("cursor keys move   ~N~ next contact", "Cursor bewegt   ~N~ nächster Kontakt"));
    if (cursor() != K_RETURN) return;
    e = launch(0, 2, 0, cux, cuy);
    if (e) { tell(e, C_LRED); ui_sfx(SFX_BAD); }
}
static void count(const char *name, u8 n) { P(name); A(": "); N(n); lbline(C_LGREY); }
static void info(void)
{
    static u8 i;
    scene(PIC_BRIDGE, mname[G.m], C_WHITE);
    line(G.m == 0 ? L("Bring the tankers to the flag in the east.", "Bring die Tanker zur Flagge im Osten.") :
         G.m == 1 ? (G.done ? L("Go home to the flag in the west.", "Fahr heim zur Flagge im Westen.") : L("Destroy the missile base (red circle).", "Zerstöre die Raketenbasis (roter Kreis)."))
                  : L("Sink the invasion fleet before it lands.", "Versenke die Invasionsflotte vor der Landung."), C_LGREEN);
    ui_putc('\n');
    count(L("Destroyers", "Zerstörer"), G.dest);
    count(L("Cruisers", "Kreuzer"), G.cruis);
    count(L("Helicopter groups", "Hubschraubergruppen"), G.eq[E_HELO]);
    count(L("Radar planes", "Radarflugzeuge"), G.eq[E_AWACS]);
    count(L("Enemies destroyed", "Feinde zerstört"), G.kills);
    count(L("Jets lost", "Jets verloren"), G.lostjets);
    for (i = 0; i < 2; ++i) if (G.f[i].st == 3) { P(""); N(G.f[i].n); A(L(" jets get new weapons.", " Jets werden neu bewaffnet.")); lbline(C_LGREY); }
    anykey();
}

/* the main part: orders, clock, orders, clock ... */
static void play(void)
{
    static char k;
    static u8 h;
    halt = 1;
    over = 0;
    scened = 1;
    for (;;) {
        if (scened) fullmap();
        if (halt) {
            drawmap(); status();
            for (;;) {
                menu();
                k = ui_key();
                if (k == ' ' || k == 'g') break;
                if (k == 'r') { plot(); drawmap(); }
                if (k == 't') { attack(); drawmap(); status(); }
                if (k == 'l') { scout(); drawmap(); status(); }
                if (k == 's') { G.speed = (G.speed + 1) % 3; if (G.speed == 2 && G.tankers) { G.speed = 0; tell(L("The tankers cannot go faster.", "Die Tanker können nicht schneller."), C_LGREY); } opts(); }
                if (k == 'e') { G.radar ^= 1; tell(G.radar ? L("Radar on: we see far. They see us too.", "Radar an: Wir sehen weit. Sie uns auch.") : L("Radar off: we are hard to find.", "Radar aus: Wir sind schwer zu finden."), C_CYAN); opts(); }
                if (k == 'c') { G.cap = (G.cap + 1) % 3; status(); opts(); }
                if (k == 'f') { G.fire = (G.fire + 1) % 3; tell(G.fire == 0 ? L("Our ships fire only in defence.", "Unsere Schiffe schießen nur zur Abwehr.") : G.fire == 1 ? L("In war our ships fire at known enemies.", "Im Krieg: Feuer auf erkannte Feinde.") : L("Our ships fire at EVERYTHING unknown!", "Feuer auf ALLES Unbekannte!"), C_CYAN); opts(); }
                if (k == 'i') { info(); fullmap(); }
            }
            halt = 0;
            running();
        }
        places(px, py);
        h = night();
        tick();
        if (over) return;
        if (scened) continue;
        animate();
        if (h != night()) tell(night() ? L("The night begins.", "Die Nacht beginnt.") : L("The sun comes up.", "Die Sonne geht auf."), C_LBLUE);
        drawmap();
        status();
        k = ui_poll();
        if (k == ' ' || k == K_RETURN) halt = 1;
    }
}

static u8 choosemission(void)
{
    static u8 i;
    static char k;
    for (;;) {
        ui_pic(PIC_BRIDGE);
        line(L("CHOOSE YOUR MISSION, COMMANDER", "WÄHLE DEINEN EINSATZ, KOMMANDEUR"), C_WHITE);
        for (i = 0; i < 3; ++i) {
            ui_putc('\n');
            P(""); opt('1' + i, mname[i]);
            ui_print(" ("); ui_print(mlevel[i]); ui_print(")\n");
            if (best[i]) { ui_print(L("  best result ", "  bestes Ergebnis ")); ui_num(best[i]); }
        }
        do k = ui_key(); while (k < '1' || k > '3');
        i = k - '1';
        ui_pic(PIC_M1 + i);
        line(mname[i], C_WHITE);
        ui_putc('\n');
        ui_print(mtext[i]);
        ui_putc('\n');
        opt('1', L("I take the command", "Ich übernehme das Kommando"));
        opt('2', L("Show me another mission", "Zeig mir einen anderen Einsatz"));
        do k = ui_key(); while (k != '1' && k != '2');
        if (k == '1') return i;
    }
}
static u8 cost(void)
{
    static u8 i, c;
    for (i = c = 0; i < NEQ; ++i) c += G.eq[i] * eprice[i];
    return c;
}
static void equip(void)
{
    static u8 i, money;
    static char k;
    money = mission[G.m][5];
    memset(G.eq, 0, NEQ);
    ui_pic(PIC_PORT);
    for (;;) {
        P(L(" EQUIPMENT      points left: ", " AUSRÜSTUNG     Punkte übrig: ")); N(money - cost());
        ui_at(0, 10, 40, lb, C_CYAN, 1);
        for (i = 0; i < NEQ; ++i) {
            P("~"); N(i + 1); A("~ "); A(ename[i]);
            ui_at(0, 12 + i, 31, lb, G.eq[i] ? C_WHITE : C_GREY, 0);
            P(""); if (eprice[i] < 10) A(" "); N(eprice[i]); A("  "); N(G.eq[i]); A("/"); N(emax[i]);
            ui_at(31, 12 + i, 9, lb, G.eq[i] ? C_WHITE : C_GREY, 0);
        }
        ui_at(0, 22, 40, L("Press a number to add one. After the", "Eine Zahl nimmt eins dazu. Nach dem"), C_DGREY, 0);
        ui_at(0, 23, 40, L("last one, it starts again at zero.", "letzten geht es wieder bei null los."), C_DGREY, 0);
        ui_at(0, 24, 40, L("~D~ staff's advice   ~RETURN~ leave port", "~D~ Rat des Stabs    ~RETURN~ auslaufen"), C_LGREY, 0);
        k = ui_key();
        if (k == 'd') { memcpy(G.eq, estaff[G.m], NEQ); opts(); }
        if (k >= '1' && k <= '9') {
            i = k - '1';
            if (G.eq[i] < emax[i] && cost() + eprice[i] <= money) ++G.eq[i]; else G.eq[i] = 0;
            opts();
        }
        if (k == K_RETURN) {
            if (G.eq[E_SQUAD]) return;
            ui_at(0, 24, 40, L("A carrier needs jets! Take a squadron.", "Ein Träger braucht Jets! Nimm Staffeln."), C_LRED, 0);
            ui_sfx(SFX_BAD); ui_wait(60);
        }
    }
}
static void depart(void)
{
    static u8 n;
    scene(PIC_LAUNCH, L("THE GROUP LEAVES PORT", "DIE GRUPPE LÄUFT AUS"), C_WHITE);
    ui_sfx(SFX_JET);
    n = 1 + G.dest + G.cruis + G.eq[E_SUPPLY] + G.eq[E_SUB] + G.tankers;
    P(""); N(n); A(L(" ships and ", " Schiffe und ")); N(G.jets); A(L(" jets are under your command.", " Jets hören auf dein Kommando.")); lbline(C_LGREY);
    ui_putc('\n');
    line(L("You choose the route. You decide when to show yourself, when to hide and when to fire.",
           "Du wählst die Route. Du entscheidest, wann du dich zeigst, wann du dich versteckst und wann du schießt."), C_LGREY);
    ui_putc('\n');
    line(L("The clock stops when something happens.", "Die Uhr hält an, wenn etwas passiert."), C_CYAN);
    anykey();
}
static void debrief(void)
{
    static int s;
    s = finalscore();
    if (over == O_WIN) { ui_sfx(SFX_GOOD); scene(PIC_WIN, L("MISSION COMPLETE", "AUFTRAG ERFÜLLT"), C_LGREEN); }
    else { ui_sfx(SFX_BAD); scene(over == O_SUNK || over == O_LANDED ? PIC_LOSE : PIC_BRIDGE, L("MISSION FAILED", "AUFTRAG GESCHEITERT"), C_LRED); }
    switch (over) {
    case O_WIN: line(G.m == 0 ? L("The tankers are safe in port.", "Die Tanker sind sicher im Hafen.") : G.m == 1 ? L("The base is gone and you are home.", "Die Basis ist weg und du bist daheim.") : L("Sandar is free. The people dance on the beach.", "Sandar ist frei. Die Menschen tanzen am Strand."), C_LGREY); break;
    case O_SUNK: line(L("Your carrier sinks. The sea is quiet.", "Dein Träger sinkt. Das Meer ist still."), C_LGREY); break;
    case O_TIME: line(L("The time is over. You came too late.", "Die Zeit ist um. Du kamst zu spät."), C_LGREY); break;
    case O_TANKERS: line(L("Too many tankers are lost.", "Zu viele Tanker sind verloren."), C_LGREY); break;
    case O_FIRED: line(L("You killed civilians twice. HQ takes your command away.", "Du hast zweimal Zivilisten getötet. HQ nimmt dir das Kommando."), C_LGREY); break;
    case O_LANDED: line(L("The enemy lands on Sandar.", "Der Feind landet auf Sandar."), C_LGREY); break;
    }
    ui_putc('\n');
    count(L("Enemies destroyed", "Feinde zerstört"), G.kills);
    count(L("Jets lost", "Jets verloren"), G.lostjets);
    count(L("Ships lost", "Schiffe verloren"), G.lostships + (G.m ? 0 : 4 - G.tankers));
    ui_putc('\n');
    ui_col = C_WHITE;
    ui_print(L("Result: ", "Ergebnis: ")); ui_num(s);
    ui_print(L("   Rank: ", "   Rang: "));
    line(s >= 850 ? L("Fleet Admiral", "Großadmiral") : s >= 700 ? L("Admiral", "Admiral") : s >= 550 ? L("Captain", "Kapitän") : s >= 300 ? L("Lieutenant", "Leutnant") : L("Deck hand", "Matrose"), C_WHITE);
    if (over == O_WIN && (unsigned int)s > best[G.m]) {
        best[G.m] = s;
        line(L("This is your best result!", "Das ist dein bestes Ergebnis!"), C_LGREEN);
        ui_save("tf64.top", best, sizeof best);
    }
    anykey();
}

int main(void)
{
    ui_init();
    if (!ui_load("tf64.top", best, sizeof best)) memset(best, 0, sizeof best);
    for (;;) {
        ui_title();
        ui_seed();
        G.m = choosemission();
        equip();
        begin();
        depart();
        if (!ui_loadmap(G.m + 1)) { ui_pic(PIC_BRIDGE); line(L("The disk does not work.", "Die Diskette geht nicht."), C_LRED); anykey(); continue; }
        chooseroute();
        scened = 0;
        tell(L("You have the command.", "Du hast das Kommando."), C_WHITE);
        play();
        debrief();
        ui_sea(0);
    }
    return 0;
}
#endif
