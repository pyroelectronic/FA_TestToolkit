# EC100 hardware validation on AI7020-8 · V0.3.0

**2026-12-17, Gate A.** The EC100 exchanged all eight idle streaming PDOs
in OP at 20 ms. Two runs yielded 3624 complete OP exchanges, including
3622 verified overwrites of every idle payload through domain byte 2263.
The [PDI and product assessment](EC100_FULL_STREAM_FEASIBILITY.md)
explains why this result does not qualify 2 ms or six active sources.

The [native build and rollback](IGH_INSTALL_AI7020.md) used the unmodified
official IgH stable-1.7 revision `3d929d3f755695ff86db1f764f31b8d562b03292`.
The 1.7 CLI, library, ec_master and ec_generic ran on the same Jetson,
kernel, LAN743x LAN2 (100 Mbit/s full duplex) and three-slave bus as the
1.6.14 reference below. Master 0 found the EC100 at position 0
(`0x125F / 0x100 / 1`). The F901 v1.0 signature and online mapping matched
the copied V0.4.0 sources. Object 0x100A still reported `0.0.1`, which
cannot identify a flashed source revision. Independent CLI snapshots
showed EC3A-IO1632 and UR20-FBC-EC in PREOP. Neither had a domain mapping.
The only output was the EC100 trigger at offset 0, always four zero bytes.

## Reproduction and measurements

Run one command at a time from the project root after checking the master
and PREOP. No CPU pinning, DC synchronization or RT scheduling was used.

```bash
build/fa-testtool --seconds 5
build/fa-testtool --mag --cycle-us 5000 --seconds 6 --samples
build/fa-testtool --slots 8 --cycle-us 20000 --seconds 15
build/fa-testtool --slots 8 --cycle-us 20000 --seconds 10
build/fa-testtool --seconds 5
```

| Run | Domain B | Cycle µs | Elapsed s | Cycles / valid OP | Interval min / mean / max µs | Max jitter / delay µs |
|---|---:|---:|---:|---:|---:|---:|
| baseline | 216 | 5000 | 5.000 | 1000 / 947 | 4785.0 / 5000.0 / 5226.8 | 226.8 / 288.0 |
| mag | 472 | 5000 | 23.605 | 4721 / 4578 | 4804.1 / 5000.0 / 5228.2 | 228.2 / 228.2 |
| eight | 2264 | 20000 | 52.641 | 2632 / 1938 | 19202.8 / 20000.5 / 22221.8 | 2221.8 / 2221.9 |
| pdi | 2264 | 20000 | 35.240 | 1762 / 1686 | 19849.1 / 20000.0 / 20150.9 | 150.9 / 151.0 |
| restore | 216 | 5000 | 5.000 | 1000 / 948 | 4765.2 / 5000.0 / 5249.9 | 249.9 / 309.2 |

Elapsed times cover the periodic loop including startup and concurrent
CoE operations. All five runs returned 0 with WKC 3/3 in OP. There were
zero missed periods, failed cyclic API calls, post-start WKC failures,
OP losses, link losses or slave count changes. Master TX errors and lost
frames and LAN2 errors and drops stayed zero. The explicit runs showed no
increase in UART, CRC, DMA or timeout errors. IgH logged the usual missing
application time warning at startup. No unmatched datagrams appeared.

In the cold eight-slot run a single 22387.4 µs interval between send
returns exceeded ±10% during PREOP. It took 694 cycles to reach OP plus
50 complete exchanges to arm the test, close to the old 15 s timeout.
The repeat used the revised startup allowance of 15 s plus 750 periods
for more than four slots. Its send intervals spanned 19820.4–20237.3 µs.

The MAG regression used P1 ID 2, IIS2MDC at 100 Hz, 32 × 6 B per block.
ROUTE generation 1, START, active STATUS (session 1332817613), STOP,
inactive STATUS and UNROUTE generation 2 were verified. The EC100 received
28 blocks and published 28 records. All 28 decoded in order, 896 samples
[0,896), including 19 records / 608 samples in the 6005 ms acquisition
window. Queue high-water was 1/32. The initial restart explained the one
unknown-gap indication. No subsequent gap, loss or overrun was detected.
The stopped sensor reported nextSample 932. Continuity covers the delivered
records only, with no assertion about draining the sensor at STOP.

## Eight-slot mapping and evidence of reception

Both runs started with the four standard inputs. PREOP assignment and OP
readback of 0x1C13 gave the same 12 indices in this order. The application
compared the fixed mapping entries over CoE and checked all 285 registered
byte and bit positions, including SM2 and the 13-bit padding.

| SM | PDOs | Length per PDO (B) | Domain offsets (decimal) |
|---|---|---|---|
| 2 | 0x1601 | 4 | 0 |
| 3 | 0x1A00, 0x1A10, 0x1A11, 0x1A12 | 4, 88, 88, 32 | 4, 8, 96, 184 |
| 3 | 0x1A20–0x1A27 | 256 each | 216, 472, 728, 984, 1240, 1496, 1752, 2008 |

Read-only checks in a second terminal during OP used the following commands.

```bash
ec=build/igh-1.7/bin/ethercat
"$ec" slaves
"$ec" domains -v
"$ec" reg_read -p 0 0x0600 32
"$ec" reg_read -p 0 0x0810 16
"$ec" master
journalctl -k --since "09:07:35" | grep EtherCAT  # adjust to test start
```

