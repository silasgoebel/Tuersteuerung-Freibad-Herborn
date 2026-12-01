/*
 * =====================================================================
 *  Türsteuerung barrierefreie Umkleide – Freibad Herborn
 *  Funktionsbeschreibung als C-Pseudocode
 *  Stand: 01.12.2026 (Prüfung, Anmerkungen Bauaufsicht, Not-Entriegelungs-
 *  kreis, Quittierung in der Kabine)
 * =====================================================================
 *
 *  Programmstruktur nach GRAFCET (DIN EN 60848). Die Schrittnummern im
 *  Code sind die des GRAFCET-Plans:
 *    G0  Betriebsarten   (übergeordnet, Zwangssteuerung von G1)
 *          0 Normalbetrieb, 10 Sonderbetrieb, 11 Rückkehr (INITIALSCHRITT),
 *          12 Init G1
 *    G1  Normalbetrieb (ohne Initialschritt, wird von G0 über G1{1} gestartet)
 *          1 FREI, 2 BELEGT, 6 VERLASSEN FLUR,
 *          3 AUSTRITT, 31 TÜR OFFEN, 4 NACHLAUF MELDER, 41 PRÜFE LEER,
 *          5 EINTRITT, 51 TÜR OFFEN, 52 PRÜFE EINTRITT
 *    G2  Aufmerksamkeit  60 inaktiv, 61 überwachen, 62 Voralarm, 63 Alarm
 *    G3  Alarm-Merker    70 kein Alarm, 71 Alarm gespeichert (AL)
 *    G4  Netzwiederkehr  80 Meldung steht an, 81 quittiert
 *
 *  Aufbau der Kabine (Schleuse):
 *    - Tür FLUR   : el.-magn. Schnapper, stromlos offen, Türkontakt,
 *                   schlägt nach AUSSEN auf (DIN 18040-1)
 *    - Tür BECKEN : el.-magn. Schnapper, stromlos offen, Türkontakt,
 *                   schlägt nach AUSSEN auf (DIN 18040-1)
 *    - RFID-Leser INNEN / AUSSEN (Lieferung und Chipverwaltung: ABUS).
 *      Jeder Leser liefert der SPS nur ein IO-Signal (potentialfreier
 *      Kontakt). Die SPS kennt keine Chip-ID. Ausgabe der Chips: Axxteq.
 *    - Taster INNEN "Tür öffnen" (nur Öffnen; Verriegeln erfolgt
 *      automatisch über den Radarmelder, siehe R9)
 *    - Türentriegelungs-Nottaster innen (grün, rastend)   } Teil des fest
 *    - Notruf-Zugschnur innen                             } verdrahteten
 *    - Quittiertaster "Notruf aus" innen                  } Not-Ent-
 *    - Schlüsselschalter außen über der Flurtür           } riegelungs-
 *                                                           kreises (R13)
 *    - Radar-Präsenzmelder innen mit zwei Ausgängen:
 *        Präsenz (RP)  = Person anwesend, auch still sitzend (Atmung)
 *        Bewegung (RB) = grobe Körperbewegung
 *    - Ampel FLUR, Ampel BECKEN, Anzeige INNEN (rot/grün, 4 Zustände)
 *    - Meldeleuchte + Summer innen (Voralarm blinkend, Alarm Dauerlicht)
 *    - Schnittstelle zum Gebäudeleitsystem (GLT)
 *
 *  Radarmelder statt reinem Bewegungsmelder (PIR):
 *    Vorteile:
 *    - Ein PIR-Melder erkennt nur Wärmebewegung. Eine Person, die still im
 *      Rollstuhl sitzt, gilt für ihn als "nicht da". Die Leerprüfung (R4)
 *      würde die Kabine dann fälschlich freigeben, die automatische
 *      Verriegelung (R9) nicht auslösen und der Aufmerksamkeitsalarm in
 *      unverriegelter Kabine (R10) nie starten.
 *    - Ein Radarmelder (z. B. 60 GHz) erkennt auch Mikrobewegungen wie die
 *      Atmung (Präsenz RP) und meldet getrennt grobe Bewegung (RB).
 *    Bewusstlose, noch atmende Person:
 *    - RP bleibt 1 (Atmung), RB wird 0. Die Kabine gilt deshalb nie als
 *      leer, und der Aufmerksamkeitsalarm läuft: 3 min ohne grobe
 *      Bewegung -> Voralarm, 1 min später Alarm und Entriegelung.
 *    - Voraussetzung: Die Schwelle für RB muss deutlich über der Atmung
 *      liegen. Würde die Atmung schon als "Bewegung" gelten, käme nie ein
 *      Alarm. Das ist bei der Auswahl und Inbetriebnahme zu prüfen.
 *    Atemstillstand:
 *    - RP kann abfallen. Damit die Kabine dann nicht als leer gilt und
 *      die Überwachung weiterläuft, merkt sich die Steuerung, dass seit
 *      dem letzten Öffnen einer Tür eine Person erkannt wurde
 *      (PERSON_DRIN). Der Merker wird nur durch Öffnen einer Tür gelöscht.
 *    Anforderungen an den Melder: Erfassungsbereich auf die Kabine
 *    begrenzt (keine Erfassung durch Türen und Wände), Schutzart für
 *    Feuchträume, zwei getrennte Ausgänge RP und RB, einstellbare
 *    Empfindlichkeit für RB.
 *
 *  Grundregeln:
 *    R1  Fluchtweg: Der Taster "Tür öffnen" wirkt in jedem Zustand.
 *        - BELEGT: Flurtür wird sofort entriegelt.
 *        - Während eines Durchgangs zum/vom Becken wird der Tastendruck
 *          gemerkt (TOM) und ausgeführt, sobald die Beckentür geschlossen
 *          und verriegelt ist. Bis dahin ist die Beckentür entriegelt
 *          oder offen und damit selbst ein Ausgang.
 *        - Unabhängig davon und von der SPS entriegeln Nottaster und
 *          Zugschnur beide Türen über den Not-Entriegelungskreis (R13).
 *    R2  Die Beckentür öffnet nur nach IO-Signal des ABUS-Systems. Was
 *        "gültig" heißt (Tagesgültigkeit, Tickettyp, ggf. Anti-Passback),
 *        entscheidet allein ABUS.
 *    R3  Schleusenprinzip: Die Beckentür wird nur entriegelt, wenn die
 *        Flurtür geschlossen und verriegelt ist.
 *    R4  Zutritt von der Beckenseite nur, wenn die Kabine LEER ist:
 *        Flurtür seit T_LEER zu, seit T_LEER keine Präsenz und keine
 *        Person seit dem letzten Türöffnen gemerkt (PERSON_DRIN).
 *    R5  Stromausfall: beide Türen offen (akzeptiert, fail-safe).
 *    R6  Meldungen laufen über die GLT.
 *    R7  NEBENSAISON (GLT-Signal): IO beider Leser wird ignoriert,
 *        Beckentür bleibt zu, Ampel Beckenseite rot. Umkleide vom Flur
 *        aus normal nutzbar, Notfallfunktionen unverändert.
 *    R8  Schlüsselschalter außen über der Flurtür:
 *          Stellung 0 = Normalbetrieb
 *          Stellung 1 = SERVICE (Reinigung, Nacht): beide Türen frei,
 *                       Ampeln rot+grün. Nachts Beckentür mechanisch
 *                       abschließen.
 *          Stellung 2 = Notöffnung über den Not-Entriegelungskreis (R13).
 *    R9  Automatische Verriegelung: In FREI wird die Flurtür verriegelt,
 *        sobald sie geschlossen ist und der Radar eine Person stabil
 *        erkennt (PERS), oder sobald am Innenleser ein Chip gelesen wird.
 *    R10 Aufmerksamkeitsalarm (G2): aktiv in BELEGT sowie in FREI,
 *        VERLASSEN FLUR und RÜCKKEHR (G0 Schritt 11), solange seit dem
 *        letzten Türöffnen eine Person erkannt wurde (PERSON_DRIN).
 *        3 min ohne grobe Bewegung -> Voralarm, 1 min später Alarm.
 *    R11 Alarm-Merker (G3): Ein Alarm (Notruf oder Aufmerksamkeit) bleibt
 *        gespeichert, bis er mit dem Quittiertaster IN DER KABINE
 *        zurückgesetzt wird (vor Ort, wie bei Notrufanlagen nach
 *        DIN VDE 0834). Notentriegelung und Schlüsselschalter verdrängen
 *        ihn nicht. "Netzwiederkehr" (G4) wird an der GLT quittiert.
 *    R12 Rückkehr: Nach Sonderbetrieb und nach dem Einschalten geht es
 *        erst auf FREI, wenn die Beckentür geschlossen ist und die Kabine
 *        leer ist oder die Flurtür einmal geöffnet und wieder geschlossen
 *        wurde (FLUR_BENUTZT). Schritt 11 ist Initialschritt von G0.
 *        In Schritt 11 laufen Aufmerksamkeitsalarm (R10) und die Meldung
 *        "belegt", sobald eine Person erkannt wird.
 *    R13 Fest verdrahteter Not-Entriegelungskreis, unabhängig von der SPS:
 *        - Auslöser (Öffner, Ruhestromprinzip, in Reihe):
 *            Notruf-Zugschnur, Türentriegelungs-Nottaster (rastend),
 *            Schlüsselschalter Stellung 2, GLT-Notentriegelung,
 *            OPTION Überwachungsrelais (Lebenssignal der SPS).
 *        - Diese Kette speist zwei Relais K1 und K2 (zwangsgeführte
 *          Kontakte) in Selbsthaltung. Öffnet ein Auslöser, fallen K1 und
 *          K2 ab. Je ein Schließer von K1 und K2 liegt in Reihe in der
 *          Versorgung der Schnapper: beide Türen werden stromlos und frei.
 *          Zwei Relais, damit ein verschweißter Kontakt die Entriegelung
 *          nicht verhindert.
 *        - Rückstellung nur vor Ort mit dem Quittiertaster in der Kabine
 *          und nur, wenn kein Auslöser mehr anliegt (Nottaster entrastet,
 *          Schlüssel nicht in Stellung 2, GLT-Befehl weg). Nach
 *          Netzwiederkehr zieht die Selbsthaltung über einen
 *          Einschaltwischkontakt selbst an, wenn kein Auslöser anliegt.
 *        - Hilfskontakte der Auslöser und von K1/K2 melden DIREKT an die
 *          GLT (soweit sie noch arbeitet) und parallel an die SPS.
 *          Die SPS überwacht K1 und K2 auf Gleichlauf: Weichen sie
 *          voneinander ab, ist ein Relais defekt (Meldung, Ampel blinkt).
 *        - Jeder Auslöser braucht einen Hilfskontakt. Ohne ihn erkennt die
 *          SPS die Öffnung nur über K1/K2 und nicht, wer ausgelöst hat.
 *
 *  Schnapperversorgung (je Tür):
 *    24 V -> K1 (Schließer) -> K2 (Schließer) -> SPS-Ausgang/Koppelrelais
 *         -> Schnapper
 *    Spule K1/K2: 24 V -> Zugschnur -> Nottaster -> Schlüsselschalter St. 2
 *         -> GLT-Notentriegelung -> [OPTION Überwachungsrelais]
 *         -> (Quittiertaster Kabine || Selbsthaltekontakt K1
 *             || Einschaltwischkontakt) -> K1, K2
 *    Die SPS kann eine Notentriegelung nicht überstimmen.
 * =====================================================================
 */

