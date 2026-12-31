/* Missions, units, equipment and prices: all numbers for the balance are here. */
#define MISSIONS 3
#define NU 14                 /* units in one mission */
#define NWP 8                 /* route points */
#define NEQ 9

enum { T_NONE, T_FISH, T_MERCH, T_BOATS, T_DEST, T_SUB, T_BATT, T_BASE, T_AIRF, T_CARR, T_TROOP };

/* symbol, weapon range (cells), missiles, air defence, strength, points */
static const u8 ut[11][6] = {
    { 0, 0, 0, 0, 0, 0 },
    { 0x5B, 0, 0, 0, 1, 0 },
    { 0x5B, 0, 0, 0, 3, 0 },
    { 0x5D, 2, 4, 1, 3, 15 },
    { 0x5B, 4, 6, 4, 5, 30 },
    { 0x5C, 2, 2, 0, 2, 30 },
    { 0x5F, 5, 5, 3, 4, 20 },
    { 0x61, 5, 6, 5, 14, 60 },
    { 0x60, 0, 0, 3, 8, 40 },
    { 0x66, 0, 0, 5, 10, 90 },
    { 0x67, 3, 4, 4, 16, 60 }
};
static const char *const uname[11] = {
    L("unknown", "unbekannt"), L("fishing boat", "Fischerboot"), L("freighter", "Frachter"),
    L("gunboats", "Schnellboote"), L("destroyers", "Zerstörer"), L("submarine", "U-Boot"),
    L("missile battery", "Raketenstellung"), L("missile base", "Raketenbasis"), L("airfield", "Flugplatz"),
    L("enemy carrier", "Feindträger"), L("invasion fleet", "Invasionsflotte")
};

#define F_KNOWN 1             /* on the map from the start */
#define F_ESC 2               /* escort: keeps its course, does not hunt */
#define F_ONCE 4              /* goes from a to b one time */
/* chance %, type, flags, speed, from x,y, to x,y */
static const u8 setup[MISSIONS][NU - 1][8] = {
  { { 100, T_BATT, F_KNOWN, 0, 14,2, 14,2 }, { 100, T_BATT, 0, 0, 20,5, 20,5 }, { 60, T_BATT, 0, 0, 30,2, 30,2 },
    { 100, T_AIRF, F_KNOWN, 0, 24,2, 24,2 },
    { 100, T_BOATS, 0, 70, 13,7, 24,7 }, { 75, T_BOATS, 0, 70, 26,5, 34,8 }, { 45, T_BOATS, 0, 70, 20,8, 20,12 },
    { 100, T_SUB, 0, 35, 14,14, 28,14 }, { 75, T_SUB, 0, 35, 31,14, 35,10 },
    { 100, T_FISH, 0, 15, 8,10, 9,14 }, { 80, T_FISH, 0, 15, 25,7, 31,7 },
    { 80, T_MERCH, 0, 40, 34,13, 8,14 }, { 70, T_MERCH, 0, 40, 36,7, 10,7 } },
  { { 100, T_BASE, F_KNOWN, 0, 33,4, 33,4 }, { 100, T_AIRF, F_KNOWN, 0, 30,3, 30,3 }, { 100, T_BATT, F_KNOWN, 0, 33,6, 33,6 },
    { 55, T_BATT, 0, 0, 23,10, 23,10 },
    { 100, T_DEST, 0, 55, 24,4, 25,9 }, { 85, T_DEST, 0, 55, 28,9, 37,9 }, { 60, T_BOATS, 0, 70, 15,3, 20,5 },
    { 85, T_SUB, 0, 35, 10,11, 19,13 }, { 55, T_SUB, 0, 35, 22,8, 27,7 },
    { 100, T_FISH, 0, 15, 5,12, 12,14 }, { 80, T_FISH, 0, 15, 26,13, 32,11 },
    { 90, T_MERCH, 0, 40, 12,14, 37,14 }, { 70, T_MERCH, 0, 40, 25,3, 13,4 } },
  { { 100, T_TROOP, F_ONCE | F_ESC, 34, 38,8, 8,7 }, { 100, T_DEST, F_ONCE | F_ESC, 34, 37,7, 8,6 },
    { 100, T_CARR, 0, 40, 36,9, 25,8 }, { 100, T_DEST, F_ESC, 40, 35,8, 24,7 },
    { 80, T_DEST, 0, 55, 30,4, 24,7 },
    { 90, T_SUB, 0, 35, 12,9, 21,8 }, { 55, T_SUB, 0, 35, 8,13, 18,14 },
    { 100, T_FISH, 0, 15, 9,10, 11,8 }, { 80, T_FISH, 0, 15, 22,10, 28,9 },
    { 90, T_MERCH, 0, 40, 30,14, 9,14 }, { 70, T_MERCH, 0, 40, 10,1, 27,1 },
    { 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0 } }
};

