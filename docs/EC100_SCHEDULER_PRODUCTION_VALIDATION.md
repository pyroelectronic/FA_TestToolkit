# EC100 V0.4.0 · Scheduler Production auf dem AI7020-8 · 17.12.2026

**SM3 hält die QSPI-DMA-Leistung.** Bei acht leeren Slots lag SM3
maximal bei **1.062,24 µs** (+0,11 %). Das höchste Task-Intervall stieg von
3.904 auf **3.955 µs** (+1,31 %). Es war schon bei der ersten OP-Abfrage sichtbar.
Im getesteten Betrieb trat keine funktionale Regression auf. Ohne Rohdatenstreams
blieb der neue Scheduler-Pfad für Folgetransaktionen ungeprüft.

## Wann steigt das Task-Maximum?

Die Intervallspalten zeigen `F100:07 / :08` in µs (letztes Intervall / Maximum seit
Initialisierung). Beim Aufbau wurde nur `:08` gelesen. Die Spalten vor und
nach dem Fenster stammen aus der Anwendung, die übrigen aus separaten
CoE-Uploads. Die Einzelwerte eines Paares sind zeitversetzt.

| Slots | PREOP davor | Aufbau | OP früh | Vor Fenster | Fenster Anfang / spät | Nach Fenster | PREOP danach | Uptime vor → nach (ms) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 0 | 611 / 2089 | – / 2089 | 906 / 2089 | 660 / 2089 | 1113 / 2089 · 1111 / 2089 | 1234 / 2089 | 611 / 2089 | 448.776 → 478.724 |
| 1 | 610 / 2089 | – / 2089 | 999 / 2089 | 1224 / 2089 | 1218 / 2089 · 1311 / 2089 | 1225 / 2089 | 612 / 2089 | 479.180 → 514.041 |
| 4 | 610 / 2089 | – / 2089 | 1344 / 2858 | 1566 / 2858 | 1561 / 2858 · 1560 / 2858 | 1567 / 2858 | 599 / 2858 | 514.493 → 560.166 |
| 8 A | 610 / 2858 | – / 2858 | 573 / 3953 | 574 / 3953 | 657 / 3953 · 2099 / 3953 | 2010 / 3953 | 696 / 3953 | 560.589 → 617.635 |
| 8 B | 610 / 3953 | – / 3953 | 1871 / 3955 | 2011 / 3955 | 2009 / 3955 · 2014 / 3955 | 2014 / 3955 | 614 / 3955 | 618.059 → 667.995 |

- Bereits vor dem Standardlauf standen 2.089 µs an (DMA vor dem Standardlauf
  1.633 µs). Im Standardlauf änderte sich `:07 / :08` von 611 / 2089 auf
  698 / 2089. Bei 0 und 1 Slot blieb dieser ältere Spitzenwert bestehen.
  Für diese beiden Konfigurationen ist kein eigenes Maximum bestimmbar.
- **Bei 4, 8 A und 8 B** entstand ein neuer Höchstwert zwischen der
  PREOP-Abfrage beim PDO-Aufbau und der ersten OP-Abfrage. Diese endete
  135, 130 bzw. 131 ms nach der ersten OP-Anzeige der CLI, bereits
  10,48 / 13,30 / 13,39 s vor Fensterbeginn und vor der SSC-Aktivierung.
  Der genaue OP-Eintritt bleibt offen. CoE-Verkehr, Zustandswechsel,
  erste PDO-Kopie und die erste Abfrage selbst lassen sich als Ursachen
  noch nicht trennen.
- Von der IgH-Domainmeldung bis WKC 3/3 vergingen 1,02 / 2,84 / 6,60 /
  8,62 / 1,50 s. Wie im DMA-Test war der zweite Acht-Slot-Anlauf
  deutlich kürzer. Trotzdem stieg das Maximum bei 8 B nochmals um 2 µs.
