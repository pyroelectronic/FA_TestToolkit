# EC100 V0.4.0 · RS485-Highspeed und XYZ

17.12.2026 auf AI7020-8, vorhandenes IgH 1.7.0 und unverändertes
FA TestToolkit V0.3.0. Vorgeschichte und erster 8-Mbit/s-Fehler im
[vorigen Hardwarebericht](EC100_XYZ_VALIDATION.md).

## RS485-Linkprüfung in PREOP

Je Stufe ein korrelierter CoE-SET_LINK_BAUD-Auftrag (Port 1 `B000/B001`,
Port 2 `B010/B011`). Jeder Sensor-ACK meldete 25 ms Umschaltverzögerung
und 1.000 ms für Confirm. Zehn Sekunden Abfragen der aktiven Baudrate,
des Online-/Linkzustands und der Prozesszähler. Die fortlaufenden
Prozesszähler belegen erfolgreiche reguläre Sensorabfragen auch in
PREOP. Die erfolgreichen Stufen lieferten jeweils zwölf Stichproben.

| Port / Ziel | Online-Verlauf | Prozesszähler Δ | Alter der Daten | CRC / Transport-Timeout / Capture-Timeout | Baudwechsel bestätigt / fehlgeschlagen |
|---|---|---:|---:|---:|---:|
| P1 · 1 Mbit/s | stabil | 1.772 | 1–10 ms | 0 / 0 / 0 | 1 / 0 |
| P1 · 3 Mbit/s | stabil | 1.740 | 1–10 ms | 0 / 0 / 0 | 2 / 0 |
| P1 · 5 Mbit/s | stabil | 1.777 | 0–9 ms | 0 / 0 / 0 | 3 / 0 |
| P1 · 8 Mbit/s ab 5 Mbit/s | Online und Recovery wechselten, später offline bei 500 kbit/s | – | wiederholt ungültig | 6 / 4 / 4 | 14 / 11 |
| P2 · 8 Mbit/s ab 500 kbit/s | Online und Recovery wechselten, danach offline bei 500 kbit/s | – | ungültig oder veraltet | 3 / 6 / 6 | 6 / 6 |

Zählerstände am Ende des Beobachtungsfensters. Die Firmware zählt auch
ihre eigenen Wiederanläufe. Der Host erteilte pro Tabellenzeile nur einen
SET-Auftrag. P1 meldete bei der späteren Kontrolle bereits 20
fehlgeschlagene Umschaltungen und war offline. UART- und RX/TX-DMA-Zähler
blieben während der Beobachtung null. `10F3` sicherte Baud- und
Capture-Ereignisse. IgH Lost Frames blieb bis zur Fehleraufnahme bei
1.429. Der 8-Mbit/s-Fehler trat vor der Aktivierung von EtherCAT-OP an
beiden Ports auf. Der gemeinsame Befund grenzt die Untersuchung auf
Baud-/RS485-Betrieb und Firmware-Recovery ein. Die physikalische oder
firmwareseitige Ursache bleibt offen.

## Berechnete Auswahl für Port 1

Annahmen wie im vorigen Bericht, nominal 26.667 Samples/s, 32 je
Block, 12 FIFO-Blöcke und vier Blöcke je Burst. Zweimal 256 B zusätzlich
zu 212 B Standarddaten ergeben 724 B SM3 und mit 4 B SM2 eine 728-B-Domain.
Zwei Slots bei 2 ms decken 32.000 Samples/s ab.

| Baudrate | Rechnerische Portlast µs/s | Zulässiges Maximum aus PDI und internem Task-Abstand |
|---|---:|---:|
| 1 Mbit/s | 2.188.200 | Portlast überschritten |
| 3 Mbit/s | 865.980 | < 5.537 µs |
| 5 Mbit/s | 601.375 | < 6.083 µs |
| 8 Mbit/s | 452.685 | < 6.388 µs |

Grenze der Portlast < 1.000.000 µs/s. Bei 5 Mbit/s liegen Prozess-,
Service- und Burstjob bei 712 / 802 / 2.156 µs einschließlich 500 µs
Guard. Die FIFO-Grenze ergibt sich aus 13.199 µs minus 712 µs,
zweimal 802 µs und 4.800 µs Sammelzeit. Die Live-Zulassung entscheidet
mit der aktuellen PDI-Zeit und dem internen Task-Maximum.

## XYZ bei 5 Mbit/s

Nach dem Aus- und Wiedereinschalten waren beide Ports bei 500 kbit/s
online. Port 1 wurde einmal direkt auf 5 Mbit/s geschaltet und
bestand die erneute Beobachtung (12 Stichproben, Prozesszähler +1.770,
keine neuen Fehler). Der erste Aufruf direkt nach Kaltstart scheiterte
vor OP beim Setzen von `1C32:01` mit SDO-Abort `0x06090030`.
Der sechssekündige Standardanlauf bei 20 ms initialisierte anschließend
den automatischen Sync `1/0x22` und erreichte WKC 3/3. Der
darauffolgende Versuch verwendete den bestehenden Aufruf.

```bash
build/fa-testtool --cycle-us 2000 --slots 2 --stream 1:0:3 --seconds 10 --samples
```

