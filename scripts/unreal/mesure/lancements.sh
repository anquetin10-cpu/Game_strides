#!/bin/zsh
# Lot M4 (mesure, sans correction) : P1 « plantage au lancement » (EXC_BAD_ACCESS dans FMallocBinned3 → FLLMTracker::PopTag
# pendant -[NSApplication _handleAEOpenEvent:], 1 lancement sur 7 le 28/11). Lance N fois le paquet Mac comme le joueur
# (open, LaunchServices : même chemin que le plantage), sans AUCUNE entrée, garde le jeu <secondes> à l'écran titre, puis
# l'arrête (SIGTERM, SIGKILL après 30 s) ; relève pour chaque lancement : vivant ou non, rapport de plantage .ips nouveau
# (~/Library/Logs/DiagnosticReports, lu, jamais supprimé ni déplacé : copié), swap, charge, journal du jeu.
# Usage : zsh scripts/unreal/mesure/lancements.sh <StridesGrandTour.app> <dossier> <étiquette> <N> <secondes> [options du jeu…]
#   ex. : … base 20 40          … llm 20 40 -llm
# Écrit <dossier>/<étiquette>/lancements.csv, banc.log, run-<i>.log (journal du jeu), copies des .ips nouveaux.
# Règles du poste partagé : aucune entrée envoyée ; aucune fenêtre touchée (une boîte « a quitté de manière imprévue »
# laissée par un plantage reste ouverte : elle n'empêche pas les lancements suivants, elle est seulement relevée) ;
# un seul paquet à la fois ; pause si moins de 8 Go libres.
set -u
APP=${1:?app}; OUT=${2:?dossier}; LAB=${3:?étiquette}; N=${4:?N}; DUR=${5:?secondes}; shift 5
D=$OUT/$LAB; mkdir -p $D
B=$D/banc.log; CSV=$D/lancements.csv
DR=$HOME/Library/Logs/DiagnosticReports
CL="$HOME/Library/Containers/com.strides.equestriantour/Data/Library/Logs/StridesGrandTour"
log() { print -r -- "$(date '+%H:%M:%S') $*" | tee -a $B; }
[[ -s $CSV ]] || print "i,debut,pid,vivant_s,plante,ips,swap_mo,charge1,unc_ouverte,arret" > $CSV
for v in /Users/julien $OUT; do
  libre=$(df -g $v | awk 'NR==2{print $4}')
  (( libre < 8 )) && { log "PAUSE : moins de 8 Go libres sur $v ($libre Go)"; exit 3; }
done
pgrep -f "MacOS/UnrealEditor /" >/dev/null && { log "REFUS : un éditeur tourne"; exit 4; }
mkdir -p "$CL"
for i in $(seq 1 $N); do
  pgrep -f "StridesGrandTour.app/Contents/MacOS/StridesGrandTour" >/dev/null && { log "REFUS : un paquet du jeu tourne déjà"; exit 4; }
  ls $DR | grep -i '^StridesGrandTour' | sort > $D/.ips-avant
  swap=$(sysctl -n vm.swapusage | awk '{gsub("M","",$6); print $6}')
  charge=$(sysctl -n vm.loadavg | awk '{print $2}')
  swap=${swap/,/.}; charge=${charge/,/.}  # virgule décimale du système : le CSV garde des points
  debut=$(date '+%H:%M:%S')
  J="$CL/m4-$LAB-$i.log"
  open -n "$APP" --args "-abslog=$J" "$@"
  PID=""
  for k in {1..40}; do PID=$(pgrep -nf "StridesGrandTour.app/Contents/MacOS/StridesGrandTour"); [[ -n $PID ]] && break; /bin/sleep 0.25; done
  vivant=0; plante=0
  if [[ -z $PID ]]; then log "lancement $i : aucun processus vu"; plante=1
  else
    while (( vivant < DUR )); do
      /bin/sleep 1; (( vivant += 1 ))
      kill -0 $PID 2>/dev/null || { plante=1; break; }
    done
  fi
  arret=aucun
  if [[ -n $PID ]] && kill -0 $PID 2>/dev/null; then
    kill -TERM $PID; arret=TERM
    for k in {1..30}; do kill -0 $PID 2>/dev/null || break; /bin/sleep 1; done
    kill -0 $PID 2>/dev/null && { kill -KILL $PID; arret=KILL; }
  fi
  /bin/sleep 6
  ls $DR | grep -i '^StridesGrandTour' | sort > $D/.ips-apres
  nouveaux=$(comm -13 $D/.ips-avant $D/.ips-apres | tr '\n' ' ')
  for f in ${=nouveaux}; do cp -p "$DR/$f" $D/; done
  unc=$(swift ${0:A:h}/../partie-manuelle/wins.swift UserNotificationCenter 2>/dev/null | wc -l | tr -d ' ')
  [[ -f $J ]] && mv "$J" $D/run-$i.log
  print "$i,$debut,${PID:-0},$vivant,$plante,${nouveaux:-},$swap,$charge,$unc,$arret" >> $CSV
  log "lancement $i : pid ${PID:-?}, vivant $vivant s, planté $plante, ips [${nouveaux:-}], swap ${swap} Mo, charge $charge, fenêtres UNC $unc, arrêt $arret"
  /bin/sleep 4
done
# (fichiers .ips-avant/.ips-apres laissés : listes de noms, quelques octets)
log "fin $LAB : $(awk -F, 'NR>1 && $5==1' $CSV | wc -l | tr -d ' ') plantage(s) sur $(awk 'NR>1' $CSV | wc -l | tr -d ' ')"
