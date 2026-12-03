#!/usr/bin/env python3

from __future__ import annotations

import argparse
import csv
import importlib.util
import json
import re
import shutil
import subprocess
import sys
from datetime import datetime
from pathlib import Path

# ============================================================
# USER CONFIGURATION
# ============================================================

COM_PORT = "COM4"

PROJECT = "ledringandencoder"

BOARD = "uno"

BOARD_ID = 101

FW_VERSION = "0.1.0"

CAPABILITIES = ["SYSTEM"]

SERIAL_BAUD = 115200

REDIRECT_APPLICATION_SERIAL_TO_SERIAL1 = False

TRT_HAS_STL = 0
TRT_HAS_DYNAMIC_MEMORY = 0
TRT_HAS_MODULES = 0
TRT_MAX_FRAME_SIZE = 64

# ============================================================
# GENERATED VALUES
# ============================================================

BOARD_NAME = PROJECT
BOARD_TYPE = BOARD.upper()
BOARD_REVISION = "UNSPECIFIED"
# Runtime directory under boards/: ESP32 PlatformIO boards ("esp32dev", ...) use boards/esp32/runtime.
BOARD_FAMILY = "esp32" if BOARD.lower().startswith("esp32") else "arduino"

# ============================================================
# PATHS
# ============================================================

ROOT = Path(__file__).resolve().parents[1]

SKETCH = ROOT / "TRT-arduino" / PROJECT / f"{PROJECT}.ino"

BUILD_ROOT = ROOT / ".trt-build" / PROJECT

REGISTRY = ROOT / "build_registry.csv"

PLATFORMIO_WRAPPER = BUILD_ROOT / "platformio_wrapper.py"

# ============================================================
# BUILD ID MANAGEMENT
# ============================================================

def next_build_id() -> int:
    if not REGISTRY.exists():
        return 1

    with REGISTRY.open(
        newline="",
        encoding="utf-8"
    ) as registry_file:

        rows = list(csv.DictReader(registry_file))

    return max(
        (int(row["build_id"]) for row in rows),
        default=0
    ) + 1


# ============================================================
# GIT
# ============================================================

def git_commit() -> str:
    try:
        return subprocess.check_output(
            [
                "git",
                "-C",
                str(ROOT),
                "rev-parse",
                "--short",
                "HEAD",
            ],
            text=True,
            stderr=subprocess.DEVNULL,
        ).strip()

    except Exception:
        return ""


# ============================================================
# METADATA
# ============================================================

def write_metadata(build_id: int) -> None:

    metadata = {
        "build_id": f"{build_id:06d}",
        "board_id": BOARD_ID,
        "board_name": BOARD_NAME,
        "board_type": BOARD_TYPE,
        "board_revision": BOARD_REVISION,
        "firmware_version": FW_VERSION,
        "capabilities": CAPABILITIES,
        "platformio_board": BOARD,
        "active_mode": PROJECT,
    }

    (BUILD_ROOT / "trt-board.json").write_text(
        json.dumps(metadata, indent=2),
        encoding="utf-8",
    )

    profile = f"""
#pragma once

#include <stdint.h>

namespace trt_profile {{

constexpr uint16_t kBoardId = {BOARD_ID};
constexpr uint32_t kBuildId = {build_id};
constexpr uint8_t kFirmwareVersionMajor = {FW_VERSION.split('.')[0]};
constexpr uint8_t kFirmwareVersionMinor = {FW_VERSION.split('.')[1]};
constexpr uint8_t kFirmwareVersionPatch = {FW_VERSION.split('.')[2]};

constexpr unsigned long kSerialBaud =
    {SERIAL_BAUD}UL;

constexpr uint8_t kHwidPins[] = {{3, 4, 5, 6}};

constexpr char kBoardName[] =
    "{BOARD_NAME}";

constexpr char kBoardType[] =
    "{BOARD_TYPE}";

constexpr char kBoardRevision[] =
    "{BOARD_REVISION}";

constexpr char kFirmwareVersion[] =
    "{FW_VERSION}";

constexpr char kActiveMode[] =
    "{PROJECT}";

}}
"""

    (BUILD_ROOT / "src" / "trt_board_profile.h").write_text(
        profile,
        encoding="utf-8",
    )


