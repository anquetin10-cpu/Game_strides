#!/bin/zsh
# jouer-t4.sh <plan> <dossier> <relevé> : pilote-t4.py dans un job launchd transitoire (seul ce python est autorisé à
# poster des événements et à capturer l'écran) ; le job est retiré à la fin. Le pilote est copié hors dépôt (t4/outils).
P=/Users/julien/.local/share/uv/python/cpython-3.11.16-macos-aarch64-none/bin/python3.11
O=/Volumes/Stockage-Qualification/Mac-Mini-Migration/Active-Projects/grand-tour-unreal/.ue-cache/travail/livraison/t4/outils
mkdir -p $O; cp -p ${0:A:h}/pilote-t4.py ${0:A:h}/trace-pole.json $O/
LOG=$2/drive.log; mkdir -p $2
launchctl remove com.tom.gt-t4 2>/dev/null
before=$(wc -l < $LOG 2>/dev/null || echo 0)
launchctl submit -l com.tom.gt-t4 -- $P -I $O/pilote-t4.py $2 $1 $3
until grep -q "fin du plan\|ABANDON" <(tail -n +$((before+1)) $LOG 2>/dev/null); do sleep 1; done
sleep 1; launchctl remove com.tom.gt-t4; tail -n +$((before+1)) $LOG | tail -60