The ESC registers showed enabled FMMU0 write, logical 0, length 4,
physical 0x1100, and FMMU1 read, logical 4, length 0x08D4 (2260),
physical 0x1400. Both covered bits 0–7 at their boundaries. SM2/SM3 were
enabled at the same physical addresses and lengths. A single input FMMU
spanned both LRDs. The kernel reported these datagrams in each run.

| Command | Logical address | Bytes | Domain range | WKC contribution |
|---|---:|---:|---:|---:|
| LWR | 0x0000 | 4 | 0–3 | 1 |
| LRD | 0x0004 | 1486 | 4–1489 | 1 |
| LRD | 0x05D2 | 774 | 1490–2263 | 1 |

IgH calculated expected WKC 3 from these three datagrams. The small
domains used one LRW with contributions 2 + 1. The application requires
`EC_WC_COMPLETE` and a nonzero counter, then retains that first complete
value for comparison and display. See the pinned [domain implementation](https://gitlab.com/etherlab.org/ethercat/-/blob/3d929d3f755695ff86db1f764f31b8d562b03292/master/domain.c#L724).

Slot 4 crosses the split, with its last six bytes in the second LRD.
After the first valid OP exchange, the test filled only the eight local
192-byte input payloads with 0xA5 after send and immediately before each
receive. IgH copies LRD responses into the mapped memory during receive.
An idle EC100 returns zeros. A nonzero byte fails the check and is cleared
before queueing. Headers are decoded separately. In the first run all
1937 probes succeeded, in the second all 1685 succeeded. Every slot had
1938 and 1686 valid empty headers respectively, zero source records and
zero errors. Independent 2264-byte CLI snapshots also showed all eight
idle records through byte 2263. This proves refresh of the received image.
It does not demonstrate new sensor samples or constitute a packet capture.

## Fresh SSC measurements and shutdown

Each explicit run used 0x1C32:01 = 1, 0x1C33:01 = 0x22 and 0x820F:01
equal to the requested cycle in µs, with 0x820F:02 = 500 µs. After OP,
50 complete exchanges and assignment readback, writing 1 to 0x1C33:08
started a fresh measurement. Final values follow. Sync error, missed SM
and too-short cycle counters read zero.

| Run | SSC min 1C33:02 ns | SM3 max 1C33:06 ns | SM2 max 1C32:06 ns | F100:07 / :08 last / lifetime max µs |
|---|---:|---:|---:|---:|
| mag | 4826720 | 1516160 | 101040 | 553 / 3662 |
| eight | 19780120 | 7105680 | 101640 | 7968 / 14781 |
| pdi | 19761840 | 7105600 | 102000 | 7993 / 14829 |

The first eight-slot read was 7104640 ns and rose to 7105680 ns. The
repeat read 7105600 ns twice. The static 1C33:05 value of 100000 ns gives
no estimate of the actual copy time. F100 maxima span earlier activity.

The final baseline confirmed the restored 216-byte domain. At 09:11:08
CET master 0 was idle and inactive with LAN2 up and all three devices in
PREOP. The four standard inputs, sync 1/0x22, measurement off, cycle policy
1000 µs, guard 500 µs and automatic baud limit 8000000 were restored or
unchanged. Both links read 500000 bit/s. Both service states, active and
unknown masks and all eight route states read zero.

Local evidence is kept outside version control under `build/v03-<run>.*`
using the table names (`.log`, `.kernel`, `.slaves`, `.domain`, `.before`,
`.after` and for eight slots `.fmmu` and `.sm`), plus `build/v03-final.txt`.

## Full-profile budget calculations

These are calculations for both ports, each carrying all three sources.
Source paths below are relative to the read-only EC100 snapshot listed
in [Scope and evidence](#scope-and-evidence). C files are under
`apps/ethercat_counter_foe_app/firmware/src/`. The P1 capabilities in
the MAG run returned 32 samples/block for each source and the following
nominal rates. Apply the same nominal rates to both boards for sizing.

| Per port | Samples/s | B/sample | B/s | Blocks per request | Records per request | Records/s | Slot masks P1 / P2 (decimal) |
|---|---:|---:|---:|---:|---:|---:|---|
| XYZ | 26667 | 6 | 160002 | 4 | 4 | 833.34375 | 3 / 48 |
| PCM | 24000 | 2 | 48000 | 3 | 1 | 250 | 4 / 64 |
| MAG | 100 | 6 | 600 | 1 | 1 | 3.125 | 8 / 128 |
| Total per port | | | 208602 | | | 1086.46875 | |
| Both ports | | | 417204 | | | 2172.9375 | |

`fa_stream.c:447–488,548–613` selects bursts and checks admission.
The table assumes full responses. Partial PCM bursts increase records/s.
At 2 ms each slot provides 500 records/s. Two XYZ slots give 64 samples
per cycle, allowing at most 64/26667 s or 2399 whole µs. A 2 ms period
uses 83.33% of each XYZ pair. Dedicated PCM and MAG slots cannot donate
their unused cycles. Eight slots at 20 ms carry only 400 records/s.

For 100 Mbit/s full duplex at 2 ms the domain alone is 9.056 Mbit/s.
The ordered LWR, full LRD and final LRD require three frames with normal
MTU and the pinned [IgH frame packing](https://gitlab.com/etherlab.org/ethercat/-/blob/3d929d3f755695ff86db1f764f31b8d562b03292/master/master.c#L1077).
For a process-only frame count `max(46, 2 + 10 + data + 2) + 38` bytes
including EC header, datagram header, WKC, Ethernet padding, preamble,
MAC, FCS and interframe gap. This gives 84 + 1538 + 826 = 2448 bytes per
direction per period, or 9.792 Mbit/s. Allowing an illustrative additional
50% for other traffic gives 14.688 Mbit/s per direction. This estimate
does not bound mailbox bursts, turnaround latency or scheduling jitter.

### RS485 per port

`docs/FA_SENSOR_PROTOCOL_V1.md` §§10, 19, 20 documents qualification at
0.5, 1, 3, 5 and 8 Mbit/s, fallback, ACK/confirm/rollback, BLOCK/BURST
and triple-stream operation. It leaves 10 Mbit/s and a final multi-hour
8 Mbit/s soak open. The six-source case in
`docs/EC100_V0_4_0_INTEGRATION.md:214–227,447–466` used synthetic
8 Mbit/s, 1 ms and 50 µs PDI. The present bench stayed at 500 kbit/s.

For half-duplex 8N1 the firmware budgets 828, 252 and 247 wire bytes per
full request/response (768+60, 192+60, 192+55). This gives 2.363 Mbit/s
per port, 2.473 Mbit/s including 100 process and three status polls per
second before management and guards. Reproduce admission in µs with
`J(n) = ceil(n × 10000000 / baud) + 500`, `P = J(106)`, `S = J(151)`.
The load is `100 × (P + S) + 3 × S + Σ ceil(J(bytes) × Hz / samples)`
with 128, 96 and 32 samples respectively. It reserves a management job
per 10 ms in addition to the process poll. The ceiling is strict.

| Mbit/s | Required µs/s | Below 1000000 | PCM limit on max(PDI, task gap), µs |
|---:|---:|---|---:|
| 0.5 | 5580772 | no | — |
| 1 | 2956502 | no | — |
| 3 | 1207126 | no | — |
| 5 | 857086 | yes | <930 |
| 8 | 660342 | yes | <2267 |

Use the previously observed capacities XYZ 12, PCM 10, MAG 8 blocks as
sizing assumptions. Verify them and the actual rate per source on both
ports for admission. At 8 Mbit/s P = 633, S = 689 and the three jobs take
1535, 815 and 809 µs. One round costs P + 4S + all three jobs = 6548 µs
before the larger of measured PDI and internal `maxTaskGapUs`. For PCM
the next visit must precede the (10−1) × 32 / 24000 s buffer limit.
Thus `6548 − 815 + 4000 + max(PDI, maxTaskGapUs) < 12000` in µs.
XYZ allows <3386 µs, MAG <1914261 µs. At the P2 PCM status rate previously
observed (24147.727 Hz, 251.539 records/s) the 8 Mbit/s load rises to
661597 µs/s and PCM requires <2217 µs. At 5 Mbit/s it requires <880 µs.
Use **8 Mbit/s per port** for qualification.

`fa_stream.c:263,503,601–611,1320–1328` retains the worst task gap since
initialization, including startup. F100:08 is a related lifetime task
metric. It cannot replace the exact admission counter available in FAAD
on rejection. The historical FAAD value was 11517 µs. A new measurement
of SM3 alone does not clear or qualify this limit.

### PDI source trace

`slave_stack/ecatappl.c:226–261,441–476` times APPL_InputMapping plus
HW_EscWriteIsr, compensates for clock read overhead and retains the
maximum. Separate output mapping, ECAT_Application, surrounding ISR and
other tasks also need time. `fa_ethercat.c:388–424,490–504` and
`fa_stream.c:1112–1194` cover serialization, plan evidence, cycle
tolerance and publication of all eight slots, including idle slots.
The earlier four-slot idle maximum of 3907.92 µs and the current 7105.68 µs
imply about 799.44 µs per extra slot across these runs.

Under `config/same53_lan9255_evb/`, see the following paths.

- `initialization.c:87–99` and `peripheral/qspi/plib_qspi_spi.c:65–68,155–173,232–339`
  identify the 20 MHz single-SPI path and DRE/TXC completion handling.
- `driver/lan9255/drv_lan9255.c:1426–1437` and
  `driver/lan9255/drv_lan9255_ecat_util.h:93–103` select the Direct write path.
- `driver/lan9255/drv_lan9255_ecat_util.c:467–580,990–995,1074–1094`
  shows one chip select, a three-byte command/address exchange including
  AL event capture, then 2260 separate one-byte spiWrite calls, each
  followed by synchronous completion and busy checks. With zero calculated
  write dummy bytes this is 2261 submissions. The 6200.48 µs difference
  from the ideal 905.2 µs including command covers all software, mapping,
  interrupts and bus gaps. Their individual shares require instrumentation.

---

# Historical EC100 multi-stream validation · V0.2.0 with IgH 1.6.14

The following instructions and four-slot limit refer to the tagged
V0.2.0 application and IgH 1.6.14 only. Use the matching saved binary
and CLI for a rollback.

**Recommended reproduction** on the tested host is
`build/fa-testtool --mag --cycle-us 5000 --seconds 60 --samples`.
The 5 ms run delivered 197/197 records across the session. Both ports also
streamed concurrently with four slots at 5 ms. All eight optional PDOs
were assignable, but the installed master can exchange at most four in
this layout. See [the datagram evidence](#the-eight-slot-question),
[source admission](#admission-of-different-stream-types) and
[timing table](#timing-across-service-runs).

## Scope and evidence

Tests on 2026-12-16 used the existing Jetson Orin Nano 4 GB, Ubuntu 22.04.5
ARM64, kernel `5.15.148-tegra`, IgH 1.6.14, ec_generic and unmanaged LAN2
(80:34:28:42:00:db). No installation or network changes. Master 0 detected
the EC100 at position 0, vendor 0x125F, product 0x100, revision 1. Only this
slave has a configuration and FMMUs in the application. EC3A-IO1632 and
UR20-FBC-EC were in PREOP during independent CLI checks. SM2 is always
four zero bytes. There is no DC synchronization.

The read-only firmware snapshot is
`/home/friedrich/friedrich-projects/workspace/project/apps/FA_SensorBox_EC100_FW/ethercat-master`.
The V0.4.0 contract comes from its AGENTS.md, docs/EC100_V0_4_0_DESIGN.md,
docs/EC100_V0_4_0_INTEGRATION.md and the following files under
`apps/ethercat_counter_foe_app/firmware/src/`.

- `fa_stream.c/.h`, `fa_coe.c/.h`, `fa_ethercat.c/.h`, `fa_sensor_service.c`
- `slave_stack/sample_appObjects.h`, `slave_stack/eeprom.h`, `slave_stack/ecatappl.c`,
  `slave_stack/coeappl.c`, `slave_stack/objdef.c`
- `slave_stack/lan9255/Friedrich_Automation_SensorBox_EC100.xml`

All 224 optional entries matched between the active ESI and SSC. Each ESI
TxPDO is fixed and optional. Snapshot SHA-256 fingerprints follow.

| File | SHA-256 |
|---|---|
| fa_stream.c | `cb0561f5072028732e7b7083fe8d0a57ce91120b11477c0ea4567c22eb28f21b` |
| Active ESI | `58ca17af3eea35594ddc20abd2b8168db436eebbb7f423bd4ae8407339571332` |
| sample_appObjects.h | `10652311bef932d5d972c836be9ada8e77f4ddca534232f890924132a743a12b` |

Online 0x100A returned `0.0.1`. The functional signature matches V0.4.0.
F901 reports interface 0x0100, eight slots, 64 + 192 bytes per record,
four default TxPDOs, 2260 bytes maximum SM3, sync modes 1/0x22 and a
32-record queue. All assigned PDO descriptions were read through CoE.
This identifies the tested interface. The exact flashed build and its
relationship to the current Windows project cannot be inferred from it.

## Procedure

Build with `make` on the gateway. Use [the CLI examples](../README.md).
Inspect `build/igh/bin/ethercat master` and `build/igh/bin/ethercat slaves`
before and after each run. Inspect `build/igh/bin/ethercat domains -v`
during cyclic exchange and `journalctl -k --since "HH:MM:SS" | grep EtherCAT`
for the actual kernel datagrams. Lost frames and TX errors are separate
master CLI readings. The cyclic ecrt API reports domain WKC and bus state.

1. Reserve master 0, require unique EC100 identity and PREOP. Check service,
   active and unknown masks and route ownership. Save the original volatile
   assignment and policy. In these tests the initial values were four
   standard inputs, sync 1/0x22, policy 1000 µs, guard 500 µs, measurement off.
2. Keep 0x1C12 = 0x1601. In PREOP write 0x1C13 count zero, ordered entries,
   then count. Read back the entire list. Compare every fixed entry with
   the source definitions. Configure the matching local IgH descriptors
   and check all returned domain byte and bit offsets including padding.
   No fixed 0x1Axx object is downloaded. Each slot adds 28 entries mapped
   to 0x6100 + slot. Domain offsets are 0, 4, 8, 96, 184 for the baseline
   and 216 + 256 × slot for the optional inputs.
3. For transmittable domains wait for OP and 50 complete exchanges. Verify
   0x1C13 again. Start fresh SSC measurement with 0x1C33:08 = 1. Read
   0x1C33:06 including ESC write, sync flags and actual policy. Recheck
   before each START and before STOP. 0x1C33:02 is the SSC cycle minimum.
   Firmware separately checks recent SM2 timing, measured plan version,
   publication state and transport resources at admission.
4. Use B000/B010 and B001/B011 on a separate control thread. Check sensor
   and descriptor generations, original capabilities (0x03), route (0x30)
   and 0x8200+slot readback. Correlate accepted/completed transaction,
   operation, object, status and result before ACK. READ_STREAM_STATUS
   (0x34) joins 96 + 40 bytes of one 136-byte snapshot. Check inactive
   status, request START (0x32), then verify the active source and session.
   A rejection is logged before ACK, including any 48-byte FAAD evidence.
5. The cycle thread examines each OP/WKC-complete slot without I/O.
   Decode quality, counters, generation, session, fragment metadata and
   signed little-endian samples. Count a record only once. Check ascending
   slot order per source and continuity across records. Report raw units.
   MAG has no valid native timestamp. A first STREAM_RESTART with matching
   unknown-gap and session-change bits is counted separately. Subsequent
   gaps, missing samples, overruns or inconsistent counters fail validation.
6. Read live queue and active masks. Stop (0x33) in reverse order, confirm
   inactive status, compare A100..A107 and A002/A012 counters before
   unroute (0x31). Verify return to PREOP and saved settings. Never repeat
   a mutation with unknown outcome. If cleanup cannot be verified, inspect
   B001/B011, A002/A012, 8200..8207 and 1C13 before further operation.

## Timing and assignment-only measurements

Run `build/fa-testtool --slots N --seconds S --cycle-us U` with the values
below. No routes or starts. All active tests reached OP with WKC 3/3,
zero post-start WKC failures, OP losses, missed periods and IgH API errors.
Empty slots reported zero records. Master TX errors and lost frames were
zero before and after each run. Captured min/mean/max and jitter include
startup and the control transactions. The machine is non-RT.

| Slots | SM3 / domain B | U / S | All cycles / valid | dt min / mean / max µs | Max jitter / late µs | SSC input max µs |
|---:|---:|---:|---:|---:|---:|---:|
| 0 | 212 / 216 | 4000 / 2 | 1412 / 1360 | 3784.5 / 4000.0 / 4223.7 | 223.7 / 284.4 | 707.76 |
| 1 | 468 / 472 | 4000 / 3 | 1781 / 1726 | 3859.6 / 4000.3 / 4542.4 | 542.4 / 542.4 | 1509.92 |
| 2 | 724 / 728 | 4000 / 3 | 1963 / 1817 | 3906.4 / 4000.1 / 4211.1 | 211.1 / 211.1 | 2309.04 |
| 3 | 980 / 984 | 4000 / 3 | 2255 / 2106 | 3885.8 / 4000.0 / 4114.2 | 114.2 / 114.3 | 3108.40 |
| 4 | 1236 / 1240 | 5000 / 3 | 2157 / 2004 | 4824.8 / 5000.2 / 5505.2 | 505.2 / 505.3 | 3907.92 |

The first 4 ms MAG attempt reached ROUTE but stopped before START. A late
wake (2889.9 µs) followed by a 1183.4 µs interval coincided with
1C33:06 = 1512800 ns, SyncError = 1 and CycleExceeded = 1. The SSC checks
for another SM2 event during mapping in PDI_Isr. The tool removed the route.
The 0-slot row predates the scheduler adjustment. Explicit mode now wakes
200 µs early, waits to the absolute deadline and rebases the next deadline
if needed to allow at least 95% of a period after send returns. Full missed
periods, rebases, send-return intervals and excursions beyond ±(10% + 1 µs)
are reported separately. These local intervals are proxies for bus timing.
One such excursion occurred in each of the 1- and 4-slot assignment runs
with no SSC error. Four slots were qualified at 5 ms given the roughly
800 µs per extra slot and limited margin at 4 ms.

## The eight-slot question

For N = 5, 6, 7, 8 run `build/fa-testtool --slots N --cycle-us 8000 --seconds 2`.
The program reports the limitation and exits 1 before cyclic traffic.
The requested period is immaterial for these four cases. Each list was
successfully written in PREOP and read back. The tool verified all 61 + 28N
entries and bit offsets and created the following actual domains. The final
eight-slot readback was `1A00 1A10 1A11 1A12 1A20 1A21 1A22 1A23 1A24 1A25 1A26 1A27`.
The slot offsets were 216, 472, 728, 984, 1240, 1496, 1752 and 2008.

| Slots | SM3 / domain B | Kernel datagrams, bytes | OP / WKC / PDI / START |
|---:|---:|---|---|
| 5 | 1492 / 1496 | LWR 4 + LRD 1492 | untested |
| 6 | 1748 / 1752 | LWR 4 + LRD 1748 | untested |
| 7 | 2004 / 2008 | LWR 4 + LRD 2004 | untested |
| 8 | 2260 / 2264 | LWR 4 + LRD 2260 | untested |

Kernel evidence for eight slots at 23:08:18 CET follows.

```text
Domain0: Logical address 0x00000000, 2264 byte, expected working counter 2.
Datagram domain0-0-main: Logical offset 0x00000000, 4 byte, type LWR.
Datagram domain0-4-main: Logical offset 0x00000004, 2260 byte, type LRD.
```

The expected WC of two describes the generated pair only. No such WC was
measured. IgH 1.6.14 sizes one FMMU for all of SM3. It splits the domain
between FMMUs. It cannot fit an LRD payload above 1500 − 2 − 10 − 2 = 1486 B
in the send path. A second domain for the same SM would register the same
full SM. Queueing an unsendable datagram can stall subsequent traffic.
The inspection therefore stops after activation and before the first queue.
See the installed source under `build/ethercat-1.6.14/master/`, especially
`slave_config.c` (ec_slave_config_prepare_fmmu), `fmmu_config.c`,
`domain.c` (ec_domain_finish), `globals.h` (EC_MAX_DATA_SIZE) and
`master.c` (ec_master_send_datagrams).

The first 5-slot teardown at 23:06:11 had a 1000 ms SDO upload timeout on
A002:07 (rc -5, abort 0). After verifying idle PREOP, exact ownership,
assignment, modes and policy, the saved baseline was restored and read back.
The application now requires stable PREOP across 26 observations spaced
20 ms apart before restoration. All four subsequent inspections restored
the original assignment and policy automatically. Master lost frames and
TX errors remained zero.

TwinCAT on 2026-12-15 had demonstrated one MAG slot at 5 ms, including
352 published records and 352 received blocks. Its eight-slot setup issue
had no equivalent frame trace supplied. These IgH runs establish that the
EC100 accepts the complete list. The proven IgH segmentation limit cannot
establish why TwinCAT failed. Compare TwinCAT's online 1C13, SM3 length,
datagrams and AL status. For IgH, the next engineering step is separate
approval to support ordered segmentation within one FMMU and verify the
resulting WKC, SM consistency and fresh PDI budget on hardware. No vendor,
module, driver or firmware change was made.

## Real sensor streams

Both ports returned the following descriptors over service 0x03. The
sensor and descriptor generations read for the tests were both 1.
Both links stayed at 500000 baud. No speed switch was requested.

| ID | Name | Descriptor Hz | Samples per block | Bytes per sample |
|---:|---|---:|---:|---:|
| 0 | IIS3DWB_XYZ | 26667 | 32 | 6 |
| 1 | IMP34DT05_PCM | 24000 | 32 | 2 |
| 2 | IIS2MDC_XYZ (MAG) | 100 | 32 | 6 |

### MAG at 4 ms and multi-slot behavior

Use `build/fa-testtool` with the arguments below. Total records include
the interval between START and the correlated active STATUS, live CoE
diagnostics and the time until STOP. In a multi-source test P1 starts
first and stops last. The separate window begins only after the last
active STATUS. Its length is the interval from the first to last valid
cycle in the window. At 100 Hz and 32 samples per block, a new full
MAG record is expected roughly every 320 ms. The program requires two
transfers and two records in the window. For windows of at least four
nominal blocks it requires progress in both halves and no silent interval
longer than half the window. These are liveness checks. Counter continuity
and received/published counts are separate checks.

- `--mag --seconds 6 --samples` reproduced the single-slot P1 stream.
  ROUTE, START, both STATUS chunks, STOP and UNROUTE succeeded.
  Session 2317687540, route generation 3, 26 published / 26 received
  blocks / 26 decoded, 832 samples [0,832). Last block 25 had quality
  0x01F, flags 0x03, offset 0, 32 × 6 bytes, time validity 0, domain 0.
  Its first raw signed XYZ sample was (395, 91, 228). No sensor timestamps
  or physical units were inferred. This early run predates window counters.
- `--stream 1:2:3 --seconds 5` bound slots 0 and 1 to the same P1 stream.
  The common window contained 15 records, 480 samples, longest silence
  324 ms. Total published per slot was +23 / +0, received blocks +23,
  736 continuous samples [0,736). No fragmented records or simultaneous
  stripes were observed. FS_Burst retains single-block access at this
  rate. FS_BeginEpoch fills the lowest assigned slot first. A successful
  group route proves neither multi-slot utilization nor high-rate striping.

### Concurrent MAG sources

Run `--stream 1:2:1 --stream 2:2:2 --seconds 6`. The two independent
sessions each delivered 19 records (608 samples) in the shared window in
all three runs below. Both ports were active at once with masks 0x04.
The IgH CLI independently observed 728 bytes, WKC 3/3, SM2 00 00 00 00,
SM3 724 bytes and both downstream slaves in PREOP. The counters below
are increments for the complete service sequence. Every published record
was decoded, with matching ReceivedBlocks deltas, no missing sample
positions and no transport or overrun increments. All three invocations
returned 4 because of temporary RESOURCE_FAULT on otherwise empty slots.

| Configuration | P1 / P2 records | P1 / P2 total samples | P1 / P2 empty 0x40F cycles | SSC input max µs |
|---|---:|---:|---:|---:|
| 4 ms, default scheduling | 39 / 26 | 1248 / 832 | 1 / 1 | 2318.64 |
| 5 ms, `taskset -c 4,5` for the process | 45 / 29 | 1440 / 928 | 1 / 0 | 2318.56 |
| 4 ms, `--cpu 5` for the cycle thread | 39 / 26 | 1248 / 832 | 8 / 4 | 2318.08 |

The resource bit is a diagnostic finding even when no samples are lost.
In the last run both slots reported four flagged cycles in the common
window. The four local send-return intervals ending at the first event
were 4426.1, 5446.2, 3863.1 and 3998.8 µs on both slots. The first two
exceed the firmware's 4401 µs upper bound. FS_BaseQuality can set bit 10
for a resource rejection, publication fault or temporarily missing
synchronization/PDI qualification. Successful START, later quality 0x00F,
last result 0, no persistent publication fault and these timing excursions
are consistent with transient loss of cycle qualification. This does
not isolate a firmware defect. Restricting the cycle thread to CPU 5
made timing worse here. Keep normal scheduling as the reference. No IRQ,
kernel or system scheduling changes were made.

### First extended MAG run and decoder regression

`--mag --seconds 60 --samples` captured 188 records / 6016 samples in
60000.5 ms, longest quiet interval 328.1 ms. The nominal sample count is
6000 and a window can include either 187 or 188 whole blocks. Over the
whole session 3513135628, 195 published records, 195 received blocks and
195 decoded records agreed, 6240 samples [0,6240), no in-session gaps,
overruns or transport errors. Queue 0/32, high-water 1, PDI 1516.32 µs.

The original decoder returned 4 for one empty quality 0x8CF at sequence
172 just before the first block. In fa_stream.c, FS_Receive calls FS_MarkGap
on STREAM_RESTART. FA_Stream_GetSlotSnapshot can expose pending
SESSION_CHANGED, GAP_BEFORE and GAP_UNKNOWN with DATA_VALID clear until
the first record is selected. This explains the observation without a
second loss event. The decoder now records this precise empty status only
before the first block, requires a matching first restart record and checks
the firmware gap counters. Later or unconfirmed indications still fail.
The following commands run the offline regression cases, including an
unconfirmed restart, stall, discontinuity, resource fault and session mismatch.

```bash
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -Isrc -Ibuild/igh/include -g -O1 \
    -fsanitize=address,undefined -fno-omit-frame-pointer src/records.cpp tests/records.cpp -o build/test-records
build/test-records
```

All eight cases passed under AddressSanitizer and UndefinedBehaviorSanitizer.

### Repeat at 4 ms with the updated decoder

`--mag --seconds 60 --samples` (long2) reproduced 195 received blocks,
195 published and decoded records and 6240 consecutive samples [0,6240).
The 59998.9 ms window contained 187 records, 5984 samples and a longest
silence of 329 ms. Route generation 25, session 2389769786, queue 0/32,
high-water 1, PDI 1516.88 µs. No lost samples between blocks, overruns,
UART, CRC, DMA or timeout increments were observed. One confirmed restart.
The last published sample index was 6239. The post-STOP sensor reported
nextSample 6356. The difference of 116 sample positions lies after the
published interval. The V0.4.0 design explicitly discards the sensor tail
at STOP without draining it. A contiguous published interval does not
establish capture of every sample produced up to the STOP acknowledgement.

The invocation returned 4. Slot 0 reported quality 0x40F on two empty
cycles in the window. The first occurred at sequence 549 with recent send intervals
5066.4 / 3833.8 / 4000.0 / 4005.3 µs. The whole run had two intervals above
the 4401 µs limit. SSC SyncError and CycleExceeded remained zero, showing
why a complete WKC and a valid initial admission alone cannot qualify all
subsequent cycles. The app preserves this failure even when record counts
match. To investigate further on EC100_3, correlate SM2 event times with
the qualification bit at the indicated sequence. There is no evidence
here that the firmware rejected a within-tolerance SM2 interval.

### Extended 5 ms MAG comparison

`--mag --cycle-us 5000 --seconds 60 --samples` (long5) returned 0.
The 60005 ms acquisition window contained 188 records and 6016 samples,
longest quiet interval 320.1 ms. Over the complete active session,
197 published records, 197 received blocks and 197 decoded records
agreed. All 6304 samples [0,6304) were consecutive. No quality faults
or timing excursions were counted. The only gap event was the initial
confirmed restart. Overruns, lost samples, UART, CRC, DMA errors and
timeouts all had zero increments. No missed cycles, WKC errors or
OP losses were seen.

- Domain 472 B, SSC minimum interval 4794320 ns, input mapping maximum
  1516640 ns, sync error 0, cycle exceeded 0, measured send-return
  intervals 4855.9–5163.3 µs. No phase rebasing.
- Session 1787853852, route generation 27, sensor generation 1.
  Last published sequence 860, block 196, first sample 6272, 32 × 6 B,
  flags 0x03, quality 0x01F, raw first XYZ (589, 292, 269).
  Post-STOP nextSample 6423. The final sensor tail is outside the
  published interval.
- Live queue 0/32, high-water 0 → 1, 264 additional stream wire jobs.
  P1 response/capture/scheduler maxima remained 55026 / 55026 / 345087 µs.
  This run supports using 5 ms for the next measurement on this host.
  It establishes no general timing or throughput guarantee.

### Four slots with two simultaneous MAG sources

Run `--cycle-us 5000 --stream 1:2:3 --stream 2:2:12 --seconds 6`. The two
routes per source were independently verified. Both STARTs succeeded.
The 1240-byte domain reached OP and WKC 3/3 with a measured PDI maximum of
3921.28 µs. Both active masks were 0x04, queue level 0/32, high-water 1.
The tool returned 0. No quality faults, in-session gaps, unknown gaps,
lost samples, overruns or transport increments occurred.

| Source | Session | Slots | Published per slot | Received blocks | Total samples | In 5995 ms | Max silence |
|---|---:|---|---:|---:|---:|---:|---:|
| P1 MAG | 1197033075 | 0,1 | 48,0 | 48 | 1536 | 19 records / 608 samples | 325 ms |
| P2 MAG | 848994695 | 2,3 | 30,0 | 30 | 960 | 19 records / 608 samples | 330 ms |

Both sources showed one confirmed initial restart. The two higher slots
were empty for all 9189 valid exchanges. All transfers consisted of one
complete 32-sample record. The simultaneous test demonstrates the common
slot pool. Multi-fragment striping still needs an admissible source with
enough queued data. The observed response/capture/scheduler maxima after
the run were 55026 / 55026 / 345087 µs on P1 and 56404 / 56404 / 330191 µs
on P2. These are retained firmware maxima, not per-run averages. Stream
wire jobs increased by 70 / 52. UART, CRC, timeouts, baud switch, RX DMA,
TX DMA and capture timeout counters all stayed at zero.

### Direct comparison to TwinCAT's 5 ms MAG run

`--mag --cycle-us 5000 --seconds 5 --samples` verified the 472-byte domain
again at 5 ms with fresh PDI evidence (1516.56 µs). ROUTE and START succeeded.
Received blocks, published and decoded records each increased by 25, with
800 consecutive samples [0,800). The 4995 ms window contained 15 records,
480 samples and a maximum silence of 320 ms. One initial restart was
identified. No additional gap, lost sample, overrun or transport error was
seen. The tool returned 0. This reproduces the one-slot 5 ms functionality
with IgH. The test lengths and counter baselines differ from TwinCAT.

### Admission of different stream types

Run with `--seconds 4`, 4 ms and two slots. Each configuration verified
the full 728-byte domain, OP, WKC 3/3, both routes and inactive status.
The two mixed-source attempts started MAG first and then requested the
second stream. The requested joint window did not begin. In each mixed
case P1 MAG delivered 14 blocks, 14 records and 448 continuous samples
during the service sequence. The rejected sources produced no data.
All attempts returned 4 and confirmed inactive status before unroute.
The EC100 retained control of admission throughout.

| CLI arguments | Rejected START | Online rate mHz | FAAD reason | SM2 / PDI µs | Capacity blocks |
|---|---|---:|---|---:|---:|
| `--mag --stream 1:0:2` | P1 XYZ, tx 85 | 26667000 | 8 PDO rate | 4000 / 2318 | 12 |
| `--mag --stream 2:1:2` | P2 PCM, tx 38 | 24147726 | 8 PDO rate | 3991 / 2317 | 10 |
| `--stream 2:1:3` | P2 PCM, tx 47 | 24147727 | 10 port load | 3992 / 2314 | 10 |

Each rejected START returned state 4, result 0x0012 RESOURCE_LIMIT, no sensor
command (0x00), no sensor error and 48 bytes of FAAD v1. Flags were 0x3B,
PDI failure mask 0, policy 4000 µs, maxTaskGap 11517 µs and 500000 baud.
The rejected slots reported route state 4, stream state 0, quality 0x407
and last result 0x0012. The repeated quality indications while waiting for
STATUS and UNROUTE represent one rejected command per source.

- At 250 cycles/s a single slot can carry 250 records/s. XYZ requires
  26667 / 32 = 833.34 records/s. With no valid status rate yet the firmware
  uses the descriptor. For PCM the status reported a 41411 ns period,
  about 24147.73 Hz instead of nominal 24000. At 96 samples per full
  record it needs about 251.54 records/s. Both reason-8 FAAD products
  saturate to 4294967295. The rate calculations use the unsaturated
  descriptors/status and the FS_Admission formula.
- Allocating two slots to PCM removed the PDO-rate constraint. FAAD
  reported port demand 2011046 against 1000000 µs/s. Raising the number
  of slots cannot remove this transport constraint. A different sensor
  rate or a separately qualified link speed would require a new admission
  test. No firmware correction is indicated by these rejections.

## Controlled shutdown and baseline check

`timeout --preserve-status --signal=INT 22s build/fa-testtool --mag --cycle-us 5000 --seconds 0`
interrupted a live session. SIGINT and SIGTERM are blocked on the CoE
worker. The cycle thread maintained traffic through cleanup. Session
735322325 transitioned from active to inactive, UNROUTE generation 30
was verified and the program exited 0 with 29 / 29 published and received
records, 928 consecutive samples, queue high-water 1 and PDI 1516.24 µs.

Immediately afterwards `build/fa-testtool --seconds 5` exercised the default
baseline. IgH's scan cache still contained the previous assignment. The
tool checked the live baseline mapping before registering it locally.
It reported 216 bytes, zero trigger, 1000 cycles, 944 with OP and WKC 3/3,
4798.2 / 5000.0 / 5219.9 µs, max jitter 219.9 µs, max lateness 279.0 µs,
zero missed periods and zero post-start communication failures. Exit 0.

Final independent reads at 23:23:49 CET confirmed master idle, LAN2 up,
all three slaves PREOP, four standard TxPDOs only, 0x820F = 1000/500 µs,
sync 1/0x22, 1C33:08 = 0, idle B001/B011, active and unknown masks zero
on both ports and all eight route states zero. IgH reported zero TX errors
and lost frames. The kernel logged the known missing application time
warning without DC and the earlier 5-slot teardown timeout. No hardware
acceptance is implied. Final approval belongs to the developer.

## Timing across service runs

Values include OP transition, admission, measurement, STOP and unroute.
The first column is the local log stem in the ignored build directory.
All rows reached OP with WC 3/3. No post-start WKC failure, OP loss,
link loss or failed cyclic API call was counted. Master TX errors and
lost frames were zero at the surrounding CLI snapshots. These counters
do not detect every physical error or application timing excursion.

| Run | Cycles / valid | dt min / mean / max µs | Max jitter / late µs | Missed | Local send intervals outside tolerance |
|---|---:|---:|---:|---:|---:|
| mag2 | 4747 / 4692 | 3859.8 / 4000.0 / 4234.6 | 234.6 / 234.7 | 0 | 0 |
| stripe | 5263 / 5203 | 3920.8 / 4000.0 / 4079.2 | 79.2 / 79.3 | 0 | 0 |
| dual | 7295 / 7237 | 3848.3 / 4000.6 / 6118.0 | 2118.0 / 2118.0 | 0 | 3 |
| dual5 | 7090 / 7032 | 4804.9 / 5000.7 / 8131.0 | 3131.0 / 3131.1 | 0 | 2 |
| dual_cpu | 7181 / 7123 | 3857.5 / 4007.5 / 16118.6 | 12118.6 / 12118.7 | 10 | 11 |
| xyz | 5264 / 5115 | 3824.4 / 4000.5 / 6578.8 | 2578.8 / 2578.8 | 0 | 2 |
| pcm | 5210 / 5152 | 3837.0 / 4000.2 / 4375.7 | 375.7 / 412.6 | 0 | 0 |
| pcm2 | 3506 / 3445 | 3860.4 / 4000.1 / 4323.1 | 323.1 / 323.1 | 0 | 0 |
| four | 9430 / 9189 | 4800.1 / 5000.0 / 5378.4 | 378.4 / 378.4 | 0 | 0 |
| twin | 4363 / 4306 | 4805.0 / 5000.0 / 5195.0 | 195.0 / 195.0 | 0 | 0 |
| long | 18383 / 18326 | 3840.6 / 4000.0 / 4230.8 | 230.8 / 230.9 | 0 | 0 |
| long2 | 18322 / 18265 | 3847.9 / 4000.2 / 5554.8 | 1554.8 / 1554.8 | 0 | 2 |
| long5 | 15433 / 15377 | 4870.8 / 5000.0 / 5129.3 | 129.3 / 129.3 | 0 | 0 |
| interrupt | 4709 / 4653 | 4943.7 / 5000.0 / 5056.4 | 56.4 / 56.4 | 0 | 0 |

The logs correspond to the single MAG short test, group route, three
dual-source variants, three admission probes, four-slot run, TwinCAT
comparison, two extended 4 ms runs, extended 5 ms run and signal test,
respectively. CLI summaries are local artifacts, independent of the
committed historical V0.1.0 results.
