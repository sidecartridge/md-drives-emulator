# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

This repo is a microfirmware app for the **SidecarTridge Multi-device**, emulating hard disks (ACSI + GEMDrive), floppy drives and a real-time clock for the Atari ST/STe/Mega ST/Mega STe/Falcon. It is split between code running on the RP2040 (`rp/`) and 68k code running on the Atari side (`target/atarist/`). See `AGENTS.md` for the authoritative set of workspace rules — the notes below summarize the parts most relevant to day-to-day code work.

**Model:** use Claude Opus 5.5 or a more capable model, at high effort or above. Lighter settings miss the register, stack and ordering rules below (see AGENTS.md).

## Build & Test Commands

Preferred incremental workflow for RP firmware changes:
```bash
cmake -S rp/src -B rp/build           # configure (once)
cmake --build rp/build -j4            # incremental build
```

Full RP rebuild (wipes `rp/build`, re-patches `fatfs-sdk`, re-pins SDK tags):
```bash
./rp/build.sh pico_w release
```

Full repo build (also wipes `dist/`):
```bash
./build.sh pico_w debug 44444444-4444-4444-8444-444444444444
```
Use the UUID `44444444-4444-4444-8444-444444444444` for local validation unless the user says otherwise.

Atari target firmware (run from inside `target/atarist/` so `$PWD` resolves correctly):
```bash
cd target/atarist && ./build.sh "$PWD" release
```
The Atari build produces `target_firmware.h` which is auto-copied to `rp/src/include/`. After any Atari-side change, rebuild the RP too. The `release` argument is the make target, not the debug switch: the Makefile defaults to `DEBUG_MODE = 1`, so pass `0` as a third argument (or set `DEBUG_MODE=0`) for a non-debug image. The top-level `build.sh` sets it from the build type.

Atari GEMDRIVE test binary (produces `tests/atarist/dist/FSTESTS.TOS`):
```bash
./tests/atarist/build.sh "$PWD/tests/atarist" release
```
Pass any non-empty third argument to enable file logging. Tests run from the Atari desktop while GEMDRIVE points at a writable folder.

To run part of `FSTESTS`, give it selectors as arguments (rename it `.TTP` to be asked for them on the desktop): suites `files`, `folder`, `listing`, `workdir`, `chksum`; cases `pterm`, `fforce`, `pexec`, `prgflags`, `registers`, `wd-chdir`, `wd-noexist`, `wd-parent`, `wd-dfreec`, `wd-dfree`, `wd-drive`, `wd-relative`, `wd-search`. With no arguments it runs everything. `hatari_tests.py` and `hardware_tests.py` always run a whole harness; `hatari_tests.py --tos 1.04` limits a run to one TOS. `FLOPTEST` and `RTCTEST` have no selectors.

The same build produces `FLOPTEST.TOS`, the floppy-only harness: it tests the disk in A: that `tools/dev/make_floppy_image.py` makes, and `tools/dev/hatari_tests.py --harness floptest` runs it against TOS's own floppy driver under Hatari (see `tools/dev/README.md`). It also produces `RTCTEST.TOS`, the clock probe: what the TOS it runs on does with the date (`--harness rtctest` in `hatari_tests.py` and `hardware_tests.py`).

To add a test, put the `test_*()` function in the closest suite file under `tests/atarist/src/` and call it from that suite's `run_*_tests()`. A new suite additionally needs its header included from `tests/atarist/src/main.c`, a `run_<name>_tests(FALSE)` call in `run()`, and the object file added to `tests/atarist/Makefile` (full steps in README.md § Atari GEMDRIVE Tests).

Toolchain: Pico SDK + Pico Extras + ARM GCC for RP2040; `stcmd` (via `atarist-docker-toolkit`) for the Atari side — `stcmd` wants a terminal; when run through an agent wrapper set `STCMD_NO_TTY=1`, as CI does. Submodules `pico-sdk`, `pico-extras`, `fatfs-sdk` are vendored — do not edit them unless explicitly asked.

