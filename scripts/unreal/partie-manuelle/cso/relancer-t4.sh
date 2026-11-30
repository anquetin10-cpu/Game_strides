#!/bin/zsh
# relancer-t4.sh <nom du relevé> : arrête NOTRE paquet, remet la sauvegarde de l'étape P (en selle près du Pôle), relance le
# paquet Development builds/t1 (code du jeu identique à HEAD du lot T4 : aucun fichier de unreal/StridesGrandTour changé
# depuis 458b0926), avec -llm (contournement S4 du plantage du traceur LLM au lancement).
SG=~/Library/Containers/com.strides.equestriantour/Data/Library/Application\ Support/Epic/StridesGrandTour/Saved/SaveGames
L=/Volumes/Stockage-Qualification/Mac-Mini-Migration/Active-Projects/grand-tour-unreal/.ue-cache/travail/livraison
p=$(pgrep -xn StridesGrandTour); [[ -n $p ]] && { kill -TERM $p; for i in {1..30}; do pgrep -x StridesGrandTour >/dev/null || break; /bin/sleep 1; done; }
cp $L/ctrl-P/sauvegardes/avant-relance.sav "$SG"/strides_main.sav
cd $L/builds/t1/staged-Development/Mac/StridesGrandTour.app/Contents/MacOS
nohup ./StridesGrandTour -llm -StridesAnimLog=/Users/julien/Library/Containers/com.strides.equestriantour/Data/tmp/$1.csv -windowed -resx=1280 -resy=720 -nosound >/dev/null 2>&1 &
/bin/sleep 40
$L/outils/garde $(pgrep -xn StridesGrandTour)
