# EC100 V0.4.0 · RS485 START/STOP und 8 Mbit/s

## Ergebnis und Quellenstand

Der lokale EC100-Quellstand reproduziert ein zu kurzes Empfangsfenster
für verzögerte START- und STOP-Antworten. Bei 5 Mbit/s stehen ab
TX-DMA-Übergabe nominell **534 µs** zur Verfügung. Der Sensor sendet seinen
Erfolgs-ACK erst nach der Sensoroperation. Die tatsächliche ACK-Latenz
und der Ort eines möglichen Byteverlusts auf der Hardware bleiben offen.
Die 8-Mbit/s-Linkabbrüche bei regulären Abfragen sind ein separater Befund.
[Hardwareprotokoll](EC100_RS485_HIGHSPEED_VALIDATION.md)

Analysiert wurde die lesende EC100-Kopie `FA_SensorBox_EC100_FW/ethercat-master`
mit HEAD `29d2511`, einschließlich der 18 geänderten Arbeitsdateien
und des aktuellen Teststands. Quellpfade unter
`apps/ethercat_counter_foe_app/firmware/src/`. Der Windows-Sensorbaum
war am AI7020 nicht verfügbar. Für den Sensor wurde der über den
GitHub-Connector erreichbare Repository-Stand gelesen. Eine Gleichheit
mit unversionierten Windows-Dateien oder dem geflashten Binary ist offen.

| Sensorquelle | Blob-SHA |
|---|---|
| `Core/Src/app_protocol.c` | `41bab62e67dff54382cd7e731edb32e826b9f219` |
| `Core/Src/app_sensor_manager.c` | `f7ea143f5bc40c05a1b24dfff1f03313aecf2382` |
| `Core/Src/app_iis3dwb.c` | `fd945c32ab12d6aedcef40169974ecf013e4f7ab` |
| `Core/Src/usart.c` | `6582ac5c60a9750156ec6cc530410fbe19593b81` |
| `Core/Src/app_rs485.c` | `233f7957df3757b5f9238f3854ee52a950155a6e` |
| `Core/Src/main.c` | `90abfb9d2ba82b83b40a7327be93295e78cebfad` |

## A · START und STOP

1. `fa_sensor_service.c` plant bei START eine Statusvorabfrage,
   prüft die Zulassung und übersetzt danach CoE-Operation `0x32`
   in Sensor-CMD `0x31`. STOP `0x33` wird Sensor-CMD `0x32`.
   Leitungsauftrag mit einem Stream-ID-Byte, normalerweise 2.000 ms
   mutierender Service-Timeout. Die Service-Deadline bleibt getrennt.
2. In `fa_ec100.c:490` ruft der Auftrag vor der DMA-Übergabe
   `FA_SensorService_WireStarting()` auf. In
   `fa_sensor_service.c:483` folgt `FA_Stream_ControlWireStarting()`.
   Diese Funktion setzt in `fa_stream.c:658` das portweite Bit für
   unklaren physischen Zustand und die gebundene Quelle auf
   STARTING oder STOPPING. Auch ohne gebundene Quelle reicht das
   Bit für `FA_Stream_HasUnsettledStreams()`. `fa_ec100.c:534–536`
   übergibt das Ergebnis als `fastCapture` an `FA_RS485_Start()`.
3. `FA_RS485_Start()` prüft, dass der frühere TX-DMA-Auftrag und
   das vorherige UART-TXC abgeschlossen sind. RX-DMA wird vor
   TX-DMA für neun Byte gestartet. Der Zeitanker ist der atomar
   erfasste Zeitpunkt unmittelbar vor TX-DMA-Übergabe. TXC des
   aktuellen Requests startet kein neues RX-Fenster. SERCOM
   verwendet Hardware-TE für die Busübergabe. Der RX-Pfad ist zu
   diesem Zeitpunkt bereits vorbereitet. Pegel-/Turnaround-Zeiten
   wurden nicht gemessen.
4. `FA_RS485_Poll()` läuft im Porttask. Vor der Deadline beendet
   es die Erfassung bei RX-DMA-COMPLETE oder einem DMA-Fehler.
   Ein ACK mit acht Byte lässt den Neun-Byte-Descriptor offen.
   Bei der nächsten Abfrage ab Deadline stoppt die Erfassung.
   Der DMAC-Zähler wird erst nach dem Disable gelesen. Ein
   vollständiger ACK mit gültiger Länge kann dann noch verarbeitet
   werden. Die Hauptschleife bestimmt die reale Abbruchzeit mit.