#include <stdbool.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/*  Parameter (Zeiten in Sekunden)                                    */
/* ------------------------------------------------------------------ */
#define T_FREIGABE         10  /* Schritte 3/5: Beckentür entriegelt       */
#define T_LEER             30  /* LEER: Flur zu + keine Präsenz            */
#define T_NACHLAUF_FT       3  /* PERS zählt erst, wenn Flur so lange zu   */
#define T_AUTOLOCK          5  /* PERS: Präsenz stabil -> verriegeln       */
#define T_ABFALL           10  /* Schritt 4: Melder muss abfallen          */
#define T_PRUEF_EINTRITT   10  /* Schritt 52: ohne Präsenz -> wieder FREI  */
#define T_TUER_OFFEN_MAX   60  /* Tür zu lange offen -> Meldung            */
#define T_VORALARM        180  /* 3 min ohne grobe Bewegung -> Voralarm    */
#define T_ALARM_NACH_VOR   60  /* +1 min -> Alarm                          */
#define T_SERVICE_MAX    3600  /* Service > 60 min -> Hinweis an GLT       */

/* ------------------------------------------------------------------ */
/*  Hardware-Abstraktion                                              */
/* ------------------------------------------------------------------ */
typedef enum { TUER_FLUR, TUER_BECKEN } Tuer;
typedef enum { LESER_INNEN, LESER_AUSSEN } Leser;
typedef enum { SS_NORMAL = 0, SS_SERVICE = 1, SS_OVERRIDE = 2 } Schluessel;

