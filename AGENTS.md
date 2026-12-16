# AGENTS.md — Friedrich Automation FA TestToolkit

## Purpose and scope
FA TestToolkit is a small, native development/diagnostic/validation tool for Friedrich Automation hardware and software. It is **not** a new SDK, framework or general application platform. Start with a working EtherCAT test on the AI7020-8; extend only when a real test requires it.

**Principle: So professionell wie möglich, so komplex wie nötig.**

## Target environment
- AI7020-8: NVIDIA Jetson Orin Nano, custom Jetson Linux BSP (JetPack 6.1 base), Ubuntu/ARM64.
- The developer confirms that the software selected in their Platform Toolkit `config.txt` has been installed and hardware-tested on this AI7020 (including GPU/AI libraries, Docker services and network setup). Do not reinstall it.
- LAN1: engineering/SSH. LAN2: Microchip LAN743x, unmanaged, dedicated to EtherCAT. Discover the actual interface name/MAC; do not assume one.
- `g++` exists. Use native C++ and the official IgH EtherCAT C API. Use CMake if available; install only if needed.
- IgH 1.6.14 is installed and hardware-tested on the AI7020-8. Reuse the native tools and library in `build/igh`, the installed ec_master/ec_generic modules and the existing Makefile. See docs/IGH_INSTALL_AI7020.md. No reinstallation, kernel, BSP or network changes for V0.2.0.
- Codex is operated from Windows via a supported remote connection; **all build and hardware commands must actually run on the AI7020**, not on Windows/WSL/cloud.

## Authoritative reference repositories
- EC100 firmware: `pyroelectronic/FA_SensorBox_EC100_FW`. Read only. Inspect the currently checked-out firmware, its `AGENTS.md`, `docs/EC100_V0_4_0_INTEGRATION.md`, active ESI/PDO definitions and SII/SSC mapping; do not rely solely on older documents or guesses.
- Platform setup: `pyroelectronic/FA_PLATFORM_TOOLKIT`. Read only. IgH installer support belongs there later, NOT in this initial TestToolkit task.
- Main project management: `pyroelectronic/FRIEDRICH-AUTOMATION`. It does not replace product-specific specifications.
- SDK: `pyroelectronic/FA_SDK`. Do not change it now.

## Editing boundaries
- Edit/create code and documentation only in THIS `FA_TESTTOOLKIT` working tree.
- Never change firmware, ESI, vendor source, BSP, Platform Toolkit or SDK in this task.
- Git write operations (including add, commit, push, tag, branch, checkout/reset/rebase/merge) remain developer-only. Read-only `git status`, `git diff`, `git log` are allowed. Codex may suggest commit messages.
- Use the running master for native builds and tests. Do NOT reflash or rebuild the kernel, change BSP packages, reconfigure network interfaces, or install PREEMPT_RT without a separate agreement. Stop and report only if such a change becomes genuinely necessary.
- No mandatory Docker, database, React, Node-RED, MQTT, Python, test framework, services or generalized API. Add nothing merely for future use.

## Engineering workflow
1. Inspect actual host configuration and relevant CURRENT source definitions.
2. Implement the whole agreed test slice in practical sections (not dozens of artificial microsteps).
3. Build, run on the connected EC100 and verify with observable measurements.
4. Provide compact terminal output and a factual test summary. Do not claim hardware PASS unless the developer confirms the physical setup/results.
5. Capture the precise IgH installation recipe for later integration into Platform Toolkit: operating system, kernel, version/source/commit, packages, commands, module(s), device mapping, startup, validation, and any workaround. Do not create the Platform Toolkit installer now.

## V0.1.0 — completed EtherCAT baseline
- IgH master natively on AI7020, using the existing LAN743x Linux driver / `ec_generic` first if compatible.
- Discover EC100 and reach EtherCAT OP.
- Exchange the existing four standard TxPDOs: 0x1A00 (4 B), 0x1A10 (88 B), 0x1A11 (88 B), 0x1A12 (32 B); combined 212 B. Check the ACTIVE descriptions before coding offsets/types; do not fake a 212-byte buffer if the actual registered domain is inconsistent.
- Start with a configurable 5 ms cycle period; no RT performance guarantees. Report OP, domain working counter/state, cyclic timing and jitter, missed cycles and errors, and a few representative live input values. Keep I/O out of the cycle loop; print aggregated status about once per second.
- Use monotonic time and an absolute-time sleep for the initial non-RT scheduler where feasible; measure actual behavior. No heavy framework.
- Keep this default invocation and zero Trigger behavior intact. The tagged V0.1.0 basic test passed developer hardware acceptance.

## V0.2.0 — current EC100 multi-stream validation
- Streaming and CoE control require explicit CLI selection. Keep the four standard inputs and 4 B zero outputs. Only configure the identified EC100, leaving downstream devices out of the domain.
- Verify the copied V0.4.0 sources, design and integration documents, active ESI/SSC and live CoE. Test 0/1/2/4/8 optional slots through PREOP assignment only. Never change fixed PDO maps. Distinguish assignment, actual domain, OP, WKC, sync/PDI budget, admission and valid payload.
- Begin with 4 ms SM synchronization, 500 µs guard and fresh SSC PDI evidence for the current plan. Prioritize port 1 MAG ID 2, then striping, multiple sources and both ports within the actual limits. Use generation and transaction checks, correlated status chunks, STOP and unroute on controlled completion. Never retry ambiguous mutations blindly.
- Measure continuity, samples, errors, transport and timing. Keep blocking service calls and reporting outside the periodic exchange. Document reproducible results and blockers for EC100_3, which owns firmware corrections. No SDK, UI, recording subsystem, camera/AI or RT changes.

## EC100 Firmware Reference

The current EC100 firmware reference is located at:

/home/friedrich/friedrich-projects/workspace/project/apps/FA_SensorBox_EC100_FW/ethercat-master

Codex may read all necessary firmware sources, ESI, SII,
PDO/CoE definitions, documentation and AGENTS.md.

This directory is strictly read-only for Codex.
Never modify, delete, generate files or execute Git writes there.

All TestToolkit development takes place exclusively
inside the FA_TESTTOOLKIT project directory.

The reference is a copied firmware snapshot.
It is not automatically synchronized with the Windows firmware.