With the Raspberry Pi Debug Probe attached, `tools/dev/` drives the hardware from the host: `tools/dev/flash.sh debug` builds out of tree, flashes and verifies over SWD; `tools/dev/console.py watch` captures the debug UART (921,600 baud); `tools/dev/swd.py` inspects and drives a running RP (`screen`, `text`, `shared`, `key`, `app gemdrive_stall`, `postmortem`, …). See `tools/dev/README.md`. Debug builds carry a devhooks mailbox (`rp/src/include/devhooks.h`) that swd.py writes over SWD. `tools/dev/hardware_tests.py --harness floptest --disk rw` (or `--harness fstests`) makes a whole hardware run: deploy to the card, menu over SWD, eject, `[E]`, SELECT on cue, the log back in `tools/dev/logs/`. Snapshot the setup screen with `swd.py screen <png>` instead of asking what it shows, and end every program put on the ST for a hardware run by restarting the device and rebooting the ST (`sidecart_restart_device()` then the reset vector, as the harnesses' `end_of_run()` does), so runs follow each other without a hand on the reset button; `swd.py reset` restarts only the RP and leaves a running ST hanging. See AGENTS.md.

Without hardware, EmuMD (submodule `emu/emumd`) runs the firmware's own C code and cartridge image in its fork of Hatari: `tools/dev/build_hatari_fork.sh` once, then `tools/dev/mdfw.sh build` and `run`, and `tools/dev/emu_tests.py` for FSTESTS, FLOPTEST, RTCTEST and FSTESTS from an ACSI image against the real drivers (`--harness`, `--tos`), and `--harness membot` for the memory the cartridge keeps from programs. Use it first for logic and the ST side. It times nothing and has no PIO, DMA or USB, so it does not replace a hardware run. A Hatari GEMDOS drive (`--harddrive`) must never be used with it: it takes the first 1 KB of the cartridge. See `emu/README.md`.

## Architecture — the parts that span multiple files

### Two cores, two bus paths

The RP2040 emulates both the cartridge ROM and the Atari-side command channel simultaneously. Two PIO programs run together from startup in `rp/src/emul.c`:
- `romemul` — the **ROM4** path ($FA0000–$FAFFFF), services cartridge ROM reads.
- `commemul` — the **ROM3** path ($FB0000–$FBFFFF), sampled-command protocol; `term.c` and `chandler.c` ingest ROM3 samples via `commemul_poll()`. Do not reintroduce the old ROM4 DMA IRQ command path.

Both paths can touch shared bus control signals, so any PIO/DMA/linker change is timing-sensitive. A successful build does **not** prove cartridge bus behavior is correct — hardware validation is required for bus-facing changes.

### Shared-memory protocol

The Atari and RP communicate through shared memory tokens. The `send_sync` / `send_write_sync` macros on the Atari side send commands via ROM3 bus reads, then poll a random token until the RP writes a matching value: `$FA8200` for the ACSI, GEMDRIVE and floppy drivers, `$FAF000` for the setup terminal and `main.s`. ACK ordering matters: delays behind slow handlers can cause retransmit. Each `.s` file includes its own copy of `sidecart_functions.s`, so **COMMAND_TIMEOUT is per-file** — changing it in one file does not affect others.

### ROM4 window memory map ($FA0000–$FAFFFF, 64 KB)

```
$FA0000  Cart header + main.s code (translation table at $FA0800)
$FA1000  GEMDRIVE code (gemdrive.s)
$FA2A00  FLOPPY code (floppy.s)
$FA3600  RTC code (rtc.s)
$FA4C00  GEMDOS pool fix (poolfix.s, TOS 1.04/1.06 only)
$FA5400  ACSI code (acsi.s)
$FA8000  Framebuffer / exchange buffer (shared, 8 KB)
$FA8200  Drivers' random token (seed at $FA8204)
$FA8208  Shared variables (SVARs per driver)
$FAA440  PUN_INFO (160 B) + BPB tables (704 B)
$FAA7A0  IMAGE_BUFFER (~22 KB, used for ACSI sector delivery)
$FAF000  Setup terminal's random token (seed at $FAF004)
```

The cart window is **read-only from the Atari CPU**. The RP populates it. Atari-side code sends commands to the RP to "write" shared variables (`CMD_SET_SHARED_VAR`).

### ACSI hard disk emulation

Full block-device emulation of ACSI hard disks from raw disk image files on the SD card. No ACSI port is involved: `acsi.s` hooks TOS's disk vectors and `pun_ptr` and the sectors come over the cartridge port. Supports Peter Putnik's **PPDRIVER TOS&DOS dual-BPB format** and HDDRIVER. Tested on TOS 1.04–2.06 and EmuTOS 1.4. It does **not** work under TOS 3.x or 4.x (a TT, a Falcon): a real Falcon fails where EmuMD's FSTESTS from an ACSI image on TOS 4.04 passes, so EmuMD proves nothing there. EmuTOS never calls `hdv_init` (it scans its own devices before the cartridge runs), so `acsi_start` puts the drives in `_drvbits` itself as well as the `hdv_init` hook; and it runs only CA_INIT bit-27 headers, after its GEMDOS is up, so the BCB pool is taken from GEMDOS there (below).

Key design points:
- **`bflags = 1`** in the BPB is critical — without it TOS interprets FAT as FAT12 instead of FAT16, truncating cluster numbers and corrupting the FAT walk. This was the root cause of the original "large files garble" bug.
- **Batch sector reads** (`CMD_READ_SECTOR_BATCH` / `acsi_read_sectors_batch`): a single RP round-trip reads up to `ACSIEMUL_BATCH_MAX_BYTES` ($5800 = 22528) bytes, eliminating per-sector command overhead. Toggle via `USE_BATCH_READ equ 1` in `acsi.s`. Falls back to per-sector for requests exceeding the image buffer.
- **BCB buffer rebind**: TOS's default 1024-byte BCB buffers overflow on 4096-byte logical sectors. `acsi_rebind_bcb_buffers` in `acsi.s` allocates a 34 KB pool (carved from `_membot` by the bit-26 cart hook) and reassigns all BCB `BUFR` pointers to 4096-byte slots. Rebind runs on every boot/reset (no idempotence guard — warm resets create fresh BCBs).
- **Pre-GEMDOS memory reservation** (`cart_early_header` in `main.s`): a second cart header fires at CA_INIT bit 26 (before GEMDOS init). It raises `_membot` by `ACSIEMUL_BCB_POOL_BYTES` so the reserved region never enters TOS's free pool. Only fires when `ACSIEMUL_SVAR_ENABLED_ADDR` ≠ `$DEAD0000` (the RP's explicit "disabled" sentinel). The RP writes the sentinel from the saved setting as soon as it copies the cartridge image, before the window is served (`acsi_markOffBeforeBoot`), so with ACSI off no boot reserves anything; with ACSI on the SVAR is still 0 and the header reserves. EmuTOS never runs this header: with no stamped pool, `acsi_rebind_bcb_buffers` recognises EmuTOS (`ETOS` at offset $2C of the OS header) and takes the bytes it needs with `Malloc` (`acsi_rebind_emutos_pool`); EmuTOS's `bufl` is at $4B2 and its BCBs keep `b_bufr` at offset 16, as TOS's. A setting changed in the setup menu leaves the pool wrong for that boot (turned on: none; turned off: held), so `rom_function` makes one warm reset and that boot's header sees the new setting; only on TOS 1.04-2.06 (not EmuTOS, not TOS 3/4, where the header may not run and the reset could repeat; two Falcons hang around a second boot). The boot after the reset matches, so it cannot repeat. On TOS 3/4 ACSI turned off in the menu keeps the pool until the next reset. FSTESTS and FLOPTEST check the pool against the setting (`check_acsi_buffer_pool`), and `emu_tests.py --harness membot` checks `_membot` against a boot with no cartridge.
- **A late answer is sent again, and run once.** ACSI reads and write chunks are retried like GEMDRIVE's commands; the command handler answers a copy identical to the last command it ran, token included, without running it again, and the write flushes leave the image buffer as it was assembled, so a chunk run twice writes the same bytes (see AGENTS.md).
- **`__not_in_flash_func`** is mandatory for any RP function called during active PIO bus serving (sector reads, byte-swap, status writes). Without it, XIP flash cache contention with PIO causes protocol failures that only manifest with DEBUG=0 (no DPRINTF delays to mask the race).
- **ACSI disabled sentinel**: the RP writes `$DEAD0000` (not `$00000000`) to `SVAR_ENABLED` when ACSI is disabled. This distinguishes "explicitly disabled" from "cold boot uninitialized" (which is 0). The Atari side checks `cmp.l #$FFFFFFFF` for enabled, `cmp.l #$DEAD0000` for disabled.