# ============================================================
# STAGE SOURCES
# ============================================================

def write_platformio_wrapper() -> None:
    wrapper = """try:
    import truststore
except ModuleNotFoundError as error:
    if error.name != "truststore":
        raise
else:
    truststore.inject_into_ssl()

from platformio.__main__ import main

raise SystemExit(main())
"""
    PLATFORMIO_WRAPPER.write_text(
        wrapper,
        encoding="utf-8",
    )


def run_platformio(*arguments: str) -> None:
    command = [
        sys.executable,
        str(PLATFORMIO_WRAPPER),
        *arguments,
    ]
    print("\nExecuting:")
    print(" ".join(command))

    completed = subprocess.run(
        command,
        cwd=BUILD_ROOT,
        capture_output=True,
        text=True,
    )
    if completed.returncode == 0:
        if completed.stdout:
            print(completed.stdout, end="")
        if completed.stderr:
            print(completed.stderr, end="", file=sys.stderr)
        return

    print("\nPlatformIO failed:", file=sys.stderr)
    print(f"Return code: {completed.returncode}", file=sys.stderr)
    print("stdout:", file=sys.stderr)
    print(completed.stdout or "<empty>", end="\n", file=sys.stderr)
    print("stderr:", file=sys.stderr)
    print(completed.stderr or "<empty>", end="\n", file=sys.stderr)
    raise subprocess.CalledProcessError(
        completed.returncode,
        command,
        output=completed.stdout,
        stderr=completed.stderr,
    )


def generate_application_prototypes(source: str) -> str:
    pattern = re.compile(
        r"(?m)^\s*(?:[A-Za-z_]\w*\s+)*[A-Za-z_]\w*\s+([A-Za-z_]\w*)\s*"
        r"\(([^{};]*)\)\s*(?:const\s*)?\{"
    )
    prototypes = []
    for match in pattern.finditer(source):
        name = match.group(1)
        if name in {"setup", "loop"}:
            continue
        signature_start = source.rfind("\n", 0, match.start()) + 1
        signature = source[signature_start:match.end()].rsplit("{", 1)[0].strip()
        if "=" not in signature:
            prototypes.append(f"{signature};")
    return "\n".join(dict.fromkeys(prototypes))


