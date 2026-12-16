# Codex task — FA TestToolkit V0.1.0: IgH EtherCAT Basic Test

Work in the new `FA_TESTTOOLKIT` working directory on the **actual AI7020-8**. Read `AGENTS.md` first and follow it. Codex is authorized to implement this complete approved hardware test slice and install the required IgH components in user space / as compatible Linux modules; do not make kernel, BSP, flashing or network-configuration changes.

## Current confirmed conditions
- Jetson Orin Nano, custom Jetson Linux BSP, JetPack 6.1 base, ARM64 Ubuntu.
- Platform Toolkit selection from `config.txt` has already been installed and hardware-tested on this gateway. LAN1/SSH works; LAN2 LAN743x is unmanaged; native `g++` works.
- IgH is **not yet installed**. No need to install Docker, AI libraries or existing platform components.
- EC100 V0.4.0, firmware/project repository `pyroelectronic/FA_SensorBox_EC100_FW` is **strictly read-only**. Use CURRENT source files, ESI and `docs/EC100_V0_4_0_INTEGRATION.md` to verify identity and default mapping. The EC100 firmware must not be modified.
- The confirmed standard TxPDOs are: `0x1A00` 4 B, `0x1A10` 88 B, `0x1A11` 88 B, `0x1A12` 32 B: **212 bytes total**. Optional stream PDOs `0x1A20..0x1A27` are out of scope in this step.

## Execute the complete slice
1. Verify command execution really takes place on the AI7020 (`hostname`, `uname -a`, `uname -m`, `lsb_release`/`os-release`, `g++`, `cmake`, `ip -br link`, `lspci`, `ethtool -i` where available). Identify LAN2 by actual hardware/driver/MAC; preserve its unmanaged state. Check appropriate kernel headers/build tree and whether IgH is already present.
2. Identify an IgH release/source suitable for this exact kernel/ARM64. Prefer its official source and the compatible generic Ethernet backend (`ec_generic`) for LAN743x. Install only necessary dependencies, compile/install modules/tools and configure the master for LAN2. Document exact versions, commands and any host modifications. If building a compatible module cannot be completed without a kernel/BSP change, STOP that branch and report technical evidence; do not improvise kernel changes.
3. Connect to the EC100 with the IgH tools, identify it reliably, verify expected Vendor/Product/Revision from the actual current firmware, and confirm the EtherCAT state. Use the actual default PDO assignment; no streaming/CoE control implementation yet. Inspect real PDO entries and assign/register them in the process-data domain using the official IgH `ecrt` API; account for mapping/byte layout rather than assuming offsets.
4. Build a minimal native C++ console program (`fa-testtool` or similarly simple name) with a 5 ms configurable initial cycle, monotonic/absolute periodic timing, continuous input process-data receive and representative decoded values. Avoid per-cycle `printf`, blocking file I/O and unnecessary allocations in the cycle. Check master/slave/domain states and WKC; record wake-up lateness, cycle intervals, missed deadlines and communication errors; aggregate status about once per second.
5. Run a real gateway+EC100 test. Confirm OP and correct 212-byte mapping with non-stale, plausible live sensor/local I/O data, appropriate working counter/domain status, and timing/error measurements over an initial short run. Print factual evidence: hardware, active kernel, IgH version, interface, EC100 identity/state, mapping size, example input values, timebase and statistics. The developer alone declares final Hardware PASS.
6. Save a concise `docs/IGH_INSTALL_AI7020.md` containing the exact reproducible install procedure so it can later be migrated into `FA_PLATFORM_TOOLKIT`. Update `README.md` with build/run commands and a factual test status. Do not edit Platform Toolkit itself.

## Scope and guardrails
- No Docker/containerization. No RT kernel/PREEMPT_RT, IRQ affinity or CPU isolation tuning. These are future, measurement-driven projects.
- No software framework, SDK-level EC100 API, Python wrapper, React UI, Node-RED/MQTT, database, stream recording or camera/AI features.
- No modifications to other repos. Only edit files under `FA_TESTTOOLKIT`.
- All Git WRITE operations are reserved for the developer (no `git add/commit/push/tag/checkout/reset/...`).
- Don't add artificial security layers for a reflashable lab device; however, keep the already agreed file/repository boundaries and avoid destructive, unrelated system changes.
- Work autonomously through the complete slice; ask only about a genuine hardware ambiguity or a required kernel/BSP/network change. If a hardware test is blocked, report evidence and the smallest actionable next step.

## Expected handover
- Runnable C++ project, minimal build files, native IgH setup.
- EC100 OP / 212-byte cyclic input test result or explicitly diagnosed blocker.
- WKC, jitter, missed cycles, errors, example actual measurements.
- Exact installation/provisioning instructions and list of changed project files.
- Concise remaining issues only. No premature V0.2.0 development.
