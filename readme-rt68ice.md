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
| MIDI UART | `$021C4000` |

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

## Console UART FIFOs

The `console-uart-fifo` branch enables the UART16750's **64-byte RX and TX
FIFOs** for EmuTOS. It requires the UART16750 FPGA implementation; the old
T16450 implementation is not supported by this FIFO driver. Baud rate and
framing are inherited from the monitor: **156,250 baud** with the fast monitor,
or the previous 57,600-baud setting with the earlier monitor. EmuTOS does not
write the baud divisor during FIFO initialization.

Initialization masks UART interrupts, waits for pending output to finish,
sets DLAB while writing FCR `$67`, restores the line format and then enables
receive interrupts on CPU level 3. FCR selects 64-byte mode, resets both queues
and sets the receive interrupt threshold to **16 bytes**. Smaller input bursts
are handled by the UART's receive-timeout interrupt.

The receive handler masks off the upper IIR FIFO-status bits and drains all
available bytes for both receive-data and receive-timeout interrupts. Input
continues to use the existing serial IOREC, or the IKBD queue when configured
as the serial console. Their existing software-buffer limits still apply.

Transmit calls can fill the FIFO across successive byte writes. A software
credit count tracks safe writes from the last empty indication; it waits for
empty only after those credits are exhausted. Credit checks and writes are
protected against interrupt-context output, while interrupts are restored
between polling attempts. Early debug output before FIFO initialization
retains conservative single-byte handling. MIDI configuration is unchanged.

Build and load the updated image with the UART16750 bitstream already running:

```sh
make rt68ice
python3 ~/rt68ice/tools/serial_load.py emutos-rt68ice.img
```

The uploader defaults to 156,250 baud with the fast monitor. For an older
57,600-baud monitor, add `--baud 57600`. Picocom can remain open at the matching
speed to display replies and program output; do not type during the upload.
The uploader retains its send-delay-run behaviour and does not read replies.
The 156,250-baud default requires a rebuilt RT68ICE FPGA bitstream. With the
earlier fast monitor still loaded, use `--baud 312500` until reprogramming.
The monitor still disables FIFOs on handoff; this driver enables them again
once its receive handler is installed.

Local validation passed `make rt68ice`, temporary checks of the driver routines
with simulated registers in all three serial-console routing configurations,
and a separate GHDL UART FIFO/IRQ test. Checks covered 64-byte RX/TX ordering,
short-burst timeout interrupts, FIFO status masking, full/empty handling,
initialization/framing, early output, interrupt masking and reinitialization.
These were separate driver and UART tests, not complete CPU/OS co-simulation.

On **2026-12-10**, console operation passed and the serial-console-off image
completed **two 256 KiB XYZ transfers**, with completion on both ends and
matching SHA-256:
`c20b55f01c3ee2e174e5b9c67b757286d4cca2674c5f6f765c2ff58276aabcba`.
The current RT68ICE host/monitor rate is **156,250 baud**, inherited by this
driver without programming its divisor. Four consecutive monitor uploads also
passed with atomic host baud/raw setup. These establish the reported paths;
longer stress, overflow/error injection and mixed-peripheral testing remain
follow-ups. Earlier transfer-completion failures preceded these successful
checks; not every earlier symptom has a separately proven cause.

On hardware, check boot output, individual serial keystrokes, short pasted
commands and longer input while USB keyboard/mouse and timers remain responsive.
Check serial output and a warm reset as well. In a serial-console build, single
keystrokes below the RX threshold specifically exercise timeout handling. For
register inspection, IIR at `$02104004` has FIFO status bits `$E0` set; a pending
RX-data interrupt reads `$E4`, RX timeout `$EC`, and no pending interrupt `$E1`.
IIR/LSR reads have acknowledgement side effects, so inspect with interrupts
masked or use a controlled diagnostic rather than reading them concurrently
with the driver.

## MIDI OUT

