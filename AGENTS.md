# AGENTS.md — Friedrich Automation FA TestToolkit

## Purpose and scope
FA TestToolkit is a small, native development/diagnostic/validation tool for Friedrich Automation hardware and software. It is **not** a new SDK, framework or general application platform. Start with a working EtherCAT test on the AI7020-8; extend only when a real test requires it.

**Principle: So professionell wie möglich, so komplex wie nötig.**

## Target environment
- AI7020-8: NVIDIA Jetson Orin Nano, custom Jetson Linux BSP (JetPack 6.1 base), Ubuntu/ARM64.
- The developer confirms that the software selected in their Platform Toolkit `config.txt` has been installed and hardware-tested on this AI7020 (including GPU/AI libraries, Docker services and network setup). Do not reinstall it.
- LAN1: engineering/SSH. LAN2: Microchip LAN743x, unmanaged, dedicated to EtherCAT. Discover the actual interface name/MAC; do not assume one.
- `g++` exists. Use native C++ and the official IgH EtherCAT C API. Use CMake if available; install only if needed.
- IgH master is NOT installed yet. Use the existing kernel initially; no PREEMPT_RT work in V0.1.0.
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
- IgH installation, required user-space tools, compilation, normal kernel module build/load and minimal configuration are within the approved test scope. Log what was changed. Do NOT reflash or rebuild the kernel, change BSP packages, reconfigure network interfaces, or install PREEMPT_RT without a separate agreement. Stop and report only if such a change becomes genuinely necessary.
- No mandatory Docker, database, React, Node-RED, MQTT, Python, test framework, services or generalized API. Add nothing merely for future use.

## Engineering workflow
1. Inspect actual host configuration and relevant CURRENT source definitions.
2. Implement the whole agreed test slice in practical sections (not dozens of artificial microsteps).
3. Build, run on the connected EC100 and verify with observable measurements.
4. Provide compact terminal output and a factual test summary. Do not claim hardware PASS unless the developer confirms the physical setup/results.
5. Capture the precise IgH installation recipe for later integration into Platform Toolkit: operating system, kernel, version/source/commit, packages, commands, module(s), device mapping, startup, validation, and any workaround. Do not create the Platform Toolkit installer now.

## V0.1.0 — only current assignment
- IgH master natively on AI7020, using the existing LAN743x Linux driver / `ec_generic` first if compatible.
- Discover EC100 and reach EtherCAT OP.
- Exchange the existing four standard TxPDOs: 0x1A00 (4 B), 0x1A10 (88 B), 0x1A11 (88 B), 0x1A12 (32 B); combined 212 B. Check the ACTIVE descriptions before coding offsets/types; do not fake a 212-byte buffer if the actual registered domain is inconsistent.
- Start with a configurable 5 ms cycle period; no RT performance guarantees. Report OP, domain working counter/state, cyclic timing and jitter, missed cycles and errors, and a few representative live input values. Keep I/O out of the cycle loop; print aggregated status about once per second.
- Use monotonic time and an absolute-time sleep for the initial non-RT scheduler where feasible; measure actual behavior. No heavy framework.
- Streaming, CoE controls, recording, KI/camera, custom real-time kernel and SDK API are deferred.

## Completion criteria
Native build succeeds on the AI7020; the actual EC100 reaches OP; the verified 212-byte default PDO mapping is read cyclically; counters/timing are visible; install/test steps are reproducible. If blocked by a genuine host/module mismatch, give the exact evidence and a minimal next action instead of modifying the BSP speculatively.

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