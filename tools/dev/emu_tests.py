#!/usr/bin/env python3
"""Run the test harnesses against the firmware's own drivers under EmuMD.

hatari_tests.py runs the harnesses against what Hatari offers (its GEMDOS
drive, its floppy drive), the reference for what is correct. This runs them
against the firmware: the plugin from tools/dev/mdfw.sh build in EmuMD's
Hatari, the harness in the AUTO folder of GEMDRIVE's C:, on a microSD card
that is a folder made fresh for the run. Nothing else is needed, no card and
no ST, but nothing is timed: the bus and sign-off stay on the device.

Usage:
    tools/dev/emu_tests.py [--harness fstests|floptest|rtctest|membot ...]
                           [--tos 1.04 ...] [--timeout SECONDS]

--harness membot checks the memory the cartridge keeps from programs: _membot
after boot against the same TOS with no cartridge, with ACSI off, on, and
turned on and off in the setup menu (keys sent through Hatari's command
fifo); ACSI's buffer pool must be there exactly when ACSI is on, and a change
in the menu costs one reset on TOS 1.04-2.06 and none elsewhere.

Each run leaves its card, flash and Hatari output in
tools/dev/logs/emu/<harness>-<TOS>/. Exit status 1 if a test fails or a run
does not finish. A failure EmuMD cannot help is listed as a limit, by name
(KNOWN_LIMITS), and does not count.
"""
import argparse
import os
import re
import shutil
import signal
import subprocess
import sys
import time

import md_settings
from hatari_tests import (DEFAULT_TOS_DIR, DIST, DONE_MARKER, HARNESSES,
                          MAKE_IMAGE, TOS_IMAGES, parse_log)

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
LOGS = os.path.join(HERE, "logs", "emu")
PLUGIN = os.path.join(ROOT, "build", "drives-emulator.mdfw")
HATARI = os.path.join(HERE, "builds/emumd-cache/hatari-fork/build/src/hatari")
ENV = dict(os.environ, EMUMD_HATARI=HATARI)
MEMSIZE = "4"
FLOPPY_FOLDER = "floppies"
# ACSI's disk images come from https://github.com/sidecartridge/atari-hd
ATARI_HD = os.environ.get("ATARI_HD", os.path.join(
    os.path.dirname(ROOT), "atari-hd", "atari_hd.py"))
ACSI_IMAGE = "ACSITEST.img"
ACSI_FIRST_LBA = 2  # where the builder starts an AHDI image's first partition
PPDRIVER_FIRST_LBA = 63  # and a PPDRIVER image's, after its MBR
ACSI_RUN = "fstests-acsi"
ACSI_MB = 32  # the image's size: over 32 MB its partition has larger sectors

# Every driver set explicitly: what a run leaves on is what it tests.
SETTINGS = {
    "GEMDRIVE_ENABLED": "true", "GEMDRIVE_FOLDER": "/hd", "GEMDRIVE_DRIVE": "C",
    "ACSI_ENABLED": "false", "FLOPPY_ENABLED": "false", "RTC_ENABLED": "false",
}

# What each harness runs on: a name for the run, the disk in drive A with its
# file name, the disk in slot 2, and the settings that differ.
FLOPTEST_DISKS = {"rw": ("FLOPTEST.ST.RW", "ro", "FLOPTEST.ST"),
                  "ro": ("FLOPTEST.ST", "rw", "FLOPTEST.ST.RW")}

# Failures that come from EmuMD's FatFs, a thin layer over the host's files,
# and not from the firmware. (test name without its "(user) " prefix, why)
KNOWN_LIMITS = [
    ("Concurrent write to an open file must fail.", "no file locks"),
    ("Hidden bit is set on FATTR.TXT", "f_chmod: read-only bit only"),
    ("Readonly+hidden bits are set on FATTR.TXT", "f_chmod: read-only bit only"),
    ("FDTIME.TXT ", "f_utime is a stand-in"),
    ("FDTOTHER.TXT ", "f_utime is a stand-in"),
    ("FDTWRITE.TXT ", "f_utime is a stand-in"),
    ("Delete a read-only file", "f_unlink: the host deletes a read-only file"),
]

