#!/usr/bin/env python3
"""Lot M3 : compare les exécutions d'un scénario déterministe (AStridesScenarioRunner).

Usage : python3 scripts/unreal/scenario/compare.py <scénario.json> <dossier des exécutions> [<id>]

Lit <dossier>/<id>-<n>.final.json et <id>-<n>.csv pour chaque exécution n trouvée, prend la première comme référence et
vérifie, pour les suivantes :
  - état final : cœur (épreuve, points, refus, chrono en ms, bilan, récompense, crédits, record, épisodes contre un
    obstacle, journal des obstacles, images jouées) à l'égalité stricte ; physique (x, z, cap, vitesse) dans la
    tolérance écrite dans le scénario (champ « tolerance ») ;
  - journal par image : même nombre d'images et, image par image, mêmes valeurs (écart maximal relevé par colonne ;
    les colonnes world_dt / world_t sont gardées pour le contrôle du pas fixe).
Sortie 0 si toutes les exécutions sont identiques à la référence (cœur strict, physique dans la tolérance), 1 sinon.
"""
import csv
import glob
import json
import math
import os
import re
import sys

CORE = ['frames', 'step', 'started', 'finished', 'eliminated', 'faults', 'refusals', 'timeFaults', 'next', 'attempt',
        'timeMs', 'result', 'reward', 'credits', 'reputation', 'record', 'stuckEpisodes', 'events']
PHYS = {'x': 'pos', 'z': 'pos', 'heading': 'heading', 'speed': 'speed'}


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    sc = json.load(open(sys.argv[1]))
    tol = {'pos': 0.05, 'heading': 0.01, 'speed': 0.05}
    tol.update(sc.get('tolerance', {}))
    sid = sys.argv[3] if len(sys.argv) > 3 else sc['id']
    d = sys.argv[2]
    runs = sorted(int(m.group(1)) for f in glob.glob(os.path.join(d, f'{sid}-*.final.json'))
                  if (m := re.search(r'-(\d+)\.final\.json$', f)))
    if len(runs) < 2:
        print(f'au moins deux exécutions attendues dans {d} ({len(runs)} trouvée(s))')
        return 1
    fin = {n: json.load(open(os.path.join(d, f'{sid}-{n}.final.json'))) for n in runs}
    rows = {n: list(csv.reader(open(os.path.join(d, f'{sid}-{n}.csv')))) for n in runs}
    ref = runs[0]
    bad = 0
    head = rows[ref][0]
    skip = {'world_dt', 'world_t'}
    for n in runs[1:]:
        ecarts = []
        for k in CORE:
            if fin[n].get(k) != fin[ref].get(k):
                ecarts.append(f'{k} : {fin[n].get(k)!r} ≠ {fin[ref].get(k)!r}')
        phys = {}
        for k, t in PHYS.items():
            a, b = fin[n][k], fin[ref][k]
            e = abs(math.remainder(a - b, 2 * math.pi)) if k == 'heading' else abs(a - b)
            phys[k] = e
            if not e <= tol[t]:
                ecarts.append(f'{k} : écart {e:.3g} > tolérance {tol[t]}')
        # Journal par image.
        if len(rows[n]) != len(rows[ref]):
            ecarts.append(f'journal : {len(rows[n]) - 1} images ≠ {len(rows[ref]) - 1}')
        diff_cols = {}
        for ra, rb in zip(rows[n][1:], rows[ref][1:]):
            for i, c in enumerate(head):
                if c in skip or i >= len(ra) or i >= len(rb) or ra[i] == rb[i]:
                    continue
                try:
                    e = abs(float(ra[i]) - float(rb[i]))
                except ValueError:
                    e = float('inf')
                diff_cols[c] = max(diff_cols.get(c, 0), e)
        dt = {round(float(r[head.index('world_dt')]), 6) for r in rows[n][2:]} if 'world_dt' in head else set()
        etat = 'IDENTIQUE' if not ecarts else 'ÉCART'
        bad += bool(ecarts)
        print(f'exécution {n} contre {ref} : {etat} ; écart physique max x {phys["x"]:.3g} m, z {phys["z"]:.3g} m, '
              f'cap {phys["heading"]:.3g} rad, vitesse {phys["speed"]:.3g} m/s ; journal : '
              + ('identique image par image' if not diff_cols else 'colonnes différentes ' + ', '.join(f'{c} (max {v:.3g})' for c, v in diff_cols.items()))
              + (f' ; pas du moteur {sorted(dt)}' if dt else ''))
        for e in ecarts:
            print('   ', e)
    r = fin[ref]
    print(f'référence {ref} : arrivée {r["finished"]}, éliminé {r["eliminated"]}, {r["faults"]} point(s), {r["refusals"]} refus, '
          f'chrono {r["timeMs"]} ms, bilan « {r["result"]} », récompense « {r["reward"]} », record {r["record"]}, '
          f'{r["frames"]} images')
    print(f'{len(runs)} exécutions, {bad} différente(s) de la référence')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
