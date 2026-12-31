#!/usr/bin/env python3
"""Enelion PilotBox I2C protocol encoder, decoder, and CRC-8 verifier.

Standalone pure-Python reference tool matching Enelion Bridge 2.5 v3.1.9.

Examples:
    python3 tools/enelion_proto.py vectors
    python3 tools/enelion_proto.py encode --addr 1 --cmd 1105 --payload a00003
    python3 tools/enelion_proto.py decode 0011f6000306000000000000
"""

from __future__ import annotations

import argparse
import struct
import sys

# Exact 256-byte lookup table extracted from Enelion Bridge 2.5 v3.1.9 (modules/i2c/crc.py)
ENELION_CRC8_TABLE: tuple[int, ...] = (
    0x06, 0x5F, 0xF3, 0xF8, 0xE4, 0x69, 0xBA, 0x62, 0xF7, 0xF1, 0x3D, 0x6F, 0xA0, 0x33, 0xC9, 0x51,
    0x78, 0xCE, 0x6D, 0xDD, 0x5D, 0x04, 0xD1, 0x19, 0xBF, 0x01, 0xAE, 0xBC, 0x75, 0xF4, 0x65, 0xDE,
    0xC8, 0x7D, 0xC2, 0x18, 0x4A, 0xB1, 0xE3, 0x88, 0x44, 0x22, 0x9E, 0x64, 0x48, 0x32, 0xBD, 0x8B,
    0xD0, 0xF2, 0x21, 0x3F, 0x29, 0x27, 0xD2, 0xE5, 0x89, 0xEB, 0x6E, 0xD9, 0x8F, 0x76, 0x02, 0x42,
    0x81, 0x7F, 0x12, 0x31, 0xEC, 0xE2, 0x9C, 0x61, 0xB5, 0xAC, 0x54, 0xCC, 0x8E, 0x14, 0x28, 0xA2,
    0x98, 0x4F, 0xAD, 0xF5, 0x2A, 0x9F, 0xD5, 0xEE, 0x49, 0x96, 0xED, 0x8A, 0xC6, 0x71, 0x41, 0xEA,
    0x8D, 0xC3, 0x1B, 0x52, 0x1D, 0x17, 0xAA, 0x13, 0xA4, 0x24, 0xDF, 0x6C, 0xB6, 0x60, 0xDB, 0x1E,
    0xCF, 0xDC, 0xE7, 0xE8, 0x53, 0x58, 0x2F, 0x40, 0x4C, 0x6A, 0x8C, 0x07, 0xB2, 0x3A, 0xFF, 0x3C,
    0xA9, 0x16, 0x83, 0xB3, 0x46, 0xE0, 0x3E, 0xC4, 0x7A, 0x55, 0x92, 0x93, 0x2E, 0x79, 0x66, 0x74,
    0xCD, 0x4D, 0xA3, 0xAB, 0x25, 0xFB, 0xFC, 0x7C, 0xA8, 0x3B, 0x7B, 0x0A, 0x57, 0x05, 0x56, 0x38,
    0x94, 0xD8, 0x73, 0x97, 0x0C, 0x34, 0x85, 0xDA, 0x1A, 0x08, 0x9A, 0x0B, 0x4E, 0xE1, 0x47, 0x63,
    0x59, 0x68, 0xFA, 0x45, 0x5B, 0x9B, 0x77, 0x72, 0x43, 0x70, 0xB4, 0xD6, 0xB9, 0x5A, 0x67, 0xC0,
    0xA7, 0x00, 0x87, 0x0E, 0xF0, 0x4B, 0xCA, 0xC1, 0x37, 0x11, 0x1F, 0xCB, 0xB8, 0x50, 0x6B, 0x03,
    0x82, 0x95, 0xE6, 0x30, 0x35, 0xD7, 0x0D, 0xD3, 0x91, 0x1C, 0x15, 0x2D, 0x36, 0xEF, 0xFE, 0xA1,
    0x23, 0xC5, 0xC7, 0x86, 0x10, 0x84, 0x20, 0xBB, 0x7E, 0x99, 0x0F, 0xAF, 0xB7, 0xFD, 0x5E, 0x2B,
    0xF6, 0xD4, 0x9D, 0xA6, 0x2C, 0xE9, 0x09, 0x90, 0xB0, 0xA5, 0x39, 0x26, 0x80, 0x5C, 0xBE, 0xF9,
)

