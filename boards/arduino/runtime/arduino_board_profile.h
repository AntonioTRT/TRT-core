#pragma once

// Platform metadata for the Arduino runtime, read by TRT-CLI (`trt board hwid-pins --platform arduino`).
// Metadata only: the Arduino build has no hand-written profile (tools/upload.py generates the identity
// header, including the board ID), so there is nothing to include here. Keep the tags accurate.
// HWID is not read by the Arduino firmware yet; these are the planned ID pins (bit 0 first).
//
// @hwid-pins: D3=D3 D4=D4 D5=D5 D6=D6
