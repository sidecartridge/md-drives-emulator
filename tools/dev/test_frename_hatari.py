"""Check the guest ROM's Frename drive selection and its outbound filename pair."""

import argparse
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile


def first_instruction(listing, label):
    after = listing.split(": " + label + ":\n", 1)[1]
    return int(re.search(r"^00:([0-9A-F]+) ", after, re.M)[1], 16)


def symbol(listing, name):
    return int(re.search(r"^" + name + r"\s+[AE]:([0-9A-F]+)$", listing, re.M)[1], 16)


def exercise(tos, guest, listing, drive, caller_drive, folder):
    entry = first_instruction(listing, ".Frename")
    tos_handler = first_instruction(listing, ".exec_old_handler")
    send = symbol(listing, "send_sync_write_command_to_sidecart")
    drive_address = symbol(listing, "GEMDRVEMUL_SHARED_VARIABLES") + 4 * symbol(listing, "SHARED_VARIABLE_DRIVE_LETTER") + 3
    # Run the production handler in isolation. Supply the drive letter a Pico
    # exposes in cartridge memory and omit the normal menu at power-on.
    cart = bytearray(guest.ljust(0x20000, b"\0"))
    cart[:4] = bytes(4)
    cart[drive_address - 0xfa0000] = ord("C")
    (folder / "handler.rom").write_bytes(cart)
    params = bytearray(512)
    struct.pack_into(">II", params, 10, 0x40100, 0x40180)
    caller = (caller_drive + ":\\").encode() + b"\0"
    params[64:64+len(caller)] = caller
    source = (drive + ":\\REMOTE\\ACK.TMP").encode() + b"\0"
    target = (drive + ":\\REMOTE\\ACK.TXT").encode() + b"\0"
    params[256:256+len(source)] = source
    params[384:384+len(target)] = target
    (folder / "args.bin").write_bytes(params)
    (folder / "begin.ini").write_text(
        "loadbin args.bin $40000\nr sr=$2700\nr a0=$40000\nr a4=$40040\nr a7=$44000\n"
        f"r pc=${entry:x}\n"
    )
    (folder / "send.ini").write_text("savebin sent.bin a4 #256\nr\nquit\n")
    (folder / "tos.ini").write_text("savebin tos.bin a0 #18\nquit\n")
    (folder / "startup.ini").write_text(
        "b VBL = #100 :once :trace :file begin.ini\n"
        f"b pc = ${send:x} :once :trace :file send.ini\n"
        f"b pc = ${tos_handler:x} :once :trace :file tos.ini\n"
    )
    log = subprocess.run(
        ["hatari", "--machine", "st", "--tos", tos, "--memsize", "1",
         "--cartridge", "handler.rom", "--patch-tos", "off", "--sound", "off",
         "--confirm-quit", "off", "--benchmark", "--run-vbls", "150", "--parse", "startup.ini"],
        cwd=folder, env=dict(os.environ, SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="dummy"),
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=True, timeout=15,
    ).stdout
    if drive == "C":
        sent = folder / "sent.bin"
        if (not sent.exists() or sent.read_bytes() != params[256:]
                or not re.search(r"\bD0 [0-9A-F]{4}0456\b", log)
                or not re.search(r"\bD6 00000100\b", log)):
            raise RuntimeError("C: rename did not send the two pathnames to the cartridge")
    elif not (folder / "tos.bin").exists() or (folder / "sent.bin").exists():
        raise RuntimeError("A: rename did not return to the TOS handler")
    print(f"PASS {drive}: source, caller A4 points to {caller_drive}:")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tos", type=Path)
    parser.add_argument("boot_bin", type=Path)
    parser.add_argument("vasm_listing", type=Path)
    args = parser.parse_args()
    guest = args.boot_bin.read_bytes()
    listing = args.vasm_listing.read_text()
    for drive, caller in (("C", "A"), ("A", "C"), ("C", "C"), ("A", "A")):
        with tempfile.TemporaryDirectory() as tmp:
            exercise(args.tos.resolve(), guest, listing, drive, caller, Path(tmp))


if __name__ == "__main__":
    main()