/* Ampel rot/grün – 4 Zustände (dunkel = ohne Strom):
 *   GRUEN = frei, ROT = belegt, ROT_GRUEN = Service,
 *   ROT_BLINK = Alarm / Notentriegelung / Störung                       */
typedef enum { AMPEL_GRUEN, AMPEL_ROT, AMPEL_ROT_GRUEN, AMPEL_ROT_BLINK } AmpelBild;
/* Meldeleuchte innen: AUS, BLINK = Voralarm (mit Summer),
 *   DAUER = Alarm ausgelöst, Bademeister informiert (bis Quittierung)   */
typedef enum { MELDE_AUS, MELDE_BLINK, MELDE_DAUER } MeldeBild;

/* Eingänge ("Flanke" = liefert nur im Zyklus der steigenden Flanke 1) */
extern bool tuer_geschlossen(Tuer t);        /* Türkontakt                  */
extern bool taster_oeffnen(void);            /* Flanke, Taster "Tür öffnen" */
extern bool nottaster_innen(void);           /* Hilfskontakt Nottaster (rastend) */
extern bool notruf_zugschnur(void);          /* Flanke, Hilfskontakt Zugschnur */
extern bool quittiertaster_kabine(void);     /* Flanke, Quittiertaster innen */
extern bool notkreis_k1(void);               /* Rückmeldung K1 angezogen    */
extern bool notkreis_k2(void);               /* Rückmeldung K2 angezogen    */
extern bool radar_praesenz(void);            /* RP: Person anwesend         */
extern bool radar_bewegung(void);            /* RB: grobe Bewegung          */
extern Schluessel schluesselschalter(void);  /* Hilfskontakte St. 1/2       */
extern bool abus_io(Leser l);                /* Flanke am IO-Kontakt        */
extern bool abus_stoerung(void);             /* optionaler Sammelstörkontakt */
extern bool glt_notentriegelung(void);       /* Dauersignal                 */
extern bool glt_quittierung(void);           /* Flanke: Quittierung Leitstand
                                                (nur Netzwiederkehr)        */
