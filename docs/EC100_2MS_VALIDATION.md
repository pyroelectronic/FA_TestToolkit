# EC100 V0.4.0 · Erste 2-ms-Hardwarequalifikation

**Der vollständige Acht-Slot-Transport lief bei 2 ms über beide
Messfenster stabil.** Im 10-s- und 60-s-Lauf zusammen 41.676 gültige
OP-Zyklen mit WKC 3/3, ohne OP-Verlust oder ausgefallene Periode.
Die Task-Diagnose zeigte im Betrieb neue Spitzen bis 7.777 µs.
Die Hardwarefreigabe bleibt beim Entwickler.

## Aufbau und Ablauf

17.12.2026 auf AI7020-8, Kernel `5.15.148-tegra`, LAN2 unmanaged.
IgH 1.7.0 (`3d929d3f755695ff86db1f764f31b8d562b03292`), CLI, Modul
und Anwendungsbibliothek aus der vorhandenen Installation. Unverändertes
FA TestToolkit V0.3.0 mit derselben Binärdatei wie bei Production.
Production-Firmware mit QSPI-DMA und Scheduler-Optimierung sowie Kaltstart
laut Entwickler. Erste Uptime 274.463 ms.

Standardanlauf 20 ms / 6 s mit der Standardzuweisung. Danach acht Slots
mit 20 ms / 10 s, 2 ms / 10 s und 2 ms / 60 s. Jeder Start nach Auswertung
des vorigen Laufs. Befehle in dieser Reihenfolge jeweils einzeln.

```bash
build/fa-testtool --cycle-us 20000 --seconds 6
stdbuf -oL -eL build/fa-testtool --slots 8 --cycle-us 20000 --seconds 10
stdbuf -oL -eL build/fa-testtool --slots 8 --cycle-us 2000 --seconds 10
stdbuf -oL -eL build/fa-testtool --slots 8 --cycle-us 2000 --seconds 60
```

SM2/SM3-Sync `1/0x22`, Guard 500 µs, Output vier Nullbytes, beide Ports
500 kbit/s, keine aktiven Streams. Das Toolkit aktivierte die frische
SSC-Messung mit `1C33:08=1` nach 50 gültigen OP-Zyklen. Der Standardanlauf
diente der Initialisierung. Im 2-ms-Betrieb zusätzlich einzelne CoE-Uploads
der SSC-Fehlerzähler zu Beginn, nach rund 7,5 s und beim langen Lauf etwa
alle 10 s. Zusätzliche Abfragen können das gemessene Timing beeinflussen.
Rohdaten in `build/ec100-2ms-KkNuXGUm/` mit `initial.*`, `warmup.*`, `ref-20ms.*`,
`trial-2ms.*`, `confirm-2ms.*` und `final.*`.

## Messwerte

Zykluszeiten und Sendeintervalle in µs. Die Statistik umfasst Anlauf,
Messfenster und Abschlusskontrollen bis zur Domain-Freigabe. Die
Sendezeit wird am Gateway direkt nach `ecrt_master_send` erfasst.
Das SSC-Minimum stammt aus der EC100.

| Lauf | Gesamt / gültig in OP | Zyklus min / Ø / max | Jitter / Verspätung max. | Senden min / max | Außerhalb ±10 % / Solltermin verschoben |
|---|---:|---:|---:|---:|---:|
| Standard 20 ms | 300 / 248 | 19.985,5 / 20.000,0 / 20.021,6 | 21,6 / 81,6 | – | – |
| 20 ms · 10 s | 2.467 / 1.688 | 19.092,1 / 20.000,1 / 20.877,9 | 907,9 / 1.037,0 | 19.103,8 / 20.838,2 | 0 / 1 |
| 2 ms · 10 s | 8.380 / 8.294 | 1.934,3 / 2.000,5 / 2.448,2 | 448,2 / 321,4 | 1.932,2 / 2.517,0 | 6 / 49 |
| 2 ms · 60 s | 33.469 / 33.382 | 1.928,2 / 2.000,4 / 3.010,4 | 1.010,4 / 1.010,5 | 1.930,7 / 3.042,4 | 14 / 166 |

