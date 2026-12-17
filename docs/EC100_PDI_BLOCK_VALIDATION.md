# EC100 · PDI nach Umstellung auf QSPI-Blocktransfer

17.12.2026 · AI7020-8 · FA TestToolkit V0.3.0 (`1d08cda`) · IgH 1.7 (`3d929d3f755695ff86db1f764f31b8d562b03292`)

**Entscheidung gegen einen 2-ms-Test.** Das Acht-Slot-Abbild benötigt für
SM3 maximal 2.309,84 µs. Gegenüber [7.105,68 µs vor der Änderung](EC100_STREAM_VALIDATION.md#fresh-ssc-measurements-and-shutdown)
ist der Pfad 3,08-mal so schnell (67,49 % weniger Zeit). Zum Ziel von 1.500 µs
fehlen 809,84 µs. Bei 20 ms bleiben nach SM3 17.690,16 µs, bei 2 ms fehlen
bereits 309,84 µs vor SM2, Anwendung und sonstigen Interrupts.

## Gemessene Werte

| Slots | SM3 / Domain B | SM3 max. µs | SM2 max. µs | F100:07 µs | F100:08 vorher → nachher µs | OP-Zyklen | Max. Jitter µs |
|---|---:|---:|---:|---:|---:|---:|---:|
| 0 | 212 / 216 | 259,44 | 100,88 | 1.152 | 1.777 → 1.785 | 1.158 | 93,7 |
| 1 | 468 / 472 | 518,96 | 100,88 | 1.403 | 1.785 → 2.204 | 1.224 | 79,1 |
| 4 | 1.236 / 1.240 | 1.285,60 | 100,88 | 2.178 | 2.204 → 3.450 | 1.422 | 213,9 |
| 8 | 2.260 / 2.264 | 2.309,20 | 100,80 | 3.208 | 3.450 → 5.558 | 1.688 | 105,2 |
| 8 erneut | 2.260 / 2.264 | 2.309,84 | 101,08 | 3.200 | 5.558 → 5.558 | 1.686 | 38,9 |

Jeweils `build/fa-testtool --slots N --cycle-us 20000 --seconds 10` ohne
aktive Quellen, 500 µs Guard und vier Nullbytes SM2. In OP nach 50 gültigen
Zyklen und CoE-Rücklesen der Zuweisung löste `0x1C33:08=1` die Rücksetzung
und Aktivierung beider SSC-Messungen aus. Die Tabelle zeigt die letzte
Ablesung von `0x1C33:06` und `0x1C32:06` bei Sync `0x0001/0x0022`.
OP-Zahlen umfassen auch die zyklischen Phasen der CoE-Diagnose und des Abbaus.
`F100:07` ist der zuletzt gelesene Task-Abstand, `:08` das Maximum seit
Initialisierung inklusive Anlauf. Es blieb über alle Läufe aktiv. Die Uptime
stieg fortlaufend. Ein unveränderter Höchstwert begrenzt das Maximum eines
weiteren Laufs nur nach oben.

## Übertragung und Fehler

Alle fünf Messläufe erreichten OP und WKC 3/3, zusammen 7.178 gültige
OP-Zyklen. Keine WKC-Fehler nach Start, OP-Verluste, verpassten Perioden,
SSC-Sync-Fehler, UART-, CRC-, DMA- oder Timeout-Zuwächse.
IgH meldete wie zuvor ohne DC beim Start fehlende Applikationszeit.
Der Zähler verlorener Frames blieb bei 104, die ESC-Zähler
`0x0300–0x0313` blieben unverändert. LAN2 meldete keine Fehler oder Drops.
`F100:03` blieb 0, `F100:04` blieb 0x08 (laut Referenz lokale
Unterstromwarnung).
Bei acht Slots zeigte IgH LWR 4 B, LRD 1.486 B und LRD 774 B über ein
gemeinsames SM3-FMMU. Slot 4 überquert die Datagrammgrenze.
Alle 3.372 Prüfungen aller acht leeren Payloads bis Byte 2.263 gelangen.
CLI-Domain, Slot-Header, wechselnde Sensorsequenzen und Local I/O waren
plausibel. Ein Nachweis für sechs aktive Quellen steht aus.

Beim ersten PREOP nach Kaltstart stand Sync auf 0/0. Der SSC lehnte
`0x1C32:01=1` mit `0x06090030` vor der ersten PDO-Größenbestimmung ab.
Der Standardlauf `build/fa-testtool --cycle-us 20000 --seconds 6` setzte
automatisch 1/0x22. Vier Datagramm-Timeouts beim Anlauf und eine zu kurze
Uptime-Abfrage lagen vor der Messreihe. Uptime wurde danach als UINT64 gelesen.
Abschluss um 10:10 MEZ mit Master idle, LAN2 aktiv, drei Geräten in PREOP,
vier Standard-TxPDOs, Sync 1/0x22, Messung aus, Policy 1.000/500 µs,
beiden Ports bei 500 kbit/s und allen Routen frei.

## Rückmeldung für EC100_3

Die zusätzliche Zeit pro 256-Byte-Slot liegt bei 256,30 µs im Mittel
über 0 bis 8 Slots, nahe 1 µs/Byte. Die reine Drahtzeit bei 20 MHz
beträgt 102,4 µs je Slot. Über das volle SM3 bleiben gegenüber 905,20 µs
inklusive Kommando 1.404,64 µs für Mapping, Software, IRQs und Buspausen.
Die unveränderte interruptgesteuerte PLIB bedient DRE im 8-Bit-Modus
byteweise. Das ist der erste Prüfpunkt. SSC misst Mapping und ESC-Schreiben
zusammen. Die lokale Firmwarekopie enthält noch die alte Schreibschleife,
`0x100A` meldet `0.0.1`. Die Zuordnung zum neuen Build beruht auf der
Programmierangabe des Entwicklers.

**Nächster Schritt im Firmwareprojekt** ist eine getrennte Messung von
Mapping, QSPI-Schreibdauer, SCK-Lücken und DRE-ISR-Last. Bei bestätigten
Nachladepausen einen unterstützten DMA-Pfad für SM3 prüfen. Weitere
35,06 % kürzere SM3-Zeit sind nötig. Parallel die Ursache der 5.558 µs
Task-Pause inklusive Anlauf eingrenzen. F100 und der interne
`maxTaskGapUs` verwenden dieselben Task-Starts. Für das
[Vollprofil](EC100_STREAM_VALIDATION.md#rs485-per-port) bei 8 Mbit/s muss
`max(PDI, maxTaskGapUs)` beim beobachteten PCM-Takt unter 2.217 µs bleiben.
Erst nach Nachweis beider Grenzen bei 20 ms den 2-ms-Test bewerten.

Lokale Rohdaten liegen in `build/pdi-block-20261217-1004/` unter
`n0a`, `n1`, `n4`, `n8`, `n8b`. `n0` und `warmup` dokumentieren den Anlauf.