5. Die EC100 prüft anschließend CRC, Sequenz und Antwortkommando
   in `FA_SensorProcessFrame()`, die Serviceantwort zusätzlich auf
   die Stream-ID. Ohne eindeutige Antwort nach einer übertragenen
   Mutation bleibt das Ergebnis unklar. Der Fehlerpfad hält
   Quarantäne und Eigentümerstatus fest. Das erklärt den beobachteten
   Zustand nach START und ist kein Nachweis eines bestimmten
   physikalischen Byteverlusts.

### Zeit- und Längenrechnung

Request 8 Byte, erfolgreicher ACK 8 Byte (`B1/B2`, die Stream-ID),
NACK 9 Byte (`7F`, ursprüngliches Kommando und Fehlercode). Pro Byte
zehn Bit bei 8N1, Frame-Overhead sieben Byte. `fa_rs485.c:224–254`
berechnet `min(Service-Timeout, ceil(17 × 10^7 / Baud) + Guard)`.
Eine absolute Deadline ab Aufruf kann das Fenster zusätzlich kürzen.

| Baudrate | Nominelles Fastfenster ab TX-DMA | Ideale Pause zwischen Request-Ende und ACK-Beginn bis zur Deadline |
|---|---:|---:|
| 500 kbit/s | 840 µs | 520 µs |
| 1 Mbit/s | 670 µs | 510 µs |
| 3 Mbit/s | 557 µs | 503,7 µs |
| 5 Mbit/s | 534 µs | 502 µs |
| 8 Mbit/s | 522 µs | 502 µs |

Die rechte Spalte zieht die ideale Drahtzeit von 8 + 8 Byte auf
Sollbaud ab. Sie ist keine gemessene Prozessierungszeit und berücksichtigt
keinen TX-DMA-Anlauf, GPIO-/Transceiver-Verzug oder Interruptbedarf.
Ein vollständiger Neun-Byte-NACK löst DMA-COMPLETE aus, ein
Acht-Byte-ACK erst mit Poll am Fensterende. Das Abschalten des schnellen
Fensters allein ließe den Acht-Byte-ACK im Normalfall bis zur bisherigen
Servicefrist von rund 2 s liegen.

### Sensorantwort

`app_protocol.c:892–942` sendet den Erfolgs-ACK erst nach Rückkehr
von `SensorManager_StartStream()` bzw. `SensorManager_StopStream()`.
Der START-Pfad sperrt den IIS3DWB-Mutex mit `osWaitForever`, setzt
den Streambuffer zurück, deaktiviert den FIFO, räumt den EXTI-Status
auf und aktiviert den FIFO mit Watermark und Timestamp-Konfiguration.
Dazu gehören das Abbrechen eines vorherigen FIFO-DMA-Transfers sowie
mehrere synchrone SPI-Registerzugriffe. Anschließend bindet der Sensor
Zeitbasis, Session und Restart-Flag, aktiviert den Buffer, weckt die
Streamtask und aktualisiert FIFO- und Sensordiagnose. Erst danach
wird der Mutex freigegeben und der Antwortframe an TX-DMA übergeben.

STOP sperrt denselben Mutex, bricht FIFO-DMA ab, deaktiviert Watermark,
Batching und Timestamp über SPI, schaltet FIFO auf Bypass, setzt
Streambuffer und Zustand zurück und publiziert die Diagnose. Erst
nach Freigabe des Mutex folgt der ACK. Die SPI-API verwendet 100 ms
als Transaktions-Fehlerfrist. Diese Frist und ein Mutex ohne Wartegrenze
ergeben keine garantierte Gesamtantwortzeit. Werte von 750 µs bis 5 ms
sind Teststimuli. Die reale Verteilung ist zu messen.

### Korrekturentwurf für EC100_3

Ausschließlich START/STOP als variable 8-/9-Byte-Steuerantwort
kennzeichnen. Die erste Fassung kann die schon vorhandene absolute
Servicefrist als Fehlerobergrenze beibehalten, mit sofortigem Abschluss
bei nachgewiesenen acht bzw. neun Byte. Ein engerer cmd-spezifischer
Grenzwert ist nach gemessener Sensorlatenz und Prüfung der
gleichzeitigen Quellen zu wählen. Je Port höchstens ein Wireowner.
Ein länger belegter Port kann bei ausbleibender Antwort die
FIFO-Revisit-Frist anderer Quellen desselben Ports beeinträchtigen.
Der andere Port darf weiterarbeiten. Beide Fälle vor Freigabe testen.

