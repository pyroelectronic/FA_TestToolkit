# EC100 V0.4.0 · QSPI-DMA auf dem AI7020-8

**Das SM3-Ziel von 1.500 µs ist mit acht leeren Slots erreicht.** Die
beiden Maxima bei 20 ms lagen bei 1.060,72 und 1.061,12 µs, nur 0,40 µs
auseinander. Für das Vollprofil zuerst die langen Firmware-Task-Abstände
untersuchen und verkürzen. Die Freigabe bleibt beim Entwickler.

## Vergleich und Zeitreserve

Gegenüber dem [Byte-Transfer](EC100_STREAM_VALIDATION.md#fresh-ssc-measurements-and-shutdown)
mit 7.105,68 µs ist der SM3-Pfad **6,70-mal** so schnell, gegenüber dem
[IRQ-Blocktransfer](EC100_PDI_BLOCK_VALIDATION.md) mit 2.309,84 µs
**2,18-mal** so schnell. Maßgeblich ist der höhere Wert der Wiederholung.

| Slots | SM3 B | IRQ µs | SM3 max. µs | Faktor zu IRQ | SM2 max. µs | F100:07 µs | F100:08 vor → nach µs |
|---|---:|---:|---:|---:|---:|---:|---:|
| 0 | 212 | 259,44 | 159,60 | 1,63× | 106,32 | 1.073 | 1.804 → 1.804 |
| 1 | 468 | 518,96 | 273,84 | 1,90× | 106,48 | 1.192 | 1.804 → 2.000 |
| 4 | 1.236 | 1.285,60 | 611,12 | 2,10× | 106,40 | 1.529 | 2.000 → 2.813 |
| 8 (A) | 2.260 | 2.309,84 | 1.060,72 | 2,18× | 106,56 | 1.985 | 2.813 → 3.899 |
| 8 (B) | 2.260 | 2.309,84 | 1.061,12 | 2,18× | 106,48 | 563 | 3.899 → 3.904 |

- **2-ms-Budget, rechnerisch.** SM3 bleibt 438,88 µs unter dem Ziel.
  Nach SM3 verbleiben 938,88 µs, mit separat gemessenen 106,56 µs für SM2
  noch 832,32 µs. Bei der kürzesten tolerierten Periode von 1.799 µs
  bleiben 631,32 µs. Anwendung, weitere Interrupts und Jitter gehen davon ab.
  Die Maxima müssen nicht im selben Zyklus aufgetreten sein. Kein 2-ms-Test.
- **Indizien für DMA-Betrieb.** Der Abstand zur idealen SPI-Zeit bei 20 MHz
  einschließlich Kopf (905,20 µs) beträgt 155,92 µs. Je zusätzlichem
  Slot stieg die Zeit im Mittel um 112,69 µs gegenüber 256,30 µs mit IRQ.
  Alle fünf Werte liegen unter der IRQ-Referenz. Es gibt keinen Hinweis auf
  einen dauerhaften Rückfall oder eine DMA-Sperre bis zum Neustart.
  Das Online-Verzeichnis bietet keinen direkten Status für DMAC 4/5,
  Abbruch oder Rückfall. `A002/A012:08/09` betreffen die Sensorports.
  Ein einzelner, intern behandelter DMA-Fehler bleibt damit möglich.
  Der programmierte Stand folgt der Entwicklerangabe. `0x100A` meldet
  `0.0.1`, die lokale Firmwarekopie enthält noch die Byte-Schleife.

## Entscheidung für EC100_3

Das Task-Maximum sank gegenüber dem IRQ-Lauf von 5.558 auf **3.904 µs**.
In beiden Acht-Slot-Läufen war der jeweils neue Höchstwert (3.899 bzw.
3.904 µs) bereits bei der ersten Ablesung vor dem 10-s-Fenster vorhanden.
Der genaue Zeitpunkt innerhalb des Anlaufs bis zur Ablesung ist unbekannt.

Für [XYZ, PCM und MAG an beiden Ports](EC100_STREAM_VALIDATION.md#rs485-per-port)
bei 8 Mbit/s muss `max(PDI, maxTaskGapUs)` für PCM unter 2.267 µs liegen,
beim zuvor beobachteten P2-Takt unter **2.217 µs**. `F100:08` nutzt in der
Referenz dieselben Task-Starts wie der interne Wert. Eine direkte
Zulassungsprüfung mit aktiven Quellen fand nicht statt. Der Task-Abstand
wird separat bewertet und nicht zur PDI-Zeit addiert.

**Nächster Schritt im Firmwareprojekt.** Die längsten Task-Abstände beim
Übergang nach SAFEOP/OP, der ersten Publikation und während CoE-Zugriffen
zeitlich zuordnen. Den internen Maximalwert mit dem stationären Betrieb
vergleichen und die Blockierung verkürzen. Die Zulassungsgrenze beibehalten.
Danach zunächst acht leere Slots kontrolliert bei 2 ms prüfen.

Die mittlere Hauptschleifenfrequenz ist über CoE nicht bestimmbar. Die
vier `F100:07`-Stichproben bei acht Slots waren 1.983, 1.985, 1.976 und
563 µs. Es fehlt ein kumulativer Schleifenzähler. Port- und ADC-Sequenzen
zählen externe Messungen bzw. Scans.

## Zyklus und Datenintegrität

Alle fünf Läufe erreichten **OP und WKC 3/3** mit 7.180 gültigen Zyklen.
Keine WKC-Fehler nach dem Anlauf, OP-Verluste, Linkwechsel oder API-Fehler.
Die Zyklusstatistik umfasst Anlauf und CoE-Verkehr. Updates zählen
beobachtete Sequenzwechsel.

| Slots | Zyklen / gültig in OP | Intervall min / Ø / max µs | Jitter max. µs | Verpasst | Updates P1 / P2 / lokal |
|---|---:|---:|---:|---:|---:|
| 0 | 1.214 / 1.162 | 19.648,6 / 20.000,0 / 20.351,4 | 351,4 | 0 | 1.152 / 1.152 / 1.161 |
| 1 | 1.366 / 1.224 | 19.920,5 / 20.000,0 / 20.079,5 | 79,5 | 0 | 1.213 / 1.214 / 1.223 |
| 4 | 1.751 / 1.422 | 19.898,6 / 20.000,0 / 20.101,4 | 101,4 | 0 | 1.412 / 1.412 / 1.421 |
| 8 (A) | 2.112 / 1.686 | 19.903,2 / 20.000,0 / 20.096,8 | 96,8 | 0 | 1.672 / 1.672 / 1.685 |
| 8 (B) | 1.762 / 1.686 | 19.846,5 / 20.000,0 / 20.153,5 | 153,5 | 0 | 1.670 / 1.671 / 1.685 |

P1/P2 zeigten am Laufende jeweils Qualität `0x0FF`, Maske `0x3FFF`,
Local I/O Maske `0x07`. Keine veralteten Werte nach der ersten Aktualisierung.
Am Ende der Wiederholung lagen die Rohwerte bei 2.918 und 3.250, CH1 bei 49.456 µV,
alle drei 3 ms alt.

Beide Acht-Slot-Läufe bestätigten 4 B LWR und eine SM3-FMMU mit
zwei LRD über 1.486 und 774 B (Domain 4–1.489 und 1.490–2.263).
Die letzten sechs Bytes von Slot 4 liegen im zweiten LRD. Ab dem zweiten
gültigen OP-Zyklus markierte das Toolkit vor jedem Empfang alle acht
192-Byte-Payloads lokal. Bei allen 3.370 Prüfungen überschrieb der Empfang die
Markierung vollständig bis Byte 2.263. Beide CLI-Abbilder bestätigten
2.264 Byte, gültige leere Header und Null-Payloads. Diese Prüfung belegt
den zyklischen Empfang des leeren Abbilds. Aktive Sensordaten über die
Datagrammgrenze bleiben separat zu prüfen.

### Fehler und Diagnose

- Jeweils vor und nach jedem Lauf meldete IgH 0 TX-Fehler und 372 bereits
  vorhandene verlorene Frames. Der EC100-ESC-Bereich `0x0300–0x0313`
  blieb bytegleich, `0x0309` und `0x030C` jeweils 2, übrige Bytes 0.
  LAN2 meldete keine Fehler oder Drops. Im separaten Anlauf meldete IgH
  vor OP einen Datagramm-Timeout. Die fünf Messläufe zeigten nur den
  bekannten Start-Hinweis zur fehlenden Applikationszeit ohne DC.
- Keine Zuwächse bei UART, CRC, RX/TX-DMA der Sensorports, Capture- und
  Transport-Timeouts. SSC SyncError, missedSM und tooShort jeweils 0.
  Die lokale Erfassung `A020:02–05` zeigte keine Fehler, Timeouts,
  veralteten Daten oder verpassten Scans.
- `0x10F3` vor und nach der Reihe mit drei identischen Meldungen.
  `0x8053` betrifft die Strommessung, `0x8001` meldet beide Ports online.
  `F100:03/04` blieb 0/0x08. Das Lesen der neuesten Meldung setzte
  die Anzeige „neu“ zurück. Kein ACK, kein Löschen. Keine neue Meldung,
  keine Allokationsfehler oder verworfenen Diagnosen.

## Prüfaufbau und Wiederholung

17.12.2026 auf AI7020-8, Ubuntu ARM64, Kernel `5.15.148-tegra`, LAN2
unmanaged mit 100 Mbit/s Vollduplex. TestToolkit V0.3.0 (`1d08cda`),
unverändertes IgH 1.7 (`3d929d3f755695ff86db1f764f31b8d562b03292`).
Nur EC100 an Position 0 konfiguriert. EC3A und UR20 blieben bei den
Kontrollen in PREOP. Beide Sensorports blieben bei 500 kbit/s.
Keine Routen oder Rohdatenstreams, SM2 immer vier Nullbytes.

Nach Kaltstart mit Sync 0/0 initialisierte der Standardlauf die PDO-Größen
und die automatische SM-Synchronisation. Danach je 10 s Messfenster.

```bash
(
  set -e
  build/fa-testtool --cycle-us 20000 --seconds 6
  for n in 0 1 4 8 8; do
    build/fa-testtool --slots "$n" --cycle-us 20000 --seconds 10
  done
)
```

Jeder Lauf prüfte nach 50 gültigen OP-Zyklen die Zuweisung und aktivierte
die SSC-Messung mit `0x1C33:08=1` frisch. Sync `1C32:01/1C33:01 = 1/0x22`,
Policy 20.000 µs, Guard 500 µs. Die Tabelle enthält die letzten gelesenen
Maxima `1C33:06` und `1C32:06` sowie das letzte Task-Intervall `F100:07`.
`F100:08` gilt seit Initialisierung und bleibt beim SSC-Reset erhalten.
Die Uptime stieg über die gesamte Reihe ohne Neustart.

Die unabhängigen Kontrollen mit `build/igh-1.7/bin/ethercat` nutzten
`master`, `slaves`, `domains -v`, `reg_read -p 0 0x0300 20`, bei acht Slots
auch `reg_read -p 0 0x0600 32` und `reg_read -p 0 0x0810 16`.
Die Datagramme stehen im Kerneljournal. Die Historie wurde mit einzelnen
Uploads von `0x10F3:00` bis zum höchsten gültigen Subindex gelesen.

**Abschluss um 13:22 MEZ.** Master idle, LAN2 aktiv, alle drei Geräte in
PREOP. SM2 `0x1601`, SM3 `0x1A00, 0x1A10, 0x1A11, 0x1A12`, Policy `0x820F`
1.000 µs / 500 µs / 8.000.000 bit/s wie vor der Reihe. Messung aus,
Sync wie nach dem Standardlauf 1/0x22. Beide Servicezustände, aktive und
unbekannte Masken sowie alle acht Routen sind null.

Lokale Rohdaten in `build/pdi-dma-20261217-1317/` unter `n0`, `n1`, `n4`,
`n8`, `n8b` sowie `initial.*`, `warmup.*`, `final.*` und `sdos.txt`.
