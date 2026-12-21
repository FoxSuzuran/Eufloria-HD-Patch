"""Prepare the game and interface changes for Steam 1.2.1.531."""

import struct


def changes():
    entries = []

    def replace(offset, before, after):
        old, new = bytes.fromhex(before), bytes.fromhex(after)
        entries.append((offset, old, new))

    # OnButton(22) can reopen a terraform tree whose root is outside the camera.
    # Register it once before SetCurrentlySelected, then reuse the normal panel entry.
    replace(0x52C65,
            "8bce e8843c0000 c6868100000001 b001 e9e6f9ffff",
            "80781800 7506 91 e8bfad0600 8bce e8783c0000 eb3e")

    # Only the title screen passes eight items to RenderMenu.
    # Keep the pause menu centered with eight buttons and seven gaps.
    replace(0x88957, "660f1f840000000000", "83ff08 0f94c2 909090")
    replace(0x9FCB6, "ba07000000", "ba08000000")
    replace(0x9FD51, "f30f5905 a4795100", "f30f5905 b8795100")

    # Reuse the original button IDs and hit areas.
    # Double the gap after Help on both menus.
    replace(0x88C26,
            "f30f1045cc f30f104dd4 c745fcffffffff f30f1140fc f30f1045d0 f30f1108 "
            "f30f114004 f30f1045c8 f30f114008 f30f5845b0",
            "8b55cc 8950fc f30f104dd4 c745fcffffffff 8b55d0 f30f1108 "
            "895004 f30f1045c8 f30f114008 f30f5845b0 83fe06 7503 0f58c0")
    replace(0xA0035,
            "f30f1045a8 8d4dd4 f30f104dcc f30f1147fc f30f1045d0 f30f110f "
            "f30f114704 f30f1045c8 f30f114708 f30f58459c",
            "8b55a8 8957fc 8d4dd4 f30f104dcc 8b55d0 f30f110f "
            "895704 f30f1045c8 f30f114708 f30f58459c 83fe04 7503 0f58c0")

    # The wings and body share a radial gradient.
    # Narrow the transition while preserving the center and half-opacity radius.
    start = 0x251A1
    original = bytes.fromhex(
        "0f28d8 0f28d0 0f28c8 c74424140000803f c744241000000000 "
        "c744240c00000000 c744240800000000 c74424040000803f c7042400007042"
    )
    # Reuse the zero register to fit both radii in the original space.
    field = (bytes.fromhex("0f28d0 0f28c8 b8") + struct.pack("<f", 98) +
             bytes.fromhex("660f6ed8 31c0 89442410 8944240c 89442408 "
                           "c74424140000803f c74424040000803f c70424") + struct.pack("<f", 77))
    entries.append((start, original, field.ljust(len(original), b"\x90")))
    entries.append((0x116378, struct.pack("<f", 1/1024), struct.pack("<f", 1.5/1024)))

    # Sample the logical font atlas and scale tutorial dimensions by one quarter.
    replace(0xD5EB0, "660f6e4008 0f5bc0 f30f5ec8 660f6e400c 0f5bc0 f30f5ed0",
            "660f6e4340 0f5bc0 f30f5ec8 660f6e4344 0f5bc0 f30f5ed0")
    replace(0x5FCA6, "660f6e600c 660f6e5008 0f5be4 0f5bd2", "0f105008 660f72d2 02 0f5bd2 f30f16e2")
    # Keep the full 256-segment fan in one batch.
    entries.append((0x1167DC, struct.pack("<f", -96), struct.pack("<f", -224)))
    for pos, n in ((0x45F55, 129), (0xC3A70, 129), (0x24630, 130)):
        entries.append((pos, struct.pack("<BI", 0x68, n), struct.pack("<BI", 0x68, n+128)))
    replace(0xD04A8, "00 01 0f 0f 02 03 04", "04 01 0f 0f 02 03 04")
    return entries