- Bis zur Rückkehr in PREOP gab es in keinem Lauf einen weiteren Anstieg von `:08`.
  Kleinere Spitzen während der Messfenster bleiben verdeckt. Die Uptime
  `F100:02` stieg über die gesamte Reihe von 368.790 auf 679.515 ms.
  Die letzten OP-Stichproben von `:07` bei acht Slots lagen bei 2.010 und
  2.014 µs (zuvor 1.985 und 563 µs). Daraus lässt sich keine mittlere
  Schleifenfrequenz ableiten.

## Vergleich mit der [QSPI-DMA-Referenz](EC100_PDI_DMA_VALIDATION.md)

Maxima in µs, jeweils letzter Messwert von `1C33:06` (SM3/PDI),
`1C32:06` (SM2) und `F100:08`. Das Zurücksetzen der SSC-Messung lässt
`F100:08` bestehen.

| Slots | SM3 B | SM3 Referenz → neu | Δ SM3 | SM2 Referenz → neu | Δ SM2 | F100:08 nachher Referenz → neu | Δ Maximum |
|---|---:|---:|---:|---:|---:|---:|---:|
| 0 | 212 | 159,60 → 160,00 | +0,40 | 106,32 → 111,44 | +5,12 | 1.804 → 2.089 | +285 |
| 1 | 468 | 273,84 → 274,16 | +0,32 | 106,48 → 111,28 | +4,80 | 2.000 → 2.089 | +89 |
| 4 | 1.236 | 611,12 → 611,28 | +0,16 | 106,40 → 111,28 | +4,88 | 2.813 → 2.858 | +45 |
| 8 A | 2.260 | 1.060,72 → 1.061,84 | +1,12 | 106,56 → 112,16 | +5,60 | 3.899 → 3.953 | +54 |
| 8 B | 2.260 | 1.061,12 → 1.062,24 | +1,12 | 106,48 → 111,36 | +4,88 | 3.904 → 3.955 | +51 |

Die beiden Acht-Slot-Werte für SM3 liegen wieder 0,40 µs auseinander.
Bis 1.500 µs bleiben 437,76 µs. SM2 liegt durchgängig 4,80–5,60 µs höher.
Bei rechnerisch 2.000 µs blieben nach den separat gemessenen Maxima
825,60 µs gegenüber 832,32 µs. Die Maxima können aus verschiedenen Zyklen
stammen. Für die PCM-Zulassung ist der Task-Abstand separat zu bewerten.

## Zyklus und Datenintegrität

Alle fünf Läufe erreichten **OP und WKC 3/3**. Wie zuvor waren 7.180
OP-Zyklen gültig, diesmal bei 8.214 Gesamtzyklen einschließlich Anlauf
und CoE-Kontrollen. Keine ausgefallene Periode, kein WKC-Fehler nach dem
Anlauf, kein OP-Verlust, Linkwechsel oder API-Fehler. Updates zählen
Sequenzwechsel. Die Intervalle beziehen sich auf das Aufwachen des Gateways.

| Slots | Gesamt / gültig in OP | Intervall min / Ø / max µs | Max. Jitter Referenz → neu µs | Updates P1 / P2 / lokal |
|---|---:|---:|---:|---:|
| 0 | 1.210 / 1.158 | 19.700,2 / 20.000,0 / 20.299,7 | 351,4 → 299,8 | 1.148 / 1.150 / 1.157 |
| 1 | 1.369 / 1.226 | 19.940,2 / 20.000,0 / 20.059,8 | 79,5 → 59,9 | 1.217 / 1.218 / 1.225 |
| 4 | 1.753 / 1.422 | 19.846,6 / 20.000,0 / 20.153,3 | 101,4 → 153,4 | 1.409 / 1.409 / 1.421 |
| 8 A | 2.118 / 1.686 | 19.117,7 / 20.002,8 / 25.552,7 | 96,8 → 5.552,7 | 1.671 / 1.670 / 1.685 |
| 8 B | 1.764 / 1.688 | 19.916,9 / 20.000,0 / 20.083,1 | 153,5 → 83,1 | 1.672 / 1.673 / 1.687 |

