# EmuTOS Porting to rt68ice

## Validation results

See the [RT68ICE validation report](https://github.com/fabbrimichele/rt68ice/blob/main/doc/validation.md)
for on-board CoreMark and YAARTTT results, test configuration and coverage,
and the unresolved Dhrystone timing and GEMBench compatibility issues.

## Software compatibility

Record application test results in the
[EmuTOS software compatibility list](doc/software-compatibility.md).

## Relocated device map

This driver requires the DS3231/I²C FPGA interface merged into rt68ice `main`
in [PR #51](https://github.com/fabbrimichele/rt68ice/pull/51). The EmuTOS driver
is merged into `master` in [PR #20](https://github.com/fabbrimichele/emutos-ice/pull/20).
The framebuffer and devices are mapped above 32 MiB. The I²C controller
replaces the DS1302 register interface at the same base address; this image
is incompatible with the old DS1302 FPGA bitstream.

| Device | New CPU address |
| --- | ---: |
| Framebuffer | `$02000000` |
| LED | `$02100000` |
| UART | `$02104000` |
| Palette | `$02108000` |
| Video control / VBL acknowledgement | `$0210C000` / `$0210C002` |
| LED array | `$02114000` |
| USB global registers / first host | `$02118000` / `$02118010` |
| Timer / timer acknowledgement | `$0211C000` / `$0211C002` |
| SD SPI controller | `$02120000` |
| YM2149 PSG | `$02124000` |
| I²C controller (DS3231 at slave address `$68`) | `$02128000` |
| MIDI UART (T16450) | `$021C4000` |

`include/rt68ice_mmap.h` supplies the shared bases for C drivers, assembly
interrupt handlers and the framebuffer configuration. The I²C controller uses
16-bit accesses with payloads in the low bits: control/status at `+0`,
slave address at `+2`, and transmit/receive data at `+4`.
Other device register offsets, access widths, interrupt levels and SPI
transfer sizes remain unchanged.
Other EmuTOS targets retain their original maps.

The EmuTOS payload now loads at `$01F80000`, with 31.5 MiB configured as
contiguous ST-RAM (`$00000000–$01F7FFFF`) and the final 512 KiB of the 32 MiB
SDRAM window reserved for the OS (`$01F80000–$01FFFFFF`). The linker enforces
that reservation. The serial image header and flash image offset are unchanged.

**Requires the updated RT68ICE monitor and 32 MiB FPGA build.** The older
monitor rejects images above its 14 MiB load limit. Rebuild with
`make rt68ice.bit` and program the FPGA before uploading this image; the FPGA
RAM expansion alone is not sufficient if its monitor is still the old version.
The matching monitor accepts image ends through `$02000000` exclusively.

Power-cycle the board or perform a cold restart when switching from an image
with a different RAM size, so warm-boot settings from the previous image are
not reused.

RAM-expansion validation: `make rt68ice` succeeded. That monitor image had a 233,732-byte
payload at `$01F80000` with CRC-32 `1AACF76A`; its header, payload and checksum
were verified, and the link map confirms the ST-RAM/OS boundaries. Board
validation on 2026-11-23 confirmed boot at `$01F80000` and 31.5 MiB ST-RAM after
a power cycle. A warm start initially reused the old 13,824 KiB limit, as
expected without a cold restart. YAARTTT selected the expanded range
`$00026AE8–$01F80000` and completed six full passes with zero errors by
55:55, with pass 7 continuing cleanly. One CoreMark run validated at
15.180265 iterations/sec (2,635 ticks, 13.175 seconds, 200 iterations),
consistent with the previous approximately 15.17 baseline. Further CoreMark
repetitions and peripheral, file-I/O, flash-boot and reset checks remain useful.
The full 32 MiB standalone RAM tests passed before this OS relocation.

Build and load with the commands below. After loading on the matching FPGA,
check boot/display, serial and USB keyboard input, mouse movement, timer/key
repeat, VBL/video-mode changes, sound and SD access. Then repeat YAART and
CoreMark and file-integrity verification. Successful standalone FPGA tests
preceded this EmuTOS update. Board testing confirmed mouse, keyboard, screen,
sound and SD boot. Selecting C: restored accessory loading and desktop
configuration loading/saving; subsequent physical resets preserved C:.
Expanded-range YAART and one CoreMark run passed as recorded above; repeat
file-integrity checks on the new image when validating application I/O.
External binaries with hard-coded MMIO addresses, such as CACHSTAT.TOS from
emutos-apps, also need matching updates before use.

Local verification: `make rt68ice` completed successfully. Disassembly confirms
timer/VBL acknowledgements at `$0211C002` / `$0210C002` and relocated peripheral
operands. The generated monitor image loads at `$01F80000` and includes a
payload length and CRC-32 checksum generated from `emutos.img`.

An earlier relocated image reached SD initialization, then panicked during
`gettime()`: the board-specific RTC code in the generic `bios/clock.c` file
still used the retired `$00F28000` address. The RTC base now comes from the
shared memory map as well. The rebuilt RTC object was checked for all eight
relocated register operands and absence of the legacy base. The corrected
image subsequently booted successfully on the relocated-device bitstream.

## MIDI OUT

The `midi-out` branch adds polling MIDI output using the independent T16450
UART at `$021C4000`. It initializes 31,250 baud, 8N1 from the 25 MHz system
clock (divisor 50), with interrupts disabled. It does not change the console
UART's configuration. A matching FPGA bitstream from RT68ICE's `midi-out`
branch / [PR #52](https://github.com/fabbrimichele/rt68ice/pull/52) is required;
older FPGA builds do not map this UART and cannot run this image safely.

- BIOS `Bconout(3, byte)` sends a MIDI byte.
- BIOS `Bcostat(4)` returns -1 when the MIDI transmitter can accept a byte,
  otherwise 0. TOS swaps the MIDI and keyboard output-status vectors.
  `Bconstat(3)` is input status, not output status.
- XBIOS `Midiws(count_minus_one, buffer)` uses the same output driver.
- MIDI IN is not implemented; the input queue remains empty. Direct access
  to Atari MIDI ACIA registers is not emulated. Output calls are blocking,
  matching the existing EmuTOS MIDI output convention.

Build with `make rt68ice`, then upload the rebuilt image using the commands
below. Use the C test in the companion `emutos-apps` repository:

```sh
make -C ../emutos-apps/rt68ice/miditest
```

Copy `MIDITEST.TOS` to the SD card or transfer it with the app's ZMODEM
`send-setting-port` target while a receiver is running on EmuTOS. Run the
program and select `1` for an MT-32 tone, `3` for an MT-32 scale, or `5` to
test `Midiws()`. GM tone/scale, percussion and panic are also available.
Select the synth mode on the MT32-pi itself; the test sends no SysEx resets.

Validation: `make rt68ice` and the 68000 C application build pass. Temporary
host checks of the actual MIDI BIOS module verified initialization dispatch,
ready/busy status, byte truncation and `Midiws()` count handling. Application
checks matched all 514 bytes from the full menu, explicit Note Off on Esc,
and the unavailable-output timeout. Compiled 68000 disassembly confirms
byte accesses to the MIDI UART and divisor 50. These checks do not replace
hardware testing. On 2026-11-29, the user confirmed the EmuTOS driver and
C application work on hardware, including BIOS output and XBIOS `Midiws()`.
The preceding monitor assembly test also produced audible MT32-pi output.

## Building and loading EmuTOS

Build the RT68ICE image with:

```shell
make rt68ice
```

This generates both `emutos.img` (the raw payload) and `emutos-rt68ice.img`
(the payload with the monitor header). Use the **headered** image for both
serial loading and flash programming.

### EmuTOS welcome screen and startup drive

The RT68ICE target uses the standard EmuTOS welcome behavior: cold starts show
the welcome screen for up to three seconds; warm restarts skip it
(`ALWAYS_SHOW_INITINFO=0`, `INITINFO_DURATION=3`). Press **Space** to skip the
cold-start countdown. The temporary eight-second screen on every startup,
used to diagnose boot-drive selection, has been removed. A monitor reload can
retain RAM and count as a warm start; use a cold restart or power cycle if you
need the welcome screen and drive-selection prompt.

At this EmuTOS screen, press **C** to select the SD-card C: drive, **Shift** to
hold the screen, or **Esc** to enter EmuCON. This is separate from the earlier
ROM-monitor countdown, where Esc stays in the monitor. Leave **Ctrl** and
**Alt** released for normal startup: Ctrl skips accessories/configuration and
Alt forces floppy boot. Holding either also ends the welcome countdown
immediately, so release both before starting EmuTOS. Accessories and `EMUDESK.INF` are read from the startup
drive, and the desktop saves its configuration back to its starting drive.
If C: contains those files, select C: before checking accessory loading or
saving the desktop. This does not prove that a remaining file-save error is
fixed; if it persists with the correct startup drive, inspect the actual path,
file attributes and returned GEMDOS error.

### Serial loading

Set **SW1 OFF and SW0 OFF**, then press the reset button to enter the monitor
immediately. Alternatively, with SW1 ON, press **ESC** in the serial terminal
during the approximately 10-second startup window. See
[Reset button and boot switches](#reset-button-and-boot-switches) below.
Then load it with:

```shell
python3 ~/rt68ice/tools/serial_load.py --port /dev/ttyACM0 --baud 57600 emutos-rt68ice.img
```

Close any serial terminal before loading. The script sends the image unchanged
and then sends `run 01F80000`; the monitor performs the CRC check. To load without
automatically sending `run`, add `--no-run`, reconnect the terminal, and check
for `Done.` before entering `run 01F80000`.

### Flash programming and booting

The current RT68ICE `main` branch provides a two-port SPI controller:
port 0 remains the SD card and port 1 accesses the onboard 32 MiB W25Q256JV
flash through the ECP5 `USRMCLK` primitive. Its updated monitor supports
`loadflash` and `boot`, with startup behavior selected by the DIP switches:
enter the monitor, boot immediately, or boot after an approximately 10-second
window during which ESC on the serial terminal cancels autoboot.

After building EmuTOS here, close the serial terminal and run these commands
from the sibling **rt68ice repository**, with its updated bitstream built:

```shell
make prog-emutos
make prog
make serial-open
```

`prog-emutos` writes `../emutos-ice/emutos-rt68ice.img` at flash offset
`0x00100000` (1 MiB) and verifies the write. It does not rebuild EmuTOS. To use
another headered image path, set `EMUTOS_IMAGE`, for example:

```shell
make prog-emutos EMUTOS_IMAGE=/path/to/emutos-rt68ice.img
```

The write replaces the application image and affected erase sectors, preserving
the configuration region below 1 MiB. Do not write the EmuTOS image at offset
zero, use a bulk erase, or pass it to the ordinary FPGA `prog-flash` target.
The FPGA bitstream must fit entirely below the application offset.
`make prog` restores the updated FPGA design into SRAM after flash programming;
it does not modify flash and is not persistent across power cycles. To persist
the updated FPGA design, the separate `make prog-flash` target programs the
**FPGA bitstream**, not EmuTOS.

### Reset button and boot switches

The current FPGA design connects an active-low reset button to the system
reset logic. Pressing it resets the system; reset remains asserted while the
button is held and for approximately 20 ms after its synchronized release.
The monitor restarts and reads the boot switches once per reset. Set the
switches before pressing reset to apply a new selection.

EmuTOS software restarts do not return to the monitor or reset the FPGA:
Ctrl+Alt+Delete performs a warm restart, and Ctrl+Alt+Right Shift+Delete
(without Left Shift) invalidates the RAM configuration marker for a cold
restart of the loaded EmuTOS image. A cold restart selects C: if available;
a warm restart preserves the boot drive. Early RT68ICE initialization masks
inherited peripheral interrupts until each driver installs its handlers.
Board testing confirmed that software restart no longer hangs after the version
banner. The subsequent keyboard-reset fix now waits for Ctrl, Alt, right Shift
and Delete to be released before restarting, polling hardware reports across
all four USB ports. The old screen remains visible while the chord is held;
release it to begin the restart. This prevents those held keys from selecting
A: and skipping accessories/configuration in the next boot. Generic startup
handling is unchanged: press Ctrl/Alt again during startup for deliberate boot
options. Physical reset and other software-reset callers are unchanged.

Local validation: `make rt68ice` passes.
The keyboard-reset fix and restored standard welcome defaults are implemented
in `master`. On 2026-11-24, the user confirmed the fix works on the board and
then confirmed warm reset skips the welcome screen while cold reset uses the
three-second countdown. Further checks include staged key release, chords split
across keyboards, C: selection, accessories/configuration and deliberate Ctrl/Alt
boot options (see [TODO](doc/rt68ice.md)). No FPGA rebuild is required.

The physical button does not explicitly clear SDRAM or the EmuTOS boot
markers, so a button reset does not guarantee cold-boot initialization.

| SW1 | SW0 | Startup behavior |
| --- | --- | --- |
| OFF | OFF | Enter the monitor immediately. |
| OFF | ON | Load, validate and boot the flash image immediately (normally EmuTOS). |
| ON | Either | Wait approximately 10 seconds, then boot; serial ESC cancels to the monitor. |

**SW1 overrides SW0. SW2 is reserved and currently ignored.** ON corresponds
to a logical set bit: the FPGA synchronizes and inverts the physical switch
inputs. The read-only DIP-switch device occupies `$0212C000`–`$0212FFFF`; a word
read at `$0212C000` returns SW0, SW1 and SW2 in bits 0, 1 and 2, with the other
bits zero. Writes have no effect. This is an RT68ICE-specific device, separate
from the Atari DIP-switch interface.

These options require the matching FPGA bitstream and monitor; rebuilding
EmuTOS alone does not add them. Further details are in the RT68ICE
[flash and monitor documentation](https://github.com/fabbrimichele/rt68ice/blob/main/doc/spi_flash.md#monitor-image-loading).

With SW1 ON, reset prints the title followed by:

```text
Boot: EmuTOS in 10 seconds; ESC on serial enters monitor
```

Press **ESC** (ASCII 27, `0x1b`) on the **serial terminal** during this window
to cancel autoboot and enter the monitor. The ESC character is consumed, leaving
the command prompt ready for input. Other received bytes are discarded without
restarting the countdown, so incidental serial input does not cancel autoboot.
If no ESC is received, the monitor automatically runs the same load-and-validate
path as `boot`. USB keyboard input does not
cancel the countdown. The delay uses a software polling loop calibrated for
25 MHz, so its duration is approximate. Immediate boot (SW1 OFF, SW0 ON)
does not offer this cancellation window; select both switches OFF and reset
to recover the monitor prompt.

### Manual flash loading and booting

At the monitor prompt:

```text
loadflash
```

This reads the fixed flash offset `0x00100000`, validates the image and copies
its payload to the address from its header. It should print `Done.` and
`Loaded at 01F80000`, then stay in the monitor. Enter `run 01F80000` to execute
the loaded image, or use:

```text
boot
```

`boot` loads and validates the flash image again, then jumps to its load
address only if successful. Neither command takes an address argument or
writes flash. Flash loading and validation take additional time after the
selected startup delay; the current monitor uses a 1.5625 MHz SPI clock.
Missing/corrupt images, invalid ranges, busy flash or SPI timeouts return to
the monitor without booting. A failed load may leave untrusted data in SDRAM;
do not manually execute it.

If automatic boot fails, the monitor reports the error and presents its command
prompt without restarting the countdown. The 10-second window is the time to
cancel autoboot; flash loading and validation take additional time. The RGB LED
stays off during normal monitor and boot operation and turns red on image load
or boot errors.

### Image format and validation

The image is a big-endian monitor transfer image, not a raw `emutos.img`:

| Offset | Size | Field |
| --- | ---: | --- |
| `0x00` | 4 bytes | ASCII magic `RT68` |
| `0x04` | 4 bytes | Load address (`0x01f80000`) |
| `0x08` | 4 bytes | Payload length |
| `0x0c` | 4 bytes | CRC-32/ISO-HDLC of the payload |
| `0x10` | variable | Raw EmuTOS payload |

The updated monitor shares header parsing and CRC-32/ISO-HDLC validation
between serial and flash loading. It rejects invalid magic, a zero payload
length, an odd load address, or a payload outside application SDRAM
(`0x00010000` through `0x00dfffff`). Flash lengths must also fit the flash
capacity. It calculates CRC while copying the payload and reports a CRC error
if the calculated value differs from the header.
`tools/make_rt68ice_image.py` creates this header as part of `make rt68ice`.

## Current hardware support

- Nine FPGA video modes, selectable from the desktop resolution dialog:

  | Hardware ID | Resolution | Bitplanes | Colours |
  | --- | --- | --- | --- |
  | 0 | 320x200 | 4 | 16 |
  | 1 | 640x200 | 2 | 4 |
  | 2 | 640x400 | 1 | 2 |
  | 3 | 320x240 | 4 | 16 |
  | 4 | 640x240 | 2 | 4 |
  | 5 | 640x480 | 1 | 2 |
  | 6 | 320x240 | 8 | 256 |
  | 7 | 640x240 | 4 | 16 |
  | 8 | 640x480 | 2 | 4 |

  Standard ST Low/Medium/High XBIOS resolution indices select hardware modes
  0/1/2. The boot default is ST High (640x400 monochrome). VIDEL-style mode
  descriptions distinguish the ST modes using `VIDEL_COMPAT`; the six extended
  modes retain their existing descriptions. All modes use the framebuffer at
  `0x02000000`; the FPGA supplies the borders for the ST modes. The largest
  modes still require 75 KiB of video RAM. The 8-bitplane mode has full EmuTOS
  VDI support for 256 palette entries; the FPGA receives 24-bit RGB palette
  values. Lower-depth modes retain ST-compatible palette handling, with white
  background/black foreground in both monochrome modes.
- USB keyboards and mice on any of the four ports. Multiple keyboards share
  keyboard input, with held keys and modifiers tracked per port; multiple mice
  share the pointer and combine their held buttons.
- USB gamepads on any port: the first two detected gamepads in physical port
  order map to Atari joystick 1, then joystick 0. With gamepads on ports 3
  and 4, this preserves the previous mapping. Additional gamepads are ignored.
  Directions map to the Atari joystick direction bits; A, B, X and Y each
  act as fire. Select and Start are ignored. The driver sends standard IKBD
  joystick packets through `joyvec` when the state changes, and supports
  event reporting (`0x14`), interrogation mode (`0x15`), interrogation
  (`0x16`), and disabling joystick events (`0x1a`). Joystick monitoring and
  keycode modes are not implemented. Both joysticks can coexist with the mouse.
- 32 MiB SDRAM. EmuTOS is loaded at `0x01f80000`, reserving the top
  512 KiB and leaving 31.5 MiB as contiguous ST-RAM; video memory
  begins at `0x02000000`.
  On the previous 13.5 MiB configuration, YAARTTT 0.2.3 tested approximately
  13.35 MiB of free SDRAM: ten complete
  passes and pass 11 in progress, with zero reported errors. See the
  [memory validation results](https://github.com/fabbrimichele/rt68ice/blob/main/doc/validation.md#yaarttt-memory-integrity).
  Dedicated byte-lane preservation and mixed byte/word/longword checks would
  extend this coverage; they are optional follow-up tests. Reserved OS memory,
  low-memory BRAM and the framebuffer were outside the YAARTTT test range.
- Serial console at 57600 baud.
- SD card storage using SPI mode (one data bit).
- Onboard SPI flash image loading and EmuTOS boot via the ROM monitor, including
  DIP-selected monitor, immediate boot and delayed boot modes. Delayed boot
  offers an approximately 10-second serial ESC cancellation window.
- Hardware reset button and three read-only DIP switches, with boot settings
  applied on reset (requires the matching FPGA design and monitor).
- 200 Hz system timer.
- DS3231 real-time clock used by the BIOS date/time calls through the I²C
  controller. RTC years 2000–2099 map to the corresponding GEMDOS dates.
  Reads support BCD calendar data in 12- or 24-hour mode; writes use 24-hour
  mode. Set the clock through the desktop clock accessory, BIOS `Settime()`,
  or GEMDOS `Tsetdate`/`Tsettime`.
  Boot reads leave the RTC unchanged. If the oscillator-stop flag (OSF) is
  set, the calendar is invalid, or I²C communication fails, reads return
  EmuTOS's default date/time. Explicitly setting a valid date enables
  battery-backed timekeeping and clears OSF while preserving alarm flags
  and other control settings. Polling is bounded; after an I²C failure,
  reset the FPGA before retrying because the controller has no software
  abort command. Temperature diagnostics remain available in the standalone
  RT68ICE utilities; alarms and the AT24C32 EEPROM are not used by EmuTOS.
  See the [module and standalone test documentation](https://github.com/fabbrimichele/rt68ice/blob/main/doc/ds3231.md).
  The standalone utilities passed board tests, including battery retention.
  On 2026-11-28, EmuTOS displayed the RTC date/time at boot and the user
  confirmed the subsequent clock-setting, reset and power-cycle checks worked.
- PSG-compatible audio.

## 68020 compatibility

On 2026-12-06, the existing EmuTOS **20261129** image booted on RT68ICE's
TG68K 68020 configuration, detected **M68020**, and reported **32256 KiB
ST-RAM**. Selecting this CPU mode requires the corresponding FPGA bitstream;
no EmuTOS source change, rebuild or replacement image was needed.
The CPU/system clock remains 25 MHz and the external data bus remains 16-bit.
This configuration adds neither an FPU nor an MMU.

Reported hardware checks completed six YAARTTT passes with zero errors over
`$00026AE8–$01F80000`; pass seven was still clean in the supplied partial log.
SD reads of programs and MIDI files, a simple text-file write, MIDI playback
and reset also worked. These are compatibility checks for the tested
configuration, rather than exhaustive instruction or peripheral validation.

With the same GCC 4.6.4 toolchain on the 68020 core, CoreMark validated at
**13.559322 iterations/s** for the 68000-targeted binary and **16.006403** for
the 68020-targeted binary (about **18.05%** higher). The 68000-targeted binary
scored **13.477089** on the 68000 core. These are single runs; the larger gain
comes from compiling the benchmark for 68020. EmuTOS itself was unchanged.
See the [FPGA implementation and full validation report](https://github.com/fabbrimichele/rt68ice/blob/cpu-68020/doc/cpu-68020.md)
and [RT68ICE PR #55](https://github.com/fabbrimichele/rt68ice/pull/55).

## SDRAM cache

The current FPGA has an 8 KiB unified cache with four-word burst fills,
write-hit updates and a single-entry posted-write buffer. Cache validity now
resides in the FPGA cache RAM, with a roughly 41 us reset-invalidation sweep.
This FPGA-only change requires no EmuTOS source change, rebuild or flash-image
update. The cache profiler is optional and disabled by default in FPGA builds.

On 2026-12-06, the supplied tests showed all five standalone SDRAM checks
passing, an unchanged 3,329-cycle copy benchmark, and four complete YAARTTT
passes with zero errors over `$00026AE8` to `$01F80000` (pass five continued).
One CoreMark run validated at **15.163002 iterations/s**, versus the prior
32 MiB result of 15.180265: three additional timer ticks (15 ms), about 0.11%
lower throughput. These single runs are consistent with preserved performance.
The earlier posted-write mean was 15.170670 iterations/s across three runs.
See the [RAM-backed cache validation](https://github.com/fabbrimichele/rt68ice/blob/main/doc/validation.md#ram-backed-cache-validity-hardware-validation-2026-12-06)
and [complete performance progression](https://github.com/fabbrimichele/rt68ice/blob/main/doc/validation.md#cache-performance-progression).

### Historical registered 2 KiB cache results (2026-11-14)

The version tested in this historical section integrated a 2 KiB unified, direct-mapped
cache for SDRAM, with 1,024 one-word entries. CPU writes reach SDRAM and
invalidate the selected cache slot; writes do not allocate entries. Requests
and responses between cache and SDRAM are registered. This requires the
updated FPGA bitstream, with no EmuTOS driver change. CPU/system and SDRAM
clocks remain 25 MHz and 50 MHz respectively.

The original cache had long combinational paths between the system and SDRAM
clock domains: reported maxima were 25.528 ns and 22.153 ns, exceeding their
shortest nominal 20 ns edge interval. Passing per-clock build checks did not
establish that these crossings met timing. Registers were added to capture
requests going to SDRAM and data/completion returning to the cache, breaking
those long paths into shorter paths. The new maxima are 11.370 ns and
7.841 ns. This improves timing margin at the cost of two extra system cycles
per miss or write; cache hits keep their previous latency. Registration was
the chosen timing improvement, rather than a requirement of caching itself;
explicit related-clock setup/hold sign-off remains outstanding.

User-supplied on-board results on 2026-11-14:

| Configuration | SDRAM copy counter cycles | Copy speed vs uncached | CoreMark iterations/s | CoreMark score vs uncached |
| --- | ---: | ---: | ---: | ---: |
| Uncached baseline | 7,191 | 1.00x | 7.013069 | 1.00x |
| Original 2 KiB cache, before registers (historical) | 3,733 | 1.93x | 12.861736 | 1.83x |
| **Registered 2 KiB cache (historical)** | **4,433** | **1.62x** | **11.010184–11.013216** | **1.57x** |

Copy speed is the uncached cycle count divided by the measured cycle count.
CoreMark score is measured iterations/s divided by uncached iterations/s.
Higher ratios indicate better performance in both columns. This historical registered cache's CoreMark ratio is
**1.57x**; **1.83x** describes the historical cache before registration.

The registered cache improves copy workload speed by **1.62x** and CoreMark
throughput by about **57.0%** versus uncached. Compared with the original
cache, copy time increases 18.8% and CoreMark throughput falls about 14.4%.
Registration adds two system cycles total to misses and writes; hit latency
is unchanged. Copy results are single measurements per configuration and
include instruction fetches and writes, rather than measuring raw bandwidth.

The registered version passed monitor data bus, row/bank conflict, timing and
upper-SDRAM stress checks. YAARTTT completed three passes with zero reported
errors over `$00026B18`–`$00D80000` (approximately 13.35 MiB); pass 4 was in
progress. Three CoreMark runs all validated with matching CRCs: two at 3,632
ticks/11.013216 iterations/s, and one at 3,633 ticks/11.010184 iterations/s,
all with 200 iterations. Loaded binary hashes and external timer accuracy
were not verified.

The original cache version completed five identical validated CoreMark runs,
including one after reboot. It also passed three 1 MiB
`FILETEST run C:\CACHE01.DAT 1 3` write/close/reopen/verify passes and a
post-reboot `FILETEST verify C:\CACHE01.DAT`, checking the retained header,
every payload byte and exact length. These FILETEST/persistence results apply
to the original cache; they have not been repeated for the registered version.
Integrity-mode timings are not comparable with the sequential `speed` workload.

An initial Desk-menu reset on the original cache could not be reproduced after
reprogramming; its cause remains unresolved. The registered-interface timing
run reports cross-domain maxima of **11.370 ns** and **7.841 ns**, below the
shortest nominal 20 ns edge interval, with all final per-clock checks passing
and 51/56 block RAMs used. The report does not establish explicit related-clock
setup/hold slack, so full timing sign-off remains outstanding. Repeated
desktop/reset/power-cycle checks also remain useful. The loaded hardware build
was not tied to the archived route by hash.

See the [registered-cache hardware results](https://github.com/fabbrimichele/rt68ice/blob/main/doc/validation.md#registered-cache-hardware-validation-2026-11-14)
and [interface timing report](https://github.com/fabbrimichele/rt68ice/blob/main/doc/cache-registered-interface.md).
Four-word lines, burst reads and a larger cache were not features of that
tested implementation; they were implemented and tested in later FPGA versions.

## Testing joystick input

The generic TOS joystick event diagnostic is maintained in the sibling
`emutos-apps` repository, under `joytest`. Build it on the host:

```sh
make -C ../emutos-apps/joytest
```

Copy `../emutos-apps/joytest/joytest.prg` to the SD card and run it under
EmuTOS. Alternatively, start a ZMODEM receiver on RT68ICE and run
`make -C ../emutos-apps/joytest send-setting-port` on the host.
Connect one gamepad to any USB port for joystick 1. With two gamepads, the
lower-numbered port supplies joystick 1 and the higher-numbered port supplies
joystick 0. Connect devices before reset for these tests; disconnect cleanup
and hot swapping are not covered by this change. The program displays
both joystick states whenever they change. Test each direction and A/B/X/Y:
up is `01`, down `02`, left `04`, right `08`, and fire `80`; combinations
OR these bits together. Releasing all controls should return the state to
`00`. Start and Select should have no effect. If two pads are connected,
verify that moving one does not clear the other pad's held controls.
Press any keyboard key to exit and restore the previous joystick callback.
This tests the USB interrupt and IKBD event callback path; it does not test
interrogation mode.

### Testing USB port routing

After loading the updated EmuTOS image, check typing, modifiers, mouse movement
and clicks with the keyboard and mouse connected to different port pairs,
resetting between arrangements. Also test two keyboards holding the same key
and two mice holding the same button: releasing one must leave the other
device's press active. Physical board validation of this routing change is
pending. The routing feature itself did not require a register-interface change;
the current image additionally requires the relocated FPGA device map above.

## SD SPI payload transfers

SD-card SPI hardware support and the EmuTOS driver are implemented and have
passed the file-integrity and throughput tests recorded below. Further
performance improvements are optional. Verification after a reboot also passed,
as reported by the user on 2026-11-09.

The RT68ICE driver uses 16-bit SPI transfers for payload byte pairs, with
one CPU word access to the data register per pair. Aligned RAM buffers also
use word accesses; unaligned buffers use byte packing/unpacking to avoid
68000 address errors. Each 512-byte payload uses 256 START/completion
sequences. Commands, tokens, response polling and CRC bytes remain in 8-bit
SPI mode. The driver preserves the clock divisor and restores 8-bit mode
before returning, including for odd-length and discarded payloads. Other
targets retain their existing byte-transfer loops.

This build requires the FPGA's new SPI register interface, including low-byte
data reads. It is incompatible with the earlier split Data High/Data Low map:

| CPU address | Driver access |
| --- | --- |
| `$02120000` | Word data writes and payload reads |
| `$02120001` | Byte reads for 8-bit SPI responses |
| `$02120003` | Byte command/status |
| `$02120005` | Byte configuration |

Build with `make rt68ice`. On the matching FPGA, three 1 MiB mixed-size
integrity passes and three 4 MiB speed passes completed with all payloads
verified. Aggregate throughput reached **245.0 KiB/s write and 293.0 KiB/s
read**. Compared with the previous driver using separate data-byte registers
(206.3/225.5 KiB/s), this improves writes by **18.7%** and reads by **29.9%**.
Full results are in the
[validation report](https://github.com/fabbrimichele/rt68ice/blob/main/doc/validation.md#cpu-word-access-spi-interface).
The user also confirmed successful file verification after a reboot on
2026-11-09, validating persistence for the tested configuration. The test
filename and command output were not recorded with that confirmation.

After loading this EmuTOS image on the matching FPGA, use new filenames for
integrity and speed checks (the test refuses existing files):

```text
FILETEST run C:\CHECKW.DAT 1 3
FILETEST speed C:\SPEEDW.DAT 4 3
```

Compare against 206.3 KiB/s write and 225.5 KiB/s read using the same card and
benchmark binary to measure the additional benefit of CPU word data accesses.
After a successful complete run, reboot normally and run
`FILETEST verify C:\SPEEDW.DAT` to check persistence.

## Remaining work

- Broaden application testing on the 68020 FPGA configuration and repeat
  matched-toolchain benchmarks. Initial EmuTOS boot, six clean YAARTTT passes,
  basic SD file I/O, MIDI playback and reset are complete; see
  [68020 compatibility](#68020-compatibility). No EmuTOS CPU-mode implementation
  remains necessary for these tested paths.
- Check boot and recovery behaviour for absent or corrupt SD media. SD SPI
  hardware, driver implementation, file-integrity tests, sequential-throughput
  measurements and verification after a reboot are complete for the tested
  configuration.
- Extend `rt68ice_ikbd_writeb()` to support mouse and keyboard IKBD commands.
  It currently handles joystick reporting commands; USB mouse and keyboard
  input is delivered directly by the interrupt handlers, without implementing
  the corresponding IKBD commands.
- The 32 MiB FPGA SDRAM/cache path and top-of-RAM EmuTOS image are implemented.
  Six expanded-range YAART passes and one validated CoreMark run passed.
  CPU address bits 24/25 work in the core's 68000 mode; a CPU-mode change is
  not required for the expanded memory. Repeat flash-boot/application checks
  with the new image.
- Complete related-clock setup/hold sign-off and repeat desktop, reset,
  power-cycle and FILETEST checks with the registered SDRAM cache. SDRAM
  diagnostics, three YAARTTT passes and three validated CoreMark runs are
  complete; the initial Desk-menu reset's cause remains unresolved.
- The 8 KiB cache, burst-filled lines, write-hit updates and posted-write buffer
  are implemented; repeat application/file-I/O checks with the relocated map.

## Optional SD performance improvements

If further SD performance work is needed, use **245.0 KiB/s write and
293.0 KiB/s read** as the current baseline. Profile filesystem and
sector-transfer time before choosing a change. Possible improvements include
continuous SPI transfers with an FPGA FIFO or sector buffer; native four-bit
SD mode is a larger future extension.

Any such change should preserve shared SD/flash controller selection and be
checked with the same mixed-size integrity, sequential-throughput and
normal-reboot readback tests, plus monitor flash boot. Record results in the
[validation report](https://github.com/fabbrimichele/rt68ice/blob/main/doc/validation.md#cpu-word-access-spi-interface).
