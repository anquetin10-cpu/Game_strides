#!/bin/zsh
# Semaine 3, lot T3b : paquet Development joué au toucher simulé par l'agent (voir toucher-simule.py).
#   zsh jouer-tactile.sh lancer <StridesGrandTour.app> <dossier> [options] lance le jeu (fenêtre 844 × 390, -TouchControls,
#        -faketouches), sauvegarde de Julien protégée (copie, chflags uchg, md5) ; écrit <dossier>/pid
#   zsh jouer-tactile.sh plan <dossier> <plan.txt>                 joue un plan (job launchd transitoire, seul python
#        autorisé à poster des événements et à capturer l'écran ; entrées au seul pid du jeu, garde avant chaque rafale)
#   zsh jouer-tactile.sh arreter <dossier>                         quitte le jeu lancé ici (SIGTERM), rend la sauvegarde
#        modifiable, compare les md5, rapatrie le journal du jeu
# Aucun réglage d'écran ni du système touché ; aucun autre processus ni fenêtre touchés. Un seul paquet à la fois.
set -u
PY=/Users/julien/.local/share/uv/python/cpython-3.11.16-macos-aarch64-none/bin/python3.11
SAV="$HOME/Library/Containers/com.strides.equestriantour/Data/Library/Application Support/Epic/StridesGrandTour/Saved/SaveGames/strides_main.sav"
S=${0:A:h}
cmd=${1:?commande}; shift
case $cmd in
lancer)
  APP=${1:?app}; D=${2:?dossier}; shift 2; mkdir -p $D; B=$D/banc.log
  log() { print -r -- "$(date '+%H:%M:%S') $*" | tee -a $B; }
  for v in /System/Volumes/Data $D; do
    libre=$(df -g $v | awk 'NR==2{print $4}')
    (( libre < 8 )) && { log "PAUSE : moins de 8 Go libres sur $v ($libre Go)"; exit 3; }
  done
  pgrep -f "MacOS/UnrealEditor /" >/dev/null && { log "REFUS : un éditeur tourne"; exit 4; }
  pgrep -f "MacOS/StridesGrandTour" >/dev/null && { log "REFUS : un paquet du jeu tourne déjà"; exit 4; }
  log "disque : $(df -h /System/Volumes/Data | awk 'NR==2{print $4}') libres (interne) ; swap : $(sysctl -n vm.swapusage)"
  if [[ -f $SAV ]]; then
    cp -p "$SAV" $D/strides_main.sav.copie; md5 -q "$SAV" > $D/sav.md5
    chflags uchg "$SAV" && log "sauvegarde de Julien protégée (uchg), md5 $(cat $D/sav.md5)"
  fi
  BIN=$APP/Contents/MacOS/$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' $APP/Contents/Info.plist)
  I="$HOME/Library/Containers/com.strides.equestriantour/Data/Library/Application Support/Epic/StridesGrandTour/Saved/T3b"
  mkdir -p "$I"; print -r -- "$I" > $D/journal-conteneur
  "$BIN" -windowed -ResX=844 -ResY=390 -TouchControls -faketouches "-abslog=$I/jeu.log" "$@" </dev/null >/dev/null 2>&1 &
  print $! > $D/pid
  log "lancé : $BIN -windowed -ResX=844 -ResY=390 -TouchControls -faketouches $* ; pid $(cat $D/pid)"
  ;;
plan)
  D=${1:?dossier}; PLAN=${2:?plan}; PID=$(cat $D/pid)
  kill -0 $PID 2>/dev/null || { print "jeu absent"; exit 1; }
  LOG=$D/toucher.log; before=$(wc -l < $LOG 2>/dev/null || echo 0)
  launchctl remove com.tom.t3b-toucher 2>/dev/null
  launchctl submit -l com.tom.t3b-toucher -- /usr/bin/env STRIDES_PID=$PID STRIDES_PATIENCE=${STRIDES_PATIENCE:-600} \
    STRIDES_CONTENU_H=${STRIDES_CONTENU_H:-390} $PY -I $S/toucher-simule.py $D $PLAN
  until grep -q "fin du plan\|ABANDON" <(tail -n +$((before+1)) $LOG 2>/dev/null); do /bin/sleep 1; done
  /bin/sleep 1; launchctl remove com.tom.t3b-toucher; tail -n +$((before+1)) $LOG | tail -40
  ;;
arreter)
  D=${1:?dossier}; B=$D/banc.log; PID=$(cat $D/pid)
  log() { print -r -- "$(date '+%H:%M:%S') $*" | tee -a $B; }
  if kill -0 $PID 2>/dev/null; then
    kill -TERM $PID; for i in {1..30}; do kill -0 $PID 2>/dev/null || break; /bin/sleep 1; done
    kill -0 $PID 2>/dev/null && { log "SIGKILL"; kill -KILL $PID; }
  fi
  I=$(cat $D/journal-conteneur); [[ -f "$I/jeu.log" ]] && mv "$I/jeu.log" $D/jeu-$(date +%H%M%S).log
  if [[ -f $SAV && -f $D/sav.md5 ]]; then
    chflags nouchg "$SAV"; A=$(cat $D/sav.md5); Bm=$(md5 -q "$SAV")
    [[ $A == $Bm ]] && log "sauvegarde de Julien inchangée (md5 $Bm), drapeau uchg retiré" || log "ATTENTION : sauvegarde modifiée ($A -> $Bm) ; copie dans $D"
  fi
  log "jeu arrêté"
  ;;
esac