CMD_NAMES: dict[int, str] = {
    101: "StartSystem",
    102: "ConnectorStart",
    103: "CheckVersion",
    105: "WhoIsTheMaster",
    106: "SoftwareVersion",
    107: "ImTheMaster",
    108: "GetSerialNumber",
    109: "SerialNumber",
    301: "SoftReset",
    302: "HardReset",
    307: "AuthorizationMethod",
    310: "SetLockMode",
    501: "GetStatus",
    502: "StatusNotification",
    503: "LockConnector",
    504: "UnlockConnector",
    505: "SetStateReady",
    507: "SetStateUnavailable",
    508: "SetStateSuspended",
    509: "ResumeCharging",
    510: "GetLockState",
    511: "LockState",
    701: "Authorize",
    702: "UserId",
    703: "StartTransaction",
    704: "StopTransaction",
    705: "RemoteStart",
    706: "RemoteStop",
    708: "ChargerId",
    709: "TriggerStopTransaction",
    904: "MeterValuesRequest",
    906: "Meter.Current.Import",
    907: "Meter.Current.Offered",
    909: "Meter.Energy.Active.Import.Register",
    916: "Meter.Frequency",
    918: "Meter.Power.Active.Import",
    920: "Meter.Power.Offered",
    925: "Meter.Temperature",
    926: "Meter.Voltage",
    1101: "SetPowerLimit",
    1105: "SetCurrentLimit",
    1106: "SetGlobalCurrentLimit",
}

STATES = [
    "Available", "Preparing", "Charging", "SuspendedEV",
    "SuspendedEVSE", "Finishing", "Reserved", "Unavailable", "Faulted",
]
ERRORS = [
    "ConnectorLockFailure", "EVCommunicationError", "GroundFailure", "HighTemperature",
    "InternalError", "LocalListConflict", "NoError", "OtherError",
    "OverCurrentFailure", "OverVoltage", "PowerMeterFailure", "PowerSwitchFailure",
    "ReaderFailure", "ResetFailure", "UnderVoltage", "WeakSignal",
]


def crc8(frame: bytes | bytearray) -> int:
    """Compute Enelion CRC-8 over frame[0..2] + frame[4..end] (skipping byte 3)."""
    c = 0
    for i, b in enumerate(frame):
        if i == 3:
            continue
        c = ENELION_CRC8_TABLE[c ^ b]
    return c


def encode_frame(addr: int, cmd: int, payload: bytes = b"", *, broadcast: bool = False) -> bytes:
    """Encode an Enelion I2C TX frame (4..12 bytes)."""
    if not (0 <= addr <= 255):
        raise ValueError("addr must be 0..255")
    if not (0 <= cmd <= 4095):
        raise ValueError("cmd must be 0..4095")
    if len(payload) > 8:
        raise ValueError("payload max length is 8 bytes")
    buf = bytearray(4 + len(payload))
    buf[0] = (0x10 if broadcast else 0x00) | ((addr >> 4) & 0x0F)
    buf[1] = ((addr & 0x0F) << 4) | ((cmd >> 8) & 0x0F)
    buf[2] = cmd & 0xFF
    buf[4:] = payload
    buf[3] = crc8(buf)
    return bytes(buf)


def decode_frame(raw: bytes) -> dict:
    """Decode an Enelion I2C TX or 12-byte RX frame."""
    if len(raw) < 4:
        raise ValueError("frame must be at least 4 bytes")
    broadcast = bool(raw[0] & 0x10)
    addr = ((raw[0] & 0x0F) << 4) | ((raw[1] & 0xF0) >> 4)
    cmd = ((raw[1] & 0x0F) << 8) | raw[2]
    rx_crc = raw[3]
    calc_crc = crc8(raw)
    d = raw[4:]
    out = {
        "broadcast": broadcast,
        "addr": addr,
        "cmd": cmd,
        "cmd_name": CMD_NAMES.get(cmd, "Unknown"),
        "crc_byte": f"0x{rx_crc:02X}",
        "crc_matches_full_len": (rx_crc == calc_crc),
        "payload_hex": d.hex(" ").upper(),
    }
    if cmd == 502 and len(d) >= 5:
        out["decoded"] = {
            "status": STATES[d[0]] if d[0] < len(STATES) else f"Unknown({d[0]})",
            "error": ERRORS[d[1]] if d[1] < len(ERRORS) else f"Unknown({d[1]})",
        }
    elif cmd == 906 and len(d) >= 6:
        l1, l2, l3 = struct.unpack_from("<HHH", d)
        out["decoded"] = {"L1_A": l1 / 10.0, "L2_A": l2 / 10.0, "L3_A": l3 / 10.0}
    elif cmd == 907 and len(d) >= 2:
        (v,) = struct.unpack_from("<H", d)
        out["decoded"] = {"offered_A": v / 10.0}
    elif cmd == 909 and len(d) >= 6:
        v0, v1, v2 = struct.unpack_from("<HHH", d)
        wh = v0 + (v1 << 16) + (v2 << 32)
        out["decoded"] = {"energy_wh": wh, "energy_kwh": round(wh / 1000.0, 3)}
    elif cmd in (918, 920) and len(d) >= 2:
        (w,) = struct.unpack_from("<H", d)
        out["decoded"] = {"power_W": w}
    elif cmd == 925 and len(d) >= 2:
        (k100,) = struct.unpack_from("<H", d)
        out["decoded"] = {"temp_C": round((k100 - 27315) / 100.0, 2)}
    elif cmd == 926 and len(d) >= 6:
        v1, v2, v3 = struct.unpack_from("<HHH", d)
        out["decoded"] = {"L1_V": v1 / 10.0, "L2_V": v2 / 10.0, "L3_V": v3 / 10.0}
    elif cmd == 1105 and len(d) >= 3:
        da, ph = struct.unpack_from("<HB", d)
        out["decoded"] = {"limit_A": da / 10.0, "phases": ph}
    return out


