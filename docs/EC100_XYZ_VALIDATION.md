# EC100 V0.4.0 · Highspeed-XYZ auf Port 1

**Der Test stoppte beim RS485-Baudwechsel.** Der Sensor bestätigte den
Wechsel auf 8 Mbit/s, die Verbindung brach aber vor dem XYZ-START ab.
Nach dem Wiedereinschalten ist Port 1 bei 500 kbit/s wieder online.

## Aufbau und beobachteter Verlauf

17.12.2026 auf AI7020-8, LAN2, vorhandener IgH 1.7.0
(`3d929d3f755695ff86db1f764f31b8d562b03292`). EC100 an Position 0,
Master idle, alle drei Geräte PREOP. Port 1 meldete SEN1, Firmware
1.0.0 und einen gültigen Deskriptor. Nach bestätigtem Kaltstart
zeigten 40.005 ms Uptime und `F100:07 / :08 = 613 / 1.383 µs` den
frischen Ausgangszustand. Beide Ports liefen mit 500 kbit/s, alle
Routen und Stream-Masken waren frei.

| Phase | Befund |
|---|---|
| Baudanforderung | `B000:01`, Envelope V1, SET_LINK_BAUD `0x35`, Transaktion 1, SensorGeneration 1, Argument 8.000.000. |
| Korrelierte Antwort | `B001` DONE, Resultat 0, Sensor-CMD `0x41`, Sensorfehler 0, 12 Byte Antwort `00127a0019000000e8030000`. Ziel 8.000.000, Umschaltverzögerung 25 ms, Confirm-Timeout 1.000 ms. `A002:01` meldete kurz 8.000.000. Das Ergebnis wurde über `B000:03` mit derselben Transaktions-ID quittiert. |
| Linkverlust | Schon in der Online-Prüfung nach dem ACK meldete `9000:02` den Sensor offline. Um 20:32:12 MEZ meldete `A002:01` wieder 500.000, Ziel blieb 8.000.000, Zustand Discovery. Um 20:32:46 waren Sensor- und Deskriptorgeneration null. |
| Fehler vor Wiederherstellung | Port 1 meldete 5 erfolgreiche und 5 fehlgeschlagene Umschaltungen in der Firmware-Diagnose, 4 CRC-Fehler, 13 Transport- und 13 Capture-Timeouts, 0 UART- und 0 RX/TX-DMA-Fehler. Es gab genau eine Host-Anforderung. `10F3` enthielt Bestätigungen `8065`, Baudfehler `8066` und Capture-Meldungen `8067`. Master Lost Frames blieb zwischen bestätigtem Kaltstart und Fehleraufnahme bei 1.309, Master TX-Fehler 0, ESC-Zähler konstant. |
| Wiederherstellung | Entwickler schaltete EC100 und Sensorversorgung aus und wieder ein. Um 20:33:25 waren Sensor, Identität und Deskriptor bei 500.000 wieder gültig. Baud-, CRC-, Capture-, UART- und DMA-Zähler waren nach dem Neustart null. |

Der Baud-ACK und die vorübergehend gemeldete Rate belegen den
Umschaltvorgang. Die RS485-Verbindung blieb bei 8 Mbit/s nicht nutzbar.
Ob die Störung im Baudautomaten, in der Konfiguration der beiden
Endpunkte oder in der physikalischen Übertragung liegt, ist offen.
Eine Messung am RS485-Signal fand nicht statt. Der Befund entstand in
PREOP vor der EtherCAT-Aktivierung.

Die Zwei-Slot-Zuweisung und START wurden wegen des fehlenden
Sensorlinks nicht ausgeführt. Es gibt daher keine FAAD-Antwort,
XYZ-Samples, Durchsatz- oder FIFO-Messwerte und keine PDI-, WKC- oder
Jitter-Messung für dieses Profil. Die 10- und 60-s-Läufe blieben offen.

## Berechnete Zulassung für das geplante Einzelprofil

Rechenbasis ist `FS_Admission` der lesenden V0.4.0-Referenz.
Historischer Online-Deskriptor `IIS3DWB_XYZ`, Port 1, ID 0, XYZ
`int16`, 6 B/Sample, nominal 26.667 Samples/s, 32 Samples pro Block.
Die früher gelesenen 12 FIFO-Blöcke dienen als Annahme. Aktuelle
FIFO-Kapazität und tatsächliche Abtastrate sind bei stabilem Link zu
bestätigen. [Frühere Deskriptor- und Statusmessung](EC100_STREAM_VALIDATION.md)

| Kriterium | Rechnung bei 2 ms, zwei Slots, 8 Mbit/s, 500 µs Guard |
|---|---|
| Prozessabbild | 212 + 2 × 256 = 724 B SM3, plus 4 B SM2 = 728 B Domain. |
| PDO-Rate | 833,344 Records/s nötig, 1.000 Records/s verfügbar. 32.000 Samples/s theoretische Obergrenze. |
| Drahtbudget | Vier Blöcke je Burst ergeben 128 Samples. Jobzeiten Prozess/Service/XYZ sind 633/689/1.535 µs. Mit Statuspoll beträgt die berechnete Portlast 452.685 µs/s bei Grenze < 1.000.000 µs/s. |
| FIFO-Zulassung | 11 nutzbare Blöcke ergeben 13.199 µs. Erneuter Besuch nach 633 + 2 × 689 + 4.800 + max(PDI, internes Task-Maximum). Firmware fordert strikt < 13.199 µs, also max(PDI, internes Task-Maximum) < 6.388 µs. |
| Nutzdaten bei 60 s | Nominal 1.600.020 Samples bzw. 9.600.120 Byte. |

Die Rechnung belegt die theoretische Kapazität für dieses Profil.
Der früher beobachtete 2-ms-Wert `F100:08 = 7.777 µs` rechtfertigt
keine Aussage über die Einzelprofil-Zulassung. Das interne Maximum
und die frische PDI-Zeit für zwei Slots fehlen. Vor dem nächsten START
zuerst den bestätigten 8-Mbit/s-Link über mehrere normale Sensorpolls
stabil verifizieren. Danach die vorgesehene Zulassung, zwei Slotfolgen,
drei Rohachsen und den Durchsatz im selben 10-s-Fenster nachweisen.
[Vorherige 2-ms-Leerslot-Messung](EC100_2MS_VALIDATION.md)

## Abschluss und Rohdaten

Master idle, alle drei Geräte PREOP. Beide Ports 500 kbit/s. Services
idle, aktive und unbekannte Masken null, alle Routen frei. Die
ursprüngliche Zuweisung SM2 `1601`, SM3 `1A00/1A10/1A11/1A12`
und Policy 1.000 µs / 500 µs / 8.000.000 bit/s waren abschließend bestätigt.

Die lokalen Rohdaten in `build/xyz-highspeed-iwaABmx3/` umfassen `cold.*`,
`baud-up.log`, `link-after-up.txt`, `link-recovery.txt`, `fault.*`
und `final.*`. `set-port1-baud.py` in diesem Logverzeichnis enthält
die verwendete Umsetzung des dokumentierten CoE-Aufrufs.
