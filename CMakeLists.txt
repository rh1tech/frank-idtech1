cmake_minimum_required(VERSION 3.19)

# Game selection: doom, heretic, hexen, strife
set(GAME "heretic" CACHE STRING "Game to build: doom, heretic, hexen, strife")

# Validate game selection
if(NOT GAME MATCHES "^(doom|heretic|hexen|strife)$")
    message(FATAL_ERROR "Invalid GAME: ${GAME}. Must be doom, heretic, hexen, or strife")
endif()

string(TOUPPER ${GAME} GAME_UPPER)
message(STATUS "Game: ${GAME}")

# The board: every frank-sdk board with a picture (frank-sdk/boards/*.yaml).
# Not C2 (experimental), SL (no video), nor the run-time targets GA/GB/XT.
set(IDTECH_BOARDS M1 M2 NA NB FZ FN Z0 OP TW AF OL PB)
set(FRANK_BOARD "M2" CACHE STRING "Board: ${IDTECH_BOARDS}")
string(TOUPPER "${FRANK_BOARD}" FRANK_BOARD)
if(FRANK_BOARD STREQUAL "NX")   # FRANK Next rev A, before rev B came
    set(FRANK_BOARD NA CACHE STRING "Board: ${IDTECH_BOARDS}" FORCE)
elseif(FRANK_BOARD STREQUAL "PC")   # Olimex PICO-PC, OP in frank-sdk since the PGA boards came
    set(FRANK_BOARD OP CACHE STRING "Board: ${IDTECH_BOARDS}" FORCE)
elseif(FRANK_BOARD STREQUAL "PG")   # FRANK PGA rev B's first name
    set(FRANK_BOARD PB CACHE STRING "Board: ${IDTECH_BOARDS}" FORCE)
endif()
if(NOT FRANK_BOARD IN_LIST IDTECH_BOARDS)
    message(FATAL_ERROR "frank-idtech1: FRANK_BOARD must be one of ${IDTECH_BOARDS}")
endif()

# frank-sdk: the submodule, or a checkout next to it while both change
set(FRANK_SDK_PATH "${CMAKE_CURRENT_LIST_DIR}/frank-sdk" CACHE PATH "frank-sdk checkout")

# The USB ports. Where the native port is the only USB host (M1, M2, OP, PB,
# NA, NB, TW) it stays the keyboard/mouse/gamepad host, as before the SDK: no console
# on M1/M2/PC/PG (their UART0 pins are a PS/2 port), the UART on NA/NB (GPIO45/46)
# and TW (UART1, its CH340C). A bench build takes -DFRANK_CONSOLE=usb (the
# native port is then the console, PS/2 the keyboard). Z0, FN, FZ, AF keep the
# SDK's choice: the console on the native port, the host on PIO-USB.
if(NOT DEFINED FRANK_CONSOLE)
    if(FRANK_BOARD MATCHES "^(M1|M2|OP|PB)$")
        set(FRANK_CONSOLE none CACHE STRING "Console: usb, uart or none")
    elseif(FRANK_BOARD MATCHES "^(NA|NB|TW|OL)$")
        set(FRANK_CONSOLE uart CACHE STRING "Console: usb, uart or none")
    endif()
endif()
if(NOT DEFINED FRANK_USB_HOST AND FRANK_BOARD MATCHES "^(M1|M2|OP|PB|NA|NB|TW|OL)$")
    if(FRANK_CONSOLE STREQUAL "usb")
        set(FRANK_USB_HOST none CACHE STRING "USB host: native, pio or none")
    else()
        set(FRANK_USB_HOST native CACHE STRING "USB host: native, pio or none")
    endif()
endif()

include(${FRANK_SDK_PATH}/cmake/board.cmake)

# The video output (frank-sdk FRANK_VIDEO_OUT): HDMI everywhere, VGA on M1, M2
# and OP, composite on M2, the one-pin composite (cvbs) on PB. VGA has two back-ends (FRANK_VGA_BACKEND): hstx,
# DispHSTX's time-dithered colour (the ladder on GPIO12-19: M2, OP), and pio,
# the Murmulator's (any pins: M1's GPIO6-13 too)
set(FRANK_VIDEO_OUT "hdmi" CACHE STRING "Video output: hdmi, vga, composite or cvbs")
if(FRANK_VIDEO_OUT STREQUAL "vga" AND NOT FRANK_BOARD MATCHES "^(M1|M2|OP|PB)$")
    message(FATAL_ERROR "frank-idtech1: VGA is on M1, M2, OP and PB")
