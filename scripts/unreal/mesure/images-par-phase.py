# Lot M4 (mesure) : temps d'image de la sonde M1 (CSV memoire-*.csv) autour des repères « viewport » (redimensionnement)
# et par tranche de temps. Usage : python3 images-par-phase.py <csv> [tranche_s=15]
import csv, sys
rows = [l for l in open(sys.argv[1]) if not l.startswith('#')]
r = list(csv.DictReader(rows))
step = float(sys.argv[2]) if len(sys.argv) > 2 else 15
for x in r:
    if x['phase'] == 'viewport': print(f"t={float(x['t_s']):.1f} s : viewport {int(x['index'])//10000} x {int(x['index'])%10000}")
s = [x for x in r if x['phase'] == 'echantillon']
t0 = 0
while s and t0 < float(s[-1]['t_s']):
    b = [x for x in s if t0 <= float(x['t_s']) < t0 + step]
    if b:
        n = sum(int(x['frames']) for x in b); dur = len(b)
        g = lambda k: sum(float(x[k]) for x in b) / len(b)
        print(f"{t0:5.0f}-{t0+step:<5.0f} s : {n/dur:5.1f} i/s, image {g('frame_ms_mean'):6.1f} ms (max {max(float(x['frame_ms_max']) for x in b):6.1f}), jeu {g('game_ms'):5.1f}, rendu {g('render_ms'):5.1f}, GPU {g('gpu_ms'):5.1f} ms")
    t0 += step