Der frühe Acht-Byte-Abschluss benötigt einen belastbaren
DMA-Fortschrittsnachweis. Ein Hardware-Blockgrenzen-Ereignis nach acht
Byte mit bereits vorbereiteter neunter DMA-Beat ist eine Möglichkeit,
wenn PLIB und SAME53-DMAC dies ohne CPU-Umschaltlücke abbilden.
Dann acht Byte nur bei passender Framelänge abschließen und den
Neun-Byte-NACK vollständig erfassen. DMAC-Schreibzustand, Restbytes,
UART-Fehler und unveränderte Frameprüfung verifizieren. Der aktuelle
`DMAC_ChannelGetTransferredCount()` ist im aktiven Transfer kein
verlässlicher Cursor. Pufferinhalt allein oder ein künstliches
Neun-Byte-ACK sind keine ausreichende Abschlussbedingung.
FastCapture für Burst-/Prozesspfade und die bestehenden Zustands-,
CRC-, Sequenz-, Kommando-, Stream-ID- und Wiederanlaufschutzregeln
bleiben beim Vorschlag bestehen. Das Empfangsfenster **nach**
Korrektur ist noch kein Build- oder Messwert.

## B · Baudratenerzeugung

EC100 SERCOM1 und SERCOM4 beziehen den Core-Takt über PCHCTRL 8 bzw.
34 aus GCLK1, FDPLL0 120 MHz geteilt durch zwei. Beide
`SerialSetup()`-Funktionen wählen die höchste rechnerisch passende
Abtastung 16/8/3 und setzen BAUD sowie `CTRLA.SAMPR=0/2/4`. Die
Anwendung wartet auf echtes TXC, leert den Empfangspfad, konfiguriert
neu und aktiviert RX. Der Sensor verwendet USART2 mit SYSCLK
`25 MHz / 5 × 68 / 2 = 170 MHz`, Prescaler DIV1, 16×, Mehrfachabtastung,
FIFO aus. `RS485_ApplyBaud()` bricht RX ab, leert Puffer, ruft
`HAL_RS485Ex_Init()` mit unverändertem Oversampling und DE auf und
startet `ReceiveToIdle_DMA` neu.

EC100 BAUD entspricht `65536 − floor(65536 × S × Baud / 60 MHz)`.
STM32 BRR entspricht der auf Ganzzahl gerundeten Division bei 16×.
Die folgenden Istwerte sind aus den Konfigurationen berechnet. Register
oder Flanken am laufenden Gerät wurden nicht gelesen.

| Soll bit/s | SAME53 SAMPR / BAUD | SAME53 rechnerisch bit/s | STM32 BRR (16×) | STM32 rechnerisch bit/s |
|---|---|---:|---:|---:|
| 500.000 | 0 / 56.798 | 499.992,37 | 340 | 500.000,00 |
| 1.000.000 | 0 / 48.060 | 999.984,74 | 170 | 1.000.000,00 |
| 3.000.000 | 0 / 13.108 | 2.999.954,22 | 57 | 2.982.456,14 |
| 5.000.000 | 2 / 21.846 | 4.999.923,71 | 34 | 5.000.000,00 |
| 8.000.000 | 4 / 39.322 | 7.999.877,93 | 21 | 8.095.238,10 |

