#!/bin/bash
# XMC4800 RTT Logger - View real-time logs via J-Link
# Usage: ./log.sh

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Cleanup on exit
trap "kill $JLINK_PID 2>/dev/null; exit" INT TERM EXIT

echo "Starting JLink..."
/opt/toolchain/JLink_Linux_V758e_x86_64/JLinkExe \
    -CommandFile "$SCRIPT_DIR/rtt_connect.jlink" > /dev/null 2>&1 &
JLINK_PID=$!

sleep 3
echo "Connecting to RTT... (Press Ctrl+C to exit)"
echo ""

/opt/toolchain/JLink_Linux_V758e_x86_64/JLinkRTTClient