extern bool glt_nebensaison(void);           /* Dauersignal                 */

/* Ausgänge */
extern void schnapper(Tuer t, bool verriegeln);  /* true = Strom an = zu   */
extern void ampel_flur(AmpelBild a);
extern void ampel_becken(AmpelBild a);
extern void anzeige_innen(AmpelBild a);
extern void meldeleuchte_innen(MeldeBild m);
extern void summer_innen(bool an);
extern void hinweiston_innen(void);              /* kurzer Ton: abgelehnt   */
extern void abus_freigabe_aussen(bool frei);     /* ZU KLÄREN mit ABUS:
                                                    Freigabeeingang Außenleser,
                                                    damit ein von der SPS
                                                    abgelehnter Chip am Leser
                                                    als abgelehnt erscheint */
extern void watchdog_puls(void);                 /* OPTION Überwachungsrelais
                                                    im Not-Entriegelungskreis */
extern void glt_meldung(uint32_t bitmaske, bool aktiv);

extern uint32_t sekunden(void);                  /* monotone Systemzeit     */

/* ------------------------------------------------------------------ */
/*  Meldungen an die GLT                                              */
/* ------------------------------------------------------------------ */
#define M_BELEGT                  0x0001
#define M_VORALARM                0x0002
#define M_ALARM                   0x0004  /* Alarm gespeichert (AL)        */
#define M_NOTRUF                  0x0008  /* Ursache: Zugschnur            */
#define M_ALARM_AUFMERKSAMKEIT    0x0010  /* Ursache: keine Bewegung       */
#define M_FLURTUER_ZU_LANGE_AUF   0x0020
#define M_BECKENTUER_ZU_LANGE_AUF 0x0040
#define M_TUER_UNBEFUGT_OFFEN     0x0080  /* offen obwohl verriegelt       */
#define M_STOERUNG_LESER          0x0100
#define M_NETZWIEDERKEHR          0x0200
#define M_SERVICE                 0x0400
#define M_SERVICE_LANGE           0x0800
#define M_OVERRIDE                0x1000  /* Schlüsselschalter Stellung 2  */
#define M_NOTENTRIEGELT           0x2000  /* GLT-Notentriegelung           */
#define M_NOTTASTER               0x4000  /* Nottaster gedrückt            */
#define M_NOTKREIS                0x8000  /* Notkreis ausgelöst (K1/K2 ab) */
#define M_STOERUNG_NOTKREIS      0x10000  /* K1 und K2 ungleich: defekt    */

/* ------------------------------------------------------------------ */
/*  Schritte (Nummern = GRAFCET)                                      */
/* ------------------------------------------------------------------ */
typedef enum { S0_NORMAL = 0, S10_SONDER = 10, S11_RUECKKEHR = 11,
               S12_INIT_G1 = 12 } SchrittG0;
typedef enum { G1_KEINER = -1,                     /* G1 zwangsgesteuert leer */
               S1_FREI = 1, S2_BELEGT = 2, S6_VERLASSEN = 6,
               S3_AUSTRITT = 3, S31_AUSTRITT_OFFEN = 31,
               S4_NACHLAUF = 4, S41_PRUEFE_LEER = 41,
               S5_EINTRITT = 5, S51_EINTRITT_OFFEN = 51,
               S52_PRUEFE_EINTRITT = 52 } SchrittG1;
typedef enum { S60_INAKTIV = 60, S61_UEBERWACHEN = 61, S62_VORALARM = 62,
               S63_ALARM = 63 } SchrittG2;
typedef enum { S70_KEIN_ALARM = 70, S71_ALARM = 71 } SchrittG3;
typedef enum { S80_NETZ_MELDUNG = 80, S81_QUITTIERT = 81 } SchrittG4;

static SchrittG0 g0;  static uint32_t t_g0;
static SchrittG1 g1;  static uint32_t t_g1;
static SchrittG2 g2;  static uint32_t t_g2;
static SchrittG3 g3;
static SchrittG4 g4;

static uint32_t seit(uint32_t t) { return sekunden() - t; }

/* ------------------------------------------------------------------ */
/*  Prozessabbild der Eingänge (einmal je Zyklus gelesen)             */
/* ------------------------------------------------------------------ */
typedef struct {
    bool ft_zu, bt_zu;      /* Türkontakte Flur / Becken                 */
    bool to;                /* Flanke Taster "Tür öffnen"                */
    bool nt;                /* Nottaster gedrückt                        */
    bool nr;                /* Flanke Notruf                             */
    bool quit_k;            /* Flanke Quittiertaster Kabine              */
    bool k1, k2;            /* Notkreis-Relais angezogen                 */
    bool rp, rb;            /* Radar Präsenz / Bewegung                  */
    bool io_i, io_a;        /* Flanke ABUS IO innen / außen              */
    bool abus_st;
    Schluessel ss;
    bool glt_ne, glt_q, ns;
} Abbild;
static Abbild E;

