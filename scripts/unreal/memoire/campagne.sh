#!/bin/zsh
# Lot M1 : campagne de mesures mémoire du paquet Development Mac, sans entrée, une passe à la fois.
# Usage : zsh scripts/unreal/memoire/campagne.sh <StridesGrandTour.app> <dossier des mesures> [secondes=600] [répétitions=2]
# Configurations : base (jeu tel quel), llm (-llm), coll-off et coll-pertile (interrupteurs de DIAGNOSTIC du relief ;
# depuis la correction finale 1, le jeu cuit la collision une seule fois et pertile rejoue l'ancienne cuisson tuile par tuile ;
# StridesMemoryProbe.h), chacune avec et sans -llm. Les répétitions sont entrelacées (r1 de toutes, puis r2…).
# Analyse ensuite : python3 scripts/unreal/memoire/analyse.py <dossier des mesures>.
set -u
APP=${1:?app}; OUT=${2:?dossier}; DUR=${3:-600}; REP=${4:-2}
S=${0:A:h}
typeset -A OPTS
OPTS=(base "" llm "-llm" coll-off "-StridesTerrainCollision=off" coll-off-llm "-StridesTerrainCollision=off -llm"
      coll-pertile "-StridesTerrainCollision=pertile" coll-pertile-llm "-StridesTerrainCollision=pertile -llm")
ORDRE=(base llm coll-off coll-off-llm coll-pertile coll-pertile-llm)
for r in $(seq 1 $REP); do
  for c in $ORDRE; do
    [[ -f $OUT/$c-r$r/banc.log ]] && grep -q "^.* fin $c-r$r" $OUT/$c-r$r/banc.log && { echo "déjà fait : $c-r$r"; continue; }
    zsh $S/mesure-paquet.sh $APP $OUT $c-r$r $DUR ${=OPTS[$c]}
    rc=$?
    (( rc == 3 )) && { echo "PAUSE disque : campagne arrêtée"; exit 3; }
    /bin/sleep 10
  done
done
echo "campagne terminée"