def stage_sources():

    if not SKETCH.exists():
        raise FileNotFoundError(
            f"Sketch not found: {SKETCH}"
        )

    if BUILD_ROOT.exists():
        shutil.rmtree(BUILD_ROOT)

    (BUILD_ROOT / "src" / "application").mkdir(
        parents=True
    )
    write_platformio_wrapper()

    shutil.copy2(
        SKETCH,
        BUILD_ROOT / "src" / "application" / SKETCH.name,
    )

    for source_directory in ("board", "capabilities", "chain", "dispatcher", "errors", "protocol", "services"):
        shutil.copytree(
            ROOT / "trt-core" / "core" / source_directory,
            BUILD_ROOT / "src" / "core" / source_directory,
        )
    shutil.copytree(ROOT / "trt-core" / "transports", BUILD_ROOT / "src" / "transports")
    shutil.copytree(ROOT / "trt-core" / "core" / "config", BUILD_ROOT / "src" / "core" / "config")
    if BOARD_FAMILY == "esp32":
        # ESP32 builds the full (TRT_HAS_STL=1) runtime path: BoardContext also needs
        # the interface headers and ModuleManager. Set TRT_HAS_STL = 1 above.
        shutil.copytree(ROOT / "trt-core" / "interfaces", BUILD_ROOT / "src" / "interfaces")
        shutil.copytree(ROOT / "trt-core" / "modules", BUILD_ROOT / "src" / "modules")
    shutil.copytree(
        ROOT / "boards" / BOARD_FAMILY / "runtime",
        BUILD_ROOT / "src" / "trt_runtime",
    )
    if BOARD_FAMILY == "esp32":
        # The wrapper below uses the shared Arduino-core application-serial sink.
        for name in ("arduino_application_serial.h", "arduino_application_serial.cpp"):
            shutil.copy2(
                ROOT / "boards" / "arduino" / "runtime" / name,
                BUILD_ROOT / "src" / "trt_runtime" / name,
            )

    application_serial = "Serial1" if REDIRECT_APPLICATION_SERIAL_TO_SERIAL1 else "trt_application_serial"
    application_source = SKETCH.read_text(encoding="utf-8")
    application_prototypes = generate_application_prototypes(application_source)

    wrapper = f"""#include "trt_runtime/trt_runtime.h"
#include "trt_runtime/arduino_application_serial.h"

{application_prototypes}

#define Serial {application_serial}
#define setup trt_application_setup
#define loop trt_application_loop

#include "application/{SKETCH.name}"

#undef Serial
#undef setup
#undef loop

extern "C" void setup() __attribute__((used, externally_visible));
extern "C" void loop() __attribute__((used, externally_visible));

extern "C" void setup()
{{
    trt_runtime_setup();
    trt_application_setup();
}}

extern "C" void loop()
{{
    trt_application_loop();
    trt_runtime_poll();
}}
"""

    (BUILD_ROOT / "src" / "main.cpp").write_text(
        wrapper,
        encoding="utf-8",
    )

    project_options = [
        "framework=arduino",
        f"build_flags=-std=gnu++17 -DTRT_HAS_STL={TRT_HAS_STL} -DTRT_HAS_DYNAMIC_MEMORY={TRT_HAS_DYNAMIC_MEMORY} -DTRT_HAS_MODULES={TRT_HAS_MODULES} -DTRT_MAX_FRAME_SIZE={TRT_MAX_FRAME_SIZE}",
        "build_unflags=-flto",
        f"lib_extra_dirs={ROOT / 'TRT-arduino' / 'libraries'}",
    ]
    if COM_PORT:
        project_options.extend((f"upload_port={COM_PORT}", f"monitor_port={COM_PORT}"))

    run_platformio(
        "project",
        "init",
        "--board",
        BOARD,
        *[argument for option in project_options for argument in ("--project-option", option)],
    )


# ============================================================
# CSV REGISTRY
# ============================================================

def record_success(
    build_id: int,
    commit: str,
):

    exists = REGISTRY.exists()

    now = datetime.now()

    with REGISTRY.open(
        "a",
        newline="",
        encoding="utf-8",
    ) as registry_file:

        fields = [
            "build_id",
            "date",
            "time",
            "project",
            "board_id",
            "board_name",
            "board_type",
            "board_revision",
            "fw_version",
            "git_commit",
            "result",
        ]

        writer = csv.DictWriter(
            registry_file,
            fieldnames=fields,
        )

        if not exists:
            writer.writeheader()

        writer.writerow(
            {
                "build_id": f"{build_id:06d}",
                "date": now.date().isoformat(),
                "time": now.strftime("%H:%M:%S"),
                "project": PROJECT,
                "board_id": f"{BOARD_ID:03d}",
                "board_name": BOARD_NAME,
                "board_type": BOARD_TYPE,
                "board_revision": BOARD_REVISION,
                "fw_version": FW_VERSION,
                "git_commit": commit,
                "result": "SUCCESS",
            }
        )


# ============================================================
# MAIN
# ============================================================

