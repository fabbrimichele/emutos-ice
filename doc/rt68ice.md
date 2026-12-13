# EmuTOS porting to rt68ice
rt68ice is an FPGA single board computer using the TG68K CPU core, with
68000 and 68020 configurations.

# Completed

- Keyboard-triggered reset is implemented in `master`: wait for Ctrl, Alt,
  right Shift and Delete to be released before restarting. Generic boot-option
  handling remains unchanged. On 2026-11-24, the user confirmed it works and
  also confirmed the restored standard welcome behavior: no welcome delay on
  warm restart, three seconds on cold restart. No FPGA rebuild is needed.
  Staged release, multi-keyboard chords and explicit boot-option/configuration
  checks are optional additional validation, not remaining implementation work.

- DS3231 BIOS clock driver implemented and merged into `master`, replacing
  DS1302 accesses with the matching RT68ICE I²C interface. It converts BCD
  dates, checks OSF, and enables battery timekeeping when setting the date.
  `make rt68ice` succeeds. A temporary TG68K simulation of the compiled
  driver passed 13 cases covering reads, 12-hour conversion, set/readback,
  leap day, invalid dates/BCD, OSF/century rejection and NACK/timeout fallback.
  On 2026-11-28, the welcome screen showed the RTC time
  `2026/11/28 17:22:40`; the user subsequently confirmed the hardware checks
  worked after being asked to test clock setting, reset and power-cycle
  retention. Standalone RTC tests also confirmed battery retention.

- MIDI OUT BIOS/XBIOS driver and companion C test are implemented and merged
  into the default branches of `emutos-ice` and `emutos-apps`. On 2026-11-29,
  the user confirmed BIOS output and XBIOS `Midiws()` on hardware. SMF-PLAYer
  playback also works at 640x480 in two and four colours. See
  [MIDI OUT](../readme-rt68ice.md#midi-out). The driver now enables the
  UART16750's 64-byte FIFOs and tracks safe transmit credits for BIOS/XBIOS
  output. Build, host-model boundary/interleaving checks and 68000 disassembly
  checks pass. On 2026-12-11, the user confirmed MIDI playback with this
  FIFO update, which was subsequently merged.

- Console UART16750 FIFO support is merged into `master`:
  64-byte queues, receive-data/timeout draining and buffered transmit calls,
  preserving the monitor's baud rate. Local checks pass. On 2026-12-10, console
  operation and two 256 KiB XYZ transfers completed with matching SHA-256 at
  156,250 baud; four monitor uploads also passed. Broader stress, overflow/error
  injection, mixed-peripheral and warm-reset/flash-boot checks remain follow-ups.
  Reload the updated FPGA bitstream and console-off EmuTOS after power-off:
  booting older flashed versions caused a later startup failure. See
  [console UART FIFOs](../readme-rt68ice.md#console-uart-fifos).

- The existing EmuTOS 20261129 image boots on the FPGA's 68020 configuration,
  detects M68020 and reports 32256 KiB ST-RAM. Hardware validation on
  2026-12-06 included six complete clean YAARTTT passes, SD file reads and a
  text-file write, MIDI playback and reset. That initial 68020 boot required
  no image change. Switching back to 68000 with retained RAM needs the
  exception-frame initialization fix included here; the user confirmed the
  rebuilt image boots on 2026-12-11. See
  [68020 compatibility](../readme-rt68ice.md#68020-compatibility).

- MIDI IN level-2 handler, FIFO draining, standard MIDI IOREC/BIOS input and
  register-ABI callbacks are implemented on `midi-in-driver`. Queue/callback,
  overrun, TX coexistence and warm-initialization checks pass using the
  compiled EmuTOS image with real 68000/68020 CPU models and modeled UART
  registers. Standalone monitor polling and interrupt reception were confirmed
  on hardware on 2026-12-13. The user also confirmed MIDIIN.TOS works on
  EmuTOS with this driver that day, establishing basic BIOS input reception.
  These changes are prepared for merging; extended stress/reset checks remain.
  See [MIDI IN](../readme-rt68ice.md#midi-in).

# TODO

- Extend console stress, overflow/error injection, mixed-peripheral activity,
  warm-reset and flash-boot checks beyond the completed tests above.
- Extend the validated EmuTOS MIDI IN path with sustained traffic, simultaneous
  MIDI OUT/USB activity and warm resets. Direct Atari MIDI ACIA compatibility
  remains separate work.
- Broader 68020 application compatibility checks and repeated benchmarks.
  The reported checks do not establish exhaustive instruction compatibility.
- An EmuTOS temperature API, RTC alarms and the module's EEPROM remain
  deferred. Standalone temperature diagnostics are available in RT68ICE.
  See the [RT68ICE roadmap](https://github.com/fabbrimichele/rt68ice/blob/main/doc/TODOs.md)
  for MIDI, CPU-mode, FreeMiNT, Doom and optional SDRAM-video work.

The active device map is documented in
[the RT68ICE port README](../readme-rt68ice.md#relocated-device-map).
Devices start above 32 MiB. The FPGA RAM expansion passed standalone board
tests; the new EmuTOS image loads at `$01F80000` and configures 31.5 MiB
contiguous ST-RAM, reserving the top 512 KiB. The updated monitor accepts its
high load address. Boot and 31.5 MiB ST-RAM were confirmed after a power cycle.
YAARTTT completed six clean passes over `$00026AE8–$01F80000` by 55:55,
with pass 7 continuing. One CoreMark run validated at 15.180265 iterations/sec,
consistent with the previous performance baseline. Further peripheral,
file-I/O, flash-boot and reset checks remain useful. The keyboard-reset fix and
restored welcome defaults are now implemented in `master` as recorded above.


## FPGA cache validity update (2026-12-06)

The RAM-backed cache-validity optimization is merged into RT68ICE `main`.
It requires an updated FPGA bitstream but no EmuTOS driver or image change.
Reported hardware checks passed all five SDRAM diagnostics, retained the
3,329-cycle copy benchmark, and completed four YAARTTT passes without errors
(pass five continued in the supplied log). The same 68000 CoreMark binary
validated at 15.163002 iterations/sec, consistent with the previous 15.180265
single-run baseline (about 0.11% lower; three additional timer ticks).
See the [cache section](../readme-rt68ice.md#sdram-cache) for details and the
RT68ICE validation report. Additional reset/flash-boot and file-I/O checks
were not reported in that initial 68000 cache test. Subsequent 68020 checks
confirmed basic file I/O and reset as recorded above; flash boot remains
a separate follow-up.
