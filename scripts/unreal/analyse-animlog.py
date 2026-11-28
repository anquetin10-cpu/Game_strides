#!/usr/bin/env python3
"""Mesures de l'étape A (animations du personnage) sur le relevé des os du paquet (-StridesAnimLog=<fichier.csv>, hors
Shipping : AStridesRider::WriteAnimLog). Une ligne par image : temps, mode (pied / selle), vitesse, positions monde (cm)
des mains, talons, têtes du métatarse, bassin, genoux, coudes, tête ; appui et pied tenu au sol ; siège du cheval.

Mesures (seuils de l'étape A) :
  - à pied, marche (0,5 à 2,2 m/s) : opposition bras / jambes, part des images où l'avance (axe de l'acteur) main gauche −
    main droite et genou gauche − genou droit sont de signes contraires (relevé aussi avec les pieds) (images au croisement : pieds < 5 cm ou mains < 3 cm,
    exclues et comptées) ; seuil 95 % ;
  - course (≥ 2,2 m/s) : corrélation des deux avances (−1 = opposition parfaite) ;
  - pose figée : plus longue durée en mouvement (vitesse > 0,3 m/s) où aucun point de bras ni de jambe ne bouge de plus de
    1 cm dans le repère de l'acteur (à pied) ou du siège (en selle) ; seuil 0,5 s ;
  - glissement d'un pied posé : déplacement horizontal cumulé, sur un appui, du point du pied au contact (le plus bas du
    talon et de la tête du métatarse) ; seuil 2 cm ;
  - en selle, par allure : amplitude verticale et longitudinale du bassin par rapport au siège, amplitude des mains et de
    la tête par rapport au siège, rotation ajoutée au bassin (bassin vivant).
Usage : analyse-animlog.py <relevé.csv> [--debut=s] [--fin=s] [--json=sortie.json]
"""
import csv, json, math, sys


def arg(k, d=None):
    for a in sys.argv[2:]:
        if a.startswith('--%s=' % k):
            return a.split('=', 1)[1]
    return d


rows = []
with open(sys.argv[1], newline='') as f:
    for r in csv.DictReader(f):
        try:
            rows.append({k: (v if k == 'mode' else float(v)) for k, v in r.items()})
        except (TypeError, ValueError):
            continue
t0, t1 = float(arg('debut', '-1e9')), float(arg('fin', '1e9'))
rows = [r for r in rows if t0 <= r['t'] <= t1]


def P(r, n):
    return (r[n + '_x'], r[n + '_y'], r[n + '_z'])


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def norm(a):
    return math.sqrt(dot(a, a))


def local(r, p):
    # Repère de l'acteur (cm) : avant, droite, haut.
    y = math.radians(r['yaw'])
    f = (math.cos(y), math.sin(y), 0.0)
    rt = (-math.sin(y), math.cos(y), 0.0)
    d = sub(p, (r['ax'], r['ay'], r['az']))
    return (dot(d, f), dot(d, rt), d[2])


LIMBS = ['hand_l', 'hand_r', 'elbow_l', 'elbow_r', 'knee_l', 'knee_r', 'heel_l', 'heel_r', 'ball_l', 'ball_r']
out = {'images': len(rows)}
foot = [r for r in rows if r['mode'] == 'pied']
ride = [r for r in rows if r['mode'] == 'selle']
if rows:
    dts = [r['dt'] for r in rows if r['dt'] > 0]
    out['images_par_seconde'] = round(len(dts) / sum(dts), 1) if dts else 0
    out['duree_s'] = round(rows[-1]['t'] - rows[0]['t'], 2)