# From an ACSI image the file system is TOS's own, and these cases, written for
# GEMDRIVE, get TOS's answers: on the hardware as well.
TOS_OWN_ANSWERS = [
    ("Concurrent read handles file ", "TOS numbers its handles its own way"),
    ("Directory-inclusive listing returns two entries", "TOS lists . and .."),
]


def mtools(*command, **kwargs):
    """An mtools command on a partition of the ACSI image."""
    return subprocess.run(command, check=True, capture_output=True,
                          env=dict(os.environ, MTOOLS_SKIP_CHECK="1"), **kwargs)


def make_acsi_image(work, harness):
    """An image with one partition 1 MB smaller than ACSI_MB, with the harness
    in its AUTO folder: AHDI up to 32 MB, PPDRIVER's TOS&DOS layout above (an
    AHDI boot partition stops at 31 MB), whose TOS sectors are larger than
    512 bytes. Returns the mtools name of the partition."""
    folder = os.path.join(work, "sd", "images")
    os.makedirs(folder)
    # The builder's prompts, in order. AHDI: file name, layout, not TOS < 1.04,
    # size. PPDRIVER: file name, layout, size. Then defaults (the name too).
    if ACSI_MB <= 32:
        answers, first_lba = "%s\n1\n\n%d\n", ACSI_FIRST_LBA
    else:
        answers, first_lba = "%s\n2\n%d\n", PPDRIVER_FIRST_LBA
    subprocess.run([sys.executable, ATARI_HD, "--no-tui", "--size", str(ACSI_MB),
                    "--auto", "off"], cwd=folder, check=True,
                   input=answers % (ACSI_IMAGE, ACSI_MB - 1) + "\n" * 8,
                   capture_output=True, text=True)
    partition = "%s@@%d" % (os.path.join(folder, ACSI_IMAGE), first_lba * 512)
    program = os.path.join(DIST, harness["program"])
    mtools("mmd", "-i", partition, "::AUTO")
    for copy in harness["copies"]:
        mtools("mcopy", "-i", partition, program, "::/" + copy)
    mtools("mcopy", "-i", partition, program,
           "::AUTO/" + harness["program"].split(".")[0] + ".PRG")
    return partition


def limit_of(test, acsi):
    """Why a failed test is expected in this run, or None."""
    name = test[len("(user) "):] if test.startswith("(user) ") else test
    for start, why in TOS_OWN_ANSWERS if acsi else KNOWN_LIMITS:
        if name.startswith(start):
            return why
    return None


def mdfw_run(tos, machine, work, flash, extra=()):
    """The command that runs the plugin, its card and flash in work/."""
    return [
        os.path.join(HERE, "mdfw.sh"), "run", PLUGIN, "--headless",
        "--no-user-config", "--tos", tos, "--sd", os.path.join(work, "sd"),
        "-O", "flash=" + flash, "--log", os.path.join(work, "hatari.log"),
    ] + list(extra) + ["--", "--machine", machine, "--memsize", MEMSIZE,
                       "--fast-forward", "on"]


def make_seed(tos_dir):
    """A flash as the Booster and the firmware's first start leave it."""
    work = os.path.join(LOGS, "seed")
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(os.path.join(work, "sd"))
    flash = os.path.join(work, "flash.bin")
    tos = os.path.join(tos_dir, TOS_IMAGES["1.04"][0])
    subprocess.run(mdfw_run(tos, "st", work, flash, ("--frames", "300")),
                   env=ENV, check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL, timeout=120)
    return flash


