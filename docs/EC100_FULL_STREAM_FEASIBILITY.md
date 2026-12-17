# EC100 mit zwei Sensorports · Entscheidung für FA TestToolkit V0.3.0

**Stand 17.12.2026 auf AI7020-8.** Der unveränderte IgH-Master überträgt
das vollständige Prozessabbild. Mit dem aktuellen PDI-Pfad der EC100 ist
der gleichzeitige Betrieb von XYZ, PCM und MAG an beiden Ports bei voller
Rate **nicht möglich**. Die acht Slots und die vorhandene Hardware bleiben
die Entwicklungsbasis. Der nächste Schritt liegt bei EC100_3.

| Entscheidung | Ergebnis | Beleg |
|---|---|---|
| A · IgH-Segmentierung | Auf der Hardware nachgewiesen | 2.264 Byte, OP, WKC 3/3, alle acht leeren Slots bei 20 ms zyklisch empfangen |
| B · PDI bei 2 ms | Ziel verfehlt | SM3 allein benötigt bis zu 7,10568 ms. Es fehlen 5,10568 ms vor weiteren Firmwarekosten. |
| C · Sechs Quellen | Keine Freigabe | Slot- und Leitungsbandbreite reichen rechnerisch. PDI und maximale Task-Abstände müssen die Zeitgrenzen gleichzeitig einhalten. |

## Was die Hardware belegt

Der [fixierte IgH-Stand](IGH_INSTALL_AI7020.md) aus `stable-1.7` löst die
Grenze von 1.6.14 mit einem LWR über 4 Byte und zwei LRD über 1.486 und
774 Byte im selben SM3-FMMU. Zwei Läufe lieferten 3.624 vollständige
OP-Zyklen. Ab dem zweiten gültigen Zyklus jedes Laufs wurden alle acht
Nutzdatenbereiche 3.622-mal bis Byte 2.263 nachweislich überschrieben.
Keine WKC-Fehler, OP-Verluste, verlorenen Frames oder verpassten Perioden.
Ein Sendeintervall lag während PREOP außerhalb der Toleranz.

Die Standard-Domain lief vor und nach dem Test mit 216 Byte. Ein aktiver
MAG-Stream auf Port 1 lieferte bei 5 ms 28 von 28 veröffentlichten Records
mit 896 fortlaufenden Samples. STOP und UNROUTE wurden bestätigt.
Die Acht-Slot-Läufe dienten dem Transportnachweis ohne aktive Quellen.
Ein 2-ms-Lauf oder ein gleichzeitiger Betrieb aller sechs Quellen wurde
wegen der gemessenen PDI-Zeit nicht gestartet.

## Erforderliches Profil

Pro Port ergeben 26.667 × 6 Byte XYZ, 24.000 × 2 Byte PCM und 100 × 6 Byte
MAG je Sekunde **208.602 Byte/s**. Beide Ports benötigen bei vollen Bursts
417.204 Byte/s und rund 2.173 Records/s. Je Port sind zwei Slots für XYZ,
einer für PCM und einer für MAG erforderlich. Die beiden XYZ-Slots begrenzen
die Periode auf höchstens 2.399 ganze µs. Ziel sind **2 ms**.
Mit 64 Byte Header und 192 Byte Payload je Slot sind dann 4.000 Records/s
und 768.000 Nutzbytes/s verfügbar. Auf 100-Mbit/s-EtherCAT ergeben sich
rechnerisch 9,792 Mbit/s je Richtung, mit 50 % Zuschlag 14,688 Mbit/s.

Die Sensorentwicklung hat 0,5/1/3/5/8 Mbit/s, Baudwechsel und Triple-Stream
dokumentiert. 10 Mbit/s sind für V1 offen. Für die Vollprüfung sind
**8 Mbit/s je Port** anzusetzen. Die Firmware kalkuliert damit bei 500 µs
Antwortreserve 66,03 % Portlast. Beide Anschlüsse blieben hier bei
500 kbit/s. Dauerbetrieb beider Ports bei 8 Mbit/s und die vollständige
Übertragung bis zum Gateway stehen als Hardwarequalifikation aus.

## Konkreter Auftrag an EC100_3

1. **Zeitanteile trennen.** Die frischen SSC-Maxima in `0x1C33:06` waren
   7.105,68 und 7.105,60 µs. Bei 20 ms bleiben nominell 12.894,32 µs vor
   weiteren Kosten. Die ideale SPI-Zeit für 2.260 Byte bei 20 MHz beträgt
   904 µs, mit Kommando 905,2 µs. Mit GPIO und Logikanalysator Mapping,
   ESC-Schreibdauer, Lücken auf SCK, Interrupts und Task-Abstände einzeln
   messen. Die Differenz von 6.200,48 µs lässt sich bisher nur insgesamt
   beziffern.
2. **Den bestehenden Direct-Mode-Schreibpfad beschleunigen.**
   `ECAT_Lan9255_SPIWrite` wartet heute für jedes der 2.260 Datenbytes
   separat auf die QSPI-PLIB. Einen von Microchip unterstützten
   zusammenhängenden Transfer unter demselben Chip Select prüfen.
   DRE/TXC-Interruptlast auch bei Blockaufrufen messen. DMA nur bei
   belegter Kompatibilität einsetzen. AL-Event, Adressierung, Dummyzyklen,
   tatsächliches Transferende, Pufferkonsistenz, SM-Epoche, Watchdog und
   parallele UART-DMA schützen. Takt und Architektur zunächst beibehalten.
3. **Beide Zeitgrenzen erfüllen.** Die Firmware verlangt nach Aufrundung
   höchstens 1.999 µs für SM3, also mindestens Faktor 3,555. Als
   Entwicklungsziel mit Reserve schlage ich **höchstens 1.500 µs**
   (Faktor 4,74) vor. Von 500 µs nomineller Reserve bleiben bei 1.799 µs
   kürzester tolerierter Periode 299 µs. Nach illustrativ 102 µs für SM2
   wären es 197 µs für weitere zeitkritische Arbeit. Die Maxima wurden
   getrennt erfasst. Den Gesamtpfad unter Last messen. Die 500 µs
   RS485-Antwortreserve gilt separat je Auftrag.
4. **Task-Abstände einschließlich Anlauf begrenzen.** Für PCM bei 8 Mbit/s
   muss `max(PDI, maxTaskGapUs)` nominal unter 2.267 µs liegen, beim
   beobachteten PCM-Takt auf Port 2 unter 2.217 µs. Der historische
   FAAD-Wert von 11.517 µs und das aktuelle verwandte F100-Maximum von
   14.829 µs erfordern eine Prüfung der längsten Unterbrechungen.
   Die Zulassungsprüfung beibehalten und den internen Maximalwert messen.
5. **Auf der Hardware abnehmen.** Nach jeder Änderung des Plans mit 0/1/4/8
   Slots frisch messen. Erst bei ausreichender Reserve bei 2 ms beide
   Ports mit allen sechs Quellen und voller Rate unter Service-Last prüfen.
   Über die LRD-Grenze in Slot 4 konsistente Daten, OP/WKC, Zyklusreserve,
   Sequenzen, Queue-Füllstände, Aussetzer, CRC/DMA, STOP und Wiederanlauf
   einschließlich mehrstündigem Betrieb belegen.

[Messprotokoll](EC100_STREAM_VALIDATION.md) ·
[Rechenweg und Firmwarequellen](EC100_STREAM_VALIDATION.md#full-profile-budget-calculations)
