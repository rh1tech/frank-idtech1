#!/bin/bash
#
# release.sh - Build release variants of frank-idtech1
#
# Creates UF2 files for every frank-sdk board with a picture (M1 M2 NA NB FZ FN
# Z0 PC TW AF OL), each output it has (HDMI; DVI, the same port for older DVI
# monitors, no HDMI sound; VGA on M1/M2/PC, both back-ends on M2/PC; composite
# on M2), overclocked and not.
#
# Output format: frank-idtech1_<board>_<output>_<MHz>_A_BB.uf2
#   A  = Major version
#   BB = Minor version (zero-padded)
#

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
CYAN='\033[0;36m'
NC='\033[0m' # No Color

# Version file
VERSION_FILE="version.txt"

# Read last version or initialize
if [[ -f "$VERSION_FILE" ]]; then
    read -r LAST_MAJOR LAST_MINOR < "$VERSION_FILE"
else
    LAST_MAJOR=1
    LAST_MINOR=0
fi

# Calculate next version (for default suggestion)
NEXT_MINOR=$((LAST_MINOR + 1))
NEXT_MAJOR=$LAST_MAJOR
if [[ $NEXT_MINOR -ge 100 ]]; then
    NEXT_MAJOR=$((NEXT_MAJOR + 1))
    NEXT_MINOR=0
fi

# Version input: from command line arg or interactive prompt
echo ""
echo -e "${CYAN}┌─────────────────────────────────────────────────────────────────┐${NC}"
echo -e "${CYAN}│                    frank-idtech1 Release Builder                  │${NC}"
echo -e "${CYAN}└─────────────────────────────────────────────────────────────────┘${NC}"
echo ""
echo -e "Last version: ${YELLOW}${LAST_MAJOR}.$(printf '%02d' $LAST_MINOR)${NC}"
echo ""

DEFAULT_VERSION="${NEXT_MAJOR}.$(printf '%02d' $NEXT_MINOR)"
if [[ -n "$1" ]]; then
    INPUT_VERSION="$1"
    echo -e "Version from command line: ${GREEN}${INPUT_VERSION}${NC}"
else
    read -p "Enter version [default: $DEFAULT_VERSION]: " INPUT_VERSION
    INPUT_VERSION=${INPUT_VERSION:-$DEFAULT_VERSION}
fi

# Parse version (handle both "1.00" and "1 00" formats)
if [[ "$INPUT_VERSION" == *"."* ]]; then
    MAJOR="${INPUT_VERSION%%.*}"
    MINOR="${INPUT_VERSION##*.}"
else
    read -r MAJOR MINOR <<< "$INPUT_VERSION"
fi

# Remove leading zeros for arithmetic, then re-pad
MINOR=$((10#$MINOR))
MAJOR=$((10#$MAJOR))

# Validate
if [[ $MAJOR -lt 1 ]]; then
    echo -e "${RED}Error: Major version must be >= 1${NC}"
    exit 1
fi
if [[ $MINOR -lt 0 || $MINOR -ge 100 ]]; then
    echo -e "${RED}Error: Minor version must be 0-99${NC}"
    exit 1
fi

# Format version string
VERSION="${MAJOR}_$(printf '%02d' $MINOR)"
echo ""
echo -e "${GREEN}Building release version: ${MAJOR}.$(printf '%02d' $MINOR)${NC}"

# Save new version
echo "$MAJOR $MINOR" > "$VERSION_FILE"

# Create release directory
RELEASE_DIR="$SCRIPT_DIR/release"
mkdir -p "$RELEASE_DIR"

# Build configurations: "BOARD OUTPUT OVERCLOCK [BACKEND]". OVERCLOCK ON:
# 504 MHz (TW 378); OFF: 378 MHz (252 where PIO HDMI or TW). Composite runs
# at 504 MHz only. VGA: hstx (DispHSTX, GPIO12-19) and pio (any pins). DVI
# (frank-sdk's murm back-end): 504 or 252 MHz, TW 378 or 252.
CONFIGS=()
for oc in ON OFF; do
    for b in M1 M2 NA NB FZ FN Z0 PC TW AF OL; do CONFIGS+=("$b hdmi $oc"); done
    for b in M1 M2 NA NB FZ FN Z0 PC TW AF OL; do CONFIGS+=("$b dvi $oc"); done
    CONFIGS+=("M2 vga $oc hstx" "M2 vga $oc pio" "PC vga $oc hstx" "PC vga $oc pio" "M1 vga $oc pio")
done
CONFIGS+=("Z0 dvi 378")   # Z0's DVI at 378 too (a number for OVERCLOCK: that clock)
CONFIGS+=("M2 composite ON")

BUILD_COUNT=0
TOTAL_BUILDS=${#CONFIGS[@]}

echo ""
echo -e "${YELLOW}Building $TOTAL_BUILDS firmware variants...${NC}"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"

for config in "${CONFIGS[@]}"; do
    read -r BOARD OUT OC BACKEND <<< "$config"
    BUILD_COUNT=$((BUILD_COUNT + 1))
    EXTRA=()
    [[ -n "$BACKEND" ]] && EXTRA=(-DFRANK_VGA_BACKEND="$BACKEND")
    VIDEO_OUT=$OUT
    if [[ "$OUT" == dvi ]]; then
        # DVI: the HDMI port through frank-sdk's murm back-end
        VIDEO_OUT=hdmi
        EXTRA=(-DFRANK_HDMI_BACKEND=murm)
    fi

    echo ""
    echo -e "${CYAN}[$BUILD_COUNT/$TOTAL_BUILDS] $BOARD $OUT overclock=$OC $BACKEND${NC}"

    CLK=(-DIDTECH_OVERCLOCK="$OC")
    [[ "$OC" =~ ^[0-9]+$ ]] && CLK=(-DIDTECH_OVERCLOCK=OFF -DIDTECH_CPU_MHZ="$OC")
    rm -rf build
    if cmake -S . -B build -DFRANK_BOARD="$BOARD" -DFRANK_VIDEO_OUT="$VIDEO_OUT" "${CLK[@]}" \
            "${EXTRA[@]}" -DCMAKE_BUILD_TYPE=Release > /dev/null 2>&1 && cmake --build build -j8 > /dev/null 2>&1; then
        # build/<board>_idtech1_<output>_<MHz>.uf2 -> frank-idtech1_<board>_<output>_<MHz>_<version>.uf2
        UF2=$(ls build/*_idtech1_*.uf2 | head -1)
        NAME=$(basename "$UF2" .uf2)
        OUTPUT_NAME="frank-idtech1_${NAME/_idtech1_/_}_${VERSION}.uf2"
        cp "$UF2" "$RELEASE_DIR/$OUTPUT_NAME"
        echo -e "  ${GREEN}✓ Success${NC} → release/$OUTPUT_NAME"
    else
        echo -e "  ${RED}✗ Build failed${NC}"
    fi
done

# Clean up build directory
rm -rf build

echo ""
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo -e "${GREEN}Release build complete!${NC}"
echo ""
echo "Release files in: $RELEASE_DIR/"
echo ""
ls -la "$RELEASE_DIR"/frank-idtech1_*_${VERSION}.uf2 2>/dev/null | awk '{print "  " $9 " (" $5 " bytes)"}'
echo ""
echo -e "Version: ${CYAN}${MAJOR}.$(printf '%02d' $MINOR)${NC}"