- Live-Deskriptor `IIS3DWB_XYZ`, ID 0, drei Kanäle, nominal
  26.667 Samples/s, 32 Samples je Block, 6 Byte je Sample.
  Der korrelierte READ_STREAM_STATUS vor START meldete 0/12 FIFO-Blöcke,
  keine Overruns und inaktiven Stream. Die Ist-Abtastrate war in
  diesem Zustand noch null.
- 728 B LRW, 724 B SM3, zwei 256-B-PDOs und Trigger 0.
  **4.573 gültige OP-Zyklen, WKC 3/3**, keine verpasste Periode.
  Zyklus 1.952,6 / 2.000,0 / 2.146,4 µs (min / Ø / max),
  Jitter und Aufwachverspätung maximal 146,4 µs. Sendespannen
  1.944,8–2.180,5 µs. IgH Lost Frames konstant 1.548 während des
  XYZ-Versuchs, keine Datagramm-Timeouts im zugehörigen Journal.
  Beim vorausgehenden Standardanlauf meldete IgH 118 gesammelte
  Timeouts beim Start vor OP.
- Frische SSC-Messungen unmittelbar vor START mit SM3 maximal
  390,96 µs, SM2 111,60 µs, SSC-Minimum 1.868,04 µs. SyncError,
  missedSM und tooShort null. `F100:07 / :08` zuletzt in OP
  1.348 / 2.887 µs. Der Lebenszeitwert blieb bis zum Abschluss 2.887 µs.
- START `B000` Op `32`, Tx 7. Der Sensorbefehl `31` wurde
  ausgegeben, der Service endete nach 10 ms mit `0x000D OUTCOME_UNKNOWN`,
  ohne Sensor-ACK und ohne FAAD-Daten. Prozessdaten von P1 wurden
  vorübergehend ungültig. Die erste Statusabfrage im Toolkit endete
  mit `OFFLINE`. Nach Wiederverbindung bei 5 Mbit/s meldete die EC100
  den Stream in Generation 2 als aktiv (`A002:06=1`, `:07=0`,
  beide Routen aktiv). Das unterscheidet den Befund von einer
  Ressourcen- oder PDI-Ablehnung vor Ausgabe des Sensorbefehls.
- **0 XYZ-Records und 0 Samples.** Kein 10-s-Messfenster erreicht,
  kein 60-s-Lauf. Beide Slots meldeten `0x2C3` als erstes
  Fehlerbild (Transportfehler und unbekannter Streamzustand).
  Ohne gültige Records bleiben Durchsatz, Achsenwerte, Block- und
  Samplekontinuität sowie Zeitqualität offen.

## Kontrollierter Abschluss

Der erste STOP mit der aktuellen Sensorgeneration 2 (Tx 9,
Sensorbefehl `32`) lieferte ebenfalls `OUTCOME_UNKNOWN`. Nach
Wiederverbindung in Generation 3 zeigten beide Routen unabhängig
Streamzustand STOPPED, die Aktiv- und Unbekannt-Masken waren null.
Es folgten zwei korrelierte UNROUTE-Aufträge mit den ursprünglichen
Bindungsgenerationen und die Wiederherstellung der PDO-Zuweisung
und Policy. STOP wurde genau einmal gesendet.

Port 1 wurde anschließend per bestätigtem Service-ACK auf 500 kbit/s
zurückgeschaltet. Beide Ports blieben bei 500 kbit/s online, mit
fortlaufenden Prozesszählern. Seit dem Neustart vor dem XYZ-Versuch
blieben auf Port 1 zwei Transport- und zwei Capture-Timeouts
stehen, bei null UART-, CRC- und RX/TX-DMA-Fehlern. Die Historie zeigt
für START und STOP je einen Servicefehler, Capture-Timeout sowie
Ab- und Wiederanmeldung. Kein neuer Fehler während der abschließenden
Beobachtung bei 500 kbit/s.

Um 20:42:26 MEZ war der Master idle, alle Geräte in PREOP, alle Routen
frei und beide Services idle. SM2 `1601`, SM3 `1A00/1A10/1A11/1A12`,
Policy 1.000 µs / 500 µs / 8.000.000 bit/s wie anfangs.
Die SSC-Messung war aus, Sync blieb wie nach dem üblichen Standardanlauf
auf `1/0x22`.

**Eingrenzung für den nächsten Versuch.** 8 Mbit/s scheitert bereits
an regulären RS485-Abfragen. Bei 5 Mbit/s ist der Messpfad für
reguläre Abfragen stabil, während START und STOP unter den geprüften
Bedingungen ihre bestätigte Sensorantwort verlieren. Für die
weitere Diagnose sind die RS485-Anfrage, die Sensorantwort und das
Empfangsfenster für CMD `31` und `32` zeitlich abzugleichen.
Die gemessenen EtherCAT- und PDI-Werte liefern keinen Hinweis auf
einen gleichzeitigen EtherCAT-Ausfall.

Rohdaten in `build/rs485-xyz-mrHbwAwS/`, insbesondere `p1-*.switch`,
`p1-*.observe`, `p2-8000000.*`, `xyz-cold-setup.log`,
`warmup.*`, `xyz-10s.*`, `post-start.txt`, `settle.log`,
`post-stop.txt`, `release.log`, `restore-baud.log` und `final.*`.
