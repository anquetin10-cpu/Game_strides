#!/bin/zsh
# Semaine 3, lot T1 (unreal/docs/livraison/endurance-semaine3.md) : une session d'endurance du paquet Mac, mesure seulement.
# Usage : zsh scripts/unreal/mesure/endurance.sh <StridesGrandTour.app> <dossier> <étiquette> <secondes> [options du jeu…]
# S'appuie sur scripts/unreal/memoire/mesure-paquet.sh (un seul paquet à la fois, pause sous 8 Go libres, relevés
# footprint du système, journal, rapport de plantage), et ajoute, selon les variables d'environnement :
#   PLAN=<plan.txt>   partie jouée par l'agent : joueur-sur.py (entrées injectées au SEUL pid du jeu par CGEventPostToPid,
#                     garde avant chaque rafale : jeu au premier plan, aucune fenêtre système ; modificateurs à 0 ;
#                     captures de la seule fenêtre du jeu), lancé PLAN_APRES s (défaut 40) après le jeu, dans un job
#                     launchd transitoire (seul python autorisé à poster des événements), retiré à la fin ;
#   XCTRACE=1        temps d'image EXTERNE (aucun outil dans le jeu : utilisable en Shipping) : instrument Instruments
#                     « Metal Application » attaché au pid du jeu par fenêtres de XCTRACE_S s (défaut 30) aux instants
#                     XCTRACE_FENETRES (s depuis le lancement, défaut « 90 390 690 990 1290 1590 ») ; ~335 Mo par fenêtre de
#                     30 s (d'où l'échantillonnage) ; lire ensuite avec xctrace-images.py (une ligne par présentation
#                     d'image du jeu, ca-client-present-request). Les traces contiennent l'environnement du processus :
#                     jamais versionnées ;
#   PROTEGE=1         la sauvegarde de Julien (strides_main.sav du conteneur) est copiée dans <dossier>/<étiquette>/ puis
#                     rendue non modifiable (chflags uchg) pendant la session : le jeu ne peut pas l'écrire (ses écritures
#                     échouent) ; drapeau retiré à la fin et md5 avant/après comparés (banc.log).
# Variables de mesure-paquet.sh transmises telles quelles (SONDE, FP_S, RELEVE_S, SCENARIO, SCENARIO_BOUCLE…).
# Relève aussi les lignes pmset d'affichage de la période (pmset.txt) pour marquer une reconnexion HDMI.
# Règles du poste partagé : aucune autre fenêtre ni aucun autre processus touché ; seuls le jeu lancé par le banc, le job
# launchd et xctrace sont arrêtés à la fin.
set -u
export DEVELOPER_DIR=${DEVELOPER_DIR:-/Applications/Xcode.app/Contents/Developer}
APP=${1:?app}; OUT=${2:?dossier}; LAB=${3:?étiquette}; DUR=${4:?secondes}; shift 4
S=${0:A:h}; D=$OUT/$LAB; mkdir -p $D; B=$D/banc.log
PY=/Users/julien/.local/share/uv/python/cpython-3.11.16-macos-aarch64-none/bin/python3.11
SAV="$HOME/Library/Containers/com.strides.equestriantour/Data/Library/Application Support/Epic/StridesGrandTour/Saved/SaveGames/strides_main.sav"
log() { print -r -- "$(date '+%H:%M:%S') $*" | tee -a $B; }
T0=$(date '+%Y-%m-%d %H:%M:%S')
if [[ ${PROTEGE:-0} == 1 && -f $SAV ]]; then
  cp -p "$SAV" $D/strides_main.sav.copie; MD5A=$(md5 -q "$SAV")
  chflags uchg "$SAV" && log "sauvegarde de Julien protégée (uchg), md5 $MD5A, copie $D/strides_main.sav.copie"
