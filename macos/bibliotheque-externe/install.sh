#!/bin/bash
# Copyright (C) 2026  papy cyber
# Installe (ou retire, avec --retirer) la mise à jour de la bibliothèque externe (9.37.0) : le programme
# bibliotheque_externe, une fois par heure et à l'ouverture de session.  Agent de l'utilisateur seulement.
LABEL=fr.fork.gulliver.bibliotheque
PLIST=$HOME/Library/LaunchAgents/$LABEL.plist
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
PROGRAM=$ROOT/build/macos-gulliver/bin/bibliotheque_externe
EXTERNE=$ROOT/build/gulliver-home/externe

launchctl bootout "gui/$(id -u)/$LABEL" 2>/dev/null
if [ "$1" = "--retirer" ]; then rm -f "$PLIST"; echo "agent retiré ; les textes copiés restent (bibliotheque_externe oublier les efface)"; exit 0; fi
[ -x "$PROGRAM" ] || { echo "manque : $PROGRAM (construire Gulliver d'abord)"; exit 1; }
[ -f "$EXTERNE/sources.json" ] || { echo "manque : $EXTERNE/sources.json (voir macos/bibliotheque-externe/README.md)"; exit 1; }

mkdir -p "$HOME/Library/LaunchAgents"
cat > "$PLIST" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>Label</key><string>$LABEL</string>
  <key>ProgramArguments</key>
  <array><string>$PROGRAM</string><string>actualiser</string><string>$ROOT/build/gulliver-home</string></array>
  <key>RunAtLoad</key><true/>
  <key>StartInterval</key><integer>3600</integer>
  <key>StandardOutPath</key><string>$EXTERNE/journal.log</string>
  <key>StandardErrorPath</key><string>$EXTERNE/journal.log</string>
  <key>ProcessType</key><string>Background</string>
</dict>
</plist>
PL
plutil -lint "$PLIST" >/dev/null || { echo "plist invalide"; exit 1; }
launchctl bootstrap "gui/$(id -u)" "$PLIST" && echo "agent installé : $LABEL (toutes les heures)"
