# EmuTOS software compatibility

Track programs tested with EmuTOS, including the tasks that worked and any
limitations. Results apply to the recorded program version, hardware and
configuration.
A program opening successfully is only a launch check.

## How to use this list

Test one or two programs per session. Add a row for each version tested and
record the actions you tried. Add detailed notes below when a failure or
workaround needs explaining. Reuse the same configuration ID until the FPGA,
EmuTOS build or another relevant part of the setup changes. Record screen mode
and colour depth per result; changing only the screen mode does not require a
new configuration ID.

Suggested checks, where applicable:

- Launch the program and exercise its menus or command input.
- Open a representative file, or create a small document/image.
- Edit it; check keyboard, mouse and screen updates.
- Save, close, reopen and check the contents.
- Exit and confirm the desktop or command shell still works.

Mark features you did not exercise as untested; record skipped checks as N/A.
Use copies of sample documents so each session is easy to repeat.

## Result labels

| Status | Meaning |
| --- | --- |
| Works | Tested tasks work in at least one listed supported mode; mode restrictions are recorded separately |
| Partial | Functional limitations remain within the listed supported modes; screen-mode restrictions alone do not imply Partial |
| Fails | The intended basic workflow cannot be completed |
| Not tested | Candidate only; no result yet |
| Unsupported mode | Program explicitly rejects the selected mode; this alone is not a platform failure |

## Configurations

Copy this block when the setup changes. Source references are useful when
known; they are not proof of which binaries were loaded on the board.

### C01

