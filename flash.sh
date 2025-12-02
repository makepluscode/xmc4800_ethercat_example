#!/bin/bash

# Flash script for XMC4800 EtherCAT example
# Usage: sudo ./flash.sh

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
JLINK_PATH="/opt/toolchain/JLink_Linux_V758e_x86_64/JLinkExe"
FIRMWARE_HEX="$SCRIPT_DIR/build/bin/xmc4800_ethercat_example.hex"
JLINK_SCRIPT="/tmp/flash_xmc4800.jlink"

# Check if firmware exists
if [ ! -f "$FIRMWARE_HEX" ]; then
    echo "Error: Firmware not found at $FIRMWARE_HEX"
    echo "Please build the project first:"
    echo "  mkdir -p build && cd build"
    echo "  cmake -DCMAKE_BUILD_TYPE=Debug .."
    echo "  make"
    exit 1
fi

# Check if JLink is available
if [ ! -x "$JLINK_PATH" ]; then
    echo "Error: JLink not found at $JLINK_PATH"
    echo "Please install JLink tools or update JLINK_PATH in this script"
    exit 1
fi

# Check if running as root or in plugdev group
if [ "$EUID" -ne 0 ] && ! groups | grep -q plugdev; then
    echo "Warning: Not running as root and not in 'plugdev' group"
    echo "If flashing fails, run with: sudo ./flash.sh"
fi

# Create JLink command script
cat > "$JLINK_SCRIPT" << EOF
si SWD
speed 4000
device XMC4800-2048
connect
r
h
loadfile $FIRMWARE_HEX
r
g
exit
EOF

echo "=========================================="
echo "XMC4800 EtherCAT Flash Script"
echo "=========================================="
echo "Firmware: $FIRMWARE_HEX"
echo "JLink:    $JLINK_PATH"
echo ""
echo "Flashing..."
echo ""

# Run JLink
$JLINK_PATH -CommanderScript "$JLINK_SCRIPT"

FLASH_RESULT=$?

# Clean up
rm -f "$JLINK_SCRIPT"

if [ $FLASH_RESULT -eq 0 ]; then
    echo ""
    echo "=========================================="
    echo "Flash completed successfully!"
    echo "=========================================="
    echo ""
    echo "The XMC4800 is now running the EtherCAT slave firmware."
    echo "You can now connect it to an EtherCAT master."
else
    echo ""
    echo "=========================================="
    echo "Flash failed with error code $FLASH_RESULT"
    echo "=========================================="
    echo ""
    echo "Troubleshooting:"
    echo "1. Ensure JLink is connected via USB"
    echo "2. Check USB passthrough: usbipd.exe wsl list"
    echo "3. Restart udev service: sudo service udev restart"
    echo "4. Run this script with sudo: sudo ./flash.sh"
    exit $FLASH_RESULT
fi
