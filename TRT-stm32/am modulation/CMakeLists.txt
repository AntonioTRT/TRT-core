#############################################################################################################################
# file:  CMakeLists.txt
# brief: Template "CMakeLists.txt" for building of executables and static libraries.
#
# usage: Edit "VARIABLES"-section to suit project requirements.
#        For debug build:
#          cmake -DCMAKE_TOOLCHAIN_FILE=cubeide-gcc.cmake  -S ./ -B Debug -G"Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
#          make -C Debug VERBOSE=1 -j
#        For release build:
#          cmake -DCMAKE_TOOLCHAIN_FILE=cubeide-gcc.cmake  -S ./ -B Release -G"Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
#          make -C Release VERBOSE=1 -j
#############################################################################################################################
cmake_minimum_required(VERSION 3.20)

###################### CONSTANTS ######################################
set (PROJECT_TYPE_EXECUTABLE          "exe")
set (PROJECT_TYPE_STATIC_LIBRARY      "static-lib")
set (MCPU_CORTEX_M0				      "-mcpu=cortex-m0")
set (MCPU_CORTEX_M0PLUS				  "-mcpu=cortex-m0plus")
set (MCPU_CORTEX_M3				      "-mcpu=cortex-m3")
set (MCPU_CORTEX_M4				      "-mcpu=cortex-m4")
set (MCPU_CORTEX_M7				      "-mcpu=cortex-m7")
set (MCPU_CORTEX_M33				  "-mcpu=cortex-m33")
set (MCPU_CORTEX_M55				  "-mcpu=cortex-m55")
set (MCPU_CORTEX_M85				  "-mcpu=cortex-m85")
set (MFPU_FPV4_SP_D16                 "-mfpu=fpv4-sp-d16")
set (MFPU_FPV4                        "-mfpu=vfpv4")
set (MFPU_FPV5_D16                    "-mfpu=fpv5-d16")
set (RUNTIME_LIBRARY_REDUCED_C        "--specs=nano.specs")
set (RUNTIME_LIBRARY_STD_C            "")
set (RUNTIME_LIBRARY_SYSCALLS_MINIMAL "--specs=nosys.specs")
set (RUNTIME_LIBRARY_SYSCALLS_NONE    "")
set (MFLOAT_ABI_SOFTWARE              "-mfloat-abi=soft")
set (MFLOAT_ABI_HARDWARE              "-mfloat-abi=hard")
set (MFLOAT_ABI_MIX                   "-mfloat-abi=softfp")
#######################################################################

###################### VARIABLES ######################################
set (PROJECT_NAME             "trt01")
set (PROJECT_TYPE             "exe")
# Target board (used by `trt build stm32 --board`). Default: the NUCLEO-L073RZ reference, so the CubeIDE
# workflow is unchanged. Only these two boards are supported.
set (TRT_BOARD "nucleo-l073rz" CACHE STRING "Board: nucleo-l073rz | nucleo-l476rg")
if (TRT_BOARD STREQUAL "nucleo-l073rz")
	set (BOARD_MCPU      "-mcpu=Cortex-M0plus")
	set (BOARD_FLOAT_ABI "")
	set (BOARD_STARTUP   "Startup/startup_stm32l073rztx.s")
	set (BOARD_LD        "STM32L073RZTX_FLASH.ld")
elseif (TRT_BOARD STREQUAL "nucleo-l476rg")
	# Cortex-M4F used without its FPU (soft float): TRT does no floating point, and the FPU would need enabling.
	set (BOARD_MCPU      "-mcpu=cortex-m4")
	set (BOARD_FLOAT_ABI "-mfloat-abi=soft")
	set (BOARD_STARTUP   "Startup/startup_stm32l476rgtx.s")
	set (BOARD_LD        "STM32L476RGTX_FLASH.ld")
	set (BOARD_DEFINES   "TRT_BOARD_L476RG")
else()
	message (FATAL_ERROR "Unsupported TRT_BOARD '${TRT_BOARD}' (nucleo-l073rz | nucleo-l476rg)")
endif()

# Relative to the build directory (the linker runs there), so it resolves from CubeIDE's Debug/
# and from the CLI's build/<app>/ alike, and contains no space from "am modulation".
file (RELATIVE_PATH LINKER_SCRIPT "${CMAKE_BINARY_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/${BOARD_LD}")
set (MCPU                     "${BOARD_MCPU}")
set (MFLOAT_ABI               "${BOARD_FLOAT_ABI}")
set (RUNTIME_LIBRARY          "--specs=nano.specs")
set (RUNTIME_LIBRARY_SYSCALLS "--specs=nosys.specs")


