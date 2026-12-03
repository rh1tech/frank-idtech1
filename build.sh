#!/bin/bash
# build.sh [BOARD] [cmake options...]: one image into ./build
#   BOARD: M1 M2 NA NB FZ FN Z0 PC TW AF OL (default M2)
#   e.g. ./build.sh M2 -DFRANK_VIDEO_OUT=vga -DIDTECH_OVERCLOCK=OFF
#        ./build.sh Z0 -DFRANK_CONSOLE=usb
#        ./build.sh M2 -DFRANK_HDMI_BACKEND=murm   (DVI, for older monitors)
BOARD=${1:-M2}
[ $# -gt 0 ] && shift
rm -rf ./build
cmake -S . -B build -DFRANK_BOARD="$BOARD" -DCMAKE_BUILD_TYPE=Release "$@" && cmake --build build -j8
