#!/usr/bin/env python3
"""Lot M1 : analyse des relevés de la sonde mémoire (StridesMemoryProbe) du paquet Strides Grand Tour.

Usage :
  python3 scripts/unreal/memoire/analyse.py <dossier des mesures> [--sortie <dossier>] [--reglages <memoire.json>]
  python3 scripts/unreal/memoire/analyse.py --autotest
  python3 scripts/unreal/memoire/analyse.py --attribution <dossier des mesures> [--sortie <dossier>] [--depuis <s>]

Mode --attribution (semaine 2, lot S1, croissance lente) : lit les relevés du SYSTÈME de chaque passe (footprint-<t>s.txt,
vmmap-<t>s.txt, heap-<t>s.txt du banc mesure-paquet.sh), donc aussi les passes SANS la sonde, et calcule la pente
(régression linéaire, Mo/min, à partir de --depuis, défaut 300 s) de l'empreinte totale, de chaque catégorie footprint,
de chaque région vmmap (sale + échangée) et de chaque classe du tas (heap). Écrit attribution.md, attribution.json et
les courbes releves-empreinte-temps.png (empreinte du système, toutes passes) et releves-<passe>.png (catégories qui
montent le plus).

Le dossier des mesures contient un sous-dossier par passe (<configuration>-r<répétition>, ex. base-r1, llm-r2,
coll-off-r1), chacun avec le CSV de la sonde (memoire-*.csv) et, si le banc les a pris, les relevés « footprint »
du système (footprint-<t>s.txt). Sorties : resume.json (chiffres par passe et par configuration), classement.md
(tableau et classement du pic), courbes PNG (empreinte au cours du temps, construction du relief tuile par tuile).
Les PNG demandent Pillow (présent dans /usr/bin/python3 de macOS) ; sans Pillow, des SVG équivalents sont écrits.

Classement (seuils dans Content/Data/mesure/memoire.json, section « classement ») :
  - pic transitoire : pic - plateau >= pic_transitoire_mo ;
  - croissance lente : pente du plateau >= croissance_mo_par_min (la mémoire monte pendant le jeu immobile) ;
  - fragmentation : réservé - utilisé de l'allocateur >= fragmentation_part du plateau ;
  - niveau stable : aucun des trois (plateau constant, quel que soit son niveau).
Vocabulaire (correction finale 1 de la semaine 1) : ce classement porte sur la FORME de la courbe d'une passe. Il ne dit
pas si la mémoire du plateau est utile. « Rétention » est réservé à une mémoire gardée sans utilité, établie par
différence entre configurations (ex. les ~3,3 Go de la cuisson tuile par tuile du relief, qui forment un plateau
constant : niveau stable au sens de ce classement, rétention au sens du rapport). Ancien nom de la classe « croissance
lente » : « rétention » (lot M1) ; l'ancienne clé retention_mo_par_min reste lue si la nouvelle manque.
La part de la collision du relief se lit par différence entre configurations (base, coll-off, coll-pertile ; avant la
correction finale 1, coll-deferred) ; le
coût du suivi LLM par différence base / llm ; les tas du pilote graphique (IOAccelerator) dans les relevés footprint.
Aucun chiffre n'est inventé : une valeur absente est écrite null et « à confirmer » dans le classement.
"""
import csv
import glob
import json
import math
import os
import re
import statistics
import sys

RACINE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
REGLAGES = os.path.join(RACINE, 'unreal/StridesGrandTour/Content/Data/mesure/memoire.json')


def lire_csv(chemin):
    lignes = []
    entete = None
    commentaire = ''
    with open(chemin, newline='', encoding='utf-8') as f:
        for brut in f:
            if brut.startswith('#'):
                commentaire = brut[1:].strip()
                continue
            if entete is None:
                entete = brut.strip().split(',')
                continue
            champs = brut.rstrip('\n').split(',')
            if len(champs) != len(entete):
                continue
            ligne = {}
            for k, v in zip(entete, champs):
                if k in ('phase', 'terrain_collision'):
                    ligne[k] = v
                else:
                    try:
                        ligne[k] = float(v)
                    except ValueError:
                        ligne[k] = None
            lignes.append(ligne)
    return commentaire, entete or [], lignes


