# Arduino sketches

This directory contains legacy application sketches and TRT mode sketches. TRT modes use the shared
Arduino runtime in `../boards/arduino/runtime/` and are named `modes/mode_<ID>_<name>.ino`.

The initial Base Mode is `modes/mode_0000_base.ino`. From the TRT-core repository:

```powershell
trt list-modes arduino
trt build arduino mode_0000_base
trt flash arduino uno
```

### Publishing a reading to the host

A mode keeps reading its inputs in its own `loop()`. To let the host read one of its variables, it
publishes it once from `setup()`:

```cpp
volatile int analog_a0_value = 0;

void setup() {
    pinMode(A0, INPUT);
    trt_runtime_publish_analog(0, &analog_a0_value);  // input 0 = A0
}

void loop() {
    analog_a0_value = analogRead(A0);
}
```

`trt board read <address> A0` (query ANALOG_READ `0x000C`) then answers with the variable's current
value. The runtime only reports it; it never reads the pin itself. `modes/mode_1000_analog_read.ino`
does exactly this.

**Mode names and HWID.** The 4 digits of `mode_<ID>_<name>` are the **decimal** mode ID, and the mode
ID must equal the daughter board's HWID (0..15, 4 ID pins; table in `docs/modes.md`). `trt boards` shows
the HWID as the ID-pin pattern in binary: a board whose pins read `1000` has HWID 8, so its mode is
`mode_0008_<name>` (as STM32 `mode_0008_analog_read`). `mode_1000_analog_read` here has mode ID 1000,
which no HWID can have: it builds and runs, but its status is always MISMATCH.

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
