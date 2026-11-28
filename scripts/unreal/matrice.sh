#!/bin/zsh
# Matrice de fin de jalon du portage Unreal (plan de livraison, « Règles communes ») :
#   0) oracles du web à jour (export-epreuves, export-defis, export-missions, export-paris --check : données du cœur =
#      ce que le jeu web produit aujourd'hui) ;
#   1) ctest de toutes les cibles du cœur (unreal/core) ;
#   2) Automation « Strides » complet dans l'éditeur (-nullrhi) ;
#   3) contrôle des chaînes d'outils du binaire Shipping (lot J1-F) contre le témoin Development ;
#   et l'autotest de l'analyse mémoire du lot M1 (scripts/unreal/memoire/analyse.py --autotest).
# Usage : zsh scripts/unreal/matrice.sh <dossier de travail> <binaire Shipping> <binaire Development>
#   (npm run unreal:matrice -- <dossier> <Shipping> <Development>). Sortie non nulle au premier échec.
# Le dossier de travail reçoit le build du cœur et les journaux (hors dépôt, ex. .ue-cache/travail/livraison).
set -u
setopt pipefail
R=${0:A:h:h:h}
W=${1:?dossier de travail}; SHIP=${2:?binaire Shipping}; DEV=${3:?binaire Development}
E=/Volumes/Stockage-Qualification/Mac-Mini-Migration/Applications/UE_5.8/Engine
mkdir -p $W/journaux
echo "== Oracles du web"
(cd $R && npm run --silent unreal:oracles >/dev/null 2>$W/journaux/matrice-oracles.log) || { echo "oracles : écart (journal $W/journaux/matrice-oracles.log)"; exit 1; }
echo "oracles à jour"
echo "== Analyse mémoire (lot M1 : autotest de scripts/unreal/memoire/analyse.py)"
python3 $R/scripts/unreal/memoire/analyse.py --autotest || exit 1
echo "== ctest"
cmake -S $R/unreal/core -B $W/core-build >/dev/null && cmake --build $W/core-build -j8 >/dev/null && ctest --test-dir $W/core-build 2>&1 | tail -3 || exit 1
echo "== Automation Strides"
J=$W/journaux/matrice-automation.log
# Lot M1 : -NSAppSleepDisabled YES (domaine d'arguments de NSUserDefaults, ce processus seulement) : sans fenêtre (-nullrhi),
# macOS met l'éditeur en App Nap (fils à la priorité 4) et, sous charge, il reste bloqué au démarrage (constaté le 28/11).
"$E/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" $R/unreal/StridesGrandTour/StridesGrandTour.uproject \
  -ExecCmds="Automation RunTests Strides; Quit" -unattended -nullrhi -nosplash -trace=none -abslog=$J -NSAppSleepDisabled YES </dev/null >/dev/null 2>&1
grep -c "Result={Success}" $J | sed 's/^/succès : /'; grep -c "Result={Fail}" $J | sed 's/^/échecs : /'
grep -q "EXIT CODE: 0" $J || { echo "Automation : échec (journal $J)"; exit 1; }
echo "== Outils absents du Shipping"
python3 $R/scripts/unreal/check-shipping-tools.py $SHIP $DEV | tail -1 || exit 1
echo "matrice verte"
