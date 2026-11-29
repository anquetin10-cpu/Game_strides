#!/bin/zsh
# Lot M4 (mesure) : P1 « ~1,9 i/s après Viewport Size Mismatch ». Garde le paquet Mac en plein écran (lancé par open,
# comme le joueur), SANS aucune entrée et sans toucher à la fenêtre, pendant <secondes>, pour qu'une reconfiguration
# d'écran naturelle (relevée par pmset) survienne pendant la partie ; capture la seule fenêtre du jeu toutes les 30 s ;
# relève ensuite les lignes pmset de la période. Usage : zsh ecran-naturel.sh <app> <dossier> <étiquette> <secondes> [options]
# Lot S2 : les options suivantes sont passées au jeu (ex. -StridesDisplayDiag -StridesSimEcran=90, outils hors Shipping).
set -u
APP=${1:?app}; OUT=${2:?dossier}; LAB=${3:?étiquette}; DUR=${4:?secondes}; shift 4
D=$OUT/$LAB; mkdir -p $D; B=$D/banc.log; S=${0:A:h}
PY=/Users/julien/.local/share/uv/python/cpython-3.11.16-macos-aarch64-none/bin/python3.11
log() { print -r -- "$(date '+%H:%M:%S') $*" | tee -a $B; }
pgrep -f "StridesGrandTour.app/Contents/MacOS/StridesGrandTour" >/dev/null && { log "REFUS : un paquet du jeu tourne déjà"; exit 4; }
pgrep -f "MacOS/UnrealEditor /" >/dev/null && { log "REFUS : un éditeur tourne"; exit 4; }
I="$HOME/Library/Containers/com.strides.equestriantour/Data/Library/Application Support/Epic/StridesGrandTour/Saved/MesureM4/$LAB"; mkdir -p "$I"
T0=$(date '+%Y-%m-%d %H:%M:%S')
open -n "$APP" --args "-abslog=$I/jeu.log" -StridesMemProbe=1 "-StridesMemProbeDir=$I" "$@"
PID=""; for k in {1..40}; do PID=$(pgrep -nf "StridesGrandTour.app/Contents/MacOS/StridesGrandTour"); [[ -n $PID ]] && break; /bin/sleep 0.25; done
[[ -z $PID ]] && { log "jeu non lancé"; exit 1; }
log "pid $PID, swap $(sysctl -n vm.swapusage)"
t=0
while (( t < DUR )); do
  /bin/sleep 30; (( t += 30 ))
  kill -0 $PID 2>/dev/null || { log "le jeu s'est arrêté seul à $t s"; break; }
  W=$(swift $S/../partie-manuelle/wins.swift StridesGrandTour 2>/dev/null | awk '$3==0{print $1; exit}')
  if [[ -n $W ]]; then
    launchctl remove com.tom.m4-ecran 2>/dev/null
    launchctl submit -l com.tom.m4-ecran -- $PY -I -c "import subprocess; subprocess.run(['/usr/sbin/screencapture','-x','-o','-l','$W','-t','jpg','$D/t$(printf %04d $t).jpg'])"
    /bin/sleep 4; launchctl remove com.tom.m4-ecran 2>/dev/null
  fi
  log "t=$t s, fenêtre $W, mismatch au journal : $(grep -c 'Size Mismatch' "$I/jeu.log" 2>/dev/null)"
done
kill -TERM $PID 2>/dev/null; for k in {1..30}; do kill -0 $PID 2>/dev/null || break; /bin/sleep 1; done
kill -0 $PID 2>/dev/null && { log "SIGKILL"; kill -KILL $PID; }
/bin/sleep 2
for f in "$I"/*(N); do mv "$f" $D/; done; rmdir "$I" 2>/dev/null
pmset -g log | awk -v a="$T0" '{ if (($1" "$2) >= a) print }' | grep -E "PUIDS|coreaudiod.*(Released|TurnedOff)|Display|Wake|Sleep" | cut -c1-200 > $D/pmset.txt
log "fin $LAB ; lignes pmset : $(wc -l < $D/pmset.txt)"