static void eingaenge_lesen(void)
{
    E.ft_zu   = tuer_geschlossen(TUER_FLUR);
    E.bt_zu   = tuer_geschlossen(TUER_BECKEN);
    E.to      = taster_oeffnen();
    E.nt      = nottaster_innen();
    E.nr      = notruf_zugschnur();
    E.quit_k  = quittiertaster_kabine();
    E.k1      = notkreis_k1();
    E.k2      = notkreis_k2();
    E.rp      = radar_praesenz();
    E.rb      = radar_bewegung();
    E.io_i    = abus_io(LESER_INNEN);
    E.io_a    = abus_io(LESER_AUSSEN);
    E.abus_st = abus_stoerung();
    E.ss      = schluesselschalter();
    E.glt_ne  = glt_notentriegelung();
    E.glt_q   = glt_quittierung();
    E.ns      = glt_nebensaison();
}

/* ------------------------------------------------------------------ */
/*  Zeitbedingung "t/b" nach GRAFCET: wahr, wenn b seit t s wahr ist  */
/*  (muss in jedem Zyklus aufgerufen werden)                          */
/* ------------------------------------------------------------------ */
typedef struct { bool an; uint32_t seit; } Verz;
static bool verz(Verz *v, bool b, uint32_t t)
{
    if (!b) { v->an = false; return false; }
    if (!v->an) { v->an = true; v->seit = sekunden(); }
    return seit(v->seit) >= t;
}

/* ------------------------------------------------------------------ */
/*  Hilfsvariablen                                                    */
/* ------------------------------------------------------------------ */
static bool LEER;   /* Flur T_LEER zu, T_LEER keine Präsenz, ¬PERSON_DRIN */
static bool PERSON_DRIN; /* Person erkannt seit letztem Türöffnen      */
static bool PERS;   /* Präsenz T_AUTOLOCK stabil, Flur T_NACHLAUF_FT zu  */
static bool NE;     /* Not-Entriegelungskreis ausgelöst (K1 oder K2 ab)  */
static bool NK_STOER; /* K1 und K2 ungleich (Relais defekt)           */
static bool AL;     /* Alarm gespeichert (X71)                           */
static bool SB;     /* Sonderbetrieb angefordert                         */
static bool TOM;    /* Taster während Durchgang gemerkt                  */
static bool IOM;    /* Chip innen in FREI/VERLASSEN gelesen (gemerkt)    */
static bool FLUR_BENUTZT; /* Rückkehr: Flur geöffnet und wieder zu  */
static bool AUFM;   /* Aufmerksamkeitsüberwachung aktiv                  */
static bool RUHE;   /* 180 s/(X61 · ¬RB)                                 */
static bool FT_LANG, BT_LANG, SERVICE_LANG;

static Verz v_leer_ft, v_leer_rp, v_ft_nachlauf, v_pers,
            v_ruhe, v_ft_offen, v_bt_offen, v_service, v_nk;
static bool flur_geoeffnet;

static bool in_durchgang(SchrittG1 s)
{
    return s == S3_AUSTRITT || s == S31_AUSTRITT_OFFEN || s == S4_NACHLAUF
        || s == S41_PRUEFE_LEER || s == S5_EINTRITT
        || s == S51_EINTRITT_OFFEN || s == S52_PRUEFE_EINTRITT;
}

static void hilfsvariablen(void)
{
    /* PERSON_DRIN: gesetzt, wenn bei geschlossenen Türen eine Person
       erkannt wird; gelöscht nur durch Öffnen einer Tür. So gilt die
       Kabine auch dann nicht als leer, wenn ein Bewusstloser nicht mehr
       erkannt wird (Atemstillstand), siehe Kopfkommentar Radar.        */
    if (!E.ft_zu || !E.bt_zu)        PERSON_DRIN = false;
    else if (E.rp)                   PERSON_DRIN = true;

    bool ft_lange_zu = verz(&v_leer_ft, E.ft_zu, T_LEER);
    bool keine_rp    = verz(&v_leer_rp, !E.rp,   T_LEER);
    LEER = ft_lange_zu && keine_rp && !PERSON_DRIN;

    bool ft_nachlauf = verz(&v_ft_nachlauf, E.ft_zu, T_NACHLAUF_FT);
    PERS = verz(&v_pers, E.rp && ft_nachlauf, T_AUTOLOCK);

    /* Not-Entriegelungskreis (R13): ausgelöst, sobald K1 oder K2 abfällt.
       Ungleichstand länger als 1 s = Relais defekt.                    */
    NE       = !E.k1 || !E.k2;
    NK_STOER = verz(&v_nk, E.k1 != E.k2, 1);
    AL = (g3 == S71_ALARM);
    SB = NE || (E.ss == SS_OVERRIDE) || AL || (E.ss == SS_SERVICE);

    /* TOM: gespeichert bei ↑TO im Durchgang, gelöscht in FREI/VERLASSEN */
    if (in_durchgang(g1) && E.to)              TOM = true;
    if (g1 == S1_FREI || g1 == S6_VERLASSEN || g1 == G1_KEINER) TOM = false;

    /* IOM: Chip innen in FREI/VERLASSEN bei geschlossener Flurtür;
       bleibt in BELEGT stehen, sonst gelöscht                         */
    if (g1 == S1_FREI || g1 == S6_VERLASSEN)
        IOM = E.io_i && E.ft_zu && !E.ns;
    else if (g1 != S2_BELEGT)
        IOM = false;

    /* FLUR_BENUTZT: nur in Schritt 11 (Rückkehr) */
    if (g0 != S11_RUECKKEHR) { flur_geoeffnet = false; FLUR_BENUTZT = false; }
    else {
        if (!E.ft_zu) flur_geoeffnet = true;
        FLUR_BENUTZT = flur_geoeffnet && E.ft_zu;
    }

    /* Aufmerksamkeit (R10) */
    AUFM = (g1 == S2_BELEGT)
        || ((g1 == S1_FREI || g1 == S6_VERLASSEN || g0 == S11_RUECKKEHR)
            && PERSON_DRIN);
    RUHE = verz(&v_ruhe, g2 == S61_UEBERWACHEN && !E.rb, T_VORALARM);

    /* Meldezeiten (in jedem Zustand) */
    FT_LANG      = verz(&v_ft_offen, !E.ft_zu, T_TUER_OFFEN_MAX);
    BT_LANG      = verz(&v_bt_offen, !E.bt_zu, T_TUER_OFFEN_MAX);
    SERVICE_LANG = verz(&v_service, E.ss == SS_SERVICE, T_SERVICE_MAX);
}