/* start x,y  goal x,y  time (half hours)  points for equipment  war at the start  storm x,y */
static const u8 mission[MISSIONS][9] = {
    { 2,8, 38,7, 84, 90, 0, 8,13 },
    { 3,12, 3,12, 144, 110, 1, 14,3 },
    { 9,10, 5,6, 144, 130, 1, 26,4 }
};
static const char *const mname[MISSIONS] = {
    L("SAFE PASSAGE", "SICHERES GELEIT"), L("HAMMER", "HAMMER"), L("THE LAST ISLAND", "DIE LETZTE INSEL")
};
static const char *const mlevel[MISSIONS] = {
    L("easy", "leicht"), L("medium", "mittel"), L("hard", "schwer")
};
static const char *const mtext[MISSIONS] = {
    L("Korvia wants to close the strait. Bring four tankers from west to east in 42 hours. "
      "Two or more must arrive. There is no war yet. One wrong shot can start it.",
      "Korvia will die Meerenge sperren. Bring vier Tanker in 42 Stunden von West nach Ost. "
      "Zwei oder mehr müssen ankommen. Noch ist kein Krieg. Ein falscher Schuss kann ihn auslösen."),
    L("Korvia has built a missile base on Skull Rock. Destroy it with your jets and come home in 72 hours. "
      "They do not know that you are coming. A silent ship is hard to find.",
      "Korvia hat auf dem Totenfels eine Raketenbasis gebaut. Zerstöre sie mit deinen Jets und "
      "komm in 72 Stunden zurück. Sie wissen nicht, dass du kommst. Ein stilles Schiff ist schwer zu finden."),
    L("An invasion fleet sails west to the island of Sandar. Sink it before it lands, in about 60 hours. "
      "An enemy carrier hunts you. Find it before it finds you.",
      "Eine Invasionsflotte fährt nach Westen zur Insel Sandar. Versenke sie, bevor sie in etwa 60 Stunden "
      "landet. Ein Feindträger jagt dich. Finde ihn, bevor er dich findet.")
};

/* three plans of the staff for each mission; 0,0 ends a plan */
static const u8 plan[MISSIONS][3][12] = {
  { { 12,7, 28,7, 38,7, 0,0 }, { 9,14, 33,14, 35,8, 38,7, 0,0 }, { 9,14, 20,14, 20,7, 38,7, 0,0 } },
  { { 11,12, 20,9, 22,7, 0,0 }, { 5,5, 14,4, 23,5, 0,0 }, { 20,13, 28,11, 0,0 } },
  { { 14,9, 20,9, 0,0 }, { 12,4, 15,1, 24,1, 0,0 }, { 11,14, 22,14, 30,14, 0,0 } }
};
static const char *const pname[MISSIONS][3] = {
  { L("The strait: short, near their guns", "Die Enge: kurz, nahe der Küste"),
    L("Open sea: long, submarines", "Offene See: lang, U-Boote"),
    L("Between the islands: half and half", "Zwischen den Inseln: halb und halb") },
  { L("The middle: short, patrols", "Die Mitte: kurz, Patrouillen"),
    L("The north: through the storm", "Der Norden: durch den Sturm"),
    L("The south: with the freighters", "Der Süden: bei den Frachtern") },
  { L("Meet them head on", "Direkt auf sie zu"),
    L("The north: attack from the side", "Der Norden: Angriff von der Seite"),
    L("The south: hunt the carrier", "Der Süden: Jagd auf den Träger") }
};

/* equipment */
enum { E_SQUAD, E_AWACS, E_HELO, E_DEST, E_CRUIS, E_SUB, E_SUPPLY, E_MSL, E_JAM };
static const u8 eprice[NEQ] = { 15, 10, 8, 14, 22, 16, 10, 6, 5 };
static const u8 emax[NEQ] = { 4, 2, 3, 3, 2, 1, 1, 5, 3 };
static const u8 estaff[MISSIONS][NEQ] = {
    { 1, 1, 2, 1, 1, 0, 0, 2, 0 }, { 3, 1, 1, 1, 0, 0, 0, 5, 0 }, { 3, 1, 1, 1, 1, 0, 0, 5, 0 }
};
static const char *const ename[NEQ] = {
    L("Squadron, 12 jets", "Staffel, 12 Jets"),
    L("Radar plane: see far", "Radarflugzeug: Weitsicht"),
    L("Helicopters: hunt subs", "Hubschrauber: U-Boot-Jagd"),
    L("Destroyer: 24 SAM, sonar", "Zerstörer: 24 SAM, Sonar"),
    L("Cruiser: 48 SAM", "Kreuzer: 48 SAM"),
    L("Own submarine: scout", "Eigenes U-Boot: Späher"),
    L("Supply ship: fuel, repair", "Versorger: Sprit, Reparatur"),
    L("12 strike missiles", "12 Angriffsraketen"),
    L("Jammers: fewer hits", "Störsender: weniger Treffer")
};
