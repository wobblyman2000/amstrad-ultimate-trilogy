#!/bin/bash
# Frank 'N' Stein Ultimate — MiSTer FPGA Native ARMv7 Launcher (60 FPS)
# Place this script in /media/fat/Scripts/ and the game folder in /media/fat/games/FrankNSteinUltimate/

GAME_DIR="/media/fat/games/FrankNSteinUltimate"
BIN="$GAME_DIR/FrankNSteinUltimate_mister"

if [ ! -x "$BIN" ]; then
    chmod +x "$BIN" 2>/dev/null
fi

if [ ! -f "$BIN" ]; then
    echo "ERROR: $BIN not found!"
    sleep 4
    exit 1
fi

stty -echo 2>/dev/null || true
clear >/dev/tty1 2>/dev/null || true
setterm -cursor off >/dev/tty1 2>/dev/null || true
echo 0 > /sys/class/graphics/fbcon/cursor_blink 2>/dev/null || true

cd "$GAME_DIR"
"$BIN" "$GAME_DIR" >/dev/null 2>&1

echo 1 > /sys/class/graphics/fbcon/cursor_blink 2>/dev/null || true
setterm -cursor on >/dev/tty1 2>/dev/null || true
stty echo 2>/dev/null || true