# Sources/ is searched recursively: main.c (launcher), mode_launcher.c, and one
# modes/mode_<ID>_<name>.c per mode. Adding a mode needs no edit here.
file (GLOB_RECURSE PROJECT_SOURCES_C CONFIGURE_DEPENDS "Sources/*.c")

# TRT-core is consumed directly from its single source location in the repo
# (../../trt-core, ../../boards/stm32/runtime) -- nothing is copied locally.
set (TRT_CORE_DIR   "${CMAKE_CURRENT_SOURCE_DIR}/../../trt-core")
set (TRT_STM32_DIR  "${CMAKE_CURRENT_SOURCE_DIR}/../../boards/stm32/runtime")

file (GLOB_RECURSE PROJECT_SOURCES_TRT_CORE_CPP CONFIGURE_DEPENDS "${TRT_CORE_DIR}/core/*.cpp")
file (GLOB PROJECT_SOURCES_TRT_MODULES_CPP CONFIGURE_DEPENDS "${TRT_CORE_DIR}/modules/*.cpp")
file (GLOB_RECURSE PROJECT_SOURCES_TRT_TRANSPORTS_CPP CONFIGURE_DEPENDS "${TRT_CORE_DIR}/transports/*.cpp")
file (GLOB PROJECT_SOURCES_TRT_STM32_CPP CONFIGURE_DEPENDS "${TRT_STM32_DIR}/*.cpp")

set (PROJECT_SOURCES
	# Sources/**/*.c is discovered automatically; add new modes under Sources/modes/, no edits needed here.
	${BOARD_STARTUP}
	${PROJECT_SOURCES_C}
	${PROJECT_SOURCES_TRT_CORE_CPP}
	${PROJECT_SOURCES_TRT_MODULES_CPP}
	${PROJECT_SOURCES_TRT_TRANSPORTS_CPP}
	${PROJECT_SOURCES_TRT_STM32_CPP}
	)

set (PROJECT_DEFINES
	# LIST COMPILER DEFINITIONS HERE
	${BOARD_DEFINES}

    )

# Optional mode override, e.g. -DACTIVE_MODE=MODE_0002_ANALOG
# (used by `trt build stm32 <mode>`). When unset, Sources/mode_selector.h decides,
# so the STM32CubeIDE workflow is unchanged.
set (ACTIVE_MODE "" CACHE STRING "Mode override (MODE_<ID>_<NAME>)")
if (ACTIVE_MODE)
	list (APPEND PROJECT_DEFINES "ACTIVE_MODE=${ACTIVE_MODE}")
endif()

set (PROJECT_INCLUDES
	# TRT-core headers use paths relative to trt-core/ (e.g. "core/board/board_context.h",
	# "transports/transport.h"); boards/stm32/runtime holds the STM32-specific glue headers.
	"${TRT_CORE_DIR}"
	"${TRT_STM32_DIR}"
	"${CMAKE_CURRENT_SOURCE_DIR}/Sources"
    )

############ MODIFY ACCORDING TO REQUIREMENTS) ########################

#######################################################################

################## PROJECT SETUP ######################################
project(${PROJECT_NAME})
enable_language(ASM)
enable_language(CXX)

if (${PROJECT_TYPE} MATCHES ${PROJECT_TYPE_EXECUTABLE})
  add_executable(${PROJECT_NAME} ${PROJECT_SOURCES})
  add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${CMAKE_PROJECT_NAME}>)
elseif (${PROJECT_TYPE} MATCHES ${PROJECT_TYPE_STATIC_LIBRARY})
  add_library(${PROJECT_NAME} ${PROJECT_SOURCES})
endif()

add_compile_definitions (${PROJECT_DEFINES})
include_directories (${PROJECT_INCLUDES})

set (CMAKE_EXECUTABLE_SUFFIX ".elf")
set (CMAKE_STATIC_LIBRARY_SUFFIX ".a")
set (CMAKE_C_FLAGS "${MCPU} -std=gnu11 ${MFPU} ${MFLOAT_ABI} ${RUNTIME_LIBRARY} -mthumb -Wall -Werror")
set (CMAKE_CXX_FLAGS "${MCPU} -std=gnu++17 ${MFPU} ${MFLOAT_ABI} ${RUNTIME_LIBRARY} -mthumb -Wall -fno-exceptions -fno-rtti")
set (CMAKE_EXE_LINKER_FLAGS "-T${LINKER_SCRIPT} ${RUNTIME_LIBRARY_SYSCALLS} -Wl,-Map=test.map -Wl,--gc-sections -static -Wl,--start-group -lc -lm -Wl,--end-group")
set (CMAKE_ASM_FLAGS "${CMAKE_C_FLAGS} -x assembler-with-cpp")
