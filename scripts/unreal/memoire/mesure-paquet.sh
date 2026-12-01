#!/bin/zsh
# Lot M1 : une passe de mesure mémoire du paquet Mac, SANS AUCUNE ENTRÉE (le jeu reste sur l'écran d'ouverture).
# Usage : zsh scripts/unreal/memoire/mesure-paquet.sh <StridesGrandTour.app> <dossier des mesures> <passe> <secondes> [options du jeu…]
#   ex. : … base-r1 600            … llm-r1 600 -llm            … coll-off-r1 600 -StridesTerrainCollision=off
# Écrit dans <dossier des mesures>/<passe>/ : CSV de la sonde (memoire-*.csv), journal du jeu (jeu.log), relevés du
# système (footprint-<t>s.txt à 30, 60, 120, 300 et 590 s ; vmmap-<t>s.txt à 120, 300 et 590 s), une capture de la SEULE fenêtre du jeu à
# 90 s (capture-90s.png, si macOS le permet), banc.log. Le jeu est quitté à la fin par SIGTERM (puis SIGKILL après 30 s).
# Le paquet Mac est sous App Sandbox (conteneur com.strides.equestriantour) : il ne peut écrire que dans son conteneur
# (constaté le 28/11 : ni -abslog ni CSV hors du conteneur). Il écrit donc dans un dossier léger du conteneur
# (…/Containers/com.strides.equestriantour/Data/Library/Application Support/Epic/StridesGrandTour/Saved/MesureM1/<passe>,
# quelques Mo) que le banc déplace dans <dossier des mesures>/<passe> à la fin. La capture passe par le python du banc
# de partie (job launchd, seul autorisé à capturer l'écran, comme scripts/unreal/partie-manuelle/jouer-sur.sh).
# Règles du poste partagé : aucune entrée n'est envoyée ; un seul paquet à la fois (refus si un autre jeu ou un éditeur
# tourne) ; pause si moins de 8 Go libres sur le disque interne ou externe.
# Semaine 2, lot S1 (passes longues, attribution de la croissance lente), variables d'environnement facultatives :
#   SONDE=0          passe SANS la sonde (-StridesMemProbe=0, aucun CSV) : la série vient des seuls relevés du système ;
#                    par défaut la sonde est demandée explicitement (-StridesMemProbe=1, elle est inerte sans drapeau) ;
#   FP_S=<s>         relevé footprint toutes les <s> secondes (série externe, identique avec et sans sonde) ;
#   RELEVE_S=<s>     vmmap --summary (et heap si STRIDES_HEAP=1) toutes les <s> secondes, au lieu de 120/300/590 s ;
#   STRIDES_MSL=lite|full  lance le jeu avec MallocStackLogging (piles des allocations du malloc système) ;
#   MEMGRAPH_AT="t1 t2"    leaks --outputGraph à ces instants (graphe mémoire .memgraph, à comparer par heap --diffFrom
#                    et malloc_history) ; le jeu est suspendu le temps de l'écriture (noté dans banc.log).
#   SCENARIO=<id>    passe EN JEU : rejoue le scénario <id> (outil hors Shipping, emplacement strides_scenario, jamais la
#                    sauvegarde du joueur), en boucle si SCENARIO_BOUCLE=1 (-StridesScenarioLoop).
# Les instants sont comptés en temps réel depuis le lancement (les relevés prennent du temps : pas de dérive).
set -u
APP=${1:?app}; OUT=${2:?dossier}; LAB=${3:?passe}; DUR=${4:?secondes}; shift 4
# Exécutable lu dans Info.plist (Development : StridesGrandTour ; Shipping : StridesGrandTour-Mac-Shipping).
BIN=$APP/Contents/MacOS/$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' $APP/Contents/Info.plist 2>/dev/null || echo StridesGrandTour)
D=$OUT/$LAB; mkdir -p $D
B=$D/banc.log
S=${0:A:h}
log() { print -r -- "$(date '+%H:%M:%S') $*" | tee -a $B; }
for v in /Users/julien $OUT; do
  libre=$(df -g $v | awk 'NR==2{print $4}')
  (( libre < 8 )) && { log "PAUSE : moins de 8 Go libres sur $v ($libre Go)"; exit 3; }