TEST_VECTORS: list[tuple[str, int, int, bytes, bool, str]] = [
    ("StartSystem (broadcast)", 0, 101, b"", True, "10 00 65 22"),
    ("WhoIsTheMaster (broadcast)", 0, 105, b"", True, "10 00 69 B1"),
    ("GetStatus (Conn 1)", 1, 501, b"", False, "00 11 F5 B7"),
    ("GetStatus (Conn 2)", 2, 501, b"", False, "00 21 F5 3A"),
    ("GetSerialNumber (Conn 1)", 1, 108, b"", False, "00 10 6C 5A"),
    ("CheckVersion (Conn 1)", 1, 103, b"", False, "00 10 67 77"),
    ("AuthorizationMethod(Conn 1, PB)", 1, 307, b"\x00", False, "00 11 33 56 00"),
    ("AuthorizationMethod(Conn 1, COM)", 1, 307, b"\x01", False, "00 11 33 38 01"),
    ("MeterValuesRequest (Conn 1, [16 A0 30])", 1, 904, bytes([0x16, 0xA0, 0x30]), False, "00 13 88 6D 16 A0 30"),
    ("MeterValuesRequest (Conn 2, [16 A0 30])", 2, 904, bytes([0x16, 0xA0, 0x30]), False, "00 23 88 59 16 A0 30"),
    ("SetCurrentLimit (Conn 1, 0.0 A, 3-ph)", 1, 1105, struct.pack("<HB", 0, 3), False, "00 14 51 98 00 00 03"),
    ("SetCurrentLimit (Conn 1, 6.0 A, 3-ph)", 1, 1105, struct.pack("<HB", 60, 3), False, "00 14 51 C5 3C 00 03"),
    ("SetCurrentLimit (Conn 1, 16.0 A, 3-ph)", 1, 1105, struct.pack("<HB", 160, 3), False, "00 14 51 CD A0 00 03"),
    ("SetCurrentLimit (Conn 2, 16.0 A, 3-ph)", 2, 1105, struct.pack("<HB", 160, 3), False, "00 24 51 F4 A0 00 03"),
    ("SetPowerLimit (Conn 1, unlimited, 3-ph)", 1, 1101, struct.pack("<HB", 65535, 3), False, "00 14 4D E1 FF FF 03"),
    ("SetStateSuspended (Conn 1)", 1, 508, b"", False, "00 11 FC 84"),
    ("ResumeCharging (Conn 1)", 1, 509, b"", False, "00 11 FD 10"),
    ("SetStateUnavailable (Conn 1)", 1, 507, b"", False, "00 11 FB C7"),
    ("SetStateReady (Conn 1)", 1, 505, b"", False, "00 11 F9 23"),
]


def main() -> int:
    ap = argparse.ArgumentParser(description="Enelion PilotBox I2C protocol helper")
    sub = ap.add_subparsers(dest="action", required=True)

    sub.add_parser("vectors", help="Verify all documented wire-level test vectors")

    enc = sub.add_parser("encode", help="Encode a TX frame")
    enc.add_argument("--addr", type=int, required=True, help="Connector address (0, 1, 2)")
    enc.add_argument("--cmd", type=int, required=True, help="Command ID (0..4095)")
    enc.add_argument("--payload", default="", help="Hex payload bytes (0..8 bytes)")
    enc.add_argument("--broadcast", action="store_true", help="Set broadcast bit (0x10)")

    dec = sub.add_parser("decode", help="Decode a hex TX or RX frame")
    dec.add_argument("hex_bytes", help="Hex bytes (spaces optional)")

    args = ap.parse_args()
    if args.action == "vectors":
        ok = True
        for name, addr, cmd, payload, bcast, expected in TEST_VECTORS:
            got = encode_frame(addr, cmd, payload, broadcast=bcast).hex(" ").upper()
            mark = "OK" if got == expected else "FAIL"
            if got != expected:
                ok = False
            print(f"[{mark}] {name:42s} -> {got}")
        return 0 if ok else 1

    if args.action == "encode":
        raw = encode_frame(args.addr, args.cmd, bytes.fromhex(args.payload), broadcast=args.broadcast)
        print(raw.hex(" ").upper())
        return 0

    if args.action == "decode":
        import json
        raw = bytes.fromhex(args.hex_bytes)
        print(json.dumps(decode_frame(raw), indent=2))
        return 0

    return 0


if __name__ == "__main__":
    sys.exit(main())