/* ------------------------------------------------------------------ */
/*  G0 Betriebsarten                                                  */
/* ------------------------------------------------------------------ */
static SchrittG0 evolution_g0(void)
{
    switch (g0) {
    case S0_NORMAL:     if (SB) return S10_SONDER;                  break;
    case S10_SONDER:    if (!SB) return S11_RUECKKEHR;              break;
    case S11_RUECKKEHR:
        if (SB) return S10_SONDER;
        if (E.bt_zu && (LEER || FLUR_BENUTZT)) return S12_INIT_G1;           /* R12 */
        break;
    case S12_INIT_G1:   return S0_NORMAL;                  /* Übergang = 1 */
    }
    return g0;
}

/* ------------------------------------------------------------------ */
/*  G1 Normalbetrieb (nur wirksam, wenn G0 nicht zwangssteuert)       */
/*  Die Übergänge eines Schritts sind gegenseitig ausschließend;      */
/*  die Reihenfolge im Code entspricht der Priorität im GRAFCET.      */
/* ------------------------------------------------------------------ */
static bool hinweis;

static SchrittG1 evolution_g1(void)
{
    switch (g1) {
    case G1_KEINER:
        break;

    case S1_FREI:              /* Flur offen, Becken zu */
        if (PERS || IOM)                          return S2_BELEGT;      /* R9 */
        if (E.io_a && LEER && !E.ns)              return S5_EINTRITT;    /* R4 */
        break;

    case S2_BELEGT:            /* beide zu */
        if (E.to || TOM)                          return S6_VERLASSEN;   /* R1 */
        if ((E.io_i || IOM) && !E.ns)             return S3_AUSTRITT;
        if (E.io_i && E.ns)                       hinweis = true;        /* R7 */
        break;

    case S6_VERLASSEN:         /* Flur offen, Becken zu */
        if (!E.ft_zu)                             return S1_FREI;
        if (IOM)                                  return S2_BELEGT;      /* R9 */
        break;

    /* --- Durchgang zum Becken --- */
    case S3_AUSTRITT:          /* Flur zu, Becken frei */
        if (!E.bt_zu)                             return S31_AUSTRITT_OFFEN;
        if (seit(t_g1) >= T_FREIGABE)             return S2_BELEGT;
        break;
    case S31_AUSTRITT_OFFEN:   /* Flur zu, Becken frei */
        if (E.bt_zu)                              return S4_NACHLAUF;
        break;
    case S4_NACHLAUF:          /* beide zu: warten, bis Melder abfällt */
        if (TOM)                                  return S2_BELEGT;
        if (!E.rp)                                return S41_PRUEFE_LEER;
        if (seit(t_g1) >= T_ABFALL)               return S2_BELEGT; /* bleibt
                                                     präsent: Person drin */
        break;
    case S41_PRUEFE_LEER:      /* beide zu */
        if (TOM || E.rp)                          return S2_BELEGT;
        if (seit(t_g1) >= T_LEER)                 return S1_FREI;
        break;

    /* --- Durchgang vom Becken --- */
    case S5_EINTRITT:          /* Flur zu, Becken frei */
        if (!E.bt_zu)                             return S51_EINTRITT_OFFEN;
        if (seit(t_g1) >= T_FREIGABE)             return S1_FREI;
        break;
    case S51_EINTRITT_OFFEN:   /* Flur zu, Becken frei */
        if (E.bt_zu)                              return S52_PRUEFE_EINTRITT;
        break;
    case S52_PRUEFE_EINTRITT:  /* beide zu */
        if (TOM || E.rp)                          return S2_BELEGT;
        if (seit(t_g1) >= T_PRUEF_EINTRITT)       return S1_FREI;
        break;
    }
    return g1;
}