endif()
if(FRANK_VIDEO_OUT STREQUAL "cvbs" AND NOT FRANK_BOARD STREQUAL "PB")
    message(FATAL_ERROR "frank-idtech1: the one-pin composite (cvbs) is on PB")
endif()
if(FRANK_VIDEO_OUT STREQUAL "composite" AND NOT FRANK_BOARD STREQUAL "M2")
    message(FATAL_ERROR "frank-idtech1: composite is on M2")
endif()

# Clocks, as frank-nes and frank-genesis: the image starts at the safe
# clocks, 252 / 66 / 66 MHz (CPU / PSRAM / flash); the settings' clocks
# (504 / 126 / 126 by default, src/fui_cfg.c) are put to work at the start,
# and a start that hangs with them, or whose PSRAM fails a test, comes back
# at the safe ones. Composite runs at 504 only (frank-sdk
# docs/gotchas/composite-504-only.md): its clock cannot change; nor can
# the one-pin composite's, a multiple of its sample rate (frank-sdk
# drivers/video/cvbs): 501 by default.
if(FRANK_VIDEO_OUT STREQUAL "composite")
    set(CPU_SPEED 504)
    set(IDTECH_CPU_FIXED 1)
elseif(FRANK_VIDEO_OUT STREQUAL "cvbs")
    # 315 exact; 444 and 501 within 1.1 kHz on the subcarrier (frank-sdk cvbs.c)
    set(IDTECH_CVBS_MHZ 501 CACHE STRING "The one-pin composite's clock: 315, 444 or 501")
    set(CPU_SPEED ${IDTECH_CVBS_MHZ})
    set(FRANK_CPU_MHZ ${CPU_SPEED})   # frank-sdk's, which takes 315 unless told
    set(IDTECH_CPU_FIXED 1)
else()
    set(CPU_SPEED 252)
    set(IDTECH_CPU_FIXED 0)
endif()
# a bench build at another clock (a multiple of 126 MHz)
set(IDTECH_CPU_MHZ "" CACHE STRING "Bench: this clock instead of the safe one")
if(IDTECH_CPU_MHZ)
    set(CPU_SPEED ${IDTECH_CPU_MHZ})
endif()
if(CPU_SPEED GREATER_EQUAL 500)   # 504, and the one-pin composite's 501
    set(CPU_VOLTAGE "VREG_VOLTAGE_1_65")
elseif(CPU_SPEED GREATER_EQUAL 378)
    set(CPU_VOLTAGE "VREG_VOLTAGE_1_50")
elseif(CPU_SPEED GREATER 252)
    set(CPU_VOLTAGE "VREG_VOLTAGE_1_30")
else()
    set(CPU_VOLTAGE "VREG_VOLTAGE_1_10")
endif()
message(STATUS "frank-idtech1: ${FRANK_BOARD}, ${FRANK_VIDEO_OUT}, ${CPU_SPEED} MHz")

# Inject version.txt as a compile-time string.
file(READ "${CMAKE_CURRENT_LIST_DIR}/version.txt" FRANK_VERSION_RAW)
string(STRIP "${FRANK_VERSION_RAW}" FRANK_VERSION_RAW)
# "1 1" is 1.01
string(REGEX REPLACE "[ \t]+" ";" FRANK_VERSION_LIST "${FRANK_VERSION_RAW}")
list(GET FRANK_VERSION_LIST 0 FRANK_VERSION_MAJOR)
list(GET FRANK_VERSION_LIST 1 FRANK_VERSION_MINOR)
math(EXPR FRANK_VERSION_MINOR "${FRANK_VERSION_MINOR}")
if(FRANK_VERSION_MINOR LESS 10)
    set(FRANK_VERSION_MINOR "0${FRANK_VERSION_MINOR}")
endif()
set(FRANK_VERSION "${FRANK_VERSION_MAJOR}.${FRANK_VERSION_MINOR}")