done
pgrep -f "MacOS/UnrealEditor /" >/dev/null && { log "REFUS : un éditeur tourne"; exit 4; }
pgrep -f "MacOS/StridesGrandTour" >/dev/null && { log "REFUS : un paquet du jeu tourne déjà"; exit 4; }
log "swap : $(sysctl -n vm.swapusage)"
# Repère de date pour les rapports de plantage de CETTE passe (voir la fin).
MARK=$D/.debut-passe; : > $MARK
log "lancement $LAB ($DUR s) : $BIN $*"
# Pas de -NSAppSleepDisabled YES ici : le jeu prendrait « YES » pour la carte à ouvrir (constaté). La priorité des fils
# est relevée à chaque relevé footprint (prio-<t>s.txt) : une majorité de fils à 4 signale l'App Nap (mesure faussée).
I="$HOME/Library/Containers/com.strides.equestriantour/Data/Library/Application Support/Epic/StridesGrandTour/Saved/MesureM1/$LAB"; mkdir -p "$I"
typeset -a SOPT
if [[ ${SONDE:-1} == 0 ]]; then SOPT=(-StridesMemProbe=0); else SOPT=(-StridesMemProbe=1 "-StridesMemProbeDir=$I"); fi
if [[ -n ${SCENARIO:-} ]]; then
  SOPT+=("-StridesScenario=$SCENARIO" "-StridesScenarioOut=$I/scenario" -UseFixedTimeStep -FPS=30)
  [[ ${SCENARIO_BOUCLE:-0} == 1 ]] && SOPT+=(-StridesScenarioLoop)
fi
typeset -a ENVV
[[ -n ${STRIDES_MSL:-} ]] && ENVV=(MallocStackLogging=${STRIDES_MSL})
log "options du banc : ${SOPT[*]} ${ENVV[*]}"
env ${ENVV[@]} "$BIN" -windowed -ResX=1280 -ResY=720 "-abslog=$I/jeu.log" ${SOPT[@]} "$@" </dev/null >/dev/null 2>&1 &
PID=$!
log "pid $PID"
CRC_LIES=""
T0=$SECONDS
FIXES=(30 60 120 300 590)
prochain_fp=${FP_S:-0}; prochain_rel=${RELEVE_S:-0}
typeset -A FAIT
releve_fp() { footprint $PID > $D/footprint-${1}s.txt 2>&1
  ps -M -p $PID | awk 'NR>1{for(i=1;i<=NF;i++) if($i ~ /^[0-9]+T?$/ && $(i-1) ~ /^[RSUTI]/){print $i; break}}' | sort | uniq -c > $D/prio-${1}s.txt; }
releve_vm() { vmmap --summary $PID > $D/vmmap-${1}s.txt 2>&1
  [[ ${STRIDES_HEAP:-0} == 1 ]] && heap --sortBySize $PID > $D/heap-${1}s.txt 2>&1; }