/* ------------------------------------------------------------------ */
/*  G2 Aufmerksamkeit                                                 */
/* ------------------------------------------------------------------ */
static SchrittG2 evolution_g2(void)
{
    switch (g2) {
    case S60_INAKTIV:     if (AUFM) return S61_UEBERWACHEN;          break;
    case S61_UEBERWACHEN:
        if (!AUFM) return S60_INAKTIV;
        if (RUHE)  return S62_VORALARM;
        break;
    case S62_VORALARM:
        if (!AUFM)  return S60_INAKTIV;
        if (E.rb)   return S61_UEBERWACHEN;
        if (seit(t_g2) >= T_ALARM_NACH_VOR) return S63_ALARM;
        break;
    case S63_ALARM:       if (!AUFM) return S60_INAKTIV;              break;
    }
    return g2;
}

/* ------------------------------------------------------------------ */
/*  G3 Alarm-Merker, G4 Netzwiederkehr                                */
/* ------------------------------------------------------------------ */
static bool ursache_notruf, ursache_aufm;

static SchrittG3 evolution_g3(void)
{
    /* Ursachen werden in jedem Zustand gespeichert (R11) */
    if (E.nr)              ursache_notruf = true;
    if (g2 == S63_ALARM)   ursache_aufm   = true;

    switch (g3) {
    case S70_KEIN_ALARM: if (E.nr || g2 == S63_ALARM) return S71_ALARM; break;
    case S71_ALARM:
        if (E.quit_k) { ursache_notruf = ursache_aufm = false;   /* R11 */
                       return S70_KEIN_ALARM; }
        break;
    }
    return g3;
}

static SchrittG4 evolution_g4(void)
{
    if (g4 == S80_NETZ_MELDUNG && E.glt_q) return S81_QUITTIERT;
    return g4;
}

/* ------------------------------------------------------------------ */
/*  Ausgänge (kontinuierliche Zuweisungen aus der Situation)          */
/* ------------------------------------------------------------------ */
static uint32_t meldungen;
static void setze(uint32_t m, bool aktiv)
{
    if (aktiv != ((meldungen & m) != 0)) {
        if (aktiv) meldungen |= m; else meldungen &= ~m;
        glt_meldung(m, aktiv);
    }
}

static void ausgaenge(void)
{
    /* Y1 Flurtür verriegeln, Y2 Beckentür verriegeln */
    bool Y1 = g1 == S2_BELEGT || g1 == S3_AUSTRITT || g1 == S31_AUSTRITT_OFFEN
           || g1 == S4_NACHLAUF || g1 == S41_PRUEFE_LEER || g1 == S5_EINTRITT
           || g1 == S51_EINTRITT_OFFEN || g1 == S52_PRUEFE_EINTRITT;
    bool Y2 = g1 == S1_FREI || g1 == S2_BELEGT || g1 == S6_VERLASSEN
           || g1 == S4_NACHLAUF || g1 == S41_PRUEFE_LEER
           || g1 == S52_PRUEFE_EINTRITT
           || (g0 == S11_RUECKKEHR && E.bt_zu);       /* R12 */
    schnapper(TUER_FLUR,   Y1);
    schnapper(TUER_BECKEN, Y2);

    /* Meldungen */
    bool unbefugt = (Y1 && !E.ft_zu) || (Y2 && !E.bt_zu);
    bool normal   = (g0 == S0_NORMAL || g0 == S12_INIT_G1);
    setze(M_BELEGT,               (normal && !(g1 == S1_FREI && LEER))
                                || (g0 == S11_RUECKKEHR && PERSON_DRIN));
    setze(M_VORALARM,              g2 == S62_VORALARM);
    setze(M_ALARM,                 g3 == S71_ALARM);
    setze(M_NOTRUF,                ursache_notruf);
    setze(M_ALARM_AUFMERKSAMKEIT,  ursache_aufm);
    setze(M_FLURTUER_ZU_LANGE_AUF, FT_LANG);              /* jeder Zustand */
    setze(M_BECKENTUER_ZU_LANGE_AUF, BT_LANG);
    setze(M_TUER_UNBEFUGT_OFFEN,   unbefugt);
    setze(M_STOERUNG_LESER,        E.abus_st);
    setze(M_NETZWIEDERKEHR,        g4 == S80_NETZ_MELDUNG);
    setze(M_SERVICE,               E.ss == SS_SERVICE);   /* erlischt mit St. 1 */
    setze(M_SERVICE_LANGE,         SERVICE_LANG);
    setze(M_OVERRIDE,              E.ss == SS_OVERRIDE);
    setze(M_NOTENTRIEGELT,         E.glt_ne);
    setze(M_NOTTASTER,             E.nt);
    setze(M_NOTKREIS,              NE);
    setze(M_STOERUNG_NOTKREIS,     NK_STOER);

    /* Ampeln */
    bool sonder_blink = (g0 == S10_SONDER)
                     && (NE || E.ss == SS_OVERRIDE || AL);
    bool service      = (g0 == S10_SONDER) && !sonder_blink;
    bool stoerung     = E.abus_st || unbefugt || NK_STOER;
    AmpelBild a;
    if (sonder_blink || AL || stoerung) a = AMPEL_ROT_BLINK;
    else if (service)                   a = AMPEL_ROT_GRUEN;
    else if (g1 == S1_FREI && LEER)     a = AMPEL_GRUEN;
    else                                a = AMPEL_ROT;
    ampel_flur(a);
    ampel_becken((E.ns && a != AMPEL_ROT_BLINK) ? AMPEL_ROT : a);   /* R7 */

    if (a == AMPEL_ROT_BLINK || a == AMPEL_ROT_GRUEN) anzeige_innen(a);
    else anzeige_innen(Y1 ? AMPEL_ROT : AMPEL_GRUEN);

    /* Außenleser nur freigeben, wenn ein Zutritt möglich ist (ABUS klären) */
    abus_freigabe_aussen(g0 == S0_NORMAL && g1 == S1_FREI && LEER && !E.ns);

    /* Meldeleuchte + Summer innen */
    if (AL)                       { meldeleuchte_innen(MELDE_DAUER); summer_innen(false); }
    else if (g2 == S62_VORALARM)  { meldeleuchte_innen(MELDE_BLINK); summer_innen(true);  }
    else                          { meldeleuchte_innen(MELDE_AUS);   summer_innen(false); }

    if (hinweis) { hinweiston_innen(); hinweis = false; }

    watchdog_puls();                                  /* OPTION */
}

