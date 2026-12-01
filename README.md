# Türsteuerung barrierefreie Umkleide – Freibad Herborn

Funktionsbeschreibung der Türsteuerung für die barrierefreie Umkleidekabine im Freibad Herborn. Die Kabine arbeitet als **Schleuse** zwischen dem Flur (Eingangshalle) und dem Beckenbereich: Gäste mit gültigem RFID-Chip gelangen durch sie barrierefrei ins Bad, ohne dass die Zugangskontrolle umgangen werden kann.

Stand: 01.12.2026

## Inhalt des Repositorys

| Datei | Inhalt |
|---|---|
| `src/tuersteuerung_umkleide.c` | Funktionsbeschreibung als C-Pseudocode, gegliedert nach GRAFCET (gleiche Schrittnummern) |
| `doc/grafcet.html` | GRAFCET nach DIN EN 60848 mit Übergangstabelle, Variablenliste, Zuweisungen und Schaltbild der fest verdrahteten Entriegelung |
| `doc/flussdiagramm.png` | Ursprüngliches Ablaufschema (Flussdiagramm) des Gastbesuchs |
| `tools/` | (optional) Python-Skripte, die die GRAFCET-Seite erzeugen |

Das Zustandsdiagramm (UML) liegt als Whiteboard vor und ist hier nicht enthalten. Bei Bedarf als PDF oder Bild exportieren und unter `doc/` ablegen.

Der Pseudocode ist eine **Spezifikation**, kein lauffähiges Programm. Alle Hardwarezugriffe sind als `extern`-Funktionen deklariert und müssen bei der Umsetzung auf der Zielsteuerung (SPS) durch echte Ein- und Ausgänge ersetzt werden. Syntaxprüfung:

```sh
gcc -std=c99 -Wall -Wextra -fsyntax-only src/tuersteuerung_umkleide.c
```

## Aufbau der Kabine

- **Flurtür** und **Beckentür**: elektromagnetische Schnapper nach dem Ruhestromprinzip (stromlos offen), je ein Türkontakt, beide Türen schlagen nach außen auf (DIN 18040-1)
- **RFID-Leser** innen und außen (ABUS). Die Steuerung erhält je Leser nur ein IO-Signal über einen potentialfreien Kontakt, die Chip-Prüfung liegt bei ABUS. Die Chips gibt das Kassensystem (Axxteq) aus.
- **Radar-Präsenzmelder** mit zwei Ausgängen: Präsenz (auch still sitzende Person, Atmung) und grobe Bewegung
- **Taster „Tür öffnen“** innen (Verriegeln erfolgt automatisch)
- **Notruf-Zugschnur**, **Türentriegelungs-Nottaster** und **Quittiertaster** innen
- **Zweistufiger Schlüsselschalter** außen über der Flurtür: 0 Normalbetrieb, 1 Service, 2 Notöffnung
- **Ampeln** rot/grün an Flur- und Beckenseite sowie innen, **Meldeleuchte** und **Summer** innen
- Anbindung an das **Gebäudeleitsystem (GLT)**

## Funktionsprinzip

1. Der Gast betritt die Kabine vom Flur. Sobald die Flurtür zu ist und der Radar ihn erkennt, verriegelt sie automatisch.
2. Mit dem Chip am Innenleser wird die Beckentür 10 s freigegeben. Nach dem Austritt prüft die Steuerung, ob die Kabine leer ist, und gibt sie dann wieder frei.
3. Zurück vom Becken öffnet der Chip am Außenleser die Beckentür, aber **nur wenn die Kabine nachweislich leer ist**. So kann niemand über eine wartende Person ohne Ticket ins Bad gelangen.
4. Zum Verlassen drückt der Gast den Taster, und die Flurtür wird entriegelt.

Es sind **nie beide Türen gleichzeitig frei**, außer im Notfall.

## Sicherheitskonzept

- **Ruhestromprinzip:** Bei Stromausfall sind beide Türen offen.
- **Fest verdrahteter Not-Entriegelungskreis**, unabhängig von der SPS:
  - Auslöser: Zugschnur, Nottaster, Schlüsselschalter Stellung 2 und GLT-Notentriegelung, optional ein Überwachungsrelais für das Lebenssignal der SPS. Sie liegen als Öffner im Spulenkreis zweier zwangsgeführter Relais K1/K2 mit Selbsthaltung.
  - Wirkung: Fällt K1 oder K2 ab, sind beide Schnapper stromlos.
  - Rückstellung: nur mit dem Quittiertaster in der Kabine.
  - Meldung: Hilfskontakte melden direkt an die GLT und an die SPS.
