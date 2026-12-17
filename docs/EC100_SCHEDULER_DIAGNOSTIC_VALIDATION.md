# EC100 V0.4.0 · Scheduler-Diagnose mit task-trace

**Die 20-ms-Messreihe lief in OP mit vollständigem WKC.** Der höchste
Task-Abstand von **3.898 µs** war schon beim ersten OP-Upload von 8 A
sichtbar. Den größten Gateway-Ausreißer gab es erst in 8 B. Die Daten
reichen für eine zeitliche Eingrenzung, die Ursache bleibt offen.
Vor einer Entscheidung über 2 ms zuerst den RAM-Snapshot auswerten.

## Nachgewiesene Ergebnisse

Maxima in µs, je Spalte in der Reihenfolge
[QSPI-DMA](EC100_PDI_DMA_VALIDATION.md) / [Production](EC100_SCHEDULER_PRODUCTION_VALIDATION.md) / Diagnose.
SM3 und SM2 sind die letzten SSC-Ablesungen pro Lauf. `F100:08` gilt seit
Initialisierung und bleibt beim SSC-Reset erhalten.

| Slots | SM3 · 1C33:06 | SM2 · 1C32:06 | F100:08 nachher |
|---|---:|---:|---:|
| 0 | 159,60 / 160,00 / 167,92 | 106,32 / 111,44 / 101,52 | 1.804 / 2.089 / 1.729 |
| 1 | 273,84 / 274,16 / 282,32 | 106,48 / 111,28 / 101,76 | 2.000 / 2.089 / 1.999 |
| 4 | 611,12 / 611,28 / 620,00 | 106,40 / 111,28 / 102,40 | 2.813 / 2.858 / 2.815 |
| 8 A | 1.060,72 / 1.061,84 / 1.069,36 | 106,56 / 112,16 / 102,08 | 3.899 / 3.953 / 3.898 |
| 8 B | 1.061,12 / 1.062,24 / 1.068,80 | 106,48 / 111,36 / 101,52 | 3.904 / 3.955 / 3.898 |

Bei acht Slots liegt das höhere SM3-Maximum 7,12 µs über Production
(+0,67 %) und 8,24 µs über DMA. SM2 liegt 10,08 µs unter Production.
Das Task-Maximum ist 57 bzw. 6 µs niedriger. Diese Differenzen belegen
keine Wirkung der Instrumentierung oder des Streaming-Schedulers.

### Anlauf und Zuordnung zum RAM-Snapshot

`:08` in µs beim PREOP-Aufbau → erste OP-Abfrage → PREOP danach.
`:07` in µs vor dem Lauf, früh in OP, vor dem Fenster, am Anfang und
spät im Fenster, danach und zurück in PREOP. Uptime `:02` in ms vor dem
Lauf, früh in OP, am Fensteranfang, spät und nach dem Lauf. Die Uploads
erfolgten einzeln, die Werte sind keine atomaren Zeitstempel.

| Slots | F100:08 | F100:07 | F100:02 |
|---|---:|---:|---:|
| 0 | 1.729 → 1.729 → 1.729 | 664 / 981 / 1.101 / 1.089 / 576 / 591 / 621 | 103.085 / 108.299 / 116.059 / 123.479 / 133.473 |
| 1 | 1.729 → 1.999 → 1.999 | 624 / 588 / 588 / 1.215 / 1.304 / 1.213 / 628 | 133.897 / 142.335 / 150.755 / 158.155 / 168.970 |
| 4 | 1.999 → 2.815 → 2.815 | 613 / 1.370 / 1.641 / 1.553 / 1.551 / 1.553 / 621 | 169.498 / 184.961 / 195.581 / 202.981 / 215.451 |
| 8 A | 2.815 → 3.898 → 3.898 | 605 / 1.798 / 2.008 / 1.996 / 2.088 / 2.001 / 625 | 215.871 / 237.518 / 250.939 / 258.419 / 273.244 |
| 8 B | 3.898 → 3.898 → 3.898 | 624 / 1.821 / 2.044 / 2.003 / 2.002 / 2.002 / 617 | 273.668 / 288.252 / 301.813 / 309.293 / 324.109 |

Bei 1, 4 und 8 A stieg `:08` zwischen der PREOP-Abfrage nach Zuweisung
und der ersten OP-Abfrage, vor Aktivierung der SSC-Messung.
Danach blieb es in allen fünf Läufen bis zur Rückkehr in PREOP konstant.
Bei 0 und 8 B blieb das alte Maximum erhalten. Insbesondere sind 3.898 µs
kein eigenständig gemessener Spitzenwert für 8 B. Kleinere Spitzen bleiben
verdeckt. Die `:07`-Stichproben erlauben keine mittlere Schleifenfrequenz.

### Einfluss des Masters

Gesamtläufe einschließlich Anlauf und CoE. Zeiten in µs. Jitter ist die
maximale absolute Abweichung vom Sollintervall, Verspätung der Abstand
zum Solltermin nach dem Warten. Die Sendemessung erfolgt direkt nach
`ecrt_master_send` auf dem Host. Hardware-Zeitstempel am Kabel fehlen.
Das SSC-Minimum stammt aus der frischen Messung nach OP.

