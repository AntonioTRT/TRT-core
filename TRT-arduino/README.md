# Arduino sketches

This directory contains legacy application sketches and TRT mode sketches. TRT modes use the shared
Arduino runtime in `../boards/arduino/runtime/` and are named `modes/mode_<ID>_<name>.ino`.

The initial Base Mode is `modes/mode_0000_base.ino`. From the TRT-core repository:

```powershell
trt list-modes arduino
trt build arduino mode_0000_base
trt flash arduino uno
```

Legacy application sketches remain in their existing project directories and can still be uploaded
with `python tools/upload.py` after configuring its constants. Arduino mode updates through
`trt board update` and non-Base peripheral modes are not implemented yet.

## Discovery diagnostics

Serial discovery uses normal system queries rather than a dedicated DISCOVER command. Set
`TRT_PROTOCOL_DEBUG=1` before running `trt discover` to log transmitted frames, received frames,
and the host's accept/reject reason.

Firmware-side packet logs are available by compiling with `TRT_ARDUINO_PROTOCOL_DEBUG`. They are
printed on the same USB serial connection as TRT frames, so enable this only for diagnostics; the
host scanner skips the text while searching for frame sync bytes.
