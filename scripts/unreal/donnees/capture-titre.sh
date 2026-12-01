#!/bin/zsh
# Semaine 3, lot T2 (essai text-first) : capture de l'écran titre d'un paquet Mac, SANS AUCUNE ENTRÉE.
# Lance le paquet comme le joueur (open, LaunchServices), attend la ligne « Strides écran titre : ouvert » du journal du
# jeu, laisse <attente> s, capture la SEULE fenêtre du jeu (screencapture -l, aucune autre application), puis arrête
# le jeu (SIGTERM à son pid, SIGKILL après 30 s). Aucune fenêtre touchée, aucun clic, aucune touche.
# Usage : zsh scripts/unreal/donnees/capture-titre.sh <StridesGrandTour.app> <dossier> <étiquette> [attente=10]
# Écrit <dossier>/<étiquette>.png, <étiquette>.log (journal du jeu), <étiquette>.txt (pid, rss, fenêtre, lignes utiles).
set -u
APP=${1:?app}; OUT=${2:?dossier}; LAB=${3:?étiquette}; WAIT=${4:-10}
S=${0:A:h}
X="${APP:t}/Contents/MacOS/"   # motif du processus : marche pour StridesGrandTour.app et StridesGrandTour-Mac-Shipping.app
PY=/Users/julien/.local/share/uv/python/cpython-3.11.16-macos-aarch64-none/bin/python3.11
mkdir -p $OUT
R=$OUT/$LAB.txt; : > $R
log() { print -r -- "$(date '+%H:%M:%S') $*" | tee -a $R; }
pgrep -f "StridesGrandTour[^/]*.app/Contents/MacOS/" >/dev/null && { log "REFUS : un paquet du jeu tourne déjà"; exit 4; }
pgrep -f "MacOS/UnrealEditor /" >/dev/null && { log "REFUS : un éditeur tourne"; exit 4; }
for v in /Users/julien $OUT; do
  libre=$(df -k $v | awk 'NR==2{print int($4/1048576)}'); (( libre < 8 )) && { log "PAUSE : $libre Go libres sur $v"; exit 3; }
done
I="$HOME/Library/Containers/com.strides.equestriantour/Data/Library/Application Support/Epic/StridesGrandTour/Saved/T2"
mkdir -p "$I"; J="$I/$LAB.log"; rm -f "$J" 2>/dev/null
open -n "$APP" --args "-abslog=$J"
PID=""; for k in {1..40}; do PID=$(pgrep -nf "$X"); [[ -n $PID ]] && break; /bin/sleep 0.25; done
[[ -z $PID ]] && { log "jeu non lancé"; exit 1; }
log "pid $PID, swap $(sysctl -n vm.swapusage)"
ok=0; for k in {1..240}; do grep -q "Strides écran titre : ouvert" "$J" 2>/dev/null && { ok=1; break; }; kill -0 $PID 2>/dev/null || break; /bin/sleep 0.5; done
(( ok )) || log "ligne « écran titre : ouvert » jamais vue"
/bin/sleep $WAIT
W=$(swift $S/../partie-manuelle/wins.swift StridesGrandTour 2>/dev/null | awk '$3==0{print $1; exit}')
log "fenêtre $W ; rss_ko $(ps -o rss= -p $PID | tr -d ' ')"
if [[ -n $W ]]; then
  launchctl remove com.tom.t2-titre 2>/dev/null
  launchctl submit -l com.tom.t2-titre -- $PY -I -c "import subprocess; subprocess.run(['/usr/sbin/screencapture','-x','-o','-l','$W','-t','png','$OUT/$LAB.png'])"
  /bin/sleep 4; launchctl remove com.tom.t2-titre 2>/dev/null
fi
kill -TERM $PID 2>/dev/null
for k in {1..60}; do kill -0 $PID 2>/dev/null || break; /bin/sleep 0.5; done
kill -0 $PID 2>/dev/null && { kill -KILL $PID; log "SIGKILL"; }
cp "$J" $OUT/$LAB.log 2>/dev/null
grep -E "Strides écran titre|Strides textes de l'écran titre|Error|Fatal" $OUT/$LAB.log | grep -v "LogInit: Display" | head -20 >> $R
[[ -f $OUT/$LAB.png ]] && log "capture $OUT/$LAB.png" || { log "PAS DE CAPTURE"; exit 1; }