| Slots | Zyklen / gültig | Zyklus min / Ø / max | Jitter / Verspätung max. | Senden min / max | SSC-Minimum |
|---|---:|---:|---:|---:|---:|
| 0 | 1.215 / 1.162 | 19.864,1 / 20.000,0 / 20.135,9 | 135,9 / 135,9 | 19.877,8 / 20.155,2 | 19.813,04 |
| 1 | 1.367 / 1.224 | 19.381,8 / 20.000,0 / 20.618,2 | 618,2 / 618,3 | 19.402,9 / 20.658,4 | 19.338,76 |
| 4 | 1.749 / 1.422 | 19.817,4 / 20.000,0 / 20.182,6 | 182,6 / 182,6 | 19.804,8 / 20.206,4 | 19.790,24 |
| 8 A | 2.115 / 1.686 | 19.907,9 / 20.000,0 / 20.092,1 | 92,1 / 92,1 | 19.787,5 / 20.156,6 | 19.816,88 |
| 8 B | 1.767 / 1.690 | 19.088,2 / 20.000,7 / 22.114,1 | 2.114,1 / 2.114,1 | 19.121,7 / 22.155,9 | 19.573,16 |

Zeitliche Einordnung in Sekunden ab IgH-Domainmeldung nach Journal
und CLI. Die rechte Seite zeigt die kumulierten Maxima und Sendegrenzen
bis zum ersten vollen Sekundenbericht nach dem frühen Upload.
Polling etwa alle 100 ms. Die Aufnahme kann über die Abfrage hinausreichen.

| Slots | WKC 3/3 / OP erkannt / Ende Upload :08 / Fensterstart (s) | Bericht (s, gerundet) | Jitter / Verspätung µs | Senden min / max µs |
|---|---:|---:|---:|---:|
| 0 | 1,040 / 1,095 / 1,226 / 8,852 | 2 | 0,1 / 0,1 | 19.961,2 / 20.036,8 |
| 1 | 2,840 / 2,961 / 3,082 / 11,327 | 4 | 0,1 / 0,1 | 19.869,0 / 20.158,2 |
| 4 | 6,520 / 6,642 / 6,762 / 17,229 | 7 | 182,6 / 182,6 | 19.804,8 / 20.206,4 |
| 8 A | 8,560 / 8,699 / 8,846 / 22,154 | 9 | 19,6 / 19,6 | 19.953,9 / 20.111,8 |
| 8 B | 1,520 / 1,624 / 1,767 / 15,159 | 2 | 2.114,1 / 2.114,1 | 19.121,7 / 22.155,9 |

- **8 A** erreichte 3.898 µs bereits bei geringem Gateway-Jitter.
  Zwischen dem Aufbau-Upload (18:20:06,028–06,078 MEZ) und der ersten
  OP-Abfrage (18:20:24,946–25,090) lagen weitere CoE-Zugriffe und der
  Wechsel über INIT, PREOP und SAFEOP nach OP. Die CLI erfasste SAFEOP
  auch bei 1 und 4, bei 0 und 8 B blieb der kurze Übergang unbeobachtet.
- **8 B** zeigte schon in der ersten Sekunde vor WKC 3/3 das einzige
  Sendeintervall außerhalb ±10 % (22.155,9 µs). Das Toolkit verschob
  den nächsten Solltermin einmal. Kein höheres Task-Maximum. Bei 1 Slot
  erschien der Jitter von 618,2 µs erst nach der frühen OP-Abfrage.
- Im Production-Lauf 8 A trat der größte Sendeabstand (25.609,1 µs)
  nach dem Messfenster auf. Bei DMA blieben beide Acht-Slot-Läufe
  innerhalb 19.819,5–20.316,7 µs. Ein großer beobachteter Sendeausreißer
  ist damit keine notwendige Voraussetzung für die gemessenen Spitzen.

### Datenintegrität und Fehler

- **7.184 von 8.213 Zyklen** gültig in OP, zuvor jeweils 7.180.
  Kein OP-Verlust, WKC-Fehler nach Anlauf, API-Fehler oder Periodenausfall.
  In den fünf Läufen keine Datagramm-Timeouts, nur der bekannte IgH-Hinweis
  zur fehlenden Applikationszeit ohne DC. SSC-Fehlerzähler und SyncError 0.
- Beide 2.264-Byte-Domains mit LWR 4 B und LRD 1.486 + 774 B bestätigt.
  Alle 3.374 Prüfungen der leeren Payloads einschließlich Slot 4 über die
  Grenze 1.489/1.490 bis Byte 2.263 fehlerfrei. P1/P2 Qualität `0x0FF`,
  Maske `0x3FFF`, Local I/O `0x07`, keine veralteten Werte nach Erstupdate.
- Bereits vor dem Anlauf und unverändert bis zum Ende 907 Lost Frames,
  0 TX-Fehler, LAN2 ein RX-Fehler und keine Drops. ESC `0300–0313`
  bytegleich, `0309=1`, `030C=2`, Rest 0. UART, CRC, Sensor-RX/TX-DMA,
  Transport- und Capture-Timeouts sowie `A020:02–05` 0. Keine direkten
  QSPI-DMA-Fehlerzähler über CoE.