def pente_mo_par_min(points):
    """Régression linéaire (t en s, valeur en Mo) -> Mo par minute."""
    if len(points) < 3:
        return None
    n = len(points)
    mt = sum(t for t, _ in points) / n
    mv = sum(v for _, v in points) / n
    den = sum((t - mt) ** 2 for t, _ in points)
    if den == 0:
        return None
    return 60.0 * sum((t - mt) * (v - mv) for t, v in points) / den


def centile(valeurs, q):
    if not valeurs:
        return None
    s = sorted(valeurs)
    k = (len(s) - 1) * q
    a, b = int(math.floor(k)), int(math.ceil(k))
    return s[a] + (s[b] - s[a]) * (k - a)


def lire_footprint(dossier):
    """Relevés `footprint <pid>` : total et catégories principales (Mo)."""
    res = {}
    for f in sorted(glob.glob(os.path.join(dossier, 'footprint-*s.txt'))):
        t = int(re.search(r'footprint-(\d+)s', f).group(1))
        texte = open(f, encoding='utf-8', errors='replace').read()
        cats = {}
        for m in re.finditer(r'^\s*([\d.]+)\s*(KB|MB|GB|B)\s+([\d.]+)\s*(KB|MB|GB|B)\s+([\d.]+)\s*(KB|MB|GB|B)\s+(\d+)\s+(.+?)\s*$', texte, re.M):
            def mo(x, u):
                return float(x) * {'B': 1 / 2 ** 20, 'KB': 1 / 1024, 'MB': 1, 'GB': 1024}[u]
            cats[m.group(8)] = round(mo(m.group(1), m.group(2)), 1)
        tot = re.search(r'Footprint:\s*([\d.]+)\s*(KB|MB|GB)', texte)
        total = None
        if tot:
            total = float(tot.group(1)) * {'KB': 1 / 1024, 'MB': 1, 'GB': 1024}[tot.group(2)]
        res[t] = {'total_mo': round(total, 1) if total is not None else None, 'categories_mo': cats}
    return res