Der Abstand bei 8 Mbit/s beträgt **1,192 %** bezogen auf die EC100.
Das SAM-D5x/E5x-Datenblatt nennt für den SERCOM-Core-Takt bis zu
100 MHz in den Bedingungen der Tabelle 54‑6. Bei den konfigurierten
60 MHz liegt die arithmetische 3×-Obergrenze bei 20 Mbit/s.
Der idealisierte 8N1-Empfangsbereich nach SAM-Formeln und `SAMPA=0`
beträgt bei 3× etwa 96,43 bis 103,45 % der lokalen Rate.
Dies ist eine Abtastgrenze unter idealisierten Bedingungen.
[Microchip SAM D5x/E5x, Operational Range](https://ww1.microchip.com/downloads/en/DeviceDoc/SAM_D5xE5x_Family_Data_Sheet_DS60001507F.pdf#page=839) · [Clock Limits](https://ww1.microchip.com/downloads/aemDocuments/documents/MCU32/ProductDocuments/DataSheets/SAM-D5x-E5x-Family-Data-Sheet-DS60001507.pdf#page=1861)

Für STM32 8N1, 16×, Mehrfachabtastung und BRR mit nichtnull
niedrigem Nibble nennt RM0440 Tabelle 375 eine Toleranz von 3,33 %.
Die 1,192 % allein liegen innerhalb der rechnerischen Bereiche.
Oszillatortoleranz, Leitung und Flankenasymmetrie verbrauchen
weitere Reserve. Das bestätigt keine elektrische Freigabe.
[ST RM0440, UART-Toleranz](https://www.st.com/resource/en/reference_manual/dm00355726.pdf#page=1710)

Sensor-DE ist aktiv high, DEAT und DEDT je vier Abtastperioden,
bei 8 Mbit/s je rund 31 ns. PA1/PA2/PA3 sind mit
`GPIO_SPEED_FREQ_LOW` konfiguriert. Besonders bei kurzer Bitzeit
sind Flanken, Terminierung, Treiberfreigabe und Tristate zu messen.
Der Sensor startet den Wechsel nach dem alten TX-Complete und
nimmt den RX-DMA vor Confirm neu in Betrieb. Ein bestätigter Probe
belegt keine ausreichende Reserve für Folgeframes. Über USART- und
DMA-Fehlerflags, RX-Overflow und DE/RE-Timing der zwei Richtungen
lässt sich die Störung eingrenzen. Für 8 Mbit/s keine Clock- oder
GPIO-Änderung ohne diese Messung.

## Tests, Build und nächste Hardwaremessung

Der zusätzliche Hosttest `tests/ec100_rs485_capture_baseline.c`
kompiliert das unveränderte Produktionsmodul mit dem bestehenden
DMAC-Mock. **3.833 Assertions** über beide Ports, alle fünf Zielraten,
beide Kommandos, 8-/9-Byte-Frames, fehlende und partielle Antworten,
750/1.500/3.000/5.000 µs und parallel aktive DMA-Captures.
Die verzögerten Antworten fallen bei regulär laufendem Poll aus
dem bestehenden Fenster. Ohne FastCapture wartet der kurze ACK
bis zum unveränderten absoluten Timeout. Der Test prüft Framegrenzen
auf Transportebene. CRC, falsche Sequenz, Stream-ID, Servicezustand,
quarantänisierte und mehrfache Aufträge liegen in der höheren Schicht.

Auf dem AI7020 liefen alle elf dokumentierten C-Suite-Varianten
mit GCC erfolgreich (Core, Mapper, reduzierte Mapper-Grenze,
Local, Transport, Stream, Service, zwei CoE-Varianten, Diagnose
und SSC-SDO). Für Diagnose und SSC-SDO
wurde im temporären Hoststub die 32-Bit-Breite an Linux LP64
angepasst. Die Produktionsquellen blieben bytegleich. Die
Windows-Stagingprüfung wurde hier nicht ausgeführt.

Reproduktion des gezielten Tests vom TestToolkit-Verzeichnis aus.

```bash
ref=$(realpath ../FA_SensorBox_EC100_FW/ethercat-master)
src="$ref/apps/ethercat_counter_foe_app/firmware/src"
test_dir="$ref/tests/ec100_host"
out=$(mktemp -d build/rs485-source-review-XXXXXXXX)
ln -s "$src/fa_rs485.c" "$out/fa_rs485_under_test.c"
cc -std=c11 -Wall -Wextra -Werror -I"$out" -I"$test_dir" \
  -I"$test_dir/rs485_stubs" -I"$test_dir/stubs" -I"$src" \
  tests/ec100_rs485_capture_baseline.c -o "$out/control-baseline"
"$out/control-baseline"
```

Dieser Auftrag änderte im TestToolkit den Hosttest und diesen Bericht.
Die AGENTS.md gibt den EC100-Referenzbaum ausschließlich lesend frei.
Für die Firmwarekorrektur, deren vollständige Negativtests und den
Production Clean and Build ist eine schreibbare Firmware-Arbeitskopie
mit XC32 nötig. XC32 war auf dem AI7020 nicht im PATH. Es gibt keine
neuen ELF/HEX- oder Schutzprüfungsergebnisse. Der bisher vom Entwickler
dokumentierte Production-Stand lag bei 122.569 B Flash und 102.987 B RAM.
Ein Vorher-/Nachher-Vergleich steht aus.
[Production-Referenz](EC100_SCHEDULER_PRODUCTION_VALIDATION.md)

Für die nächste Hardwaremessung erst bei 5 Mbit/s die Zeit vom
letzten Request-Stopbit bis zum ersten und letzten ACK-Byte beider
Kommandos erfassen. Parallel EC100 RX-DMA aktiv, TXC, Capture-Ende,
Sensor-DE und den differentiellen Bus beobachten. Nach freigegebener
Korrektur gezielt das Profil Port 1 / ID 0 / Slots 0–1 / 2 ms prüfen,
mit bestätigtem START und STOP, 10 s lückenlosen Rohdaten und danach
60 s. Leitungsmessung zur 8-Mbit/s-Frage separat mit regulären Abfragen
an beiden Ports durchführen.

Lokales Testlog `build/rs485-source-review-pgxLbqel/control-baseline.log`.
