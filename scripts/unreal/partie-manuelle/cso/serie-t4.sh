#!/bin/zsh
# serie-t4.sh <dossier> <première> <dernière> : série de parties du Prix STRIDES jouées par l'agent (lot T4, pilote v5)
# dans le paquet Development builds/t1, pilote pilote-t4.py (entrées injectées au SEUL pid du jeu, garde avant chaque
# rafale ; voir l'en-tête du pilote). Chaque partie : relance du paquet avec la sauvegarde de l'étape P (relancer-t4.sh),
# plan plan-t4.txt (dégagement du départ, épreuve lancée exigée), puis copie du relevé, du journal du jeu et du résultat (bilan / Éliminé / ni l'un ni l'autre).
# La sauvegarde de Julien est sauvegardée avant la série et REMISE à la fin (md5 contrôlé), même en cas d'arrêt.
set -u
# Chemin absolu obligatoire : le pilote tourne en job launchd (dossier courant « / ») ; un chemin relatif le faisait
# échouer en boucle avant toute entrée (constaté le 29/11, 14:50).
OUT=${1:?dossier}; OUT=${OUT:A}; A=${2:-1}; Z=${3:-6}
H=${0:A:h}
SG=~/Library/Containers/com.strides.equestriantour/Data/Library/Application\ Support/Epic/StridesGrandTour/Saved/SaveGames
TMPD=~/Library/Containers/com.strides.equestriantour/Data/tmp
GAMELOG=~/Library/Containers/com.strides.equestriantour/Data/Library/Logs/StridesGrandTour/StridesGrandTour.log
mkdir -p $OUT/sauvegarde-julien
[[ -f $OUT/sauvegarde-julien/strides_main.sav ]] || cp -p "$SG"/strides_main.sav $OUT/sauvegarde-julien/
REF=$(md5 -q $OUT/sauvegarde-julien/strides_main.sav)
remettre() {
  p=$(pgrep -xn StridesGrandTour); [[ -n $p ]] && { kill -TERM $p; for i in {1..30}; do pgrep -x StridesGrandTour >/dev/null || break; /bin/sleep 1; done; }
  cp -p $OUT/sauvegarde-julien/strides_main.sav "$SG"/strides_main.sav
  print "sauvegarde de Julien remise : $(md5 -q "$SG"/strides_main.sav) (attendu $REF)" | tee -a $OUT/serie.log
}
trap remettre EXIT
trap 'exit 130' INT TERM  # un arrêt demandé arrête la série (la sauvegarde est remise par le piège EXIT)
for n in {$A..$Z}; do
  for v in /Users/julien $OUT; do
    libre=$(df -g $v | awk 'NR==2{print $4}'); (( libre < 8 )) && { print "PAUSE : moins de 8 Go libres sur $v" | tee -a $OUT/serie.log; exit 3; }
  done
  D=$OUT/partie$n; mkdir -p $D
  print "$(date '+%H:%M:%S') partie $n : swap $(sysctl -n vm.swapusage | awk '{print $6}') charge $(sysctl -n vm.loadavg | awk '{print $2}')" | tee -a $OUT/serie.log
  zsh $H/relancer-t4.sh t4-partie$n > $D/relance.log 2>&1
  zsh $H/jouer-t4.sh $H/plan-t4.txt $D $TMPD/t4-partie$n.csv > /dev/null 2>&1
  p=$(pgrep -xn StridesGrandTour); [[ -n $p ]] && { kill -TERM $p; for i in {1..30}; do pgrep -x StridesGrandTour >/dev/null || break; /bin/sleep 1; done; }
  cp $GAMELOG $D/journal-jeu.log 2>/dev/null; mv $TMPD/t4-partie$n.csv $D/releve-os.csv 2>/dev/null
  r=$(grep -o "Strides épreuve : bilan « [^»]*»" $D/journal-jeu.log | tail -1)
  nref=$(grep -c "obstacle:refusal" $D/journal-jeu.log); nsaut=$(grep -c "^.* SAUT " $D/drive.log); nrep=$(grep -c "reprise : face" $D/drive.log)
  print "$(date '+%H:%M:%S') partie $n : ${r:-pas de bilan} ; refus au journal $nref ; appuis SAUT $nsaut ; reprises $nrep ; $(grep 'course fin' $D/drive.log | cut -c10-) ; $(grep 'T4 :' $D/drive.log | cut -c10-) ; charge fin $(sysctl -n vm.loadavg | awk '{print $2}')" | tee -a $OUT/serie.log
done