t=0
while (( t < DUR )); do
  /bin/sleep 5; t=$(( SECONDS - T0 ))
  if ! kill -0 $PID 2>/dev/null; then log "le jeu s'est arrêté seul à $t s"; break; fi
  # CrashReportClient lié au jeu : enfant du pid du jeu (le moteur le lance au plantage) ; noté pendant la passe.
  for c in $(pgrep -x CrashReportClient); do
    [[ $(ps -o ppid= -p $c 2>/dev/null | tr -d ' ') == $PID ]] && [[ " $CRC_LIES " != *" $c "* ]] && { CRC_LIES="$CRC_LIES $c"; log "CrashReportClient $c lancé par le jeu"; }
  done
  # Relevés fixes de la semaine 1 (footprint 30/60/120/300/590 s ; vmmap 120/300/590 s ; heap 120/590 s si STRIDES_HEAP=1).
  for f in $FIXES; do
    if (( t >= f )) && [[ -z ${FAIT[fp$f]:-} ]]; then FAIT[fp$f]=1; releve_fp $f
      if [[ -z ${RELEVE_S:-} ]]; then
        (( f == 120 || f == 300 || f == 590 )) && vmmap --summary $PID > $D/vmmap-${f}s.txt 2>&1
        [[ ${STRIDES_HEAP:-0} == 1 ]] && (( f == 120 || f == 590 )) && heap --sortBySize $PID > $D/heap-${f}s.txt 2>&1
      fi
    fi
  done
  if [[ -n ${FP_S:-} ]] && (( t >= prochain_fp )); then releve_fp $(( prochain_fp )); (( prochain_fp += FP_S )); fi
  if [[ -n ${RELEVE_S:-} ]] && (( t >= prochain_rel )); then a=$SECONDS; releve_vm $(( prochain_rel )); log "relevé vmmap/heap à $prochain_rel s ($(( SECONDS - a )) s)"; (( prochain_rel += RELEVE_S )); fi
  for m in ${=MEMGRAPH_AT:-}; do
    if (( t >= m )) && [[ -z ${FAIT[mg$m]:-} ]]; then FAIT[mg$m]=1; a=$SECONDS
      leaks --outputGraph=$D/graphe-${m}s.memgraph $PID > $D/leaks-${m}s.txt 2>&1
      log "graphe mémoire à $m s ($(( SECONDS - a )) s, jeu suspendu pendant l'écriture)"
    fi
  done
  if (( t >= 90 )) && [[ -z ${FAIT[cap]:-} ]]; then FAIT[cap]=1
    W=$(swift $S/../partie-manuelle/wins.swift StridesGrandTour 2>/dev/null | awk '$3==0{print $1; exit}')
    PY=/Users/julien/.local/share/uv/python/cpython-3.11.16-macos-aarch64-none/bin/python3.11
    if [[ -n $W && -x $PY ]]; then
      launchctl remove com.tom.m1-capture 2>/dev/null
      launchctl submit -l com.tom.m1-capture -- $PY -I -c "import subprocess; subprocess.run(['/usr/sbin/screencapture','-x','-o','-l','$W','-t','jpg','$D/capture-90s.jpg'])"
      /bin/sleep 4; launchctl remove com.tom.m1-capture 2>/dev/null
      [[ -s $D/capture-90s.jpg ]] && log "capture de la fenêtre $W" || log "capture impossible"
    fi
  fi
done
if kill -0 $PID 2>/dev/null; then
  kill -TERM $PID
  for i in {1..30}; do kill -0 $PID 2>/dev/null || break; /bin/sleep 1; done
  kill -0 $PID 2>/dev/null && { log "SIGKILL"; kill -KILL $PID; }
fi
wait $PID 2>/dev/null
rc=$?
/bin/sleep 1
for f in "$I"/*(N); do mv "$f" $D/; done; rmdir "$I" 2>/dev/null
log "fin $LAB, code $rc ; fichiers : $(ls $D | tr '\n' ' ')"
# Plantage : nom de processus exact (correction finale 2 : « pgrep -f » trouvait aussi « CrashReports » dans les arguments
# d'autres processus, fausse alerte) ET nouveau rapport .ips du jeu daté de cette passe.
# Semaine 2 (lot S1) : un CrashReportClient n'est signalé que s'il est lié au jeu (lancé par son pid pendant la passe, ou
# dont les arguments désignent le jeu) ; un CrashReportClient d'un autre programme (autre jeu, éditeur) est noté à part.
ips=$(find ~/Library/Logs/DiagnosticReports -maxdepth 1 -name 'StridesGrandTour*' -newer $MARK 2>/dev/null | tr '\n' ' ')
for c in $(pgrep -x CrashReportClient); do
  args=$(ps -o args= -p $c 2>/dev/null)
  if [[ " $CRC_LIES " == *" $c "* || $args == *StridesGrandTour* || $args == *equestriantour* ]]; then
    log "ATTENTION : CrashReportClient $c lié au jeu"
  else
    log "note : CrashReportClient $c présent, sans lien avec le jeu (parent $(ps -o ppid= -p $c 2>/dev/null | tr -d ' ')), ignoré"
  fi
done
[[ -n $CRC_LIES ]] && log "ATTENTION : CrashReportClient lancé par le jeu pendant la passe :$CRC_LIES"
[[ -n $ips ]] && log "ATTENTION : rapport de plantage du jeu pendant la passe : $ips"
[[ $rc -ne 0 && $rc -ne 143 && -z $ips ]] && log "note : code $rc sans rapport de plantage"
exit 0
