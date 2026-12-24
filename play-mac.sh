#!/bin/bash
# Launch the Mac build with the M4-friendly GPU profile (see MACOS.md).
# Usage: ./play-mac.sh [path-to-Underglass.app]
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
APP="${1:-$ROOT/_build/Mac/Underglass.app}"
[ -d "/Applications/Underglass.app" ] && APP="/Applications/Underglass.app"
SAVED="$HOME/Library/Containers/com.YourCompany.Underglass/Data/Library/Application Support/Epic/Underglass/Saved/Config/Mac"
if [ -d "$SAVED" ]; then
  printf '[SystemSettings]\nr.DynamicGlobalIlluminationMethod=0\nr.ReflectionMethod=0\nr.Shadow.Virtual.Enable=0\nr.Nanite.Tessellation=0\nr.MotionBlurQuality=0\n' > "$SAVED/Engine.ini"
fi
BIN=$(find "$APP/Contents/MacOS" -maxdepth 1 -type f -perm +111 | head -1)
MTL_HUD_ENABLED=1 exec "$BIN" -windowed -ResX=1920 -ResY=1080