/* ------------------------------------------------------------------ */
/*  Initialsituation (Einschalten / Netzwiederkehr):                  */
/*  X11 (G0), G1 leer, X60, X70, X80                                  */
/* ------------------------------------------------------------------ */
void init(void)
{
    uint32_t jetzt = sekunden();
    g0 = S11_RUECKKEHR;    t_g0 = jetzt;   /* Initialschritt G0 (R12)  */
    g1 = G1_KEINER;        t_g1 = jetzt;   /* G1 leer bis G1{1}        */
    g2 = S60_INAKTIV;      t_g2 = jetzt;
    g3 = S70_KEIN_ALARM;
    g4 = S80_NETZ_MELDUNG;                 /* Meldung Netzwiederkehr */
    TOM = IOM = PERSON_DRIN = false;
    meldungen = 0;
}

/* ------------------------------------------------------------------ */
/*  Zyklus: Abbild lesen, alle GRAFCETs synchron weiterschalten,      */
/*  Zwangssteuerung G0 -> G1 anwenden, Ausgänge zuweisen              */
/* ------------------------------------------------------------------ */
void zyklus(void)
{
    eingaenge_lesen();
    hilfsvariablen();

    SchrittG0 n0 = evolution_g0();
    SchrittG1 n1 = evolution_g1();
    SchrittG2 n2 = evolution_g2();
    SchrittG3 n3 = evolution_g3();
    SchrittG4 n4 = evolution_g4();

    /* Zwangssteuerung hat Vorrang vor der Evolution von G1 */
    if (n0 == S10_SONDER || n0 == S11_RUECKKEHR) n1 = G1_KEINER;  /* G1{}  */
    else if (n0 == S12_INIT_G1)                   n1 = S1_FREI;    /* G1{1} */

    if (n0 != g0) { g0 = n0; t_g0 = sekunden(); }
    if (n1 != g1) { g1 = n1; t_g1 = sekunden(); }
    if (n2 != g2) { g2 = n2; t_g2 = sekunden(); }
    g3 = n3;
    g4 = n4;

    ausgaenge();
}

/*
 * =====================================================================
 *  Ablauf Badegast (Flussdiagramm -> Schritte)
 * ---------------------------------------------------------------------
 *  0. Einschalten: Rückkehr (11), Beckentür zu, Kabine leer -> 12 -> 0,
 *     G1 startet in Schritt 1 FREI
 *  1. Ticket, Chip-Ausgabe (Axxteq), Chipverwaltung ABUS   (außerhalb)
 *  2. Ampel grün, Gast betritt Kabine, Flurtür zu, Radar erkennt
 *     Person -> Flurtür verriegelt automatisch              1 -> 2
 *     (oder sofort, wenn der Chip innen gelesen wird)
 *  3. Chip innen -> Beckentür 10 s frei                     2 -> 3
 *  4. Gast geht hinaus, Tür zu, Melder fällt ab,
 *     30 s leer -> Flurtür frei, Ampel grün                 31 -> 4 -> 41 -> 1
 *  5. Rückkehr: Chip außen, Kabine LEER -> Flur zu,
 *     Beckentür 10 s frei                                   1 -> 5
 *  6. Gast tritt ein, Tür zu, Radar erkennt ihn             51 -> 52 -> 2
 *     (bleibt der Melder 10 s ruhig: niemand kam -> FREI)   52 -> 1
 *  7. "Besuch beenden?" nein: Chip innen -> weiter bei 3
 *                       ja:   Taster -> Flurtür offen       2 -> 6
 *                             Gast geht hinaus              6 -> 1
 *                             (Ampel grün erst bei LEER)
 * =====================================================================
 */