- `F100:03/04` durchgehend 0/0x08. `10F3` vor und nach der Reihe
  unverändert eine Stromwarnung `8053` und zweimal Sensor online `8001`.
  Lesen setzte die Neu-Anzeige zurück. Keine Quittierung oder Löschung.

## Plausible Ursachen und offene Fragen

Wechsel der AL-Zustände, CoE-Verarbeitung einschließlich der Abfragen
selbst und erste Prozessdatenkopien fallen in dasselbe Zeitfenster.
Eine Überlagerung mit PDI, Interrupts oder der Ankunft eines Frames ist
möglich. Die kürzesten beobachteten Sendespannen liegen deutlich über den
gemessenen Kopierzeiten. Das spricht gegen eine einfache Überlast durch
die regelmäßige 20-ms-Folge. Die SSC-Messung beginnt aber erst nach dem
Anlauf. Ohne gemeinsame Zeitbasis ist weder eine Überlappung noch eine
Verursachung durch Gateway oder Firmware nachgewiesen.

**Nächster Schritt für EC100_3.** Im separaten Snapshot die Spitze von
8 A dem AL-Zustand und den laufenden Arbeiten zuordnen. Prüfen, ob
das interne `maxTaskGapUs` die Anlaufspitze übernimmt und wie häufig im
stationären Betrieb 2.216 µs überschritten werden. `F100:08` liegt
1.682 µs über dieser PCM-Grenze und lässt die interne Zulassung offen.

SM3 hat 430,64 µs Reserve zum Ziel von 1.500 µs. Bei 2 ms blieben
rechnerisch 828,56 µs nach den getrennten Acht-Slot-Maxima für SM3 und
SM2, vor übriger Verarbeitung und Jitter. Der Task-Abstand ist separat
zu bewerten. Nach Auswertung zunächst einen eigenen 2-ms-Versuch mit
leeren Slots bewerten. Reale Folgetransaktionen und XYZ, PCM und MAG
an beiden Ports benötigen anschließend eine eigene Streaming-Qualifikation.

## Messbedingungen und Ausgangslage

17.12.2026 auf AI7020-8, Kernel `5.15.148-tegra`, LAN2 100 Mbit/s.
IgH-Modul und CLI 1.7.0 (`3d929d3f`), Bibliothek aus `build/igh-1.7`.
Unverändertes TestToolkit V0.3.0, SHA-256 wie Production (`c41d23b5…1192c`).
Diagnose-Build und Kaltstart ohne Debugger laut Entwickler.

- Vor Messbeginn protokollierte IgH um 18:16 Uhr Linkverlust, 65 und 112
  Datagramm-Timeouts, SII- und Topologiefehler. Nach erneutem Scan um
  18:16:30 waren alle drei Geräte in PREOP. Erstkontrolle um 18:17:21
  mit inaktivem Master, Uptime 54.368 ms, `F100:07/08` 624 / 1.560 µs.
- Standardanlauf 6 s, 248 von 300 Zyklen gültig in OP, WKC 3/3,
  Jitter 127,3 µs, maximale Verspätung 187,2 µs, keine Periodenausfälle.
  `:08` stieg auf 1.729 µs. Beim Masterstart meldete IgH vor OP vier
  gesammelte Datagramm-Timeouts (DMA 1, Production 73). Ihr genauer
  Entstehungszeitpunkt ist unbekannt. Die erste Statusabfrage direkt
  nach Freigabe sah noch OP. Das Journal bestätigte PREOP 64 ms nach
  Freigabe, die Folgeabfrage ebenfalls. Kein zweiter Standardlauf.
- [Messfolge und Kontrollabfragen wie bei Production](EC100_SCHEDULER_PRODUCTION_VALIDATION.md#aufbau-und-reproduktion).
  Nur EC100 an Position 0, SM2-Sync `1/0x22`, 20.000 µs, Guard 500 µs,
  vier Nullbytes Ausgang, leere Slots, je 10 s Messfenster. Frische
  SSC-Maxima über `1C33:08=1` nach 50 gültigen OP-Zyklen und
  Zuweisungsprüfung. Zusätzliche CoE-Uploads wie bei Production.
  Lokale Rohdaten in `build/scheduler-diag-yQp4ZLoJ/`.

**Abschluss um 18:22 MEZ.** Uptime 333.457 ms, kein Reset. SM2 `1601`,
SM3 `1A00/1A10/1A11/1A12` und Policy `820F` 1.000 µs / 500 µs /
8.000.000 bit/s wie anfangs. Sync nach Standardlauf 1/0x22, Messung aus.
Beide Ports 500 kbit/s, alle acht Routen frei, Servicezustände und
Aktiv-/Unbekannt-Masken null. EC100, EC3A und UR20 in PREOP, Master idle
und inaktiv. Keine weiteren Hardwarezugriffe, kein Auslesen von
`faTaskTrace`. Hardwarefreigabe beim Entwickler.