def analyser_passe(dossier, regl):
    csvs = sorted(glob.glob(os.path.join(dossier, 'memoire-*.csv')))
    if not csvs:
        return None
    commentaire, entete, L = lire_csv(csvs[-1])
    c = regl['classement']
    ech = [l for l in L if l['phase'] == 'echantillon' and l.get('phys_footprint_mb') is not None]
    tout = [l for l in L if l.get('phys_footprint_mb') is not None]
    if not tout:
        return None
    pic = max(tout, key=lambda l: l['phys_footprint_mb'])
    duree = tout[-1]['t_s']
    plateau = [l for l in ech if l['t_s'] >= c['plateau_debut_s']]
    plat_med = statistics.median([l['phys_footprint_mb'] for l in plateau]) if plateau else None
    pente = pente_mo_par_min([(l['t_s'], l['phys_footprint_mb']) for l in plateau])
    reperes = {}
    for l in L:
        if l['phase'] not in ('echantillon', 'terrain_tuile'):
            reperes.setdefault(l['phase'], {'t_s': l['t_s'], 'phys_footprint_mb': l.get('phys_footprint_mb')})
    tuiles = [l for l in L if l['phase'] == 'terrain_tuile']
    terr = {}
    if 'terrain_debut' in reperes and 'terrain_fin' in reperes:
        d, f = reperes['terrain_debut'], reperes['terrain_fin']
        terr = {
            'duree_s': round(f['t_s'] - d['t_s'], 2),
            'footprint_debut_mo': d['phys_footprint_mb'], 'footprint_fin_mo': f['phys_footprint_mb'],
            'hausse_mo': round(f['phys_footprint_mb'] - d['phys_footprint_mb'], 1),
            'tuiles': len(tuiles),
        }
        if len(tuiles) >= 20:
            dt = [tuiles[i]['t_s'] - tuiles[i - 1]['t_s'] for i in range(1, len(tuiles))]
            terr['ms_par_tuile_10_premieres'] = round(1000 * statistics.mean(dt[:10]), 1)
            terr['ms_par_tuile_10_dernieres'] = round(1000 * statistics.mean(dt[-10:]), 1)
            dm = [tuiles[i]['phys_footprint_mb'] - tuiles[i - 1]['phys_footprint_mb'] for i in range(1, len(tuiles))]
            terr['mo_par_tuile_10_premieres'] = round(statistics.mean(dm[:10]), 2)
            terr['mo_par_tuile_10_dernieres'] = round(statistics.mean(dm[-10:]), 2)
            terr['pic_pendant_relief_mo'] = max(l['phys_footprint_mb'] for l in tuiles)
        if 'terrain_lointain' in reperes:
            terr['cuisson_finale_s'] = round(f['t_s'] - reperes['terrain_lointain']['t_s'], 2)
            terr['cuisson_finale_mo'] = round(f['phys_footprint_mb'] - reperes['terrain_lointain']['phys_footprint_mb'], 1)
    images = [l['frame_ms_mean'] for l in plateau if l.get('frame_ms_mean') and l['frame_ms_mean'] > 0]
    maxi = [l['frame_ms_max'] for l in plateau if l.get('frame_ms_max') and l['frame_ms_max'] > 0]
    # Allocateur : colonnes alloc_* ; utilisé / réservé selon les clés de l'allocateur (choisies ci-dessous).
    alloc_cols = [k for k in entete if k.startswith('alloc_')]
    dern = plateau[-1] if plateau else tout[-1]
    alloc = {k: dern.get(k) for k in alloc_cols}
    frag = None
    u, r = c.get('allocateur_utilise'), c.get('allocateur_reserve')
    if u in alloc and r in alloc and alloc[u] is not None and alloc[r] is not None:
        frag = round(alloc[r] - alloc[u], 1)
    llm_cols = [k for k in entete if k.startswith('llm_')]
    llm = {k: dern.get(k) for k in llm_cols if dern.get(k) is not None and dern.get(k) >= 0}
    llm_pic = {}
    for k in llm_cols:
        v = [l[k] for l in tout if l.get(k) is not None and l[k] >= 0]
        if v:
            llm_pic[k] = max(v)
    gc = dern.get('gc_count')
    res = {
        'dossier': os.path.basename(dossier), 'csv': os.path.basename(csvs[-1]), 'entete_sonde': commentaire,
        'mode_relief': L[-1].get('terrain_collision'), 'llm_actif': bool(L[-1].get('llm_active')),
        'duree_s': round(duree, 1), 'arret_propre': L[-1]['phase'] == 'arret',
        'pic_mo': round(pic['phys_footprint_mb'], 1), 'pic_t_s': round(pic['t_s'], 1), 'pic_phase': pic['phase'],
        'plateau_median_mo': round(plat_med, 1) if plat_med is not None else None,
        'plateau_pente_mo_par_min': round(pente, 2) if pente is not None else None,
        'fin_mo': round(tout[-1]['phys_footprint_mb'], 1),
        'peak_used_physical_mo': round(max(l['peak_used_physical_mb'] or 0 for l in tout), 1),
        'reperes': reperes, 'relief': terr,
        'image_ms_mediane': round(statistics.median(images), 2) if images else None,
        'image_ms_p95_des_moyennes': round(centile(images, 0.95), 2) if images else None,
        'image_ms_max': round(max(maxi), 1) if maxi else None,
        'gc': gc, 'allocateur': alloc, 'allocateur_reserve_moins_utilise_mo': frag,
        'llm_fin_mo': llm, 'llm_pic_mo': llm_pic,
        'footprint_systeme': lire_footprint(dossier),
        'courbe': [(l['t_s'], l['phys_footprint_mb']) for l in tout],
        'courbe_tuiles': [(l['index'], l['t_s'], l['phys_footprint_mb']) for l in tuiles],
    }
    res['classement'] = classer(res, regl)
    return res


