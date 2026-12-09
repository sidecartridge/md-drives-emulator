<div align="center">

<img src="icon.png" alt="SidecarTridge Multi-device Drives Emulator" width="180" />

# Drives Emulator

[![Build](https://github.com/sidecartridge/md-drives-emulator/actions/workflows/build.yml/badge.svg)](https://github.com/sidecartridge/md-drives-emulator/actions/workflows/build.yml)
[![Release](https://github.com/sidecartridge/md-drives-emulator/actions/workflows/release.yml/badge.svg)](https://github.com/sidecartridge/md-drives-emulator/actions/workflows/release.yml)
[![License: GPL v3](https://img.shields.io/badge/license-GPLv3-blue.svg)](LICENSE)

</div>

A [SidecarTridge Multi-device](https://sidecartridge.com) microfirmware that
emulates **hard disks** (GEMDrive and ACSI), **floppy drives**, and a
**real-time clock** on the Atari ST, STe, Mega ST, Mega STe, and Falcon (the ACSI hard disk
needs TOS 2.06 or earlier, or EmuTOS; the TT has not been tested).

> Learn how to install and use it:
> <https://docs.sidecartridge.com/sidecartridge-multidevice/microfirmwares/drives_emulator/>

> 🛒 **Get the hardware:** [SidecarTridge Multi-device](https://sidecartridge.com/products/sidecartridge-multidevice-atari-st/)

## Installation

To install the Drives Emulator app on your SidecarTridge Multi-device:

1. Launch the **Booster App** on your SidecarTridge Multi-device.
2. Open the Booster web interface.
3. In the **Apps** tab, select **"Drives Emulator"** from the list of available apps.
4. Click **"Download"** to install the app to your SidecarTridge's microSD card.
5. Once installed, select the app and click **"Launch"** to activate it.

After launching, the app will automatically run every time your Atari computer is powered on.

## Usage

When you boot your Atari ST/STE/Mega ST/Mega STe/Falcon, the app displays a **setup screen** for 5 seconds.  
If no key is pressed, the emulator will start emulating the floppy and hard disk drives configured in the setup screen.

This menu will pop up every time you power on your Atari computer, but not when you reset it. If you want to enter into this menu without powering off your Atari, press the **`RESET`** button on your Multi-device and then press the reset button on your Atari.

During normal runtime, a short press on **`SELECT`** can also cycle floppy **A:** to the next configured image if you have configured multiple images for drive A.

On first use, the microfirmware automatically creates the default folders it needs on the microSD card if they do not already exist:

- `/hd` for GEMDrive hard disk emulation
- `/floppies` for floppy image emulation

You can change both folders later from the setup screen.

## Setup screen

### Information on the setup screen

The setup screen displays the following information:
- **Emulator Version**: The version of the Drives Emulator app.
- **Boot information line**: The bottom line shows the setup countdown, `Countdown stopped. Press [E] or [X] to continue.`, or `USB Mass Storage Connected` when the device is mounted over USB.

### GEMDrive hard disk emulation

#### What is GEMDrive?

The Multi-device introduces a hard disk emulation feature for the Atari ST, offering a significant storage solution without the necessity for an actual hard disk. Distinct from other methods, the Multi-device uniquely facilitates hard disk emulation by integrating the Atari ST's file system with that of a microSD card, managed by the RP2040 microcontroller. This method presents several benefits and drawbacks:

- **Advantages**:
  - Unlimited hard disk size, allowing the use of the full capacity of the microSD card.
  - Not affected by the infamous Bad-DMA issue, as the Multi-device doesn't rely on the Atari ST's DMA controller.
  - Compatibility across TOS versions 1.00 to 2.06, TOS 4.04 on the Falcon, and EmuTOS.
  - Enables organizing files into folders on the microSD card, simulating multiple hard disks on a single card.
  - Facilitates easy file transfer between the microSD card and computers (PC/Mac/Linux).
  - Requires less or no memory compared to other emulation drivers.
  
- **Disadvantages**:
  - Writing operations to the hard disk are slower than reading due to the slower protocol communication with the RP2040 during write operations.
  - Not all software is compatible, particularly those making direct hardware calls to the hard disk, as the Multi-device emulates hard disk functions by intercepting GEMDOS calls.
  - The emulation driver is less mature, potentially leading to bugs or issues during use.

Despite these challenges, the benefits of Hard Disk Emulation often surpass the drawbacks, providing a reliable storage solution. Moreover, with ongoing development, the Multi-device is poised for further enhancements, promising an even more robust and user-friendly experience in the future.

The concept for the GEMdrive hard disk emulation originated with the GEMDOS component of the Hatari emulator, though it's worth noting that there exists a GemDrive for the ACSI2STM project, which serves a different purpose. Initially, the plan was to borrow the GEMDOS implementation from Hatari and adapt it for use with the Multi-device. However, this strategy proved unfeasible due to the Hatari emulator's capability for extensive interaction with both the Atari ST's internals and the host computer—capabilities that the Multi-device, as a peripheral, cannot match due to its need to adhere to the Atari ST's hardware constraints. The GEMDOS code from Hatari was ultimately deemed too intricate and too intertwined with the emulator itself for direct application in the Multi-device environment. Nevertheless, the exploration of Hatari's GEMDOS code was highly informative, leading to the development of a bespoke GEMdrive code specifically tailored for the Multi-device.

#### GEMDrive related setup screen commands

| Command | Description |
|---------|-------------|
| **[G]EMDRIVE** | Enable or disable GEMDrive emulation. |
| **F[o]lder** | Select the folder for the GEMDrive. By default, the emulator uses `/hd` and creates it automatically on first use if needed. You can change it at boot time by navigating through the microSD card's directory structure. |
| **[D]rive** | Choose the drive letter for the GEMDrive (e.g., `C:`). Change it if there is a conflict with other hard disk drivers. |

As on a real disk, a program that asks for a name longer than 8.3 gets the file with that name cut to 8.3: `dmalogo.imgg` opens `DMALOGO.IMG`. A file on the microSD card with the full, long name is opened as it is.

### ACSI hard disk emulation

#### What is ACSI emulation?

In addition to GEMDrive, the Multi-device can emulate **ACSI** hard disks at the block-device level, driven by a raw disk image file on the microSD card. Unlike GEMDrive — which intercepts GEMDOS calls and presents a folder as a drive — the ACSI path emulates the disk at the BIOS level (`hdv_init` / `hdv_bpb` / `hdv_rw` / `hdv_boot` / `hdv_mediach`) and hands TOS a real partition table plus BPBs. Disk images are standard hard disk images compatible with Peter Putnik's **PPDRIVER** (TOS&DOS dual-BPB) and **HDDRIVER** layouts.

It is disabled by default.

- **Advantages**:
  - Works with software that talks to the hard disk at the BIOS level rather than through GEMDOS.
  - Announces a real partition table with up to 14 FAT16 partitions (drive letters `C:`..`P:`).
  - Carries a dual-BPB view so the same image is readable from both TOS and MS-DOS style tools.
  - Does not consume a folder per partition on the microSD card — a single image file is mounted.

- **Disadvantages**:
  - Maximum partition/image size is bounded by the FAT16 limits of the image format.
  - Transferring files in and out of the image requires either USB Mass Storage at the setup screen or a host-side image editor.
  - Less battle-tested than GEMDrive; some corner cases may still trigger regressions.

**TOS compatibility.** This release has been tested from **TOS 1.04 through TOS 2.06** and with **EmuTOS 1.4**. It does **not** work with TOS 3.x or 4.x, so not on a TT or a Falcon: use GEMDrive there. Under EmuTOS, a partition whose sectors are larger than 512 bytes (a partition over 32 MB) takes a few KB of memory from the system for its buffers when the computer starts.

**Coexistence with real ACSI hardware.** The emulated drives can sit beside a real hard disk on the ACSI port, run by its own driver (PPDRIVER, HDDRIVER, AHDI): pick a starting drive letter after the ones the real driver takes, and both sets appear in TOS. The emulated drives are not on the ACSI bus, so they have no ACSI ID: their `pun_info` entries say "no physical unit" (`$FF`), and a real driver loaded from the real disk replaces that table with its own. Tested on TOS 1.04 with a real disk as `C:`–`E:` and the emulated one from `F:`.

When ACSI is **enabled** in the setup screen, the emulator also reserves a small RAM pool (~34 KB) under `_membot` on boot so TOS can rebind its buffer control blocks to the larger logical sector sizes used by the image. With ACSI off nothing is reserved. If you turn ACSI on or off in the setup menu, the computer resets once when you leave the menu, so the memory matches the setting (TOS 1.04 to 2.06; on TOS 3 and 4, which ACSI does not support, turning it off there keeps the pool until the next reset). EmuTOS needs no reset: it takes the buffers from its own memory when ACSI starts.

The GEMDrive drive letter and the ACSI starting drive letter are checked for conflicts at save time.

#### Building disk images for ACSI

The companion tool for building AHDI / PPDRIVER / HDDRIVER images compatible with this emulator lives in its own repo: **[sidecartridge/atari-hd](https://github.com/sidecartridge/atari-hd)**. It's a stdlib-only Python image builder with both a TUI and a scriptable CLI; the output is a raw `.img` you drop on the Multi-device's microSD card. See that repo's README for the one-line installer and usage.

#### ACSI related setup screen commands

| Command | Description |
|---------|-------------|
| **A[C]SI Enabled** | Enable or disable ACSI block-device emulation. Changing it resets the computer once when you leave the menu (TOS 1.04 to 2.06), so the RAM pool is reserved exactly when ACSI is on. |
| **[I]mage** | Select the hard disk image file on the microSD card to mount. The internal browser navigates the microSD card so you can pick any regular file. |
| **Dri[v]e** | Choose the starting drive letter for the first announced partition (`C:` to `P:`). Subsequent partitions take consecutive letters. Must not overlap with the GEMDrive drive letter when both are enabled. |

### Floppy drive emulation

The Floppies Emulation represents a significant enhancement to the Multi-device. With this, the Atari ST can interface with floppy images on a microSD card as though they were actual floppy disks. Here's how to get started with Floppies Emulation.

#### Floppy drive related setup screen commands

| Command | Description |
|---------|-------------|
| **[F]loppy** | Enable or disable Floppy emulation. |
| **Fo[l]der** | Select the base folder for the Floppy images. By default, the emulator uses `/floppies` and creates it automatically on first use if needed. You can change it at boot time by navigating through the microSD card's directory structure. |
| **[A] Drive** | Select the .ST (Read only) or .ST.RW (Read/Write) image file to use as the floppy disk. It allows to navigate through the microSD card's directory structure. |
| **[CTRL+A] Configure multiple images** | Configure up to 10 persistent images for floppy drive A. Slot 1 is the main **[A] Drive** image; slots 2..10 are optional extra images. In this submenu, press `2..9` or `0` to assign a slot, and press `SHIFT + 2..9` or `0` to clear a slot. |
| **[B] Drive** | Select the .ST (Read only) or .ST.RW (Read/Write) image file to use as the second floppy disk. It allows to navigate through the microSD card's directory structure. |
| **[SHIFT+A] Drive** | Unmount the floppy disk image from the A: drive. |
| **[SHIFT+B] Drive** | Unmount the floppy disk image from the B: drive. |
| **Boo[t] enabled** | Enable or disable the boot sector emulation. When enabled, the emulator will attempt to boot from the floppy disk image. |
| **XBIO[S] trap** | Enable or disable the XBIOS trap for floppy disk operations. When enabled, the emulator will intercept XBIOS calls related to floppy disk operations. |

Formatting floppy images and converting `.MSA` images to `.ST` are no longer done from the Drives Emulator setup menu. Use the **[File & Download Manager](https://docs.sidecartridge.com/sidecartridge-multidevice/microfirmwares/browser/)** microfirmware for those maintenance tasks. The desktop's **Format** does not work on an emulated drive either: the emulator answers that the disk cannot be formatted (write protected, for a read-only `.ST` image), and the disk in the computer's own drive is never touched.

When **A:** is emulated and no image is mounted in **B:**, **B:** is the image in **A:**, as on a computer with a single floppy drive: a program that asks for B: reads the same disk. The computer's own floppy drive cannot be used while **A:** is emulated. The other way round works: leave **[A] Drive** empty and mount an image in **[B] Drive** to have the computer's own drive as **A:** and the image as **B:**. The desktop's **Disk Copy** can then copy a real disk from **A:** onto the image in **B:**, as long as the image has the same shape: a 360 KB image for a single-sided disk, 720 KB for a double-sided one.

#### Runtime floppy A image cycling

Floppy drive **A:** can keep a persistent list of up to **10 images**:

- **Slot 1** is always the normal **[A] Drive** image.
- **Slots 2..10** are configured through **[CTRL+A] Configure multiple images** in the setup menu.
- The slot list is stored in flash and survives power cycles.

When the emulator is already running:

- A short press on **`SELECT`** cycles floppy **A:** to the next configured slot.
- Empty slots are skipped automatically.
- After the last configured slot, cycling wraps back to slot 1.
- The Pico W LED flashes the active slot number so you can see which image was selected.

If only slot 1 is configured, a short **`SELECT`** press does nothing during runtime.

### Real-time clock emulation

The Real Time Clock (RTC) emulation allows the Multi-device to emulate RTC functionality for Atari ST computers, enabling accurate timekeeping and date management.

When RTC is enabled, the emulator can also synchronize the internal RP2040 clock with an NTP server during boot:

- The WiFi STA stack is started **only on demand**, right before the NTP sync.
- If RTC is disabled, the emulator skips the whole WiFi/NTP startup path and continues booting immediately.
- If WiFi is not configured in **STA** mode, NTP sync is skipped and the emulator continues booting.
- After the NTP attempt finishes, the WiFi stack is shut down again.

When the RTC/NTP flow runs, the emulator shows the progress on screen:

- WiFi initialization
- connection attempts and failures
- the assigned IP address when a connection succeeds
- NTP synchronization status

If the NTP sync fails or times out, the emulator still continues into normal emulation, and
leaves the Atari's clock as it was.

| Command | Description |
|---|---|
| **[R]TC Enabled** | Enable or disable the RTC emulation and its NTP sync. |
| **[H]ost NTP** | The NTP server to ask (default `pool.ntp.org`). |
| **[P]ort** | The NTP server's port (default 123). |
| **[U] Offset** | Hours to add to UTC for the local time, e.g. `1` or `-5.5`. |

With the date from NTP, the emulator sets the Atari's clock through TOS and then checks whether
TOS kept it. A Mega ST (from TOS 1.02), a Mega STE and a Falcon have a clock chip that keeps any
year, and TOS is left alone there. An ST or an STE has only the keyboard processor's clock, where
TOS 1.00 to 2.06 cannot keep a year from 2000 (TOS 1.00 on a Mega ST uses it too): there the
emulator answers the XBIOS `Gettime` call from its own clock, which also takes the date a program
sets with `Settime`. No setting is needed. With the RTC on, remove any Y2K fixer (TIMEFIX and the
like) from the AUTO folder: it would correct a year that is already right.

Refer to the RTC Emulator documentation in the SidecarTridge docs for the complete setup and usage details.

### Other setup screen commands

| Command | Description |
|---------|-------------|
| **[E]xit to Desktop** | Exit to desktop and start the emulation |
| **[X] Return to the Booster menu** | Exit setup and return to the Booster Loader main menu. |

### Browsing the microSD card

The internal browser allows you to navigate through the microSD card's directory structure. You can select folders and files using the keyboard:

| Key | Action |
|-----|--------|
| **`UP`** | Move up in the directory structure |
| **`DOWN`** | Move down in the directory structure |
| **`LEFT`** | Move to the previous page of the directory structure |
| **`RIGHT`** | Move to the next page of the directory structure |
| **`ENTER`** | Enter into a folder, or go to the parent folder if you are not in the root folder |
| **`SPACE`** | Select a file or folder, and then exit with the newly selected item. |

As a rule of thumb, **`SPACE`** will select the current item. So, if you want to choose a new folder, navigate to it, press **`ENTER`** to enter it, and then press **`SPACE`** to select it. If you want to select a file, navigate to it, and then press **`SPACE`** to select it.

### USB mass storage

USB mass storage is currently available only while you are in the **setup menu**.

You can read and write the microSD card from your computer during setup without interrupting the setup screen.

The USB device is exposed as a pure **MSC** device. The old composite CDC + MSC configuration is no longer used.

When USB mass storage is mounted, the Pico W green LED stays on. During active USB read/write traffic, the LED turns off and then returns on again when the transfer finishes.

It is recommended to connect the Multi-device to your computer via USB before launching the emulator.

### Exiting to desktop

Pressing **`E`** on the setup screen will exit the emulator and return to the Atari desktop enabling the hard or floppy drives emulation.

If RTC is enabled, the emulator may briefly initialize WiFi at this point to obtain the NTP time before continuing. The screen will show the connection progress and, when successful, the assigned IP address and time-sync result.

To return to the setup screen, press **`RESET`** on your Multi-device and then reset your Atari. Or simply power off your Atari and power it on again.  
Note that during runtime, a short **`SELECT`** press is used for floppy A image cycling if multiple drive-A slots are configured.

### System reset behavior

The Drives Emulator app is **resistant to system resets**. Pressing the reset button on your Atari will continue emulating the hard disk and floppy drives, maintaining the current state of the emulator.

### Power cycling

The Drives Emulator app is designed to return to the setup screen after a power cycle. When you power off and on your Atari, the app will display the setup screen again, allowing you to configure the emulator or launch it with the last used settings.

### Advanced features

#### Changing the speed of the microSD card

The microSD card speed is controlled by the SPI bus clock between the RP2040 and the card. The supported range is from **1 MHz** to **24 MHz**. The default is **12.5 MHz**, which is a good balance between performance and stability.

This is a global SidecarTridge Multi-device setting, so it is configured in the **Booster App**, not in the Drives Emulator setup screen.

To change it:

1. Launch the **Booster App**.
2. Open the Booster web interface.
3. In the **Config** tab, locate **SD card bus speed (KHz)**.
4. Enter the desired value in KHz, for example `24000` for 24 MHz.
5. Save the setting and relaunch the Drives Emulator app.

Values below `1000` are clamped to **1 MHz**, and values above `24000` are clamped to **24 MHz**.

`24 MHz` is usually safe, but if you see instability, try `12500` or `6000`.

## Building

Build with the repo-root `build.sh` (see `CLAUDE.md` for the full toolchain
requirements):

```bash
# ./build.sh <board_type> <build_type> <app_uuid>
./build.sh pico_w release <app-uuid>
```

The build produces `dist/<uuid>-<version>.uf2` (the firmware you flash) and
`dist/<uuid>.json` (the app descriptor from `desc/app.json`).

This project is based on an early version of the [SidecarTridge Multi-device Microfirmware App Template](https://github.com/sidecartridge/md-microfirmware-template).  
To set up your development environment, please follow the instructions provided in the [official documentation](https://docs.sidecartridge.com/sidecartridge-multidevice/programming/).

## Atari GEMDRIVE tests

The GEMDRIVE Atari-side test program lives under `tests/atarist`.

### Adding tests

For small additions, put the new `test_*()` function in the closest existing suite file under `tests/atarist/src`:

- `files_tests.c`
- `folder_tests.c`
- `folder_listing_tests.c`
- `workdir_tests.c`
- `chksum_tests.c`

Then register it by calling it from that suite's `run_*_tests(int presskey)` function.

If you need a brand new suite:

1. Add `tests/atarist/src/<name>_tests.c`.
2. Add `tests/atarist/src/include/<name>_tests.h`.
3. Include the header from `tests/atarist/src/main.c`.
4. Call `run_<name>_tests(FALSE)` from `run()` in `tests/atarist/src/main.c`, through
   `run_suite()` so the runner restores what the suite borrows.
5. Add the new object file to the compile/link lists in `tests/atarist/Makefile`.

A test may change the DTA, the current drive and the current path: the runner takes a copy before
each suite and puts it back after, and says in the log which suite left something behind. Do not
rely on what the previous test left, and do not leave the DTA pointing at a local of your own -
once that frame dies, a later `Fsnext` reads whatever overwrote it.

### Building the tests

The test build uses `stcmd` from the `atarist-docker-toolkit` wrapper in `tests/atarist/build.sh`.

From the repository root:

```bash
./tests/atarist/build.sh "$PWD/tests/atarist" release
```

The build output is:

- `tests/atarist/dist/FSTESTS.TOS`

If you want file logging enabled in the test binary, pass any non-empty third argument:

```bash
./tests/atarist/build.sh "$PWD/tests/atarist" release 1
```

### Running the tests

Launch `FSTESTS.TOS` from the Atari desktop while GEMDRIVE is active and pointing to a writable test folder.

Keep a disk in drive A: (an emulated one will do). Some tests make A: the current drive, and with
no disk there the desktop stops the run at its "Drive A: is not responding" alert. Started from the
AUTO folder (below), TOS returns the error to the test instead and the run goes on.

The program prints:

- the current drive and path at startup
- each suite result on screen
- `All tests completed.` when it reaches the end

The main program currently calls all suites with `FALSE`, so the test run is automatic and does not pause between cases.

### Running the tests unattended

The same binary, copied to `AUTO\FSTESTS.PRG` in the GEMDRIVE folder with GEMDRIVE as C:, runs at
boot. Started from the AUTO folder it does not wait for a key at the end: it asks the device to
restart, so the device comes back in the setup menu with the card available over USB and `LOG.TXT`
can be read from a computer. Build with file logging on for there to be a log.

### Floppy tests

`FLOPTEST.TOS` is built by the same command, and tests the floppy drive only. It reads a disk made
for it, where every byte is predictable:

```bash
python3 tools/dev/make_floppy_image.py rw FLOPTEST.ST.RW   # writable
python3 tools/dev/make_floppy_image.py ro FLOPTEST.ST      # read-only
```

`ro-hd` and `rw-hd` make the same disks at 1.44 MB, and `ro-ss` a two-sided disk whose boot
sector says one side, as many menu disks have; FLOPTEST reads which one it has from the disk.

Put one of them in drive A and run `FLOPTEST.TOS`, from the desktop or as `AUTO\FLOPTEST.PRG` in
the GEMDRIVE folder (on its own there: whichever harness is in the AUTO folder ends the run by
restarting the device). It checks the BIOS, XBIOS and GEMDOS calls against the disk, writes only
on the writable one, and logs to `FLOPTEST.TXT` on the boot drive. After a run on the writable
disk, `make_floppy_image.py check-rw FLOPTEST.ST.RW` says whether the sector it leaves written
reached the card. One case needs the host: on a debug build, `tools/dev/swd.py app
floppy_fail_read 1320` before the run makes a read fail, and FLOPTEST checks that it is reported
as a failure; without it that case is skipped. The last case is a real media change: with the
other test disk as drive A's slot 2 (`CTRL+A` in the setup menu), it waits for drive A to be
cycled - `tools/dev/console.py wait "LSECTOR: 1330 " && tools/dev/swd.py select short` does it
from the host when the case reads sector 1330 - and checks GEMDOS then reads the other disk.

Its reference is TOS's own floppy driver: `tools/dev/hatari_tests.py --harness floptest` runs it
under Hatari on both disks and every TOS Hatari can, and puts hardware logs beside those results.

### Clock tests

`RTCTEST.TOS`, built by the same command, measures what the TOS it runs on does with the date:
which clock XBIOS `Gettime` reads (the keyboard processor's, or the clock chip of a Mega ST, Mega
STE, TT or Falcon), whether `Settime` then `Gettime` gives each year back, which year bytes the
keyboard processor keeps, whether `Tsetdate` reaches the clock, how the clock ticks into a new year
and a leap day, and which date GEMDOS keeps when a program ends. It changes the clock and puts it
back, near enough, at its end. Run it as `AUTO\RTCTEST.PRG` in the GEMDRIVE folder; it logs to
`RTCTEST.TXT` on the boot drive. With the RTC off it measures TOS alone, with it on TOS and the
cartridge's clock. `tools/dev/hatari_tests.py --harness rtctest` runs it under Hatari on every TOS
from 1.00 to 4.04 and EmuTOS, on each machine that TOS runs on, and `tools/dev/hardware_tests.py
--harness rtctest` on the hardware.

## Project docs

- `CLAUDE.md` / `AGENTS.md`: build, architecture, and contributor playbook.

## License

Licensed under the GNU General Public License v3.0. See [LICENSE](LICENSE).

## Contributing

Made with ❤️ by [SidecarTridge](https://sidecartridge.com)
