#!/bin/zsh
# Lot M4 (mesure, sans correction) : P1 « ~1,9 i/s après Viewport Size Mismatch 1920 x 1050 » (28/11, 13:43:26).
# Lance le paquet Mac comme le joueur (open, mode de fenêtre par défaut), SANS aucune entrée clavier ni souris ; la sonde
# du lot M1 écrit les temps d'image par seconde (CSV) ; après <attente> s, la fenêtre du SEUL jeu est redimensionnée par
# l'API d'accessibilité (ax-taille.py, pid du jeu) à <l>x<h>, puis, après <attente> s, remise à sa taille d'origine ;
# captures de la seule fenêtre du jeu à chaque palier. Le jeu est quitté par SIGTERM.
# Usage : zsh scripts/unreal/mesure/redim.sh <StridesGrandTour.app> <dossier> <étiquette> <attente> <l> <h> [options du jeu…]
# Règles du poste partagé : avant chaque action sur la fenêtre, garde.swift (jeu au premier plan, aucune fenêtre système) ;
# sinon attente sans rien faire ; aucune autre application touchée ; un seul paquet à la fois.
set -u
APP=${1:?app}; OUT=${2:?dossier}; LAB=${3:?étiquette}; WAIT=${4:?attente}; WW=${5:?l}; HH=${6:?h}; shift 6
D=$OUT/$LAB; mkdir -p $D
B=$D/banc.log
S=${0:A:h}
PY=/Users/julien/.local/share/uv/python/cpython-3.11.16-macos-aarch64-none/bin/python3.11
GARDE=$OUT/garde
[[ -x $GARDE ]] || swiftc -O $S/../partie-manuelle/garde.swift -o $GARDE 2>>$B
log() { print -r -- "$(date '+%H:%M:%S') $*" | tee -a $B; }
pgrep -f "StridesGrandTour.app/Contents/MacOS/StridesGrandTour" >/dev/null && { log "REFUS : un paquet du jeu tourne déjà"; exit 4; }
pgrep -f "MacOS/UnrealEditor /" >/dev/null && { log "REFUS : un éditeur tourne"; exit 4; }
I="$HOME/Library/Containers/com.strides.equestriantour/Data/Library/Application Support/Epic/StridesGrandTour/Saved/MesureM4/$LAB"; mkdir -p "$I"
open -n "$APP" --args "-abslog=$I/jeu.log" -StridesMemProbe=1 "-StridesMemProbeDir=$I" "$@"
PID=""; for k in {1..40}; do PID=$(pgrep -nf "StridesGrandTour.app/Contents/MacOS/StridesGrandTour"); [[ -n $PID ]] && break; /bin/sleep 0.25; done
[[ -z $PID ]] && { log "jeu non lancé"; exit 1; }
log "pid $PID, swap $(sysctl -n vm.swapusage)"
job() {  # job launchd transitoire : seul ce python est autorisé (accessibilité, capture d'écran)
  launchctl remove com.tom.m4-redim 2>/dev/null
  launchctl submit -l com.tom.m4-redim -- $PY -I "$@"
  /bin/sleep 5; launchctl remove com.tom.m4-redim 2>/dev/null
}
capture() {
  local W=$(swift $S/../partie-manuelle/wins.swift StridesGrandTour 2>/dev/null | awk '$3==0{print $1; exit}')
  [[ -n $W ]] && job -c "import subprocess; subprocess.run(['/usr/sbin/screencapture','-x','-o','-l','$W','-t','jpg','$D/$1.jpg'])"
  [[ -s $D/$1.jpg ]] && log "capture $1 (fenêtre $W)" || log "capture $1 impossible"
}
garde() {  # attend que le jeu soit au premier plan sans fenêtre système (60 s au plus)
  for k in {1..60}; do r=$($GARDE $PID); [[ $? == 0 ]] && { log "garde : $r"; return 0; }; /bin/sleep 1; done
  log "garde : $r — action annulée"; return 1
}
/bin/sleep $WAIT
kill -0 $PID 2>/dev/null || { log "le jeu s'est arrêté seul"; exit 1; }
job $S/ax-taille.py $PID $B
capture avant
ORIG=$(grep "fenêtre 0 du jeu" $B | tail -1 | sed -E 's/.*\(([^)]*)\).*/\1/')
log "taille d'origine : $ORIG"
if garde; then job $S/ax-taille.py $PID $B $WW $HH; fi
/bin/sleep $WAIT
capture apres
OW=$(print $ORIG | awk -F', ' '{print $3}'); OH=$(print $ORIG | awk -F', ' '{print $4}')
if [[ -n $OW ]] && garde; then job $S/ax-taille.py $PID $B $OW $OH; fi
/bin/sleep $WAIT
capture retour
kill -TERM $PID; for k in {1..30}; do kill -0 $PID 2>/dev/null || break; /bin/sleep 1; done
kill -0 $PID 2>/dev/null && { log "SIGKILL"; kill -KILL $PID; }
/bin/sleep 2
for f in "$I"/*(N); do mv "$f" $D/; done; rmdir "$I" 2>/dev/null
log "fin $LAB ; fichiers : $(ls $D | tr '\n' ' ')"