fi
zsh $S/../memoire/mesure-paquet.sh $APP $OUT $LAB $DUR "$@" &
BANC=$!
# Charge du poste partagé (autres agents, navigateurs) toutes les 60 s : la mesure du temps d'image en dépend.
( while kill -0 $BANC 2>/dev/null; do
    print -r -- "$(date '+%H:%M:%S') $(uptime | sed 's/.*load averages*: //') | swap $(sysctl -n vm.swapusage | awk '{print $6}') | $(ps -Ao pcpu,comm -r | awk 'NR>1&&NR<=4{n=split($2,p,"/"); printf "%s %s ; ", $1, p[n]}')" >> $D/charge.txt
    /bin/sleep 60; done ) &
PID=""
for i in {1..60}; do PID=$(awk '/ pid [0-9]+$/{print $NF}' $B 2>/dev/null | tail -1); [[ -n $PID ]] && break; /bin/sleep 1; done
log "endurance : pid du jeu ${PID:-absent}"
XPID=""
if [[ ${XCTRACE:-0} == 1 && -n $PID ]]; then
  ( T0X=$SECONDS
    for f in ${=XCTRACE_FENETRES:-90 390 690 990 1290 1590}; do
      while (( SECONDS - T0X < f )); do kill -0 $PID 2>/dev/null || exit 0; /bin/sleep 2; done
      kill -0 $PID 2>/dev/null || exit 0
      print -r -- "$(date '+%H:%M:%S') fenêtre $f s" >> $D/xctrace.log
      xcrun xctrace record --instrument "Metal Application" --attach $PID --time-limit ${XCTRACE_S:-30}s \
        --output $D/trace-${f}s.trace --no-prompt >> $D/xctrace.log 2>&1
      print -r -- "$(date '+%H:%M:%S') xctrace code $? (fenêtre $f s)" >> $D/xctrace.log
    done ) &
  XPID=$!
  log "xctrace « Metal Application » : fenêtres de ${XCTRACE_S:-30} s à ${XCTRACE_FENETRES:-90 390 690 990 1290 1590} s"
fi
if [[ -n ${PLAN:-} && -n $PID ]]; then
  /bin/sleep ${PLAN_APRES:-40}
  launchctl remove com.tom.t1-drive 2>/dev/null
  launchctl submit -l com.tom.t1-drive -- /usr/bin/env STRIDES_PID=$PID STRIDES_PATIENCE=${STRIDES_PATIENCE:-1200} \
    $PY -I $S/../partie-manuelle/joueur-sur.py $D/partie $PLAN
  log "joueur lancé (plan $PLAN, pid du jeu $PID)"
fi
wait $BANC
launchctl remove com.tom.t1-drive 2>/dev/null
if [[ -n $XPID ]]; then
  # Constaté le 30/11 : un enregistrement peut rester bloqué (« ending recording », 0 % de CPU) après la fin du jeu ;
  # au-delà de 10 min, le xctrace de CE banc (attaché à CE pid) est arrêté (SIGINT puis SIGTERM), rien d'autre.
  for i in {1..120}; do kill -0 $XPID 2>/dev/null || break; /bin/sleep 5; done
  if kill -0 $XPID 2>/dev/null; then
    pkill -INT -f "xctrace record .*--attach $PID " ; /bin/sleep 20; pkill -TERM -f "xctrace record .*--attach $PID "
    log "xctrace bloqué après la fin du jeu : arrêté"
  fi
  wait $XPID 2>/dev/null
  log "xctrace : $(grep -c 'xctrace code 0 (fenêtre' $D/xctrace.log) fenêtre(s) terminée(s) sans erreur (à vérifier par xctrace-images.py)"
fi
if [[ ${PROTEGE:-0} == 1 && -f $SAV ]]; then
  chflags nouchg "$SAV"; MD5B=$(md5 -q "$SAV")
  [[ $MD5A == $MD5B ]] && log "sauvegarde de Julien inchangée (md5 $MD5B), drapeau uchg retiré" || log "ATTENTION : sauvegarde de Julien modifiée ($MD5A -> $MD5B) ; copie dans $D"
fi
pmset -g log | awk -v a="$T0" '{ if (($1" "$2) >= a) print }' | grep -E "Display|Wake|Sleep|PUIDS" | cut -c1-200 > $D/pmset.txt
log "fin endurance $LAB ; lignes pmset d'affichage : $(wc -l < $D/pmset.txt)"
