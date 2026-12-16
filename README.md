# Friedrich Automation — FA TestToolkit

Native tools for hardware, software, interface and end-to-end testing on Friedrich Automation edge systems. Not an SDK or a new framework.

## Initial target — V0.1.0 / IgH EtherCAT Basic Test
- AI7020-8 (Jetson Orin Nano); LAN1 engineering, LAN2 Microchip LAN743x dedicated to EtherCAT.
- IgH native on the existing Ubuntu/Jetson Linux kernel (no Docker, no PREEMPT_RT yet).
- EC100 in EtherCAT OP; cycle through the four default TxPDOs totalling 212 B.
- Inspect working counter, AL/master/domain status, cycle timing and jitter; compact console report.
- Record exact IgH install steps for later optional integration into `FA_PLATFORM_TOOLKIT`.

## Technical references
Read-only: `pyroelectronic/FA_SensorBox_EC100_FW` (current ESI/SSC and `docs/EC100_V0_4_0_INTEGRATION.md`), `pyroelectronic/FA_PLATFORM_TOOLKIT` (host setup). See `AGENTS.md` for developer/agent rules.

Implementation, actual build commands and test results will be added after the first real gateway session; do not predeclare success.
