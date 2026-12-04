# missmetal-downlink

Builds MissMetal downlink payloads: device config (FPort 161) and device mode
(FPort 162).

```sh
uv run missmetal-downlink
```

It asks for the action, then for each value in real units (mg, ms, min) -
press Enter to keep the firmware default shown. Values are checked against the
firmware limits in `Core/Inc/app_settings.h` (the firmware would otherwise
silently replace them with its defaults). Prints the FPort and the payload in
hex and base64 (for the network server queue).

The config is always the full 8 bytes: the firmware ignores a shorter one, so
every field is sent, including the ones you don't change.

The limits and defaults are copied in `CONFIG_FIELDS` (`src/missmetal_downlink/cli.py`):
update both when they change in the firmware.