def classer(r, regl):
    c = regl['classement']
    motifs = []
    if r['plateau_median_mo'] is None:
        return {'classe': 'à confirmer', 'motifs': ['passe trop courte pour un plateau']}
    ecart = r['pic_mo'] - r['plateau_median_mo']
    if ecart >= c['pic_transitoire_mo']:
        motifs.append(f"pic transitoire : pic {r['pic_mo']:.0f} Mo à {r['pic_t_s']:.0f} s ({r['pic_phase']}), plateau {r['plateau_median_mo']:.0f} Mo, écart {ecart:.0f} Mo")
    seuil_pente = c.get('croissance_mo_par_min', c.get('retention_mo_par_min'))
    if r['plateau_pente_mo_par_min'] is not None and r['plateau_pente_mo_par_min'] >= seuil_pente:
        motifs.append(f"croissance lente : pente du plateau {r['plateau_pente_mo_par_min']:.1f} Mo/min")
    f = r['allocateur_reserve_moins_utilise_mo']
    if f is not None and f >= c['fragmentation_part'] * r['plateau_median_mo']:
        motifs.append(f"fragmentation : réservé - utilisé {f:.0f} Mo")
    if not motifs:
        motifs.append(f"niveau stable : plateau {r['plateau_median_mo']:.0f} Mo, écart au pic {ecart:.0f} Mo, pente {r['plateau_pente_mo_par_min']} Mo/min")
        return {'classe': 'niveau stable', 'motifs': motifs}
    return {'classe': ' + '.join(m.split(' :')[0] for m in motifs), 'motifs': motifs}


def config_de(nom):
    return re.sub(r'-r\d+$', '', nom)


def resumer(passes, regl):
    par = {}
    for p in passes:
        par.setdefault(config_de(p['dossier']), []).append(p)
    out = {}
    for k, ps in par.items():
        def moy(cle):
            v = [p[cle] for p in ps if p.get(cle) is not None]
            return round(statistics.mean(v), 1) if v else None

        def ecart(cle):
            v = [p[cle] for p in ps if p.get(cle) is not None]
            return round(max(v) - min(v), 1) if len(v) > 1 else None
        rel = [p['relief'] for p in ps if p['relief']]
        out[k] = {
            'passes': [p['dossier'] for p in ps], 'pic_mo': moy('pic_mo'), 'pic_ecart_entre_passes_mo': ecart('pic_mo'),
            'plateau_mo': moy('plateau_median_mo'), 'plateau_ecart_entre_passes_mo': ecart('plateau_median_mo'),
            'pente_mo_par_min': moy('plateau_pente_mo_par_min'), 'image_ms_mediane': moy('image_ms_mediane'),
            'relief_duree_s': round(statistics.mean([r['duree_s'] for r in rel]), 2) if rel else None,
            'relief_hausse_mo': round(statistics.mean([r['hausse_mo'] for r in rel]), 1) if rel else None,
            'classes': [p['classement']['classe'] for p in ps],
        }
    s = regl['seuils']
    if 'base' in out:
        b = out['base']
        for k in out:
            if k != 'base' and out[k]['pic_mo'] is not None and b['pic_mo'] is not None:
                out[k]['pic_moins_base_mo'] = round(out[k]['pic_mo'] - b['pic_mo'], 1)
                if out[k]['plateau_mo'] is not None and b['plateau_mo'] is not None:
                    out[k]['plateau_moins_base_mo'] = round(out[k]['plateau_mo'] - b['plateau_mo'], 1)
        b['seuil_pic_iphone_mo'] = s['pic_phys_footprint_mo']
    return out