# ---- À pied
if foot:
    wk = dict(n=0, opp=0, amb=0, pd=0, po=0)
    sxy = sxx = syy = 0.0
    runN = 0
    frozen = longest = 0.0
    prev = None
    slides = []
    cur = [0.0, 0.0]
    last = [None, None]
    lastpt = [-1, -1]
    waslk = [False, False]
    maxjump = 0.0
    jumpt = None
    lastA = None
    for r in foot:
        A = (r['ax'], r['ay'], r['az'])
        if lastA is not None and math.hypot(A[0] - lastA[0], A[1] - lastA[1]) > 50:
            # Personnage déplacé d'un coup (descente de cheval, reprise) : appuis et images précédentes oubliés.
            prev = None
            cur = [0.0, 0.0]
            last = [None, None]
            waslk = [False, False]
        lastA = A
        v = r['speed']
        y = math.radians(r['yaw'])
        F = (math.cos(y), math.sin(y), 0.0)
        dh = dot(sub(P(r, 'hand_l'), P(r, 'hand_r')), F) / 100
        df = dot(sub(P(r, 'knee_l'), P(r, 'knee_r')), F) / 100  # jambe = cuisse (genou)
        dp = dot(sub(P(r, 'ball_l'), P(r, 'ball_r')), F) / 100  # pieds, relevés à part
        if 0.5 < v < 2.2:
            wk['n'] += 1
            if abs(df) < 0.05 or abs(dh) < 0.03:
                wk['amb'] += 1
            elif dh * df < 0:
                wk['opp'] += 1
            if abs(dp) >= 0.05 and abs(dh) >= 0.03:
                wk['pd'] += 1
                wk['po'] += dh * dp < 0
        elif v >= 2.2:
            runN += 1
            sxy += dh * df
            sxx += dh * dh
            syy += df * df
        L = [local(r, P(r, n)) for n in LIMBS]
        if prev is not None and r['dt'] > 0:
            mx = max(norm(sub(a, b)) for a, b in zip(L, prev))
            ex = mx - (10 + 250 * v * r['dt'])  # au-delà d'un pied en suspension
            if ex > maxjump:
                maxjump, jumpt = ex, r['t']
            if v > 0.3 and mx < 1.0:
                frozen += r['dt']
            else:
                frozen = 0.0
            longest = max(longest, frozen)
        prev = L
        for s, side in enumerate('lr'):
            lk = r['stance_' + side] > 0.5 and r['locked_' + side] > 0.5
            he, ba = P(r, 'heel_' + side), P(r, 'ball_' + side)
            pt = 1 if ba[2] < he[2] else 0
            c = ba if pt else he
            if lk and waslk[s] and lastpt[s] == pt and last[s] is not None:
                cur[s] += math.hypot(c[0] - last[s][0], c[1] - last[s][1])
            elif not lk:
                if waslk[s] and cur[s] > 0:
                    slides.append(cur[s])
                cur[s] = 0.0
            last[s] = c
            lastpt[s] = pt
            waslk[s] = lk
    dec = wk['n'] - wk['amb']
    slides.sort()
    out['pied'] = {
        'images': len(foot),
        'marche_images': wk['n'],
        'opposition_pct': round(100 * wk['opp'] / dec, 1) if dec else None,
        'opposition_detail': '%d / %d images retenues, %d au croisement' % (wk['opp'], dec, wk['amb']),
        'course_images': runN,
        'course_correlation': round(sxy / math.sqrt(sxx * syy), 2) if sxx > 0 and syy > 0 else None,
        'pose_figee_max_s': round(longest, 3),
        'appuis': len(slides),
        'glissement_max_cm': round(slides[-1], 2) if slides else None,
        'glissement_p95_cm': round(slides[int(0.95 * (len(slides) - 1))], 2) if slides else None,
        'saut_os_au_dela_suspension_cm': round(maxjump, 2),
        'saut_os_t': jumpt,
        'opposition_pieds_pct': round(100 * wk['po'] / wk['pd'], 1) if wk['pd'] else None,
        'vitesse_max_ms': round(max(r['speed'] for r in foot), 2),
    }

# ---- En selle
if ride:
    gaits = {}
    for r in ride:
        g = 'saut' if r['jump'] > 0.5 else {0: 'arret', 1: 'pas', 2: 'trot', 3: 'galop', 4: 'grand galop'}.get(int(r['gait']), str(r['gait']))
        gaits.setdefault(g, []).append(r)
    res = {}
    for g, rs in gaits.items():
        rel = {n: [sub(P(r, n), (r['seat_x'], r['seat_y'], r['seat_z'])) for r in rs] for n in ['pelvis', 'hand_l', 'head', 'knee_l']}

        def amp(vals, i):
            xs = [v[i] for v in vals]
            return round(max(xs) - min(xs), 2) if xs else 0

        frozen = longest = 0.0
        prev = None
        for r in rs:
            L = [sub(P(r, n), (r['seat_x'], r['seat_y'], r['seat_z'])) for n in LIMBS]
            if prev is not None and r['dt'] > 0:
                mx = max(norm(sub(a, b)) for a, b in zip(L, prev))
                if r['horse_speed'] > 0.3 and mx < 1.0:
                    frozen += r['dt']
                else:
                    frozen = 0.0
                longest = max(longest, frozen)
            prev = L
        res[g] = {
            'images': len(rs),
            'vitesse_moy_ms': round(sum(r['horse_speed'] for r in rs) / len(rs), 2),
            'bassin_amplitude_verticale_cm': amp(rel['pelvis'], 2),
            'bassin_amplitude_horizontale_cm': round(max(amp(rel['pelvis'], 0), amp(rel['pelvis'], 1)), 2),
            'main_amplitude_verticale_cm': amp(rel['hand_l'], 2),
            'tete_amplitude_verticale_cm': amp(rel['head'], 2),
            'genou_amplitude_verticale_cm': amp(rel['knee_l'], 2),
            'rotation_bassin_ajoutee_max_deg': round(max(r['pelvis_delta_deg'] for r in rs), 2),
            'pose_figee_max_s': round(longest, 3),
        }
    out['selle'] = res

js = json.dumps(out, ensure_ascii=False, indent=1)
print(js)
if arg('json'):
    open(arg('json'), 'w').write(js + '\n')