### GEMDRIVE hard disk emulation

Intercepts GEMDOS trap #1 to provide a virtual hard disk backed by a folder on the SD card.

Key design points:
- **Drive-letter gating**: `Dsetdrv()` and `Dsetpath()` in `create_virtual_hard_disk` are only called when the drive is C: (drive number 2). For other letters, these are skipped so TOS doesn't boot from / run AUTO programs from the GEMDRIVE drive. The drive still appears in `_drvbits` for desktop access.
- **`_bootdev`** is only set for C:. Non-C: drives skip it.
- **COMMAND_TIMEOUT** in `gemdrive.s` must be `$6FFF` or higher — FatFS operations (Fopen with SD card directory scan) can exceed the old `$FFF` (~20 ms) timeout, causing `send_write_sync` retries that duplicate file descriptors (every Fopen executes twice, leaking fds).
- **Fwrite chunk dedup**: the RP serves a chunk sequence number at `GEMDRIVE_WRITE_CHK`; `gemdrive.s` reads it once per chunk (before the retry loop) and echoes it in d4 of `CMD_WRITE_BUFF_CALL`. A repeated sequence means the ST never heard the answer, so the RP replays the stored byte count instead of writing again — a retransmit used to append the chunk twice and lose the file tail. Ordering is load-bearing: the per-fd memo and the served-sequence bump must both happen **before** the `WRITE_BYTES` answer.
- **Handles are closed when their program ends**: Fopen/Fcreate send the running basepage (`os_run`; TOS 1.00 `$602C`/`$873C`) in d4 and the RP records it as the handle's owner; Pterm0/Ptermres/Pterm send `CMD_PTERM_CALL` with the ending basepage and the RP closes that owner's files, as TOS's `ixterm()` does. A crash ends through a real `trap #1` Pterm, so it is covered.
- **Fforce onto a GEMDRIVE file**: TOS refuses a handle it did not allocate, so GEMDRIVE keeps the alias itself. The RP holds a table of the six standard handles (`GEMDRIVE_FORCED`: the GEMDRIVE handle and the basepage that forced it) and the ST reads it to route `Fread`/`Fwrite`/`Fseek` on a standard handle, so a plain `printf` costs no RP call. The alias applies to the forcing process and its descendants (`p_parent` walk), and is dropped when the file is closed, when that process ends, or when the standard handle is forced back to a TOS handle. `Fdup` stays with TOS, and `Cconws`/`Cconout` do not follow the alias (neither does Hatari).
- **`GEMDRIVE_EXEC_PD` is a 256-byte basepage buffer**, not a pointer: `CMD_SAVE_BASEPAGE` fills it. `sizeof(PD)` on the RP is larger (its `p_curdir` is a word array), so copies into it must use `GEMDRIVE_EXEC_PD_SIZE`; `sizeof(PD)` wrote 32 bytes past the buffer, over the next variables in the window.
- **A name is found the way GEMDOS cuts it**: GEMDOS reads each part of a name as 8.3 and drops the rest, so a program can open `dmalogo.imgg` and get `DMALOGO.IMG`. `getLocalFullPathname` (Fopen, Fcreate, Fdelete, Fattrib, Frename, Dcreate, Ddelete) takes the 8.3 form only when the name as it came is not on the card and that form is, and only the program's part of the path is cut, so long names on the card still open. `Dsetpath` and `Fsfirst` build their paths elsewhere.
- **Dfree cluster counts are clamped** so `b_free × b_clsize × b_secsize` stays ≤ 0x7FFFFFFF: TOS and the desktop do that multiplication in 32-bit longs, and honest FAT32 numbers from a >4 GB card wrap (a 32 GB card showed ~720 MB). Don't "fix" the clamp by reporting real counts.