- Date recorded: 2026-11-07
- Machine/board: RT68ICE on iCESugar Pro, Lattice ECP5 LFE5U-25F.
- FPGA source: [`220f7af`](https://github.com/fabbrimichele/rt68ice/commit/220f7af6f6ebac0008b99abb5059f805802cf79e),
  `main` after merging PR #40 (16-bit SPI register interface).
- EmuTOS source: [`3289c304`](https://github.com/fabbrimichele/emutos-ice/commit/3289c304e734517b383cbd9ae2c24669d8d3c85c),
  `master` after merging PR #17 (SPI CPU word-access driver); RT68ICE build.
- CPU and clock: TG68K in 68000 mode, 25 MHz system clock.
- Memory: 32 MiB physical SDRAM, 16-bit bus, 50 MHz SDRAM clock;
  14 MiB CPU window with EmuTOS loaded at `$00D80000`.
- Storage: SD over 12.5 MHz SPI, 16-bit payload transfers through CPU word
  data accesses. SD card model/capacity and filesystem details not recorded.
- Boot: user rebuilt both merged source trees, programmed the FPGA and
  EmuTOS image into flash, then reset the board. EmuTOS image is stored at
  flash offset `$00100000` and loaded by the ROM monitor.
- Launch environment: the reported FILETEST checks ran from the EmuTOS
  command shell. Record application launch arguments/environment in detailed
  results when relevant.
- Relevant setup: accessories, AUTO programs, additional drivers and exact
  input-device models not recorded. Screen mode belongs to each result below.
- Baseline checks: three 1 MiB mixed-size integrity passes succeeded;
  the retained 4 MiB `SPEEDW.DAT` passed full verification after the merged
  builds were flashed and the board reset. A further three 4 MiB speed passes
  on the merged builds all verified, averaging 252.6 KiB/s write and
  295.5 KiB/s read.

The source revisions above are the merged checkouts inspected for this entry,
consistent with the user's reported rebuild. Hashes of the programmed
bitstream and EmuTOS image were not captured.

Suggested source tag: `compat-c01` in both repositories, pointing to the
respective commits above. Tags have not been created. Keep the compatibility
list up to date independently; it can gain results without changing the
tested firmware configuration.

### C02

- Date recorded: 2026-11-29.
- Machine/board: RT68ICE on iCESugar Pro, TG68K in 68000 mode,
  25 MHz system clock.
- Memory: expanded 32 MiB SDRAM window; EmuTOS loaded at `$01F80000`,
  with 31.5 MiB configured as ST-RAM.
- Relevant FPGA feature: independent T16450 MIDI UART at `$021C4000`,
  TX on K4, 31,250 baud, 8N1; SN7407N MIDI OUT prototype.
- EmuTOS: RT68ICE MIDI OUT BIOS/XBIOS driver. The user previously confirmed
  the companion C MIDI test works, including BIOS output and `Midiws()`.
- MIDI receiver: MT32-pi. Synth mode, sound bank, playback file and exact
  programmed FPGA/EmuTOS binary revisions were not recorded for this session.
- Screen mode is recorded per application below. Other software and
  peripheral configuration details were not recorded.

### C03

- Date recorded: 2026-12-13.
- Machine: RT68ICE on iCESugar Pro, 32 MiB SDRAM, EmuTOS at `$01F80000`.
- FPGA: UART16750 MIDI at `$021C4000`, RX on H3 through an opto-isolated
  3.3 V interface, receive IRQ routed to CPU level 2 (`midi-interrupt`).
- EmuTOS: `midi-in-driver`, FIFO receive through the standard MIDI callbacks
  and BIOS queue; MIDIIN.TOS works as reported by the user. Source branch
  names describe the candidate changes, not hashes of the programmed images.
- Exact CPU mode, loaded binary hashes, keyboard model and synth setup were
  not separately reported for this session. Video modes are recorded per row.

## Compatibility list

Use one row per program version and configuration. List resolution and colour
depth in the two mode columns: supported modes are those tested successfully;
non-working/unsupported modes are those tested with problems or explicitly
rejected by the program. Explain the distinction and any workaround in the
notes. Unlisted modes remain untested; "None reported" does not imply every
other mode works. The status describes application functionality in the supported modes, not
the proportion of screen modes supported.
Retain older results when retesting on a different configuration. When testing
on multiple dates, record the dates or date range and put mode-specific
details in the notes as needed.

| Program | Version | Config | Supported modes (tested, resolution / bpp) | Non-working / unsupported modes (tested, resolution / bpp) | Date tested | Status | Tested actions / limitations |
| --- | --- | --- | --- | --- | --- | --- | --- |
| GEM Calculator — Axel T. Schreiner (`CALC.PRG`) | Not stated; local `CALC_2` copy | C01 | 640x480 / 1; 640x400 / 1; 640x480 / 2; 320x240 / 8 | None reported after XControl reset | 2026-11-07 | Works | User reports working in all listed modes; green desktop visible at 640x480 / 2. Black title bar at 320x240 / 8 resolved after disabling XControl colour-module loading and rebooting (see resolved issue below). Specific calculations, input methods and exit behaviour not recorded. |
| Everest | 3.6Eß (23.1.1999) | C01 | 640x480 / 1; 640x480 / 2; 640x240 / 4 | None reported | 2026-11-07 | Works | Created, saved and reopened a file; search, keyboard Help key, block selection and copy tested successfully. Startup reports minimum resolution 640x200. |
| Krabat Chess | 1-0b | C01 | 640x480 / 1; 640x400 / 1; 640x200 / 2 | 640x480 / 2; 640x240 / 2; 320x200 (bpp not recorded) | 2026-11-08 | Works | Runs incorrectly at 640x480 / 2 and 640x240 / 2; exact symptoms unrecorded. Rejects 320x200 and asks for at least medium resolution; that restriction alone is not a platform failure. Specific gameplay, input and save/load checks not recorded. |
| SMF-PLAYer | Build Jun 2 1994 | C02 | 640x480 / 1 (2 colours); 640x480 / 2 (4 colours) | None reported | 2026-11-29 | Works | User confirmed MIDI playback works in both listed modes with the MIDI OUT setup. Playback controls, other files, other screen modes and exit behaviour were not separately recorded. |
| MIDIIN.TOS | BIOS input diagnostic; build hash not recorded | C03 | Resolution/bpp not recorded | None reported | 2026-12-13 | Works | User confirmed MIDI input test works on EmuTOS. Counters, exit, sustained traffic and reset were not separately reported. |
| Sweet Sixteen (`Sweet_16.prg`) | Version/hash of loaded copy not reported | C03 | None confirmed | 640x400 / 1; 640x200 / 2 | 2026-12-13 | Fails | Bus error at `text+$289F0` in both modes. A0 points to Atari MFP IERA `$FFFFFA07`; local matching-text-size executable accesses this register directly. See failure analysis below. |
| ... | ... | C01 | ... | ... | YYYY-MM-DD | Not tested | ... |

## Session notes

Copy this short block for each session. Detailed failure notes are optional.

### YYYY-MM-DD — session 1

- Configuration: C01
- Screen modes tested:
- Programs tested:
- Main findings:
- Next session: one or two programs, or a specific retest

## Program identification notes

### GEM Calculator (`CALC.PRG`)

The local `CALC_2` folder contains `CALC.PRG`, `CALC.RSC` and `C_SOURCE`.
Its source identifies the author as Axel T. Schreiner (copyright 1985).
`C_SOURCE/READ.ME` records a modulo-operation fix dated 24 May 1986; this is a
source-history date, not a confirmed application version. The executable hash
of the copy run on the board was not recorded.

### Everest

Version reported by the user: `3.6Eß (23.1.1999)`. At startup, the program
reports a minimum supported resolution of `640x200`; this message is not a
record of a separate test at that resolution. The reported mode list included
`640x480 / 1 bpp` twice and is recorded once.

## Observed issues

### Resolved configuration issue — black title bar in low-resolution modes

- Configuration: C01 source builds; control-panel colour settings were changed
  during the investigation, as noted in the affected result above.
- CALC and the desktop C: window showed a completely black title bar with an
  invisible right-hand button at `320x240 / 8 bpp`. The button still worked.
  The title-bar issue was also observed at `320x200 / 4 bpp`.
- The user reported the problem fixed after the suggested reset test:
  disabling XControl colour-module loading and rebooting. The instructions
  were to rename `WCOLORS.CPX` to `WCOLORS.OFF`, and also `COLOR.CPX` to
  `COLOR.OFF` if needed. Which module(s) were disabled was not specified.
- This resolves the reported symptom through control-panel configuration;
  no EmuTOS rendering or FPGA change was required. The exact saved setting
  responsible has not been identified.
- Restoring fresh CPX files from their original distribution is an option for
  re-enabling the modules without their previously saved settings.
- No separate complete CALC workflow test is recorded for `320x200 / 4 bpp`.

## Detailed result template

Copy for a result that needs more detail; remove unused fields.

### Program name — version — configuration C01

- Date:
- Screen mode and colour depth:
- Executable filename and launch command/arguments:
- Download/source URL, if known:
- Result: Works / Partial / Fails
- Tasks completed successfully:
- Features not tested:
- Failure: exact action, expected behaviour and observed behaviour
- Reproduction steps:
  1. ...
  2. ...
- Error/panic output: paste in a fenced text block below
- Workaround, if tested:
- Repeatability: every attempt / intermittent / tried once
- Retest result, configuration and screen mode, if applicable:

```text
Paste relevant output here, or remove this block.
```

A failure alone does not identify the cause. Keep observations separate from
suspected CPU, EmuTOS, video, input or unsupported Atari-hardware issues.

### Sweet Sixteen — direct Atari MFP access (2026-12-13)

The user reported the same bus error in 640x400 / 1 bpp and 640x200 / 2 bpp:
`pc=$0004C54C`, `text=$00023B5C`, offset `$289F0`, and `A0=$FFFFFA07`.
RT68ICE does not map the Atari MFP register block; `$FFFFFA07` is interrupt
enable register A. The TG68K 68000 bus-error frame has placeholder fields,
so its printed `addr=$00042004` is not reliable as the failing address.

The local downloaded `Sweet_16.prg` has text size `$2BF3E`, matching the
text/data boundary in the report. Disassembly around that offset shows:

```asm
$289E8: movea.w #$FA07,a0
$289EC: move.b  (a0),d0
$289F4: ori.b   #$06,(a0)
```

This supports direct MFP access as the cause, rather than a BIOS MIDI input
failure. The local executable's SHA-256 is
`df151d07bffbcc2fe02ab444880eaa670ea9518bae589efdcf351ded1fc8ca24`;
a hash of the copy loaded on the board was not supplied. No workaround or
application patch has been validated. MFP emulation or application changes
are separate compatibility work; the successful MIDIIN.TOS result establishes
the BIOS input path, not universal Atari sequencer compatibility.