def configure_arguments() -> tuple[bool, bool]:
    global BOARD, BOARD_FAMILY, BOARD_NAME, BOARD_TYPE, BUILD_ROOT, COM_PORT, PLATFORMIO_WRAPPER, PROJECT, SKETCH
    global TRT_HAS_DYNAMIC_MEMORY, TRT_HAS_MODULES, TRT_HAS_STL, TRT_MAX_FRAME_SIZE

    parser = argparse.ArgumentParser(description="Build or upload a TRT Arduino sketch.")
    parser.add_argument("--mode", help="Build a TRT mode from TRT-arduino/modes")
    parser.add_argument("--board", help="PlatformIO board ID (default: uno)")
    parser.add_argument("--port", help="Serial upload port")
    parser.add_argument("--build-only", action="store_true", help="Build without uploading")
    parser.add_argument("--upload-existing", action="store_true", help="Upload a previously built mode project")
    arguments = parser.parse_args()

    if arguments.mode is None:
        if arguments.board or arguments.port or arguments.build_only or arguments.upload_existing:
            parser.error("--board, --port, --build-only, and --upload-existing require --mode")
        return False, False
    if arguments.build_only and arguments.upload_existing:
        parser.error("--build-only and --upload-existing cannot be combined")
    if not re.fullmatch(r"mode_\d{4}_[a-z0-9_]+", arguments.mode):
        parser.error(f"Invalid mode name: {arguments.mode}")

    PROJECT = arguments.mode
    BOARD = arguments.board or "uno"
    BOARD_FAMILY = "esp32" if BOARD.lower().startswith("esp32") else "arduino"
    if BOARD_FAMILY == "esp32":
        TRT_HAS_STL = 1
        TRT_HAS_DYNAMIC_MEMORY = 1
        TRT_HAS_MODULES = 1
        TRT_MAX_FRAME_SIZE = 256
    BOARD_NAME = PROJECT
    BOARD_TYPE = BOARD.upper()
    COM_PORT = arguments.port
    SKETCH = ROOT / "TRT-arduino" / "modes" / f"{PROJECT}.ino"
    BUILD_ROOT = ROOT / ".trt-build" / PROJECT
    PLATFORMIO_WRAPPER = BUILD_ROOT / "platformio_wrapper.py"
    if not SKETCH.is_file():
        parser.error(f"Arduino mode sketch not found: {SKETCH}")
    if arguments.upload_existing and not (BUILD_ROOT / "platformio.ini").is_file():
        parser.error(f"No staged build found for {PROJECT}; run 'trt build arduino {PROJECT}' first")
    return arguments.build_only, arguments.upload_existing


def main():
    build_only, upload_existing = configure_arguments()

    if importlib.util.find_spec("platformio") is None:
        print(
            "PlatformIO Core is not installed for this Python interpreter.\n"
            f"Install it with: {sys.executable} -m pip install platformio",
            file=sys.stderr,
        )
        return 1

    build_id = next_build_id()

    commit = git_commit()

    try:
        if upload_existing:
            metadata = json.loads((BUILD_ROOT / "trt-board.json").read_text(encoding="utf-8"))
            if metadata.get("active_mode") != PROJECT or metadata.get("platformio_board") != BOARD:
                raise ValueError(
                    f"The staged project is not {PROJECT} for PlatformIO board {BOARD}; rebuild it first"
                )
            build_id = int(metadata["build_id"])
            if build_id != next_build_id():
                raise ValueError(f"Staged build ID {build_id:06d} is stale; rebuild {PROJECT} before uploading")
            upload_arguments = ["run", "-t", "upload"]
            if COM_PORT:
                upload_arguments.extend(("--upload-port", COM_PORT))
            run_platformio(*upload_arguments)
        else:
            stage_sources()
            write_metadata(build_id)
            if build_only:
                run_platformio("run")
            else:
                run_platformio("run", "-t", "upload")

    except Exception as error:

        print(
            f"\nTRT build/upload failed:\n{error}"
        )

        print(
            f"\nBuild ID {build_id:06d} NOT consumed."
        )

        return 1

    if not build_only:
        record_success(build_id, commit)

    print("\n-----------------------------------")
    print("TRT Build Information")
    print("-----------------------------------")
    print(f"Project        : {PROJECT}")
    print(f"Build ID       : {build_id:06d}")
    print(f"Board ID       : {BOARD_ID:03d}")
    print(f"Board Type     : {BOARD_TYPE}")
    print(f"Version        : {FW_VERSION}")
    print(f"Port           : {COM_PORT or 'auto-detect'}")
    print(f"Build Result   : {'NOT REQUESTED' if upload_existing else 'SUCCESS'}")
    print(f"Upload Result  : {'NOT REQUESTED' if build_only else 'SUCCESS'}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())