Polling MIDI output uses the independent UART at `$021C4000`, now UART16750
on current RT68ICE hardware in place of the original T16450. It initializes
31,250 baud, 8N1 from the 25 MHz system clock (divisor 50), with 64-byte
hardware FIFOs enabled, receive interrupts on CPU level 2, and polling output. FIFO support requires
the UART16750 FPGA implementation; the older T16450 configuration is no longer
supported by this MIDI driver.
The MIDI device map was introduced by [RT68ICE PR #52](https://github.com/fabbrimichele/rt68ice/pull/52);
FPGA builds predating that map cannot run this image safely. Console FIFO
support additionally requires the UART16750 FPGA implementation.

- BIOS `Bconout(3, byte)` sends a MIDI byte.
- BIOS `Bcostat(4)` returns -1 when the MIDI transmitter can accept a byte,
  otherwise 0. TOS swaps the MIDI and keyboard output-status vectors.
  `Bconstat(3)` is input status, not output status.
- XBIOS `Midiws(count_minus_one, buffer)` uses the same output driver.
- The driver queues up to 64 bytes after observing an empty transmit FIFO.
  It tracks conservative free-space credits because the UART's THRE bit
  reports empty, rather than whether one more byte fits. Status queries do
  not consume credits. When credits run out, output waits for empty before
  refilling them; a partially drained FIFO may therefore still report busy.
- Checking space, reserving a slot and writing the byte happen with CPU
  interrupts masked. Each wait iteration restores the caller's interrupt
  mask, allowing normal foreground output to coexist with USB and timer
  interrupts. Calls made with interrupts already masked preserve that mask.
- Initialization drains previous output before resetting both FIFOs, enables
  64-byte mode with DLAB set, and retains divisor 50. The receive FIFO is
  serviced by the [MIDI IN driver](#midi-in). The wire rate remains 31,250 baud; buffering reduces software
  waiting for short bursts and does not increase MIDI bandwidth.
- MIDI IN uses the standard BIOS input queue and callbacks described below.
  Direct access to Atari MIDI ACIA registers is not emulated. Output calls are blocking,
  matching the existing EmuTOS MIDI output convention.

Build with `make rt68ice`, then upload the rebuilt image using the commands
below. This image requires UART16750 with MIDI IRQ routing to level 2; see
[MIDI IN](#midi-in). Use the C output test in the companion `emutos-apps` repository:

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

### MIDI FIFO validation

Local validation of the original MIDI OUT FIFO update includes a successful `make rt68ice`
build and temporary host checks using the actual MIDI driver functions with
a modeled UART. These cover a 513-byte stream, the 64-byte boundary,
busy/status queries without
consuming slots, empty-FIFO credit replenishment, byte order, waiting with
the caller's interrupt mask restored, interrupt-context interleaving and
reinitialization. Compiled 68000 disassembly confirms byte-wide MIDI register
accesses, divisor 50, FCR `$27` while DLAB is set, and atomic credit/write
handling. These checks do not replace FPGA timing or hardware playback tests.

On 2026-12-11, the user confirmed MIDI playback with the FIFO update, which
was subsequently merged. To extend coverage with the full-duplex driver, run MIDITEST's BIOS tone/scale, XBIOS `Midiws()` and panic options, then
play a multi-instrument MIDI file with SMF-PLAYer, including percussion.
Exercise USB keyboard/mouse input during playback, check for missing or stuck
notes, and repeat playback after a warm reset. A controlled burst longer than
64 bytes and sustained output would extend the coverage. Previously reported
MIDI playback tests from 2026-11-29 used the earlier one-byte polling driver.

## MIDI IN

The MIDI UART16750 receive interrupt is routed to **CPU level 2**, below
console serial (3), video (4), timer (5) and USB (6). This driver requires
that FPGA routing, validated with the standalone `midi_in_irq_test` monitor
application on 2026-12-13. A UART16750 bitstream with working polling RX
alone is insufficient. If the level-2 routing is already programmed, no
further FPGA rebuild is needed to test this EmuTOS image.

Connect the opto-isolated MIDI receiver's 3.3 V logic output to H3, sharing
logic-side ground with the FPGA. Do not connect DIN current-loop signals
directly to FPGA pins. See the [RT68ICE MIDI diagnostics and wiring](https://github.com/fabbrimichele/rt68ice/blob/main/doc/midi.md).

The driver configures 31,250 baud/8N1, 64-byte RX/TX FIFOs, a 16-byte receive
threshold (FCR `$67`) and receive-data/timeout plus line-status interrupts
(IER `$05`). Short packets are serviced through the character timeout,
approximately 1.28 ms after reception stops. The handler drains the FIFO
and forwards every raw byte through `Kbdvbase()->midivec`, including Active
Sensing (`FE`), MIDI Clock (`F8`) and bytes using running status. It does not
parse MIDI messages or automatically echo received data to MIDI OUT.

- BIOS `Bconstat(3)` returns -1 when input is queued, otherwise 0.
- BIOS `Bconin(3)` waits for and returns the next byte as a nonnegative value
  in the range 0-255.
- XBIOS `Iorec(2)` exposes the standard MIDI IOREC. Its default 128-byte
  buffer has 127 usable slots. The default `midivec` respects a buffer or
  size installed by the application, wraps indices and discards new bytes
  when full. The hardware FIFO is still drained when this queue is full.
- Applications can replace the normal register-ABI `midivec`, `vmiderr` and
  `midisys` callbacks. The IRQ wrapper and C-callable bridges preserve the
  required registers. The default `midivec` queues input; a replacement
  callback must chain it if BIOS input should remain available.
- Hardware overrun invokes `vmiderr` with the next delivered byte. Transmit
  LSR reads acknowledge UART errors too, so the driver retains overrun until
  reception can notify the callback. Line-status reads acknowledge parity,
  framing and break indications; input is forwarded as raw bytes. These
  hooks do not emulate Atari ACIA registers or MFP interrupts.

Startup first disables stale MIDI IRQs, then initializes the IOREC and
callbacks before installing the level-2 vector and enabling reception. This
also applies to warm reset with continuing keyboard/Active Sensing traffic.
MIDI OUT keeps its existing FIFO credits and divisor 50.

Validation: `make rt68ice` succeeds. A temporary co-simulation runs functions
from the compiled EmuTOS image on the real translated TG68K core in both
68000 and 68020 modes with modeled UART registers. It checks receive-data,
timeout and line-status handling; unsigned BIOS reads (including NUL and FF);
IOREC overflow/wrap and application-resized queues; custom MIDI callbacks
that clobber scratch registers; overrun acknowledgement during TX; a
status-only interrupt; and warm initialization with pending input. The image
header/CRC is checked, and the unchanged Atari ACIA backend still compiles.
These checks do not replace physical UART/FIFO timing or OS hardware tests.

On 2026-12-13, the user confirmed that
[MIDIIN.TOS](https://github.com/fabbrimichele/emutos-apps/tree/main/rt68ice/midiin)
works on EmuTOS with this receive driver, exercising BIOS `Bconstat(3)` and
`Bconin(3)`. This confirms basic end-to-end reception, following successful
standalone polling and level-2 IRQ monitor tests. Upload the rebuilt image
and run MIDIIN.TOS to repeat the check. Expect `FE` while idle on keyboards
that send Active Sensing, and Note On/release messages when playing keys.
Extended traffic, simultaneous MIDI OUT/USB activity and warm-reset
validation remain follow-ups.
Do not treat launching a sequencer as proof of MIDI compatibility: programs
accessing Atari ACIA/MFP hardware directly may need additional support.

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
python3 ~/rt68ice/tools/serial_load.py --port /dev/ttyACM0 emutos-rt68ice.img
```

The fast monitor/uploader default is 156,250 baud; use `--baud 57600` with an
older monitor. Picocom may remain open at the same speed to display monitor
replies; do not type during upload. The script sends the image unchanged,
waits briefly and then sends `run 01F80000`; it does not read acknowledgements.
The monitor performs the CRC check. To load without automatically sending
`run`, add `--no-run` and check for `Done.` before entering `run 01F80000`.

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
no EmuTOS source change, rebuild or replacement image was needed for that
initial 68020 validation.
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
See the [FPGA implementation and full validation report](https://github.com/fabbrimichele/rt68ice/blob/main/doc/cpu-68020.md)
and [RT68ICE PR #55](https://github.com/fabbrimichele/rt68ice/pull/55).

### Switching back to 68000 with retained RAM

On 2026-12-11, booting EmuTOS after selecting the 68000 FPGA configuration
failed with a bus error during `getmpb()`. The exception-frame flag
`longframe` could retain its 68020 value in system-variable RAM across the
CPU change. The BIOS trap handler then skipped an extra two bytes and read
an incorrect argument pointer (`$78760000` instead of `$00007876`).

CPU initialization now explicitly clears `longframe` before CPU detection;
it sets the flag again for 68010 and later CPUs. The updated image built
successfully, and the user confirmed that it boots with the 68000 FPGA
configuration. Rebuild and reload EmuTOS to obtain this fix; no FPGA rebuild
is required for the software correction. Repeat testing in both CPU modes,
including resets and power cycles, remains useful.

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
  [68020 compatibility](#68020-compatibility). Extend CPU-switch, warm-reset
  and cold-start coverage beyond the confirmed 68000 boot with the frame fix.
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

### XYZ transfer and power-cycle checks

Use `RT68ICE_DEFS=-DCONF_SERIAL_CONSOLE=0` for XYZ so received bytes enter the
RS232 IOREC instead of the console keyboard queue. Clean when switching that
option to avoid mixing differently configured objects. Use USB keyboard and
display input to operate EmuTOS:

```sh
make clean
make rt68ice RT68ICE_DEFS=-DCONF_SERIAL_CONSOLE=0
```

**FPGA SRAM programming and serial-loaded EmuTOS are temporary.** After moving
the SD card to Linux and power-cycling, older flash images may boot instead.
This caused a later startup failure; reloading both tested versions resolved
it. With SW1 OFF and SW0 OFF, reload before repeating the test:

```sh
cd ~/rt68ice
make prog
python3 tools/serial_load.py ~/emutos-ice/emutos-rt68ice.img
```

Create the test file in a persistent folder before starting XYZ:

```sh
mkdir -p ~/uart-test
dd if=/dev/urandom of=~/uart-test/FIFOTEST.BIN bs=1024 count=256
sha256sum ~/uart-test/FIFOTEST.BIN
```

Remove the previous destination test file, start XYZ in receive mode, and close
picocom. Explicitly configure the PC port because terminal exit can restore
older settings. The validated sender uses the original `sz -b -e` options,
without diagnostic packet/window limits:

```sh
python3 - <<'PYCODE'
import os, subprocess, sys
sys.path.insert(0, os.path.expanduser("~/rt68ice/tools"))
from serial_load import configure_serial
filename = os.path.expanduser("~/uart-test/FIFOTEST.BIN")
if not os.path.isfile(filename):
    raise SystemExit("Create ~/uart-test/FIFOTEST.BIN before starting XYZ")
with open("/dev/ttyACM0", "r+b", buffering=0) as port:
    configure_serial(port.fileno(), 156250)
    subprocess.run(["sz", "-b", "-e", filename],
                   stdin=port, stdout=port, check=True)
PYCODE
```

Require completion on both ends without timeout, cancellation or a skipped-file
message. Safely move the card to Linux and compare the file size (262,144 bytes)
and hashes:

```sh
sha256sum ~/uart-test/FIFOTEST.BIN
sha256sum /run/media/michele/EMUTOS/FIFOTEST.BIN
```

The software RS232 queue remains 256 bytes. Increasing it was considered during
diagnosis but was not needed for the verified transfers. These tests do not
prove it can absorb arbitrary delays or sustained unthrottled traffic.

### FPGA UART integration requirements

Use the updated RT68ICE bitstream with stable CPU write direction for console
and MIDI and upper-byte strobe-qualified UART selection. The old pulsed-write
mapping could generate unintended reads during TX and consume RX bytes; a GHDL
negative control reproduced that fault. The correction and bus-controller
regression pass, and the latest board checks above used the corrected build.
Host configuration also now applies raw/custom baud in one operation without
an intermediate 38,400-baud setting and allows 100 ms to settle before sending.

No EmuTOS source change is required when the monitor's baud changes: the driver
inherits it. This PR adds the FIFO initialization/interrupt/transmit support.
MIDI remains at 31,250 baud; its FIFO output and level-2 receive driver are
documented above. See [RT68ICE serial documentation](https://github.com/fabbrimichele/rt68ice/blob/main/doc/serial.md)
for the companion firmware/hardware changes and their validation limits.
