#pragma once

// Platform metadata for the Arduino runtime, read by TRT-CLI (`trt board hwid-pins --platform arduino`).
// Metadata only: the Arduino build has no hand-written profile (tools/upload.py generates the identity
// header, including the board ID and the pin numbers below), so there is nothing to include here.
// The runtime samples these four pins at startup; external pull-downs must define open/GND as zero.
//
// @hwid-pins: D3=D3 D4=D4 D5=D5 D6=D6