def tracer(passes, sortie):
    try:
        from PIL import Image, ImageDraw
    except ImportError:
        Image = None
    couleurs = [(31, 119, 180), (255, 127, 14), (44, 160, 44), (214, 39, 40), (148, 103, 189), (140, 86, 75),
                (227, 119, 194), (127, 127, 127), (188, 189, 34), (23, 190, 207), (0, 0, 0), (100, 100, 255)]
    fichiers = []

    def graphe(nom, series, xl, yl, marques=()):
        W, H, m = 1400, 700, 80
        xs = [x for _, pts in series for x, _ in pts]
        ys = [y for _, pts in series for _, y in pts]
        if not xs:
            return
        x0, x1 = 0, max(xs) or 1
        y0, y1 = 0, max(ys) * 1.08 or 1
        X = lambda x: m + (x - x0) / (x1 - x0) * (W - 2 * m)
        Y = lambda y: H - m - (y - y0) / (y1 - y0) * (H - 2 * m)
        if Image is None:
            p = os.path.join(sortie, nom + '.svg')
            with open(p, 'w') as f:
                f.write(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}"><rect width="100%" height="100%" fill="white"/>')
                for i, (lab, pts) in enumerate(series):
                    c = couleurs[i % len(couleurs)]
                    f.write('<polyline fill="none" stroke="rgb%s" points="%s"/>' % (str(c), ' '.join(f'{X(x):.1f},{Y(y):.1f}' for x, y in pts)))
                    f.write(f'<text x="{W - m - 260}" y="{m + 16 * i}" fill="rgb{c}">{lab}</text>')
                f.write(f'<text x="{m}" y="30">{yl} / {xl}</text></svg>')
            fichiers.append(p)
            return
        im = Image.new('RGB', (W, H), 'white')
        d = ImageDraw.Draw(im)
        d.rectangle([m, m, W - m, H - m], outline=(0, 0, 0))
        for k in range(6):
            yv = y0 + (y1 - y0) * k / 5
            d.line([m, Y(yv), W - m, Y(yv)], fill=(225, 225, 225))
            d.text((5, Y(yv) - 6), f'{yv:.0f}', fill=(0, 0, 0))
            xv = x0 + (x1 - x0) * k / 5
            d.text((X(xv) - 10, H - m + 8), f'{xv:.0f}', fill=(0, 0, 0))
        for yv, lab in marques:
            if y0 <= yv <= y1:
                d.line([m, Y(yv), W - m, Y(yv)], fill=(200, 0, 0))
                d.text((m + 5, Y(yv) - 14), lab, fill=(200, 0, 0))
        for i, (lab, pts) in enumerate(series):
            c = couleurs[i % len(couleurs)]
            if len(pts) > 1:
                d.line([(X(x), Y(y)) for x, y in pts], fill=c, width=2)
            d.text((W - m - 330, m + 6 + 14 * i), lab, fill=c)
        d.text((m, 20), f'{yl}  en fonction de  {xl}', fill=(0, 0, 0))
        p = os.path.join(sortie, nom + '.png')
        im.save(p)
        fichiers.append(p)

    graphe('empreinte-temps', [(p['dossier'], p['courbe']) for p in passes], 't (s)', 'phys_footprint (Mo)',
           marques=[(1536, 'seuil pic iPhone 13 : 1536 Mo (1,5 Gio)')])
    graphe('empreinte-relief-tuiles', [(p['dossier'], [(i, f) for i, _, f in p['courbe_tuiles']]) for p in passes if p['courbe_tuiles']],
           'tuile du relief (indice de section)', 'phys_footprint (Mo)')
    graphe('temps-relief-tuiles', [(p['dossier'], [(i, t - p['courbe_tuiles'][0][1]) for i, t, _ in p['courbe_tuiles']]) for p in passes if p['courbe_tuiles']],
           'tuile du relief (indice de section)', 'temps depuis la 1re tuile (s)')
    return fichiers


def ecrire_classement(passes, resume, sortie):
    L = ['# Classement des passes (généré par scripts/unreal/memoire/analyse.py)', '',
         '| passe | relief | LLM | durée (s) | pic (Mo) | t pic (s) | plateau (Mo) | pente (Mo/min) | relief : durée (s) / hausse (Mo) | image médiane (ms) | GC | classe |',
         '|---|---|---|---|---|---|---|---|---|---|---|---|']
    for p in passes:
        r = p['relief']
        L.append(f"| {p['dossier']} | {p['mode_relief']} | {'oui' if p['llm_actif'] else 'non'} | {p['duree_s']} | {p['pic_mo']} | {p['pic_t_s']} | {p['plateau_median_mo']} | {p['plateau_pente_mo_par_min']} | {r.get('duree_s')} / {r.get('hausse_mo')} | {p['image_ms_mediane']} | {p['gc']} | {p['classement']['classe']} |")
    L += ['', '## Par configuration (moyenne des répétitions)', '', '```json', json.dumps(resume, ensure_ascii=False, indent=1), '```', '', '## Motifs', '']
    for p in passes:
        L.append(f"- {p['dossier']} : " + ' ; '.join(p['classement']['motifs']))
    open(os.path.join(sortie, 'classement.md'), 'w').write('\n'.join(L) + '\n')


