"""Check the cartridge GEMDOS Fread handler on a 1 MiB ST, with Pico replies supplied by the debugger."""

import argparse
import os
import re
import struct
import subprocess
import tempfile
from pathlib import Path

def symbol(listing, name):
    match = re.search(r"^" + re.escape(name) + r"\s+[AE]:([0-9A-F]+)$", listing, re.M)
    if not match:
        raise ValueError(f"missing {name} in the GEMDRIVE listing")
    return int(match[1], 16)


def exercise(rom, cartridge, symbols, contents, destination, requested, reply_counts, folder):
    disk_buffer = 0x40000
    user_stack = 0x48000
    trap = 0x49000
    first_fd = 32
    base = 0xfa0000
    cart = bytearray(cartridge.ljust(0x20000, b"\0"))
    cart[:4] = bytes(4)  # Start TOS directly and install the driver vector after boot.
    shared = symbol(symbols, "GEMDRVEMUL_SHARED_VARIABLES")
    for name, value in (
        ("SHARED_VARIABLE_STACK", 0x47000),
        ("SHARED_VARIABLE_FIRST_FILE_DESCRIPTOR", first_fd),
    ):
        struct.pack_into(">I", cart, shared + 4 * symbol(symbols, name) - base, value)
    seed = symbol(symbols, "RANDOM_TOKEN_SEED_ADDR")
    token = symbol(symbols, "RANDOM_TOKEN_ADDR")
    size = symbol(symbols, "GEMDRVEMUL_READ_BYTES")
    data = symbol(symbols, "GEMDRVEMUL_READ_BUFFER")
    struct.pack_into(">I", cart, seed - base, 1)
    (folder / "driver.rom").write_bytes(cart)
    (folder / "arguments.bin").write_bytes(struct.pack(">HHII", 0x3f, first_fd, requested, destination))
    # TRAP #1 followed by NOP. The arguments are on the ordinary user stack.
    (folder / "caller.bin").write_bytes(bytes.fromhex("4e414e71"))
    guard = b"\x55"
    (folder / "guard.bin").write_bytes(guard * (requested + 32))
    (folder / "saved-area.bin").write_bytes(guard * 20)
    (folder / "begin.ini").write_text(
        f"w l $4c6 ${disk_buffer:x}\nw l $84 ${symbol(symbols, 'gemdrive_trap'):x}\n"
        f"loadbin saved-area.bin ${disk_buffer+0x100:x}\nloadbin guard.bin ${destination-16:x}\n"
        f"loadbin arguments.bin ${user_stack:x}\nloadbin caller.bin ${trap:x}\n"
        f"r sr=$0000\nr a7=${user_stack:x}\nr pc=${trap:x}\n"
    )
    start = ["b VBL = #100 :once :trace :file begin.ini"]
    written = 0
    for i, count in enumerate(reply_counts, start=1):
        # After the cartridge sends the request, its RAM wait loop has the
        # original seed in D2 with the words reversed. Advance it once per reply.
        start.append(f"b pc = ${disk_buffer:x} && d2 = ${i<<16:x} :once :trace :file reply{i}.ini")
        reply = f"w l ${token:x} ${i:x}\nw l ${seed:x} ${i+1:x}\nw l ${size:x} ${count & 0xffffffff:x}\n"
        if count > 0:
            block = contents[written : written + count]
            if len(block) != count:
                raise ValueError("Cartridge image too short for the read")
            (folder / f"data{i}.bin").write_bytes(block)
            reply += f"loadbin data{i}.bin ${data:x}\n"
            written += count
        (folder / f"reply{i}.ini").write_text(reply)
    start.append(f"b pc = ${trap+2:x} :once :trace :file end.ini")
    (folder / "start.ini").write_text("\n".join(start) + "\n")
    (folder / "end.ini").write_text(
        f"r\nsavebin result.bin ${destination-16:x} #{requested+32}\n"
        f"savebin preserved.bin ${disk_buffer+0x100:x} #20\nquit\n"
    )
    log = subprocess.run(
        ["hatari", "--machine", "st", "--memsize", "1", "--tos", rom,
         "--cartridge", "driver.rom", "--patch-tos", "off", "--sound", "off",
         "--confirm-quit", "off", "--benchmark", "--run-vbls", "550", "--parse", "start.ini"],
        cwd=folder, env=dict(os.environ, SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="dummy"),
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=30, check=True,
    ).stdout
    regs = re.findall(r"\bD0 ([0-9A-F]{8})", log)
    expected = reply_counts[-1] if reply_counts[-1] < 0 else written
    if not regs or int(regs[-1], 16) != (expected & 0xffffffff):
        raise AssertionError(f"Fread at ${destination:x}, expected count/status {expected}, got {regs[-1:]}")
    assert f"A7 {user_stack:08X}" in log and f"USP  {user_stack:08X}" in log, "Fread did not return on the user stack"
    assert all(f"Reading debugger commands from 'reply{i}.ini'" in log for i in range(1, len(reply_counts) + 1))
    expected_data = guard * 16 + contents[:written] + guard * (requested - written + 16)
    assert (folder / "result.bin").read_bytes() == expected_data, "Fread changed the wrong bytes"
    if destination >= disk_buffer + 1024:
        assert (folder / "preserved.bin").read_bytes() == guard * 20, "disk buffer used as register storage"
    print(f"PASS Fread at ${destination:x}, {requested} bytes requested, returned {expected}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("rom", "boot_bin", "listing"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    cart = args.boot_bin.read_bytes()
    listing = args.listing.read_text()
    chunk = symbol(listing, "BUFFER_READ_SIZE")
    for destination, requested, counts in (
        (0x40100, 512, [512]),
        (0x40101, 511, [511]),
        (0x41100, chunk + 17, [chunk, 17]),
        (0x41101, chunk, [13]),
        (0x41100, 128, [0]),
        (0x41100, 128, [-90]),
    ):
        with tempfile.TemporaryDirectory() as tmp:
            exercise(args.rom.resolve(), cart, listing, cart, destination, requested, counts, Path(tmp))


if __name__ == "__main__":
    main()