def run(name, disk, version, tos_dir, seed, timeout):
    """One harness on one TOS. Returns (results, log), or (None, None)."""
    acsi = name == ACSI_RUN
    harness = HARNESSES["fstests" if acsi else name]
    image, machine = TOS_IMAGES[version]
    work = os.path.join(LOGS, "%s-%s" % (name + ("-" + disk if disk else ""),
                                         version))
    shutil.rmtree(work, ignore_errors=True)
    drive = os.path.join(work, "sd", "hd")
    os.makedirs(os.path.join(drive, "AUTO"))
    program = os.path.join(DIST, harness["program"])
    for copy in harness["copies"]:
        shutil.copy(program, os.path.join(drive, copy))
    shutil.copy(program, os.path.join(
        drive, "AUTO", harness["program"].split(".")[0] + ".PRG"))
    log_path = os.path.join(drive, harness["log"])

    settings = dict(SETTINGS)
    partition = None
    if acsi:
        partition = make_acsi_image(work, harness)
        settings.update(ACSI_ENABLED="true", GEMDRIVE_ENABLED="false",
                        ACSI_IMAGE="/images/" + ACSI_IMAGE, ACSI_DRIVE="C")

    def read_log():
        """The harness's log so far, or None."""
        if partition:
            # The firmware syncs the image a while after a write and Hatari
            # stops answering at the restart, so the end of a log inside the
            # image may never get there: the console's copy is whole.
            hatari_log = os.path.join(work, "hatari.log")
            if not os.path.exists(hatari_log):
                return None
            with open(hatari_log, errors="replace") as handle:
                text = handle.read()
            return text if harness["banner"] in text else None
        if not os.path.exists(log_path):
            return None
        with open(log_path, errors="replace") as handle:
            return handle.read()

    if name == "rtctest":
        settings["RTC_ENABLED"] = "true"
    image_a = None
    # FSTESTS has cases about another drive: the writable disk in A:, as on
    # the hardware runs.
    in_drive = disk or ("rw" if harness is HARNESSES["fstests"] else None)
    if in_drive:
        floppies = os.path.join(work, "sd", FLOPPY_FOLDER)
        os.makedirs(floppies)
        a_name, other_kind, other_name = FLOPTEST_DISKS[in_drive]
        image_a = os.path.join(floppies, a_name)
        for kind, path in ((in_drive, image_a),
                           (other_kind, os.path.join(floppies, other_name))):
            subprocess.run([sys.executable, MAKE_IMAGE, kind, path], check=True,
                           stdout=subprocess.DEVNULL)
        settings.update(FLOPPY_ENABLED="true",
                        FLOPPY_FOLDER="/" + FLOPPY_FOLDER,
                        FLOPPY_DRIVE_A="/%s/%s" % (FLOPPY_FOLDER, a_name),
                        FLOPPY_DRIVE_A_2="/%s/%s" % (FLOPPY_FOLDER, other_name))
    flash = os.path.join(work, "flash.bin")
    with open(seed, "rb") as handle:
        contents = md_settings.set_values(handle.read(), settings)
    if name == "rtctest":
        # EmuMD joins any network and reaches NTP through the host's.
        contents = md_settings.set_values(contents, {"WIFI_MODE": "1"},
                                          md_settings.GLOBAL)
    with open(flash, "wb") as handle:
        handle.write(contents)

    command = mdfw_run(os.path.join(tos_dir, image), machine, work, flash,
                       # headless runs stop after 500 frames by default
                       ("--frames", "100000000", "--timeout", str(timeout + 30)))
    if acsi:
        command += ["--conout", "2"]
    with open(os.path.join(work, "mdfw.out"), "w") as out:
        # Its own session: a run must end Hatari as well as mdfw.
        process = subprocess.Popen(command, env=ENV, stdout=out,
                                   stderr=subprocess.STDOUT,
                                   start_new_session=True)
        deadline = time.time() + timeout
        # The harness ends by restarting the device, after which Hatari stops
        # answering, even to SIGTERM: what the log holds by then is the result.
        while time.time() < deadline and process.poll() is None:
            log = read_log()
            if log and DONE_MARKER in log:
                time.sleep(2)
                break
            time.sleep(1)
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        process.wait()
    log = read_log()
    if log is None:
        return None, None
    if disk == "rw":
        check = subprocess.run([sys.executable, MAKE_IMAGE, "check-rw", image_a],
                               stdout=subprocess.PIPE, universal_newlines=True)
        print("  image: " + check.stdout.strip())
    return parse_log(log, harness["banner"]), log


MEMBOT_RUN = "membot"
ACSI_POOL_BYTES = 34 * 1024  # ACSIEMUL_BCB_POOL_BYTES in main.s and acsi.s
MEMBOT_VBL = 6000  # past the setup screen, a reset and the desktop's start
MENU_KEY_DELAY = 1.5  # seconds after start: the setup screen is up by then
MEMBOT_TIMEOUT = 900  # seconds for one boot: a Falcon under load is slow