def autotest():
    """Données synthétiques : un pic transitoire, une rétention, une passe stable."""
    import tempfile
    regl = json.load(open(REGLAGES))
    with tempfile.TemporaryDirectory() as tmp:
        def ecrire(nom, f):
            d = os.path.join(tmp, nom)
            os.makedirs(d)
            with open(os.path.join(d, 'memoire-x.csv'), 'w') as o:
                o.write('# strides-memoire v1, test\n')
                o.write('t_s,phase,index,terrain_collision,llm_active,frames,frame_ms_mean,frame_ms_max,phys_footprint_mb,peak_used_physical_mb,gc_count\n')
                o.write('1,terrain_debut,-1,normal,0,0,-1,-1,500,500,0\n')
                for i in range(10):
                    o.write(f'{1 + i * 0.1:.1f},terrain_tuile,{i},normal,0,0,-1,-1,{500 + 100 * i},{500 + 100 * i},0\n')
                o.write('2.5,terrain_fin,-1,normal,0,0,-1,-1,1500,1500,0\n')
                for t in range(3, 600):
                    o.write(f'{t},echantillon,-1,normal,0,60,16.6,20,{f(t)},1500,{t // 60}\n')
                o.write('600,arret,-1,normal,0,0,-1,-1,1000,1500,10\n')
            return d
        a = analyser_passe(ecrire('pic-r1', lambda t: 1000), regl)
        b = analyser_passe(ecrire('fuite-r1', lambda t: 1000 + t / 10), regl)
        c = analyser_passe(ecrire('stable-r1', lambda t: 1500 - 100 * (t < 4)), regl)
        ok = True
        ok &= a['classement']['classe'] == 'pic transitoire' and a['pic_mo'] == 1500 and a['relief']['hausse_mo'] == 1000
        ok &= 'croissance lente' in b['classement']['classe'] and abs(b['plateau_pente_mo_par_min'] - 6.0) < 0.01
        ok &= c['classement']['classe'] == 'niveau stable'
        ok &= a['relief']['tuiles'] == 10 and a['arret_propre']
        print('autotest', 'OK' if ok else 'ÉCHEC', a['classement']['classe'], '|', b['classement']['classe'], '|', c['classement']['classe'])
        return 0 if ok else 1


UNITES = {'B': 1 / 2 ** 20, 'K': 1 / 1024, 'KB': 1 / 1024, 'M': 1, 'MB': 1, 'G': 1024, 'GB': 1024}


def taille_mo(x):
    m = re.fullmatch(r'([\d.]+)\s*([KMG]?B?|B)', x.strip())
    if not m:
        return None
    return float(m.group(1)) * UNITES.get(m.group(2) or 'B', 1 / 2 ** 20)


def lire_vmmap(dossier):
    """vmmap --summary : par région (tableau « REGION TYPE »), sale + échangée (Mo), c.-à-d. sa part de l'empreinte."""
    res = {}
    for f in glob.glob(os.path.join(dossier, 'vmmap-*s.txt')):
        t = int(re.search(r'vmmap-(\d+)s', f).group(1))
        regions, dedans = {}, False
        for ligne in open(f, encoding='utf-8', errors='replace'):
            if ligne.startswith('REGION TYPE'):
                dedans = True
                continue
            if dedans and ligne.startswith('TOTAL'):
                break
            m = re.match(r'^(\S.*?)\s+([\d.]+[KMG]?)\s+([\d.]+[KMG]?)\s+([\d.]+[KMG]?)\s+([\d.]+[KMG]?)\s+\S+\s+\S+\s+\S+\s+(\d+)', ligne) if dedans else None
            if m and not m.group(1).startswith('='):
                regions[m.group(1)] = round(taille_mo(m.group(4)) + taille_mo(m.group(5)), 2)
        res[t] = regions
    return res


def lire_heap(dossier):
    """heap --sortBySize : par classe (« CLASS_NAME  TYPE  BINARY »), octets en Mo et nombre d'objets."""
    res = {}
    for f in glob.glob(os.path.join(dossier, 'heap-*s.txt')):
        t = int(re.search(r'heap-(\d+)s', f).group(1))
        classes = {}
        for ligne in open(f, encoding='utf-8', errors='replace'):
            m = re.match(r'^\s*(\d+)\s+(\d+)\s+([\d.]+)\s+(.+?)\s*$', ligne)
            if m:
                cle = re.sub(r'\s+', ' ', m.group(4))
                classes[cle] = (int(m.group(2)) / 2 ** 20, int(m.group(1)))
        res[t] = classes
    return res


