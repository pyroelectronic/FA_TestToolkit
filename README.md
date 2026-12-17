# FA TestToolkit V0.3.0

Native C++17 console test for one SensorBox EC100 on AI7020-8 LAN2.
It uses the IgH EtherCAT C API on the existing Jetson Linux kernel.

On 2026-12-17 the EC100 reached OP with a 2264-byte domain at 20 ms.
IgH 1.7 exchanged all eight idle slots through byte 2263 with WKC 3/3.
The measured SM3 maximum of 7.106 ms by itself exceeds the 2 ms target.
The full six-source profile awaits EC100 firmware optimization and
hardware qualification. See the [measurements](docs/EC100_STREAM_VALIDATION.md)
and [decision for EC100_3](docs/EC100_FULL_STREAM_FEASIBILITY.md).

## Build and run on the AI7020

V0.3.0 uses the pinned official IgH 1.7 snapshot. The tagged V0.2.0 and
its installed 1.6.14 modules and library remain the rollback reference.
See [native build, module startup and rollback](docs/IGH_INSTALL_AI7020.md)
and [full stream feasibility](docs/EC100_FULL_STREAM_FEASIBILITY.md).
Use the project root and the same user that has access to `/dev/EtherCAT0`.

```bash
make
build/igh-1.7/bin/ethercat version
build/igh-1.7/bin/ethercat slaves -v
build/igh-1.7/bin/ethercat pdos -p 0
build/fa-testtool --cycle-us 5000 --seconds 30
```

The Makefile uses `build/igh-1.7` for headers and the shared library.
Use `make -B` after switching versions. Verify with `ldd build/fa-testtool`.
The default is 5000 µs and continuous operation until Ctrl+C or SIGTERM.
The test accepts 1000–50000 µs. A finite duration includes transition to OP.
To check OP and WKC independently, run `build/igh-1.7/bin/ethercat slaves` and
`build/igh-1.7/bin/ethercat domains -v` while the test is active.

## Explicit EC100 streaming tests

Without a streaming option the application runs the V0.1.0 baseline.
Run one command at a time with the master idle and the EC100 in PREOP.

```bash
build/fa-testtool --slots 1 --seconds 3
build/fa-testtool --mag --samples --seconds 10
build/fa-testtool --slots 8 --cycle-us 20000 --seconds 10
build/fa-testtool --stream 1:2:3 --seconds 10
build/fa-testtool --stream 1:2:1 --stream 2:2:2 --seconds 10
```

- `--slots N` assigns the first N optional PDOs (0–8) alongside the four
  standard TxPDOs. On its own it tests the assignment with no source running.
  Five to eight slots require the pinned 1.7 master and generic module.
  With 5–8 slots and no routes it checks that each measured receive after
  the first valid OP exchange refreshes every idle payload through the last
  input byte. The trigger stays zero and fixed PDO mappings stay unchanged.
- `--stream PORT:ID:MASK` selects a sensor port (1 or 2), stream ID
  (0 XYZ, 1 PCM, 2 MAG) and decimal slot mask. Mask 3 gives one source
  slots 0 and 1. Use distinct sources and disjoint masks. The highest
  selected bit determines the assignment size unless `--slots` is given.
  `--mag` is shorthand for `--stream 1:2:1`.
- Explicit tests default to 4000 µs (20000 µs for five to eight slots)
  and 5 seconds of acquisition **after**
  qualification and any START/STATUS transactions. Setup and cleanup add
  time. Use `--seconds 0` for continuous operation. Send SIGINT or SIGTERM
  once and let STOP, STATUS, UNROUTE and PREOP restoration finish.
  `--samples` prints all samples of the last record per populated slot.
- For four slots use `--cycle-us 5000` on this device. The measured SM3
  copy time alone is about 3908 µs. Optional `--cpu 5` pins only the cycle
  thread to an available CPU for this process and increases the wake-up
  margin from 200 to 500 µs. The thread spins for the remainder of that
  margin. Scheduling remains non-RT. Leave affinity unset for reference
  runs. The CPU 5 experiment increased timing excursions on this gateway.
- The final report separates the complete START-to-STOP sequence from
  the shared acquisition window. Select several seconds for MAG. At least
  two records in the window are needed for continuity checks.
- Exit 4 indicates a failed streaming check, including sync, admission,
  service or payload errors. Review the diagnostics even on exit 0.
  An unresolved service or occupied stream pool requires inspection before
  another run. The tool does not clear other owners' results.

See [EC100 streaming validation](docs/EC100_STREAM_VALIDATION.md) for
the online checks, measurement definitions, test matrix and limitations.

## What the V0.1.0 baseline checks

