"""
@file cli.py
@brief Builds MissMetal downlink payloads: device config (FPort 161 / 0xA1) and
       device mode (FPort 162 / 0xA2).

Interactive: asks for the action, then each value in real units (mg, ms,
min), checked against the firmware limits in Core/Inc/app_settings.h -
out-of-range values would otherwise be silently replaced by the firmware
defaults. Press Enter to keep the default shown.

Run it from tools/missmetal-downlink:
    uv run missmetal-downlink

@copyright Copyright (c) Lynkz Instruments Inc, Amos 2026
"""

import base64
import struct

CONFIG_PORT = 0xA1  # SET_CONFIG_COMMMAND in Core/Src/app_communication.c
MODE_PORT = 0xA2    # SET_DEVICE_MODE_COMMAND

MODES = ["STORAGE", "OPERATION", "RF_TEST", "BEACON", "CALIBRATION"]

# BMA400 hysteresis codes: 0-3 = 0/24/48/96 mg
HYST_MG = [0, 24, 48, 96]

# (name, struct format, unit, min, max, default) - in wire order, mirrors
# struct AppConfig_s and the limits/defaults in Core/Inc/app_settings.h.
# The threshold is in mg (1 LSB = 8 mg on the wire), hysteresis in mg.
# The firmware only accepts the full 8-byte config.
CONFIG_FIELDS = [
    ("motion_thresh",           "B", "mg",  8,  2000,  32),
    ("activity_duration",       "H", "ms",  40, 10000, 100),
    ("sleep_time",              "H", "min", 1,  10080, 5),
    ("schedule_offset",         "H", "min", 0,  1439,  0),
    ("motion_hyst",             "B", "mg",  0,  96,    0),
]


def check(name, unit, lo, hi, value):
    """Returns an error message, or None if the firmware accepts the value."""
    if name.endswith("_hyst"):
        if value not in HYST_MG:
            return f"must be one of {HYST_MG} mg"
        return None
    if not lo <= value <= hi:
        return f"must be {lo}-{hi} {unit}"
    if name.endswith("_thresh") and value % 8:
        return "must be a multiple of 8 mg"
    return None


def to_wire(name, value):
    """Converts a value in real units to its on-the-wire integer."""
    if name.endswith("_hyst"):
        return HYST_MG.index(value)
    if name.endswith("_thresh"):
        return value // 8
    return value


def ask_int(name, unit, lo, hi, default):
    while True:
        answer = input(f"  {name} ({unit}) [{default}]: ").strip()
        if not answer:
            return default
        try:
            value = int(answer)
        except ValueError:
            print("    not a number")
            continue
        error = check(name, unit, lo, hi, value)
        if error:
            print(f"    {error}")
            continue
        if name.endswith("_duration") and unit == "ms" and value % 40:
            print(f"    note: rounded down to {value // 40 * 40} ms by the firmware (25 Hz samples)")
        return value


def ask_choice(prompt, options):
    """Numbered menu; returns the index picked."""
    for i, option in enumerate(options, 1):
        print(f"  {i}) {option}")
    while True:
        answer = input(f"{prompt}: ").strip()
        if answer.isdigit() and 1 <= int(answer) <= len(options):
            return int(answer) - 1
        print(f"    pick 1-{len(options)}")


def print_payload(port, payload):
    print()
    print(f"  FPort:   {port} (0x{port:02X})")
    print(f"  Hex:     {payload.hex().upper()}")
    print(f"  Base64:  {base64.b64encode(payload).decode()}")
    print(f"  Length:  {len(payload)} bytes")


def build_config():
    print("\nDevice config - press Enter to keep the default")
    payload = b""
    for name, fmt, unit, lo, hi, default in CONFIG_FIELDS:
        value = ask_int(name, unit, lo, hi, default)
        payload += struct.pack("<" + fmt, to_wire(name, value))
    print_payload(CONFIG_PORT, payload)


def build_mode():
    print("\nDevice mode")
    mode = ask_choice("Mode", MODES)
    print_payload(MODE_PORT, bytes([mode]))


def main():
    print("MissMetal downlink builder")
    actions = [("Device config (FPort 161)", build_config),
               ("Device mode (FPort 162)", build_mode),
               ("Quit", None)]
    try:
        while True:
            print()
            action = actions[ask_choice("Action", [label for label, _ in actions])][1]
            if action is None:
                return
            action()
    except (KeyboardInterrupt, EOFError):
        print()


if __name__ == "__main__":
    main()