def pentes(series, depuis, arrondi=3):
    """series : {t: {nom: Mo}} -> [(nom, pente Mo/min, premier, dernier)] triées par pente décroissante."""
    ts = sorted(t for t in series if t >= depuis)
    noms = set()
    for t in ts:
        noms |= set(series[t])
    out = []
    for n in noms:
        pts = [(t, series[t].get(n, 0.0)) for t in ts]
        p = pente_mo_par_min(pts)
        if p is not None:
            out.append((n, round(p, arrondi), round(pts[0][1], 2), round(pts[-1][1], 2)))
    return sorted(out, key=lambda x: -x[1])


def attribution(src, sortie, depuis):
    os.makedirs(sortie, exist_ok=True)
    resultat, courbes, md = {}, [], ['# Attribution de la croissance lente (généré par scripts/unreal/memoire/analyse.py --attribution)', '',
                                     f'Pentes par régression linéaire sur les relevés du système à partir de {depuis} s (Mo/min). '
                                     'Footprint : catégories de `footprint` ; vmmap : sale + échangée par région ; heap : octets par classe du malloc système.', '']
    for d in sorted(glob.glob(os.path.join(src, '*'))):
        if not os.path.isdir(d):
            continue
        fp = lire_footprint(d)
        if len([t for t in fp if t >= depuis]) < 3:
            continue
        nom = os.path.basename(d)
        tot = [(t, v['total_mo']) for t, v in sorted(fp.items()) if v['total_mo'] is not None]
        p_tot = pente_mo_par_min([(t, v) for t, v in tot if t >= depuis])
        cats = pentes({t: {k: x for k, x in v['categories_mo'].items() if k != 'TOTAL'} for t, v in fp.items()}, depuis)
        vm = pentes(lire_vmmap(d), depuis)
        hp_raw = lire_heap(d)
        hp = pentes({t: {k: v[0] for k, v in c.items()} for t, c in hp_raw.items()}, depuis)
        hp_n = pentes({t: {k: v[1] / 2 ** 20 for k, v in c.items()} for t, c in hp_raw.items()}, depuis, arrondi=12)
        n_par_min = {k: round(p * 2 ** 20) for k, p, _, _ in hp_n}
        duree = max(t for t, _ in tot)
        resultat[nom] = {'duree_s': duree, 'empreinte_debut_mo': tot[0][1], 'empreinte_fin_mo': tot[-1][1],
                         'pente_empreinte_mo_par_min': round(p_tot, 3) if p_tot is not None else None,
                         'categories': cats[:12], 'regions_vmmap': vm[:12], 'classes_heap': hp[:15],
                         'objets_heap_par_min': {k: n_par_min.get(k) for k, _, _, _ in hp[:15]}}
        courbes.append((nom, tot))
        md += [f'## {nom}', '', f'Durée {duree} s ; empreinte {tot[0][1]} → {tot[-1][1]} Mo ; pente après {depuis} s : '
               f'**{round(p_tot, 2) if p_tot is not None else "?"} Mo/min**.', '',
               '| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |', '|---|---|---|---|']
        md += [f'| {n} | {p} | {a} | {b} |' for n, p, a, b in cats[:8]]
        if vm:
            md += ['', '| vmmap (région) | pente (Mo/min) | début (Mo) | fin (Mo) |', '|---|---|---|---|']
            md += [f'| {n} | {p} | {a} | {b} |' for n, p, a, b in vm[:8]]
        if hp:
            md += ['', '| heap (classe) | pente (Mo/min) | objets/min | début (Mo) | fin (Mo) |', '|---|---|---|---|---|']
            md += [f'| {n} | {p} | {n_par_min.get(n)} | {a} | {b} |' for n, p, a, b in hp[:10]]
        md.append('')
        # Courbe des catégories qui montent le plus.
        top = [n for n, _, _, _ in cats[:6]]
        resultat[nom]['_courbe_cats'] = [(n, [(t, fp[t]['categories_mo'].get(n, 0.0)) for t in sorted(fp)]) for n in top]
    if not resultat:
        print('aucune passe avec au moins 3 relevés footprint après', depuis, 's dans', src)
        return 1
    figs = tracer_releves(courbes, {k: v.pop('_courbe_cats') for k, v in resultat.items()}, sortie)
    open(os.path.join(sortie, 'attribution.md'), 'w').write('\n'.join(md) + '\n')
    json.dump(resultat, open(os.path.join(sortie, 'attribution.json'), 'w'), ensure_ascii=False, indent=1)
    for k, v in resultat.items():
        print(f"{k:28} {v['duree_s']:6} s  {v['empreinte_debut_mo']} -> {v['empreinte_fin_mo']} Mo  pente {v['pente_empreinte_mo_par_min']} Mo/min ; "
              f"1re catégorie : {v['categories'][0] if v['categories'] else None}")
    print('figures :', ', '.join(os.path.basename(f) for f in figs))
    return 0


