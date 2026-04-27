#!/usr/bin/env bash
# B. Elusive Cursor - Linux/X11 safe demo version
#
# Original assignment is written for Win32 APIs. This Linux version uses xdotool
# to get mouse position and move the cursor. It runs in the foreground and stops
# with Ctrl+C, so it is safe for class demonstration.

set -euo pipefail

if ! command -v xdotool >/dev/null 2>&1; then
    echo "xdotool is not installed. Install it with: sudo apt install xdotool"
    exit 1
fi

if [[ "${XDG_SESSION_TYPE:-}" == "wayland" ]]; then
    echo "Warning: you appear to be using Wayland. xdotool works best on X11/Xorg."
    echo "If this demo does not move the cursor, log out and choose Ubuntu on Xorg from the login screen."
    echo
fi

read -r SCREEN_W SCREEN_H < <(xdotool getdisplaygeometry)

RUN_SECONDS=30
INTERVAL=2
JUMP=40
START_TIME=$(date +%s)

cleanup() {
    echo
    echo "Elusive cursor demo stopped."
}
trap cleanup EXIT

echo "Elusive cursor Linux demo is running for $RUN_SECONDS seconds."
echo "Move your mouse near the bottom-left corner to see it jump away."
echo "Press Ctrl+C any time to stop."
echo

while true; do
    NOW=$(date +%s)
    if (( NOW - START_TIME >= RUN_SECONDS )); then
        break
    fi

    POS=$(xdotool getmouselocation --shell)
    eval "$POS"

    # Treat the bottom-left area like a Linux equivalent of a Start button area.
    if (( X < 160 && Y > SCREEN_H - 160 )); then
        NEW_X=$(( X + JUMP ))
        NEW_Y=$(( Y - JUMP ))

        if (( NEW_X < 0 )); then NEW_X=0; fi
        if (( NEW_Y < 0 )); then NEW_Y=0; fi
        if (( NEW_X >= SCREEN_W )); then NEW_X=$(( SCREEN_W - 1 )); fi
        if (( NEW_Y >= SCREEN_H )); then NEW_Y=$(( SCREEN_H - 1 )); fi

        xdotool mousemove "$NEW_X" "$NEW_Y"
        echo "Cursor jumped from ($X, $Y) to ($NEW_X, $NEW_Y)"
    else
        # Small harmless jitter every interval.
        NEW_X=$(( X + 8 ))
        NEW_Y=$(( Y + 8 ))
        if (( NEW_X >= SCREEN_W )); then NEW_X=$(( SCREEN_W - 1 )); fi
        if (( NEW_Y >= SCREEN_H )); then NEW_Y=$(( SCREEN_H - 1 )); fi
        xdotool mousemove "$NEW_X" "$NEW_Y"
        sleep 0.05
        xdotool mousemove "$X" "$Y"
    fi

    sleep "$INTERVAL"
done