def membot_output(work):
    """What a boot has said: mdfw's log is written line by line, its own
    output (and Hatari's, run alone) as it comes."""
    text = ""
    for name in ("out.txt", "hatari.log"):
        path = os.path.join(work, name)
        if os.path.exists(path):
            with open(path, errors="replace") as handle:
                text += handle.read()
    return text


def membot_boot(version, tos_dir, seed, work, settings=None, keys=()):
    """Boots TOS (with the plugin unless settings is None) and returns
    (_membot at MEMBOT_VBL, the resets after power-on), or (None, None).
    keys are typed into the setup screen."""
    image, machine = TOS_IMAGES[version]
    tos = os.path.join(tos_dir, image)
    with open(tos, "rb") as handle:
        reset_pc = int.from_bytes(handle.read()[4:8], "big")
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(os.path.join(work, "sd", "hd"))
    dump = os.path.join(work, "dump.ini")
    with open(dump, "w") as handle:
        handle.write("m $432-$436\n")
    parse = os.path.join(work, "parse.ini")
    with open(parse, "w") as handle:
        # Power-on starts at the reset entry without matching: each hit is a
        # reset.
        handle.write("b pc = $%x :trace\nb VBL = %d :once :quiet :file %s\n"
                     % (reset_pc, MEMBOT_VBL, dump))
    fifo = os.path.join(work, "cmd.fifo")
    debugger = ["--parse", parse, "--cmd-fifo", fifo]
    if settings is None:
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy",
                   HOME=work)
        command = [HATARI, "--sound", "off", "--fast-boot", "on",
                   "--fast-forward", "on", "--tos", tos, "--machine", machine,
                   "--memsize", MEMSIZE] + debugger
    else:
        env = ENV
        flash = os.path.join(work, "flash.bin")
        with open(seed, "rb") as handle:
            contents = md_settings.set_values(handle.read(), settings)
        with open(flash, "wb") as handle:
            handle.write(contents)
        command = mdfw_run(tos, machine, work, flash,
                           ("--frames", "100000000", "--timeout",
                            str(MEMBOT_TIMEOUT)))
        command += debugger
    out_path = os.path.join(work, "out.txt")
    with open(out_path, "w") as out:
        process = subprocess.Popen(command, env=env, stdout=out,
                                   stderr=subprocess.STDOUT,
                                   start_new_session=True)
        if keys:
            for _ in range(100):
                if os.path.exists(fifo):
                    break
                time.sleep(0.1)
            time.sleep(MENU_KEY_DELAY)
            for key in keys:
                with open(fifo, "w") as handle:
                    handle.write("hatari-event keypress %s\n" % key)
                time.sleep(1)
        # Hatari stays in its debugger after the dump: end it once the value
        # is out.
        dumped = re.compile(r"^00000432: ((?:[0-9a-f]{2} ){4})", re.M)
        deadline = time.time() + MEMBOT_TIMEOUT
        while time.time() < deadline and process.poll() is None:
            if dumped.search(membot_output(work)):
                break
            time.sleep(1)
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except OSError:  # the group is gone already
            pass
        process.wait()
    text = membot_output(work)
    found = dumped.search(text)
    if not found:
        return None, None
    hits = re.findall(r"breakpoint condition\(s\) matched (\d+) times", text)
    return (int(found.group(1).replace(" ", ""), 16),
            max(int(hit) for hit in hits) if hits else 0)