- **8 A** zeigte bis Sekunde 33 maximal 961,2 µs Jitter. Bei den
  Abschlusskontrollen nach dem Messfenster (Sekunde 33–34) lag ein
  Sendeintervall mit 25.609,1 µs außerhalb von ±10 %. Das Toolkit
  verschob den nächsten Sendetermin insgesamt dreimal. Bei 8 B trat
  kein solcher Ausreißer auf. Das Task-Maximum stand jeweils vorher fest.
- P1/P2 jeweils Qualität `0x0FF`, Maske `0x3FFF`, Local I/O `0x07`,
  keine veralteten Werte nach Erstaktualisierung. Ende 8 B lagen die
  Rohwerte bei 2.933 / 3.264 und CH1 bei 63.193 µV (Alter 5 / 12 / 6 ms).
- Beide 2.264-Byte-Abbilder bestätigten vier Nullbytes LWR und eine
  SM3-FMMU mit zwei LRD (1.486 B ab Byte 4, 774 B ab Byte 1.490).
  Die letzten sechs Bytes von Slot 4 liegen im zweiten LRD. Alle
  **3.372** Prüfungen (zuvor 3.370) bestätigten den Empfang der acht
  lokal markierten 192-Byte-Payloads bis Byte **2.263**. Beide CLI-Abbilder
  zeigten gültige leere Header und Null-Payloads. Aktive Daten über die
  Grenze wurden nicht geprüft.

## Fehler und Diagnose

- Vor der Reihe meldete das Journal um 15:27 Uhr einen Linkabbruch und
  erneuten Scan. Beim Start des Standardlaufs um 15:33:42 Uhr meldete
  IgH vor OP gesammelt **73 Datagramm-Timeouts** (zuvor 1). Der genaue
  Entstehungszeitpunkt ist offen. Im Standardlauf waren 248 von 300 Zyklen
  in OP gültig, bei 43,9 µs maximalem Jitter und 0 verpassten Perioden.
  In den fünf Vergleichsläufen gab es nur den bekannten Start-Hinweis
  zur fehlenden Applikationszeit ohne DC.
- IgH TX-Fehler 0, Lost Frames konstant 676 (zuvor konstant 372).
  LAN2 ohne Fehler oder Drops. ESC `0x0300–0x0313` vor und nach jedem
  Lauf bytegleich, `0x0309` und `0x030C` je 2, sonst 0 wie zuvor.
  SSC SyncError, missedSM und tooShort 0, abschließend bei SM2 und SM3
  auch `:0B/:0C/:0D/:20` alle 0.
- UART, CRC, Transport- und Capture-Timeouts sowie RX/TX-DMA beider
  Sensorports blieben bei 0. Für QSPI-DMAC 4/5 fehlen direkte CoE-Zähler.
  Die PDI-Zeiten sprechen gegen einen dauerhaften Rückfall.
  `A020:02–05` alle 0, maximale Scandauer / maximales Intervall
  12.063 / 14.343 µs (zuvor 11.688 / 13.208 µs).
- `0x10F3` enthielt vor und nach der Reihe drei bytegleiche Einträge.
  Wie zuvor gab es eine Stromwarnung `0x8053` und zweimal Sensor online `0x8001`.
  `F100:03/04` unverändert 0/0x08, keine Allokationsfehler oder verworfenen
  Diagnosen. Lesen setzte die Anzeige „neu“ zurück, kein ACK oder Löschen.

## Empfehlung für EC100_3

**Zuerst die Initialisierung mit der Diagnose-Firmware untersuchen.**
Die 3.955 µs liegen 1.739 µs über der rechnerischen PCM-Grenze von
2.216 µs beim bisherigen Port-2-Takt. Das interne `maxTaskGapUs` ist
über diese Messung nicht direkt sichtbar. Die Zulassung bleibt offen.

1. In welcher Firmwarephase entsteht der längste Abstand? Zeitstempel
   mit Mapping, AL-Wechsel, erster SM2/SM3-Kopie, CoE, ADC und Interrupts
   abgleichen. Ist der Anstieg bei SM2 reproduzierbar?
2. Welche Spitzen übernimmt `maxTaskGapUs` aus dem Anlauf? Wie oft und
   wie lange überschreitet der stationäre Betrieb 2.216 µs mit und ohne
   begleitende CoE-Zugriffe?