def tracer_releves(courbes, cats, sortie):
    """Courbes des relevés du système (réutilise le tracé de tracer() par une passe factice)."""
    faux = [{'dossier': n, 'courbe': pts, 'courbe_tuiles': []} for n, pts in courbes]
    figs = []
    tmp = os.path.join(sortie, '_tmp_tracer')
    os.makedirs(tmp, exist_ok=True)
    for f in tracer(faux, tmp):
        if os.path.basename(f).startswith('empreinte-temps'):
            dest = os.path.join(sortie, 'releves-' + os.path.basename(f))
            os.replace(f, dest)
            figs.append(dest)
    for n, series in cats.items():
        for f in tracer([{'dossier': f'{n} : {c}', 'courbe': pts, 'courbe_tuiles': []} for c, pts in series], tmp):
            if os.path.basename(f).startswith('empreinte-temps'):
                dest = os.path.join(sortie, f'releves-{n}' + os.path.splitext(f)[1])
                os.replace(f, dest)
                figs.append(dest)
    for f in glob.glob(os.path.join(tmp, '*')):
        os.remove(f)
    os.rmdir(tmp)
    return figs


def main(argv):
    if '--autotest' in argv:
        return autotest()
    if '--attribution' in argv:
        src = argv[argv.index('--attribution') + 1]
        sortie = argv[argv.index('--sortie') + 1] if '--sortie' in argv else src
        depuis = int(argv[argv.index('--depuis') + 1]) if '--depuis' in argv else 300
        return attribution(src, sortie, depuis)
    if len(argv) < 2:
        print(__doc__)
        return 2
    src = argv[1]
    sortie = argv[argv.index('--sortie') + 1] if '--sortie' in argv else src
    regl = json.load(open(argv[argv.index('--reglages') + 1] if '--reglages' in argv else REGLAGES))
    os.makedirs(sortie, exist_ok=True)
    passes = []
    for d in sorted(glob.glob(os.path.join(src, '*'))):
        if os.path.isdir(d):
            r = analyser_passe(d, regl)
            if r:
                passes.append(r)
    if not passes:
        print('aucune passe trouvée dans', src)
        return 1
    resume = resumer(passes, regl)
    figs = tracer(passes, sortie)
    ecrire_classement(passes, resume, sortie)
    sans_courbes = [{k: v for k, v in p.items() if k not in ('courbe', 'courbe_tuiles')} for p in passes]
    json.dump({'passes': sans_courbes, 'configurations': resume}, open(os.path.join(sortie, 'resume.json'), 'w'), ensure_ascii=False, indent=1)
    for p in passes:
        print(f"{p['dossier']:22} relief={p['mode_relief']:8} llm={int(p['llm_actif'])} pic={p['pic_mo']:8.1f} Mo à {p['pic_t_s']:6.1f} s  plateau={p['plateau_median_mo']}  pente={p['plateau_pente_mo_par_min']}  relief={p['relief'].get('duree_s')} s/{p['relief'].get('hausse_mo')} Mo  -> {p['classement']['classe']}")
    print('figures :', ', '.join(os.path.basename(f) for f in figs))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