### Floppy drive emulation

The emulation hooks the disk vectors `hdv_bpb`/`hdv_rw`/`hdv_mediach`, not the BIOS trap in front of them: the desktop's Esc wraps those vectors and needs GEMDOS's calls for the drive to go through its wrappers, or it leaves them in and the next Esc hangs every other disk (see AGENTS.md). While the disk's boot sector runs it answers at the BIOS trap instead and leaves the vectors as TOS set them, since menu disks check that `hdv_bpb` is in the ROM (Medway: "A virus is lurking in memory"); it moves into the vectors once the boot sector returns. Medway still reports a virus on v1.2.0 (another hook it sees, not yet found); turning off `Boo[t]` avoids it. Media change follows TOS's own floppy driver: the RP raises `MED_CHANGED` on a drive-A slot swap, and on a write to a drive's boot sector after rebuilding its BPB from it (TOS's driver marks a boot-sector write a change and rereads the boot sector in every `Getbpb`); `Mediach` answers it and `Rwabs` (modes 0 and 1) answers `E_CHNG` while it is set; GEMDOS then calls `Getbpb`, which ends the change by telling the RP, as TOS's `getbpb` resets its own state. `Rwabs` with a NULL buffer sets the state, as TOS's does. See AGENTS.md.

Every read and write answers a status, `FLOPPYEMUL_TRANSFER_STATUS` (after drive B's BPB: the SVAR block is full), written before the token: 0, or the BIOS error TOS's own floppy driver gives for that failure (-13 for a read-only image, -11 for a read fault). `Rwabs` sends a failure through `etv_critic` and tries again on `$10000`, as TOS's driver does, so the desktop shows its usual alert; `Floprd` and `Flopwr` only return it, as TOS's do.

The BPB handed to GEMDOS is built from the boot sector as TOS's own floppy `Getbpb` builds it, on 1.04 and 2.06 alike (measured under Hatari): one reserved sector and two FATs whatever the boot sector says, the root directory truncated to whole sectors. A disk that works on a real ST is laid out that way. An `Rwabs` record is placed as TOS's `floprw` places it, with the boot sector's own sectors per track and sides; the XBIOS reads the disk as it physically is, with the geometry the RP finds from the image's size (Hatari's rule). The two differ only on disks whose boot sector does not describe them, like menu disks with a one-sided BPB on two sides.

Flopfmt on an emulated drive is refused: `floppy.s` sends it to the RP (`FLOPPYEMUL_FORMAT_TRACK`), which answers E_WRPRO for a read-only image and -1 otherwise. Handed to the ROM, as it used to be, it formatted whatever disk was in the physical drive while the desktop's follow-up writes landed on the image.

With A: emulated and B: not, B: is the image in A:, as a one-drive ST reads the disk in A when asked for B: `Getbpb`, `Mediach`, `Rwabs` and the XBIOS calls for B: are served from A's image and never reach TOS's driver, whose wait loop on an empty physical drive can hang on TOS 1.62. An emulated A: with a physical B: is not a supported set-up; a physical A: with an emulated B: is. B:'s own media-change state stays clear, so a `Getbpb` on B: cannot end a change on A:.

Floppy A multi-slot: 10 persistent slots in flash. Setup submenu `CTRL+A` configures them. Runtime short-`SELECT` cycles A if ≥2 slots configured.

### Start order and boot drive

`main.s` starts the modules in this order: pool fix, floppy, GEMDRIVE, ACSI, RTC. The pool fix must be first (it has to see the ROM's GEMDOS entry). Floppy sets `_bootdev` to A: and may run the image's boot sector; GEMDRIVE (when it is C:) and ACSI (when its first partition is C:) then set C:, like a real hard-disk driver booting after the floppy, so `C:\AUTO\` and `C:\DESKTOP.INF` are used. Each of them also makes its drive GEMDOS's current drive (`Dsetdrv`): GEMDOS took the current drive from `_bootdev` when it started, before the cartridge runs, `_bootdev` survives a reset, and TOS looks for `\AUTO\*.PRG` on the current drive - without it the first boot after a change of boot drive searched the old one.

### GEMDOS pool fix (TOS 1.04/1.06)

TOS 1.04/1.06 GEMDOS has a broken pool-compaction routine (what Atari's POOLFIX3.PRG fixes); POOLFIX3 cannot install once the cartridge has hooked trap #1. `poolfix.s` installs its own XBRA `SDPF` hook first (only on GEMDOS $1500 + TOS 1.04/1.06 with the expected ROM code), compacts the pool before the next GEMDOS call after Mfree/Mshrink/Pterm, and chains to the ROM. It does that work on its own 1 KB stack (see the trap-hook rule below). Its variables live in its own window and are written by the RP (`rp/src/poolfix.c`, app $06), including `pf_enabled` at `$FA4C04` from the `POOLFIX_ENABLED` setting (setup menu `[K]`, default on). See AGENTS.md.

### SELECT button

Watched on core 0 by the non-blocking `select_poll()` (main loop, SD-error wait, Wi-Fi connect callback); core 1 is not used. Setup-menu short press restarts the RP; during emulation a short press cycles floppy A; a 10 s press is a factory reset (by design) and restarts. `tools/dev/select_harness.py` checks every behaviour on hardware; see AGENTS.md for why core 1 must not come back and why the edge interrupt cannot be the only debounce.

### LED ownership

`blink.c` owns the Pico W LED. Runtime activity goes through `blink_activityPulse()` + `blink_poll()`. USB MSC inverts: LED on when mounted, off during traffic (`blink_trafficDip()`, restored by `blink_poll()` after 100 ms quiet). `blink.c` may call `network_initChipOnly()` for LED access even when WiFi is down.

### USB mass storage

MSC-only device (the old CDC composite path was removed from the TinyUSB config/descriptors), available only at the setup menu. The MSC read/write callbacks support chunked host transfers, including multi-sector and partial-sector accesses — do not regress them to the old single-sector `offset == 0` assumption. `CFG_TUD_MSC_EP_BUFSIZE` is 4096 (16384 measured no faster). `usb_mass_poll()`, called right after every `tud_task()`, writes the chunk the last write callback parked and reads ahead the next one while USB transfers; every MSC callback finishes a parked write first. TinyUSB 0.18 has an RP2040 endpoint race that can panic (`ep XX was already available`); fixed in TinyUSB 0.21, to be taken with Pico SDK 2.3.2 (see AGENTS.md).

### RTC clock

What decides is the clock TOS reads, not the TOS version: TOS 1.00-2.06 cannot keep a year from 2000 in the keyboard processor's clock (the IKBD refuses the non-BCD byte TOS writes), while the Mega ST (from TOS 1.02), Mega STE, TT and Falcon clock chips keep any year. `rtc.s` sets the date through TOS (Tsetdate before Tsettime), asks TOS's own Gettime whether it kept it, and only when it did not hooks the XBIOS: Gettime is answered from the RP's clock, Settime goes to that clock and on to TOS unchanged. Never `Settime(Gettime())`, no year offsets, and nothing touched when NTP did not set the RP's clock (`RTCEMUL_CLOCK_SET`). RTCTEST measures it per TOS and machine. See AGENTS.md.

### RTC/NTP WiFi

On-demand only. Boot does no unconditional STA init. `APP_MODE_NTP_INIT` in `emul.c` owns the full transient cycle. The leading `network_deInit()` before `network_wifiInit()` is required because `blink.c` may have done a chip-only init. `lwipopts.h` is tuned for this RTC-only profile (DHCP + DNS + UDP for NTP; **TCP disabled**) — don't re-enable TCP/mDNS/HTTP lwIP features unless a runtime feature actually needs them.

## Critical implementation rules

- **`__not_in_flash_func`** on all RP functions in the ACSI/GEMDRIVE/floppy read/write hot path. XIP flash contention with PIO causes silent protocol failures.
- **No `PRIu32` / `PRIx32` / other `PRI*` macros.** Cast explicitly: `(unsigned long)x` with `%lu`.
- **`send_sync_command_to_sidecart` / `send_sync_write_command_to_sidecart` return with Z set exactly when d0 is 0.** `acsi.s` branches on the flags straight after the call instead of testing d0; any change to the wait loops must keep the closing `tst.w d0`.
- **`COMMAND_TIMEOUT` is per-file** — each `.s` file includes its own `sidecart_functions.s`. Changing acsi.s's timeout does not affect gemdrive.s.
- **A send destroys registers.** `send_sync` keeps d1-d6 and destroys d0, d7 (its retry count) and a0-a3; `send_write_sync` keeps d1-d5 and a4 and destroys d0, d6 (its retry count), d7 and a0-a3. The table is at the top of `inc/sidecart_macros.s`: check it before holding a pointer across a send, take what you need into a kept register first, and reload address registers after. See AGENTS.md for what it costs when you don't.
- **Trap #1 hooks push nothing before they know they handle the call.** TOS 1.04 starts GEM on a 132-byte stack and calls GEMDOS from it with ~110 bytes to spare; overflowing it zeroed GEM's standard handles (every program's console output went to MIDI) and can hit the AES resolution variables. GEMDRIVE looks a call up with `d0` alone and runs the ones it takes on its own stack, as the pool fix does - at boot a nested call had less than 8 bytes to spare. Both give the caller its registers back as TOS's GEMDOS does (all but `d0` from supervisor mode, all but `a0` from user mode); the desktop's Esc depends on `a0`. See AGENTS.md.
- **On a Mega STE the cache is off while the cartridge is talked to; the speed is the user's.** With the cache on, commands to the cartridge fail (ACSI crashed, floppy commands never arrived); 16 MHz alone is fine. Each driver clears bit 0 of `$FFFF8E21` once it knows a call is its own and puts the setting back after - GEMDRIVE on its own stack, the floppy through `floppy_serve` (NOPs on other machines, patched by the RP), ACSI through entries that re-push the vector's arguments, the RTC around its send, `main.s` for the setup menu and the drivers' start. Don't bring back the step-down to 8 MHz. See AGENTS.md.
- **On a 68010 or later a trap hook finds a user-mode call at `usp` as it is.** The longer exception frame (`_longframe`) adds its word to the supervisor stack only; our hooks added it for user mode too, and on the Falcon every user-mode GEMDOS, BIOS and XBIOS call through them was read 2 bytes off. And code copied into RAM and run there needs a 68030's instruction cache cleared first: the senders' wait loop runs from the cache otherwise, half of it someone else's, and commands were sent twice (`clear_icache_after_copy`). See AGENTS.md.
- **Code that gets control from a trap's RTE runs in the caller's mode.** `.pexec_mshrink_exit` in `gemdrive.s` (the TOS 1.00/1.02 `PE_GO` return hook) is entered that way, so it runs in user mode whenever an ordinary program starts another one. It must not touch the first 2 KB of memory, which bus-errors in user mode: that rules out `send_sync`, which reads `_dskbufp` at `$4C6`. See AGENTS.md.
- **Cart window ($FA0000+) is read-only from the Atari CPU.** Writes are silently ignored by the bus. Use `CMD_SET_SHARED_VAR` commands to update SVARs.
- **Every `.s` module must close with `even / nop × ≥8 / <module>_end:` AFTER `include "inc/sidecart_functions.s"`.** `target/atarist/firmware.py` strips trailing zeros from `BOOT.BIN` before generating `target_firmware.h`, and `COMMAND_SYNC_WRITE_CODE_SIZE` reads 4 bytes past `_end_sync_write_code_in_stack`. Without the NOP tail, the polling code becomes the last non-zero bytes of the firmware, the RP's `ROM_IN_RAM` region past `target_firmware_length` is uninitialized, and the over-read copies garbage into `_dskbufp` (or the 68000 prefetches garbage in modes 0/2). The symptom is 4-bomb bus errors only on write paths, intermittently — acsi.s hit this and it cost a full day to diagnose. Floppy/gemdrive/rtc already follow this convention; keep it.
- Keep debug traces low-noise. Per-sector Rwabs traces were removed for performance (each `send_sync CMD_DEBUG` is a full bus round-trip).
- When touching PIO, DMA, or linker code, validate incrementally on real hardware.

Keep `AGENTS.md` updated when new workflow rules or hardware gotchas are discovered.

## Hard-disk specs: validate against the Atari Compendium via `/notebooklm`

When working on Atari ST hard-disk on-disk formats — partition tables (AHDI / MBR / XGM / EBR), partition idents (GEM / BGM / XGM), the FAT16 BPB used by TOS, the dual-BPB hybrid layout used by PPDRIVER / HDDRIVER, partition-size caps and TOS-version rules, or any related low-level detail — use the `/notebooklm` skill against the **Atari ST/STE/TT/Falcon — Technical Reference** notebook as the source of truth before making non-trivial claims in code or docs. The notebook indexes the Atari Compendium and related references; the skill opens a fresh browser session per question.

Applies anywhere these surfaces are touched: `rp/src/acsi.c`, `target/atarist/src/acsi.s`, and any docstring or `CLAUDE.md` / `README.md` that describes the on-disk format.

The Python image-builder tool that consumes the same on-disk-format knowledge has moved to its own repo: <https://github.com/sidecartridge/atari-hd>. If the work touches both the firmware ACSI path here and the image-builder there, validate against the same NotebookLM source so the two stay in sync.

Workflow: ask focused questions, follow up on gaps (each NotebookLM answer ends with "Is that ALL you need to know?" — read it and decide), then record the non-obvious conclusions in a docstring or comment so the next reader doesn't have to re-validate.

Drift example we already caught with this skill: the "first AHDI partition must be GEM" rule was framed as a TOS boot rule across the image-builder code and docs. The Compendium clarifies that TOS itself only checks the boot flag (bit 7 of the AHDI flag byte); the GEM-on-slot-0 clamp is a *legacy-driver* compatibility default (original AHDI / SCSI Tools required it; modern drivers — HDDRIVER, PPDRIVER, ICD Pro — accept BGM boot up to 512 MB). The clamp stayed in the code but the framing was corrected. That's the kind of mistake this validation step exists to catch.

## Editing guardrails

- **Never modify** `pico-sdk/`, `pico-extras/`, `fatfs-sdk/` or `emu/emumd/` — they are git submodules pinned to specific upstream revisions, and the build re-pins them on every run. To change FatFs configuration, edit `rp/src/ff/ffconf.h` (project-owned override); the include path is set up via `target_include_directories(... BEFORE PRIVATE)` so this file wins over the submodule's default.
- Match the existing C style (clang-format config in `.clang-format`, clang-tidy in `.clang-tidy` — both wired up via CMake when the binaries are on `PATH`). `cmake --build rp/build --target clang-format` rewrites every `.c` file under `rp/src` recursively, `rp/src/u8g2` included, so for normal edits run `clang-format -i <file>`.

## Release workflow

These rules apply to every new version:

- **A version starts with a release branch.** Create `release/vX.Y.Z` from `main`, where `vX.Y.Z`
  is exactly what `version.txt` will contain for that release.
- **One branch per epic, cut from the release branch**, named `epic/NN-<slug>`. All work for the
  epic is committed there, including the `version.txt` bump in the first epic of a release.
- **An epic's pull request targets `release/vX.Y.Z`, never `main`.** It is merged only after
  Diego has verified the epic on real hardware.
- **`main` receives the release branch once**, when the whole version is done and verified.
- Commit, push, open and merge pull requests only when Diego asks.

## Working style

These behavioral guidelines bias toward caution over speed. For trivial tasks, use judgment.

### 1. Think before coding

Before implementing:
- State your assumptions explicitly. If uncertain, ask.
- If multiple interpretations exist, present them — don't pick silently.
- If a simpler approach exists, say so. Push back when warranted.
- If something is unclear, stop. Name what's confusing. Ask.

### 2. Simplicity first

Minimum code that solves the problem. Nothing speculative.
- No features beyond what was asked.
- No abstractions for single-use code.
- No "flexibility" or "configurability" that wasn't requested.
- No error handling for impossible scenarios.
- If you write 200 lines and it could be 50, rewrite it.

Ask: "Would a senior engineer say this is overcomplicated?" If yes, simplify.

### 3. Surgical changes

Touch only what you must. Clean up only your own mess.
- Don't "improve" adjacent code, comments, or formatting.
- Don't refactor things that aren't broken.
- Match existing style, even if you'd do it differently.
- If you notice unrelated dead code, mention it — don't delete it.
- When your changes orphan an import/variable/function, remove it. Don't remove pre-existing dead code unless asked.

The test: every changed line should trace directly to the user's request.

### 4. Goal-driven execution

Define success criteria. Loop until verified.
- "Add validation" → "Write tests for invalid inputs, then make them pass"
- "Fix the bug" → "Write a test that reproduces it, then make it pass"
- "Refactor X" → "Ensure tests pass before and after"

For multi-step tasks, state a brief plan with a verification check per step.

### 5. No AI attribution

Never add AI-tool attribution to commits, PR descriptions, code comments,
docs, or any other artifact. This means **no**:
- "Generated with Claude Code", "Co-authored by Claude", "Made with ChatGPT",
  or any similar phrasing.
- `Co-Authored-By: Claude …`, `Co-Authored-By: ChatGPT …`, or any other
  AI co-author trailer.
- "AI-assisted", "written with the help of an LLM", etc., as comments or
  changelog entries.

Write the message as the human author. Do not mention AI tools used to
produce the work.

### 6. No planning references in released content

The local backlog lives in `docs/` (epics, stories, iterations), which is **gitignored** — it
exists only on the developer's machine. **Never name an epic, story, iteration or task in
anything that is committed or pushed**: code comments, documentation, the changelog, commit
messages, PR descriptions. (Epic branches are the one exception: they are named
`epic/NN-<slug>`, and the slug says what the work is.) A planning identifier tells a reader of this repository
nothing and cannot be looked up — and a commit message cannot be cleaned up before a release.
Write what the code does and why instead: the information, not the pointer. Traceability runs
one way only: the local story notes record the commit hashes. Before tagging a release, check
with `git grep -IiE "EPIC-|STORY-|docs/epics" -- ':!CLAUDE.md' ':!AGENTS.md'` (this rule is the
only allowed match).