def membot_checks(version, tos_dir, seed):
    """Every case on one TOS. Returns the failures, printing each case."""
    work = os.path.join(LOGS, "%s-%s" % (MEMBOT_RUN, version))
    resetting = version in ("1.04", "1.06", "1.62", "2.06")
    base = dict(SETTINGS, GEMDRIVE_ENABLED="false")
    off, on = dict(base, ACSI_ENABLED="false"), dict(base, ACSI_ENABLED="true")
    bare, _ = membot_boot(version, tos_dir, seed, os.path.join(work, "nocart"))
    if bare is None:
        return ["no _membot without the cartridge"]
    print("  no cartridge: _membot $%06x" % bare, flush=True)
    # The header reserves on every TOS that runs it, all but EmuTOS (which
    # Mallocs ACSI's buffers); a change in the menu resets on 1.04-2.06 only.
    header = "none" if version == "EmuTOS" else "pool"
    cases = [  # name, settings, keys, expected memory, expected resets
        ("ACSI off", off, (), "none", 0),
        ("ACSI on", on, (), header, 0),
        ("ACSI turned on in the menu", off, ("c", "e"),
         "pool" if resetting else "none", 1 if resetting else 0),
        ("ACSI turned off in the menu", on, ("c", "e"),
         "none" if resetting else header, 1 if resetting else 0),
    ]
    failures = []
    for name, settings, keys, memory, resets in cases:
        tag = name.lower().replace(" ", "-")
        membot, hits = membot_boot(version, tos_dir, seed,
                                   os.path.join(work, tag), settings, keys)
        if membot is None:
            failures.append("%s: no _membot" % name)
            print("  %s: no _membot" % name)
            continue
        kept = membot - bare
        got = ("none" if kept == 0 else
               "pool" if ACSI_POOL_BYTES <= kept <= ACSI_POOL_BYTES + 3 else
               "%d bytes" % kept)
        good = got == memory and hits == resets
        print("  %s %s: _membot $%06x, %s kept, %d reset(s) (expected %s, %d)"
              % ("OK  " if good else "FAIL", name, membot, got, hits, memory,
                 resets), flush=True)
        if not good:
            failures.append(name)
    return failures


def main():
    global ACSI_MB
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--harness", action="append",
                        choices=list(HARNESSES) + [ACSI_RUN, MEMBOT_RUN],
                        help="repeatable; default all of them. %s is FSTESTS "
                        "from an ACSI image as C:, GEMDRIVE off; %s the memory "
                        "kept for ACSI's buffers" % (ACSI_RUN, MEMBOT_RUN))
    parser.add_argument("--tos", action="append", metavar="VERSION",
                        help="a TOS of %s (repeatable; default 1.04)"
                        % ", ".join(TOS_IMAGES))
    parser.add_argument("--tos-dir", default=DEFAULT_TOS_DIR)
    parser.add_argument("--timeout", type=int, default=600,
                        help="seconds for each run")
    parser.add_argument("--acsi-mb", type=int, default=ACSI_MB,
                        help="size of the ACSI image in MB (default 32)")
    args = parser.parse_args()
    ACSI_MB = args.acsi_mb

    seed = make_seed(args.tos_dir)
    ok = True
    for version in args.tos or ["1.04"]:
        for name in args.harness or list(HARNESSES) + [ACSI_RUN, MEMBOT_RUN]:
            if name == MEMBOT_RUN:
                print("MEMBOT, TOS %s" % version, flush=True)
                ok = not membot_checks(version, args.tos_dir, seed) and ok
                continue
            for disk in FLOPTEST_DISKS if name == "floptest" else [None]:
                print("%s%s, TOS %s" % (name.upper(), " " + disk if disk else "",
                                        version), flush=True)
                results, log = run(name, disk, version, args.tos_dir, seed,
                                   args.timeout)
                if results is None:
                    print("  no log: did the program run?")
                    ok = False
                    continue
                if DONE_MARKER not in log:
                    print("  the run did not finish: partial results")
                    ok = False
                failed = [t for t, r in results.items() if r == "FAIL"]
                limits = [t for t in failed if limit_of(t, name == ACSI_RUN)]
                real = [t for t in failed if t not in limits]
                values = list(results.values())
                if name == "rtctest":
                    # A measurement of what TOS does with the date: compare
                    # with hatari_tests.py --harness rtctest, nothing passes or
                    # fails.
                    print("  measured: %d yes, %d no (not a pass or fail)" % (
                        values.count("OK"), values.count("FAIL")))
                    continue
                print("  %d OK, %d FAIL, %d SKIP, %d expected failures" % (
                    values.count("OK"), len(real), values.count("SKIP"),
                    len(limits)))
                for test in real:
                    print("  FAIL: " + test)
                ok = ok and not real and bool(values)
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