| Acht-Slot-Lauf | SSC-Minimum | SM3 max. `1C33:06` | SM2 max. `1C32:06` |
|---|---:|---:|---:|
| QSPI-DMA 20 ms, höchste Mappingwerte | – | 1.061,12 µs | 106,56 µs |
| Scheduler Production 20 ms, höchste Mappingwerte | – | 1.062,24 µs | 112,16 µs |
| Scheduler Diagnose 20 ms, höchste Mappingwerte | – | 1.069,36 µs | 102,08 µs |
| 20 ms · 10 s | 19.830,24 µs | 1.061,44 µs | 112,08 µs |
| 2 ms · 10 s | 1.848,28 µs | 1.061,28 µs | 112,08 µs |
| 2 ms · 60 s | 1.859,96 µs | 1.062,32 µs | 112,16 µs |

Referenzen [DMA](EC100_PDI_DMA_VALIDATION.md),
[Scheduler Production](EC100_SCHEDULER_PRODUCTION_VALIDATION.md) und
[Scheduler-Diagnose](EC100_SCHEDULER_DIAGNOSTIC_VALIDATION.md).

### Phasen und Task-Abstände

`F100:07 / :08` in µs. `:07` ist der letzte Abstand, `:08` das seit
Initialisierung erhaltene Maximum. Die Einzel-Uploads sind zeitversetzt.

| Lauf | PREOP davor | OP früh | Vor Fenster | Fenster Anfang / nach ca. 7,5 s | Nach Fenster | PREOP danach |
|---|---:|---:|---:|---:|---:|---:|
| 20 ms · 10 s |  – / 1.806 | 1.791 / 3.950 | 2.008 / 3.950 | 2.000 / 3.950 · 2.012 / 3.950 | 2.009 / 3.950 | 691 / 3.950 |
| 2 ms · 10 s | – / 3.950 | 1.876 / 4.096 | 2.055 / 4.099 | 2.005 / 5.459 · 2.020 / 5.577 | 2.097 / 5.586 | 627 / 5.597 |
| 2 ms · 60 s | – / 5.597 | 1.812 / 5.597 | 2.018 / 5.597 | 2.055 / 5.598 · 2.016 / 7.777 | 2.053 / 7.777 | 651 / 7.777 |

PREOP davor bezeichnet hier den Upload beim PDO-Aufbau. Im Standardanlauf
stieg das Maximum von 1.359 auf 1.806 µs. Beim 20-ms-Referenzlauf stand
die Spitze früh in OP und blieb bestehen. Bei 2 ms stieg das Maximum
in **beiden** OP-Fenstern. Im langen Lauf lag der neue Wert zwischen den
beiden Uploads von 20:17:38,998–39,042 und 20:17:46,481–46,519 MEZ.
Er blieb auch bei fünf weiteren Abfragen und beim Abschalten bestehen.
Beim kurzen Lauf stieg `:08` in der Abschlussphase nochmals um 11 µs.

Von der Domainmeldung bis WKC 3/3 vergingen 15,560 / 0,168 / 0,172 s.
Bei 20 ms stand der größte Jitter bereits vor dem Messfenster.
Bei 2 ms kam es auch im Fenster zu verlängerten Sendeintervallen.
Im langen Lauf war der größte Sendeabstand (3.042,4 µs) erstmals im
Bericht bei Laufsekunde 24 sichtbar, nach der bereits in Sekunde 12
abgelesenen Task-Spitze. Die kumulierten Sekundenberichte erlauben
keine Zuordnung einzelner Hostintervalle zu Firmware-Ereignissen.
WKC und Prozessdaten blieben in allen drei Phasen nach OP-Anlauf gültig,
bis das Toolkit die Domain zur Wiederherstellung freigab.

### Prozessdaten und Diagnose

- Je acht PDOs mit 256 Byte zusätzlich zu den 212 Byte Standarddaten.
  Die IgH-Domain hatte 2.264 Byte. LWR 4 Byte, LRD 1.486 Byte für
  Offset 4–1.489 und 774 Byte für Offset 1.490–2.263. Slot 4 endet
  mit sechs Bytes im zweiten LRD. Alle 41.674 Prüfungen der leeren
  Slot-Payloads bei 2 ms bestätigten den zyklischen Empfang bis Byte 2.263.
  Verglichen wurden auch die unabhängigen Domain-Abbilder und SM/FMMU.
