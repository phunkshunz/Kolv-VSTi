#!/bin/bash
# Installerar KOLV. Kör från Terminal:  bash installera.command
set -e
cd "$(dirname "$0")"

VST3="$HOME/Library/Audio/Plug-Ins/VST3"
AU="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$VST3" "$AU"

# Zippen kan innehålla bara VST3, bara AU eller bara appen: installera det som finns
if [ -d KOLV.vst3 ]; then
  rm -rf "$VST3/KOLV.vst3" && cp -R KOLV.vst3 "$VST3/"
  xattr -dr com.apple.quarantine "$VST3/KOLV.vst3" 2>/dev/null || true
fi
if [ -d KOLV.component ]; then
  rm -rf "$AU/KOLV.component" && cp -R KOLV.component "$AU/"
  xattr -dr com.apple.quarantine "$AU/KOLV.component" 2>/dev/null || true
fi
# Pluginet är osignerat, så macOS spärrar det. Detta tar bort spärren.
[ -d KOLV.app ] && xattr -dr com.apple.quarantine KOLV.app 2>/dev/null || true

echo ""
echo "Klart! KOLV ligger nu i:"
echo "  $VST3"
echo "Starta om Bitwig, eller tryck Rescan under Settings > Locations > Plug-ins."
