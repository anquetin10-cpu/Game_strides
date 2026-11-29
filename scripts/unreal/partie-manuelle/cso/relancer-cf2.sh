#!/bin/zsh
# relancer-cf2.sh <nom du relevé> : arrête NOTRE paquet (builds/cf2), remet la sauvegarde de l'étape P (en selle près du Pôle), relance.
SG=~/Library/Containers/com.strides.equestriantour/Data/Library/Application\ Support/Epic/StridesGrandTour/Saved/SaveGames
p=$(pgrep -xn StridesGrandTour); [[ -n $p ]] && { kill -TERM $p; for i in {1..30}; do pgrep -x StridesGrandTour >/dev/null || break; /bin/sleep 1; done; }
cp /Volumes/Stockage-Qualification/Mac-Mini-Migration/Active-Projects/grand-tour-unreal/.ue-cache/travail/livraison/ctrl-P/sauvegardes/avant-relance.sav "$SG"/strides_main.sav
cd /Volumes/Stockage-Qualification/Mac-Mini-Migration/Active-Projects/grand-tour-unreal/.ue-cache/travail/livraison/builds/cf2/staged-Development/Mac/StridesGrandTour.app/Contents/MacOS
nohup ./StridesGrandTour -StridesAnimLog=/Users/julien/Library/Containers/com.strides.equestriantour/Data/tmp/$1.csv -windowed -resx=1280 -resy=720 -nosound >/dev/null 2>&1 &
/bin/sleep 40
/Volumes/Stockage-Qualification/Mac-Mini-Migration/Active-Projects/grand-tour-unreal/.ue-cache/travail/livraison/outils/garde $(pgrep -xn StridesGrandTour)
