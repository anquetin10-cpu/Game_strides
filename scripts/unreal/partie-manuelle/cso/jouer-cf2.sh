#!/bin/zsh
# jouer-cf2.sh <plan> <dossier> <relevé> : pilote-cf2.py dans un job launchd transitoire (seul ce python est autorisé à
# poster des événements et à capturer l'écran) ; le job est retiré à la fin.
P=/Users/julien/.local/share/uv/python/cpython-3.11.16-macos-aarch64-none/bin/python3.11
LOG=$2/drive.log; mkdir -p $2
launchctl remove com.tom.gt-cf2 2>/dev/null
before=$(wc -l < $LOG 2>/dev/null || echo 0)
launchctl submit -l com.tom.gt-cf2 -- $P -I /Volumes/Stockage-Qualification/Mac-Mini-Migration/Active-Projects/grand-tour-unreal/.ue-cache/travail/livraison/cf2/outils/pilote-cf2.py $2 $1 $3
until grep -q "fin du plan\|ABANDON" <(tail -n +$((before+1)) $LOG 2>/dev/null); do sleep 1; done
sleep 1; launchctl remove com.tom.gt-cf2; tail -n +$((before+1)) $LOG | tail -60