3. Bei einem später separat freigegebenen Streaming-Test klären, wie
   häufig nach einer Antwort sofort eine zulässige Transaktion startet
   und welchen Abstand die beiden Ports damit tatsächlich erreichen.

Die Hardwarefreigabe bleibt beim Entwickler.

## Aufbau und Reproduktion

AI7020-8, Ubuntu 22.04.5 ARM64, Kernel `5.15.148-tegra`, `lan2` unmanaged,
100 Mbit/s Vollduplex, MAC `80:34:28:42:00:db`.
IgH 1.7 `3d929d3f755695ff86db1f764f31b8d562b03292`, unverändertes TestToolkit
V0.3.0 mit identischer Binärdatei wie im Referenzlauf. EC100 an Position 0,
V0.4.0 Production laut Entwickler (122.569 B Flash, 102.987 B RAM,
Kaltstart ohne Debugger). `0x100A = 0.0.1` identifiziert den Build nicht.
QSPI mit 20 MHz und TX/RX-DMA laut Entwickler. Die lokale Firmwarekopie
wurde nicht zur Identifikation des Builds verwendet.

```bash
(
  set -euo pipefail
  out=$(mktemp -d build/scheduler-prod-XXXXXXXX)
  echo "$out"
  build/fa-testtool --cycle-us 20000 --seconds 6 2>&1 | tee "$out/warmup.log"
  i=0
  for n in 0 1 4 8 8; do
    i=$((i + 1))
    stdbuf -oL -eL build/fa-testtool --slots "$n" --cycle-us 20000 --seconds 10 \
      2>&1 | tee "$out/$i-slots-$n.log"
  done
)
```

Der Standardlauf initialisierte Sync von 0/0 auf 1/0x22. Je Messlauf
20.000 µs und 500 µs Guard. Nach 50 gültigen OP-Zyklen und Zuweisungsprüfung
aktivierte das Toolkit beide SSC-Messungen frisch über `0x1C33:08=1`.
Die unabhängigen [IgH- und CoE-Kontrollen](EC100_PDI_DMA_VALIDATION.md#prüfaufbau-und-wiederholung)
umfassten wie zuvor `master`, `slaves`, `domains -v`, ESC-Zähler, SM/FMMU
bei acht Slots, Kerneljournal und Einzel-Uploads von `0x10F3`.

Die Zeilenpufferung diente zur zeitlichen Zuordnung. Die Zusatzkontrollen
lasen `F100:08` nach Ausgabe von `SM2 0x1601`.
Ab Ausgabe von `SM2=4 B` wurde `ethercat slaves -p 0` etwa alle 100 ms
abgefragt. Bei erster OP-Erkennung, ab Ausgabe von `acquisition` und ca.
7,5 s später folgten jeweils `:08`, `:07`, `:02` per `ethercat upload -p 0`
(uint32, uint32, uint64). Zusätzliche SDOs können das Timing beeinflussen.

Lokale Rohdaten in `build/scheduler-prod-eaBwBcR7/`. Die Messwerte stehen in
`*.log`, `*.before`, `*.after`, `*.states` und `*.tasks`, die Gegenprüfungen in
`*.domain`, `*.sm`, `*.fmmu`, `*.kernel`, `initial.*` und `final.*`.

**Abschluss um 15:38:27 MEZ.** IgH idle und inaktiv, LAN2 aktiv, EC100,
EC3A und UR20 in PREOP. Ursprüngliche Zuweisung SM2 `0x1601` und SM3
`0x1A00, 0x1A10, 0x1A11, 0x1A12` sowie Policy `0x820F`
1.000 µs / 500 µs / 8.000.000 bit/s wiederhergestellt. Messung aus,
Sync wie nach dem Standardlauf 1/0x22. Beide Ports unverändert bei
500 kbit/s. Servicezustände, aktive und unbekannte Masken sowie alle acht
Routen null. Ausschließlich 20 ms, keine aktiven Streams, kein Trace-Zugriff.