include(${FRANK_SDK_PATH}/pico_sdk_import.cmake)

project(frank-idtech1 C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_subdirectory(${FRANK_SDK_PATH} frank-sdk)

# =============================================================================
# Multi-game build: all engines in one binary with symbol namespacing
# =============================================================================

# Common shared sources
file(GLOB COMMON_SOURCES src/common/*.c)

# Exclude files not needed on this platform
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*doomgeneric_.*\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_main\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*d_dedicated\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*z_native\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*w_file_stdc\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*w_file_win32\\.c$")
# Exclude sound/music modules replaced by pico versions
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_sdl.*\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_allegro.*\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_pcsound\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_musicpack\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_oplmusic\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_winmusic\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_flmusic\\.c$")
# i_cdmus.c is needed by Hexen (CD music stubs)
# list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_cdmus\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_scale\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_videohr\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_joystick\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_input_stubs\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*i_system\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*midifile\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*m_misc\\.c$")
# Exclude network files not used on embedded (saves ~30K SRAM)
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*net_dedicated\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*net_server\\.c$")
list(FILTER COMMON_SOURCES EXCLUDE REGEX ".*net_client\\.c$")

# Shared compile definitions for all game targets
set(SHARED_GAME_DEFS
    CMAP256
    DOOMGENERIC_RESX=320
    DOOMGENERIC_RESY=240
    FEATURE_SOUND
    USE_PICO_SOUND
    USE_OPL_MUSIC=1
    USE_EMU8950_OPL=1
    NUM_SOUND_CHANNELS=16
    NO_USE_LIBSAMPLERATE
    NO_USE_TIMIDITY
    NO_USE_GUS
    NO_USE_MUSIC_PACKS
    USE_DIRECT_MIDI_LUMP=0
    EMU8950_NO_WAVE_TABLE_MAP=1
    EMU8950_NO_TLL=1
    EMU8950_NO_FLOAT=1
    EMU8950_NO_TIMER=1
    EMU8950_NO_TEST_FLAG=1
    EMU8950_SIMPLER_NOISE=1
    EMU8950_SHORT_NOISE_UPDATE_CHECK=1
    EMU8950_LINEAR_SKIP=1
    EMU8950_LINEAR_END_OF_NOTE_OPTIMIZATION=1
    EMU8950_NO_PERCUSSION_MODE=1
    EMU8950_LINEAR=1
    EMU8950_ASM=0
    EMU8950_SLOT_RENDER=1
    EMU8950_NO_RATECONV=1
    PICO_ON_DEVICE=1
    PICO_MALLOC_PANIC=0
    PICO_CORE1_STACK_SIZE=0
    FRANK_VERSION="${FRANK_VERSION}"
)

# Game-specific sources (each game compiled with symbol prefix)
file(GLOB DOOM_GAME_SOURCES src/doom/*.c)
file(GLOB HERETIC_GAME_SOURCES src/heretic/*.c)
file(GLOB HEXEN_GAME_SOURCES src/hexen/*.c)
file(GLOB STRIFE_GAME_SOURCES src/strife/*.c)

# Shared game include/compile setup (avoids linking pico_stdlib into OBJECT libs)
set(GAME_INCLUDE_DIRS
    src src/common src/pico src/opl drivers
    ${FRANK_SDK_PATH}/drivers/storage/fatfs
    $<TARGET_PROPERTY:pico_stdlib,INTERFACE_INCLUDE_DIRECTORIES>
)

# Doom object library (namespaced with DOOM_ prefix)
add_library(doom_game OBJECT ${DOOM_GAME_SOURCES})
target_include_directories(doom_game PRIVATE src/doom ${GAME_INCLUDE_DIRS})
target_compile_options(doom_game PRIVATE -Ofast -fdata-sections -ffunction-sections -include ${CMAKE_SOURCE_DIR}/src/doom/doom_prefix.h)
target_compile_definitions(doom_game PRIVATE GAME_DOOM=1 DOOM=1 ${SHARED_GAME_DEFS}
    $<TARGET_PROPERTY:pico_stdlib,INTERFACE_COMPILE_DEFINITIONS>)

# Heretic object library (namespaced with HERETIC_ prefix)
add_library(heretic_game OBJECT ${HERETIC_GAME_SOURCES})
target_include_directories(heretic_game PRIVATE src/heretic ${GAME_INCLUDE_DIRS})
target_compile_options(heretic_game PRIVATE -Ofast -fdata-sections -ffunction-sections -include ${CMAKE_SOURCE_DIR}/src/heretic/heretic_prefix.h)
target_compile_definitions(heretic_game PRIVATE GAME_HERETIC=1 HERETIC=1 ${SHARED_GAME_DEFS}
    $<TARGET_PROPERTY:pico_stdlib,INTERFACE_COMPILE_DEFINITIONS>)

# Hexen object library (namespaced with HEXEN_ prefix)
add_library(hexen_game OBJECT ${HEXEN_GAME_SOURCES})
target_include_directories(hexen_game PRIVATE src/hexen ${GAME_INCLUDE_DIRS})
target_compile_options(hexen_game PRIVATE -Ofast -fdata-sections -ffunction-sections -include ${CMAKE_SOURCE_DIR}/src/hexen/hexen_prefix.h)
target_compile_definitions(hexen_game PRIVATE GAME_HEXEN=1 HEXEN=1 ${SHARED_GAME_DEFS}
    $<TARGET_PROPERTY:pico_stdlib,INTERFACE_COMPILE_DEFINITIONS>)

# Strife object library (namespaced with STRIFE_ prefix)
add_library(strife_game OBJECT ${STRIFE_GAME_SOURCES})
target_include_directories(strife_game PRIVATE src/strife ${GAME_INCLUDE_DIRS})
target_compile_options(strife_game PRIVATE -Ofast -fdata-sections -ffunction-sections -include ${CMAKE_SOURCE_DIR}/src/strife/strife_prefix.h)
target_compile_definitions(strife_game PRIVATE GAME_STRIFE=1 STRIFE=1 ${SHARED_GAME_DEFS}
    $<TARGET_PROPERTY:pico_stdlib,INTERFACE_COMPILE_DEFINITIONS>)

# Pico platform + OPL sources
set(PICO_SOURCES
    src/pico/i_picosound.c
    src/pico/i_oplmusic.c
    src/midifile.c
    src/opl/emu8950.c
    src/opl/emuadpcm.c
    src/opl/opl_api.c
    src/opl/opl_pico.c
    src/opl/slot_render.cpp
)

add_executable(frank-idtech1
    src/main.c
    src/doomgeneric_rp2350.c
    src/fui_video.c
    src/fui_gfx.c
    src/fui_cfg.c
    src/font6x8.c
    src/idt_mem.c
    src/idt_wads.c
    src/idt_ui.c
    src/ui_hal_pico.c
    src/ui/gfx.c
    src/ui/palette.c
    src/ui/fonts.c
    src/ui/pixfont.c
    src/ui/theme.c
    src/ui/ui_core.c
    src/ui/doomlogo.c
    src/ui/browser_view.c
    src/ui/browser.c
    src/ui/settings_ui.c
    src/ui/ingame.c
    src/ui/welcome.c
    drivers/hid_doomkeys.c
    drivers/video_hdmi.c
    drivers/psram_allocator.c
    src/doomgeneric_fatfs/w_file_fatfs.c
    src/doomgeneric_fatfs/m_misc_fatfs.c
    src/doomgeneric_fatfs/stdio_fatfs.c
    ${COMMON_SOURCES}
    ${PICO_SOURCES}
    $<TARGET_OBJECTS:doom_game>
    $<TARGET_OBJECTS:heretic_game>
    $<TARGET_OBJECTS:hexen_game>
    $<TARGET_OBJECTS:strife_game>
)

target_include_directories(frank-idtech1 PRIVATE
    src
    src/ui
    src/ui/fonts
    src/common
    src/pico
    src/opl
    drivers
)

target_compile_options(frank-idtech1 PRIVATE -Ofast)
# the line IRQ's and the prefetcher's loops must not become calls to memcpy in flash
set_source_files_properties(drivers/video_hdmi.c PROPERTIES COMPILE_OPTIONS "-fno-tree-loop-distribute-patterns")

# AF, FZ, FN (PIO-USB host and the USB console together, AF's SDIO) take
# half: 41 ms; AF has no SRAM for the CRT look's tables either
if(FRANK_BOARD MATCHES "^(AF|FZ|FN)$")
    set(IDTECH_AUDIO_RING 2048)
else()
    set(IDTECH_AUDIO_RING 4096)
endif()
if(FRANK_BOARD STREQUAL "AF")
    set(IDTECH_CRT 0)
else()
    set(IDTECH_CRT 1)
endif()
# murm (plain DVI over PIO) has no 640x480 mode, which the menus are: the
# HDMI image is plain DVI already while the sound is not on HDMI
if(FRANK_HDMI_BACKEND STREQUAL "murm")
    message(FATAL_ERROR "frank-idtech1: no murm images: its DVI has no 640x480 for the menus (the HDMI image is DVI unless the sound is on HDMI)")
endif()

target_compile_definitions(frank-idtech1 PRIVATE
    ${SHARED_GAME_DEFS}
    PICO_MALLOC_PANIC=0
    FRANK_CPU_MHZ=${CPU_SPEED}
    FRANK_VREG=${CPU_VOLTAGE}
    FRANK_PSRAM_MHZ=66
    FRANK_FLASH_MHZ=66
    IDTECH_CPU_FIXED=${IDTECH_CPU_FIXED}
    # sound rings for a game loop that mixes once a frame: 82 ms at 49.7 kHz
    # (I2S, PWM), 93 ms at 44.1 kHz (HDMI)
    FRANK_AUDIO_RING=${IDTECH_AUDIO_RING}
    FRANK_HDMI_AUDIO_RING=${IDTECH_AUDIO_RING}
    # core 1 runs the video interrupt and the row prefetcher only (4 KB before
    # the SDK); frank_core1_stack_used() ("~C core1~") shows what it takes:
    # 276 bytes on HSTX HDMI after the menus, three games and the CRT look
    FRANK_CORE1_STACK=3072
    # the menus are 640x480 (their screen is the game block, src/idt_mem.c);
    # the CRT look on HSTX HDMI (frank-sdk, 7 KB of tables); the console's
    # lines at 128
    FRANK_VIDEO_CRT=${IDTECH_CRT}
    FRANK_CONSOLE_LINE=128
)

target_link_options(frank-idtech1 PRIVATE -Wl,-Map=frank-idtech1.map -Wl,--gc-sections)

target_link_libraries(frank-idtech1
    pico_stdlib
    pico_multicore
    hardware_clocks
    hardware_dma
    hardware_pio
    hardware_irq
    hardware_interp
    hardware_exception
    hardware_flash
    frank_video
    frank_audio
    frank_storage
    frank_input
)

# Wrap stdio and memory allocation (redirect to PSRAM/FatFS)
target_link_options(frank-idtech1 PRIVATE
    -Wl,--wrap=fopen
    -Wl,--wrap=fclose
    -Wl,--wrap=fread
    -Wl,--wrap=fgetc
    -Wl,--wrap=fwrite
    -Wl,--wrap=fprintf
    -Wl,--wrap=fscanf
    -Wl,--wrap=fseek
    -Wl,--wrap=ftell
    -Wl,--wrap=remove
    -Wl,--wrap=rename
)

# frank-sdk: the platform, the console, <board>_idtech1_<output>.uf2
# (vga: DispHSTX over HSTX; vgapio: the PIO back-end; dvi: HDMI through murm)
set(IDTECH_OUT_NAME ${FRANK_VIDEO_OUT})
if(FRANK_VIDEO_OUT STREQUAL "vga" AND FRANK_VGA_BACKEND STREQUAL "pio")
    set(IDTECH_OUT_NAME vgapio)
elseif(FRANK_VIDEO_OUT STREQUAL "hdmi" AND FRANK_HDMI_BACKEND STREQUAL "murm")
    set(IDTECH_OUT_NAME dvi)
endif()
frank_firmware(frank-idtech1 NAME idtech1_${IDTECH_OUT_NAME})
# an 8 KB main stack (as before the SDK: the SRAM is the games'), and the four
# engines' .bss in one region: only one runs
frank_linker_script(frank-idtech1 STACK_KB 8 BSS_OVERLAY doom_game heretic_game hexen_game strife_game)

# The game block (src/idt_mem.c): the four engines' .bss overlay, then
# their code and data in RAM at the start of .data, so that one stretch of
# SRAM (about 385 KB) is the engines' alone. The menus' 640x480 screen lives
# there while they are shown: before a game, the block is loaded again from
# the flash when the WAD is chosen; over a game, it is put aside in PSRAM.
# At the start of .data, not its end: the linker's long-branch veneers go at
# the end, and the SDK's interrupts call through them.
set(_ld_file ${CMAKE_CURRENT_BINARY_DIR}/frank-idtech1_memmap_frank.ld)
file(READ ${_ld_file} _ld)
set(_eng "*doom_game.dir* *heretic_game.dir* *hexen_game.dir* *strife_game.dir*")
macro(_ld_replace _from _to)
    string(FIND "${_ld}" "${_from}" _at)
    if(_at LESS 0)
        message(FATAL_ERROR "frank-idtech1: the game block: the SDK's linker script no longer has: ${_from}")
    endif()
    string(REPLACE "${_from}" "${_to}" _ld "${_ld}")
endmacro()
_ld_replace("        *(.time_critical*)\n" "        *(EXCLUDE_FILE(${_eng}) .time_critical*)\n")
_ld_replace("        *(.text*)\n        . = ALIGN(4);\n        *(.rodata*)\n"
            "        *(EXCLUDE_FILE(${_eng}) .text*)\n        . = ALIGN(4);\n        *(EXCLUDE_FILE(${_eng}) .rodata*)\n")
_ld_replace("        *(.data*)\n        *(.sdata*)\n"
            "        *(EXCLUDE_FILE(${_eng}) .data*)\n        *(EXCLUDE_FILE(${_eng}) .sdata*)\n")
# the overlay out of its place after .bss
string(FIND "${_ld}" "    /* frank-sdk BSS_OVERLAY" _ov_at)
if(_ov_at LESS 0)
    message(FATAL_ERROR "frank-idtech1: the game block: no BSS_OVERLAY in the SDK's linker script")
endif()
string(SUBSTRING "${_ld}" ${_ov_at} -1 _ov)
string(FIND "${_ov}" "\n    } > RAM\n" _ov_end)
math(EXPR _ov_end "${_ov_end} + 13")
string(SUBSTRING "${_ov}" 0 ${_ov_end} _ov)
string(REPLACE "${_ov}" "" _ld "${_ld}")
# ... to right before .data, whose first input sections are the engines'
_ld_replace("    .data : {\n        __data_start__ = .;\n"
            "    . = ALIGN(8);
    __idt_game_start__ = .;
${_ov}    . = ALIGN(8);   /* .data's alignment: the overlay ends where its largest engine's .bss does (GCC 12: Hexen's, 4 short) */
    __idt_game_bss_end__ = .;

    .data : {
        __data_start__ = .;
        /* frank-idtech1: the engines' code and data, first */
        __idt_game_data__ = .;
        *doom_game.dir*(.time_critical* .text* .rodata* .data* .sdata*)
        *heretic_game.dir*(.time_critical* .text* .rodata* .data* .sdata*)
        *hexen_game.dir*(.time_critical* .text* .rodata* .data* .sdata*)
        *strife_game.dir*(.time_critical* .text* .rodata* .data* .sdata*)
        . = ALIGN(8);
        __idt_game_end__ = .;
")
_ld_replace("    } > RAM AT> FLASH\n\n    .tdata : {\n"
            "    } > RAM AT> FLASH
    __idt_game_load__ = LOADADDR(.data);
    ASSERT(__idt_game_data__ == __idt_game_bss_end__, \"frank-idtech1: the game block is not one stretch\")
    ASSERT(__idt_game_end__ - __idt_game_start__ >= 640 * 480 + 28 * 1024, \"frank-idtech1: the game block is smaller than the menus' screen\")

    .tdata : {\n")
file(WRITE ${_ld_file} "${_ld}")
# the bench console's characters are keys (console_poll); ~BOOT~ ~RST~ ~C~ are the SDK's
frank_console_wrap_getchar(frank-idtech1)