The test waits up to 10 s for a completed scan on master 0. It locates
exactly one EC100 among the responding devices. Use the discovered position
for the CLI's `-p` option (0 on this gateway). Only the EC100 is configured.
The expected vendor, product and revision are `0x125F / 0x100 / 0x1`.
The program compares the scanned assignment, entry indices, subindices and
bit lengths against [the V0.4.0 mapping](src/ec100.hpp). It registers all
entries by position, checks each returned byte and bit offset, and rejects
any other layout before activation. It never requests stream PDOs.

| SM | PDO | Meaning | Bytes | Domain offset |
|---|---|---|---:|---:|
| 2 | 0x1601 | Trigger, master to EC100 | 4 | 0 |
| 3 | 0x1A00 | Counter | 4 | 4 |
| 3 | 0x1A10 | Sensor port 1 | 88 | 8 |
| 3 | 0x1A11 | Sensor port 2 | 88 | 96 |
| 3 | 0x1A12 | Local I/O including 13 padding bits | 32 | 184 |

The single domain contains **212 bytes of inputs and 4 bytes of outputs**.
The program always writes zero to `0x7010:01`. This resets the firmware's
reference counter to zero. Use sample sequences to check freshness.

## Reading the report

- A separate thread prints cumulative statistics about once a second.
  `TOTAL` reports the last exchange before deactivation. `valid` counts OP
  cycles with a complete WKC. IgH derives the expected value from the actual
  datagrams. The denominator is unknown (0) until the first complete result.
  `badWKC`, `nonOP`, `linkDown` and
  `countMismatch` count affected cycles after the first valid exchange.
  The last compares responding slaves with the initial scan. Counts can overlap.
  `errors` counts failed IgH calls during exchange or shutdown.
- Absolute `CLOCK_MONOTONIC` sleeps avoid drift. `dt_us` measures intervals
  between wake-ups. `jitter_max_us` is the maximum absolute difference from
  the requested interval. `late_max_us` measures the worst wake-up delay
  relative to the deadline. `missed` counts whole skipped periods. These
  measurements include startup and provide no real-time guarantee.
- P1/P2 show quality and valid mask in hex, sequence, age and the first
  signed raw value. Local I/O shows CH1 in µV and device current in µA
  when valid. Values require a changing sequence, age below 100 ms and
  the channel's valid bit. Sensor quality must also indicate valid data
  without the stale bit. `updates` counts observed sequence changes and
  `stale` counts unconfirmed cycles after the first fresh sample.
- Exit 0 means the bus and local acquisition checks succeeded. Exit 1
  indicates a setup, API or timer error, 2 a bus or WKC failure, and 3
  missing or stale local data. Sensor availability and timing outliers
  are reported separately. Hardware acceptance remains with the developer.

## Historical V0.1.0 test record

On 2026-12-16, `ai7020-8` ran Ubuntu 22.04.5 aarch64 and kernel
`5.15.148-tegra`. IgH 1.6.14 and the application built natively.
The EC100 at position 0 reached OP. Both downstream devices (EC3A-IO1632
and UR20-FBC-EC) stayed in PREOP during the check. The CLI independently
confirmed a single LRW domain, WKC 3/3, SM2 size 4 with `00 00 00 00` and
SM3 size 212 at offset 4. All 61 entries matched the reference, including
the gap. The EC100 returned to PREOP after release.

| Measurement | 5 ms, timed | 10 ms, SIGINT |
|---|---:|---:|
| Elapsed | 60.000 s | 4.990 s |
| Cycles / valid in OP | 12000 / 11946 | 499 / 447 |
| Interval min / mean / max (µs) | 4531.8 / 5000.0 / 5475.7 | 9878.2 / 10000.0 / 10133.2 |
| Max absolute jitter / wake-up delay (µs) | 475.7 / 535.9 | 133.2 / 194.1 |
| Missed periods / IgH API errors | 0 / 0 | 0 / 0 |
| Incomplete WKC / non-OP cycles after startup | 0 / 0 | 0 / 0 |

Both runs exited 0. In the 60 s run, the first 54 cycles were startup.
The last samples on P1 and P2 were 2923 and 3263 (raw), aged 7 and 9 ms,
both with quality `0x0FF` and mask `0x3FFF`. Each port showed 5695 sequence
changes. Local I/O showed 5761 changes, CH1 at 74184 µV and mask `0x07`
(current invalid). No source went stale after its first fresh sample.
Local console summaries are in `build/test-5ms.log` and `build/test-10ms.log`.

The master reported zero lost frames and zero TX errors. LAN2 showed zero
RX/TX errors and drops. Some ESC port counters already read 255 before
testing, including EC100 port 0 PHY and EC3A port 1 CRC/PHY. The readings
were unchanged and were never cleared. Saturated counters cannot rule
out further physical errors.

IgH logged a missing application time at startup. The test uses monotonic
scheduling without distributed clock synchronization. Earlier 10 ms trials
showed unmatched or skipped datagrams and an AL state error at transitions.
After collecting the final response and sending pending master traffic
without another domain request, neither final run showed those transition
errors. This does not establish a general timing guarantee.