- **Aufmerksamkeitsalarm:** 3 min ohne grobe Bewegung lösen einen Voralarm aus (Meldeleuchte blinkt, Summer), 1 min später folgt der Alarm an den Bademeister mit Entriegelung.
- **Alarm-Merker:** Ein Alarm bleibt gespeichert, bis er vor Ort in der Kabine quittiert wird.
- **Radar statt Infrarot-Bewegungsmelder:** Eine still sitzende oder bewusstlose, noch atmende Person wird sicher als anwesend erkannt. Die Kabine gilt dann nie fälschlich als leer. Ein Merker (`PERSON_DRIN`) verhindert das auch bei Atemstillstand.

## Betriebsarten

| Betriebsart | Auslöser | Verhalten |
|---|---|---|
| Normalbetrieb | Schlüssel Stellung 0 | Schleusenbetrieb wie oben |
| Service | Schlüssel Stellung 1 | Beide Türen frei, Ampeln rot + grün (Reinigung, Nacht; nachts Beckentür mechanisch abschließen) |
| Notentriegelung | Not-Entriegelungskreis | Beide Türen frei, Ampeln rot blinkend |
| Alarm | Notruf oder Aufmerksamkeit | Beide Türen frei, Meldeleuchte Dauerlicht |
| Nebensaison | GLT-Signal | Leser gesperrt, Beckentür dauerhaft zu, Kabine nur vom Flur nutzbar |

Nach dem Einschalten und nach jedem Sonderbetrieb startet die Steuerung im Schritt **Rückkehr**. In den Normalbetrieb geht es erst, wenn die Beckentür geschlossen und die Kabine leer ist oder die Flurtür einmal benutzt wurde.

## Struktur nach GRAFCET (DIN EN 60848)

| Teil | Aufgabe | Schritte |
|---|---|---|
| G0 | Betriebsarten (übergeordnet, Zwangssteuerung von G1) | 0 Normal, 10 Sonderbetrieb, **11 Rückkehr (Initialschritt)**, 12 Init G1 |
| G1 | Normalbetrieb | 1 Frei, 2 Belegt, 6 Verlassen Flur, 3/31/4/41 Durchgang zum Becken, 5/51/52 Durchgang vom Becken |
| G2 | Aufmerksamkeit | 60 inaktiv, 61 überwachen, 62 Voralarm, 63 Alarm |
| G3 | Alarm-Merker | 70 kein Alarm, 71 Alarm gespeichert |
| G4 | Netzwiederkehr | 80 Meldung steht an, 81 quittiert |

## Parameter

| Zeit | Wert | Bedeutung |
|---|---|---|
| `T_FREIGABE` | 10 s | Beckentür nach Chip freigegeben |
| `T_LEER` | 30 s | Leerprüfung |
| `T_AUTOLOCK` | 5 s | Stabile Präsenz bis zur automatischen Verriegelung |
| `T_ABFALL` | 10 s | Warten auf Abfall des Melders nach dem Austritt |
| `T_PRUEF_EINTRITT` | 10 s | Prüfung nach dem Eintritt vom Becken |
| `T_VORALARM` / `T_ALARM_NACH_VOR` | 180 s / 60 s | Aufmerksamkeitsalarm |
| `T_TUER_OFFEN_MAX` | 60 s | Meldung „Tür zu lange offen“ |
| `T_SERVICE_MAX` | 3600 s | Hinweis „Service zu lange aktiv“ |

Die Zeiten sind Annahmen und mit dem Betreiber abzustimmen.

## Offene Punkte

- **ABUS:**
  - Freigabeeingang am Außenleser, damit ein von der Steuerung abgelehnter Chip am Leser als abgelehnt erscheint
  - Tagesgültigkeit der Chips
  - Anti-Passback (Außenleser nur für Chips, die vorher innen gelesen wurden)
  - Welche Chips werden angenommen?
  - Liegt das IO als Impuls oder als Dauersignal an?
  - Gibt es einen Störkontakt?
- **Überwachungsrelais** im Not-Entriegelungskreis: Option, Entscheidung offen
- **Selbsthaltung nach Netzwiederkehr:** automatisches Wiederanziehen über Einschaltwischkontakt bestätigen
- **Radarmelder:** Produktauswahl. Schwelle für „Bewegung“ deutlich über der Atmung, Erfassung auf die Kabine begrenzt, Schutzart für Feuchträume
- **Fachplanung:** Gilt die Kabine als Rettungsweg? Gefährdungsbeurteilung der Schutzfunktionen
- **Restrisiko:** Mehrere Personen können mit einem Chip gemeinsam durch die Beckentür (für Begleitpersonen gewollt)
- **Prüfliste** für die Inbetriebnahme aus der Übergangstabelle ableiten