- P1/P2 Qualität `0x0FF`, Maske `0x3FFF`, Local I/O `0x07`,
  kein Stale nach der Erstaktualisierung. Beobachtete Sequenzwechsel
  im langen Lauf P1/P2/Local 6.329 / 6.311 / 5.674. Maximales
  stichprobenartiges Alter im langen Lauf 50 / 44 / 22 ms (20-ms-Referenz
  12 / 12 / 12 ms), im kurzen Lauf 12 / 66 / 24 ms. Am Ende des langen
  Laufs 8 / 12 / 22 ms, Sensorwerte 2.949 / 3.281, CH1 57.698 µV.
  Uptime und Sequenzen liefen weiter. PDO-Zähler `6000:01` blieb bei
  Trigger 0 auf null. Die physische Heartbeat-LED ist über die
  verfügbare EtherCAT-Diagnose nicht beobachtbar.
- IgH Lost Frames konstant 1.227, TX-Fehler 0, LAN2 ein vorhandener
  RX-Fehler und keine Drops. Der Standardanlauf meldete 114 gesammelte
  Datagramm-Timeouts direkt beim Masterstart vor OP. Die einzelnen
  Entstehungszeiten sind offen. Keine weiteren Timeouts in den drei
  Acht-Slot-Läufen. ESC `0300–0313` bytegleich, `0309` und `030C` je 2,
  sonst 0. SyncError, missedSM und tooShort sowie separat gelesene
  `1C32/33:0B/0C/0D/20` blieben 0.
- UART, CRC, Transport- und Capture-Timeouts, Sensor-RX/TX-DMA und
  `A020:02–05` ohne Zuwachs. ADC-Maxima für Dauer und Intervall
  stiegen auf 17.726 / 18.099 µs (anfangs 8.150 / 11.364 µs).
  `F100:03/04` 0/0x08, Diagnosehistorie `10F3` vor und nachher
  bytegleich mit `8053` (Stromwarnung) und zweimal `8001` (online).
  Das Lesen setzte das Neu-Flag zurück. Direktzähler für QSPI-DMA
  stehen über CoE nicht zur Verfügung.

## Reserve und Entscheidung für XYZ

**Gemessen** wurden 1.062,32 µs SM3 im langen Lauf, 437,68 µs unter
dem PDI-Ziel. Die PDI-Kopierzeiten liegen auf Production-Niveau.
**Berechnet** bleiben beim Nennzyklus 825,52 µs nach Abzug der
getrennten SM2- und SM3-Maxima. Kombiniert man das jeweilige gemessene
SSC-Minimum mit den getrennten Kopiermaxima, verbleiben 674,92 µs
(kurz) und 685,48 µs (lang). Das sind rechnerische Teilbudgets.
Minima und Maxima können aus verschiedenen Zyklen stammen. Weitere
Firmwarearbeit, Interruptlast und Streamingkosten sind darin offen.
Der unveränderte Guard von 500 µs gehört zur Streaming-Policy.

Gateway-Jitter ist messbar, hat hier aber keinen Austauschfehler
ausgelöst. Die stabile PDI-Zeit und die SSC-Zähler liefern keinen Hinweis
auf einen PDI- oder Synchronisationsengpass beim leeren Transport.
Die gestiegenen Task-Maxima und Datenalter zeigen eine Auffälligkeit
während des 2-ms-Betriebs. Koordination mit CoE, PDI-Ereignissen und
Linux-Scheduling bleibt ohne gemeinsame Zeitstempel offen. Das
Lebenszeitmaximum allein weist keinen Synchronisations- oder Transportfehler
nach. Die Anstiege innerhalb der Fenster unterscheiden sich dennoch vom
20-ms-Befund, bei dem der größte Abstand schon im Anlauf vorlag.

**Nächster Schritt** ist die zeitliche Einordnung der OP-Spitzen bei 2 ms
und die Prüfung des tatsächlich für die Zulassung verwendeten
`maxTaskGapUs` gegen das XYZ-Zeitbudget. Danach einen separat
freigegebenen Einzelport-XYZ-Test mit unveränderter Zulassung durchführen
und Admission, Datenrate, Sequenzkontinuität und Verluste prüfen.
Anschließend auf beide Ports ausweiten. Leere Slots bestätigen den
Transportweg, eine Freigabe für Highspeed-Streaming folgt daraus nicht.

**Abschluss um 20:18:50 MEZ.** SM2 `1601`, SM3 `1A00/1A10/1A11/1A12`,
Policy 1.000 µs / 500 µs / 8.000.000 bit/s wie anfangs wiederhergestellt.
Sync nach Standardanlauf 1/0x22, SSC-Messung aus. Alle acht Routen frei,
Servicezustände und Aktiv-/Unbekannt-Masken null. Alle drei Geräte
PREOP und Master idle. Firmware-Uptime zuletzt 513.755 ms.
