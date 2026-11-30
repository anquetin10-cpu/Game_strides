#!/bin/zsh
# Semaine 3, lot T2 (essai hybride text-first) : régénère la DataTable des textes fixes de l'écran titre
# (Content/Generated/DT_TitleScreen.uasset) depuis la source versionnée Content/Data/title_screen.json, par le commandlet
# StridesTitleData de l'éditeur (validation StridesCore/TitleScreen : erreurs lisibles, sortie 1, rien d'écrit).
# Usage : zsh scripts/unreal/donnees/generer-titre.sh <dossier de travail> [--deux] [--source=<json>]
#   --deux : génère deux fois et compare les octets du .uasset et les valeurs relues (déterminisme).
# Le dossier de travail (hors dépôt, ex. .ue-cache/travail/livraison/t2) reçoit journaux et relevés. Une seule instance
# d'éditeur à la fois ; garde disque : refus sous 8 Go libres sur le SSD interne ou sur le disque du projet.
set -u
zmodload zsh/datetime
setopt pipefail
R=${0:A:h:h:h:h}
W=${1:?dossier de travail}; shift
DEUX=0; SRC=()
for a in "$@"; do case $a in --deux) DEUX=1;; --source=*) SRC=("-source=${a#--source=}");; *) echo "option inconnue : $a"; exit 2;; esac; done
E=/Volumes/Stockage-Qualification/Mac-Mini-Migration/Applications/UE_5.8/Engine
P=$R/unreal/StridesGrandTour/StridesGrandTour.uproject
OUT=$R/unreal/StridesGrandTour/Content/Generated/DT_TitleScreen.uasset
mkdir -p $W/journaux
for d in /Users/julien $R; do
  libre=$(df -k $d | awk 'NR==2{print int($4/1048576)}')
  (( libre < 8 )) && { echo "PAUSE : $libre Go libres sur $d (< 8 Go)"; exit 3; }
done
pgrep -x UnrealEditor >/dev/null && { echo "un éditeur tourne déjà : attendre"; exit 4; }
gen() {
  local n=$1 t0=$EPOCHREALTIME
  "$E/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" $P -run=StridesTitleData $SRC -dump=$W/dt-titre-$n.json \
    -unattended -nullrhi -nosplash -trace=none -abslog=$W/journaux/generer-titre-$n.log -NSAppSleepDisabled YES </dev/null >/dev/null 2>&1
  local rc=$?
  printf 'génération %s : code %d, %.1f s\n' $n $rc $(( EPOCHREALTIME - t0 ))
  grep -E "LogStridesTitleData: (Error|Display)" $W/journaux/generer-titre-$n.log | sed 's/^.*LogStridesTitleData: /  /'
  return $rc
}
gen 1 || exit 1
[[ -f $OUT ]] && { shasum -a 256 $OUT | sed 's/^/  /'; cp $OUT $W/DT_TitleScreen-1.uasset; }
if (( DEUX )); then
  gen 2 || exit 1
  shasum -a 256 $OUT | sed 's/^/  /'
  cmp -s $OUT $W/DT_TitleScreen-1.uasset && echo "déterminisme : mêmes octets" || echo "déterminisme : OCTETS DIFFÉRENTS"
  cmp -s $W/dt-titre-1.json $W/dt-titre-2.json && echo "déterminisme : mêmes valeurs relues" || { echo "déterminisme : VALEURS DIFFÉRENTES"; exit 1; }
fi
