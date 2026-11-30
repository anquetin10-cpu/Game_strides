# Lot S4 (mesure, lecture seule) : rattache les rapports de plantage macOS (.ips) du jeu aux lancements d'une ou plusieurs
# séries de scripts/unreal/mesure/lancements.sh, par pid, et classe chaque plantage :
#   LLM-lancement     : fil Cocoa en faute dans FLLMTracker::PopTag (portée LLM fermée pendant ou après le vidage du
#                       traceur ; « vidage en cours » si un autre fil est encore dans FLLMGlobals::Clear, comme le 28/11)
#   arret-demande     : plantage survenu APRÈS le SIGTERM du banc (debut + pret_s + vivant_s), donc pendant l'arrêt
#   autre             : le reste (piles à lire)
# Les .ips arrivent jusqu'à ~45 s après le plantage : ce rattachement se fait après la série, pas pendant.
# Usage : python3 scripts/unreal/mesure/ips-lancements.py <dossier série> [...]   (copie, sans les toucher, les .ips
#   rattachés dans leur dossier de série ; écrit <dossier série>/plantages.csv ; n'écrit rien d'autre)
import csv, json, os, shutil, sys, datetime as dt
DR = os.path.expanduser('~/Library/Logs/DiagnosticReports')

def lire_ips(p):
    t = open(p).read(); i = t.index('\n'); return json.loads(t[:i]), json.loads(t[i + 1:])

def date(s):  # « 2026-11-30 08:47:35.8261 +0100 »
    return dt.datetime.strptime(s.rsplit(' ', 1)[0][:23], '%Y-%m-%d %H:%M:%S.%f')

def symboles(t):
    return [f.get('symbol', '?') for f in t.get('frames', [])]

ips = {}
for n in sorted(os.listdir(DR)):
    if not n.startswith('StridesGrandTour') or not n.endswith('.ips'): continue
    try: h, d = lire_ips(os.path.join(DR, n))
    except Exception: continue
    ips[d.get('pid')] = (n, h, d)

total = 0
for serie in sys.argv[1:]:
    lignes = list(csv.DictReader(open(os.path.join(serie, 'lancements.csv'))))
    sortie = []
    for l in lignes:
        pid = int(l['pid'] or 0)
        if pid not in ips: continue
        n, h, d = ips[pid]
        lancement, capture = date(d['procLaunch']), date(d['captureTime'])
        age = (capture - lancement).total_seconds()
        ft = d['threads'][d.get('faultingThread', 0)]
        tous = [s for t in d['threads'] for s in symboles(t)]
        haut = [s for s in symboles(ft) if 'RaiseException' not in s and 'Serialize' not in s and 'Logf' not in s
                and 'CheckVerifyFailed' not in s][:3]
        pret = float(l.get('pret_s') or 0); pret = max(pret, 0)
        term = pret + float(l['vivant_s'] or 0)
        if any('FLLMTracker::PopTag' in s for s in symboles(ft)):
            classe = 'LLM-lancement' + (' (vidage en cours)' if any('FLLMGlobals::Clear' in s for s in tous) else ' (après vidage)')
        elif l['arret'] in ('TERM', 'KILL') and age > term:
            classe = 'arret-demande'
        else:
            classe = 'autre'
        if not os.path.exists(os.path.join(serie, n)): shutil.copy2(os.path.join(DR, n), serie)
        sortie.append(dict(i=l['i'], pid=pid, ips=n, age_s=round(age, 1), term_s=round(term, 1), classe=classe,
                           fil=ft.get('name') or ft.get('queue') or '?', pile=' < '.join(haut)))
    with open(os.path.join(serie, 'plantages.csv'), 'w', newline='') as f:
        w = csv.DictWriter(f, fieldnames=['i', 'pid', 'ips', 'age_s', 'term_s', 'classe', 'fil', 'pile']); w.writeheader()
        w.writerows(sortie)
    par = {}
    for s in sortie: par[s['classe']] = par.get(s['classe'], 0) + 1
    print(f"{os.path.basename(serie)} : {len(lignes)} lancements, {len(sortie)} plantage(s) {par}")
    for s in sortie: print(f"  #{s['i']} pid {s['pid']} {s['classe']} à {s['age_s']} s (arrêt demandé à {s['term_s']} s) [{s['fil']}] {s['pile'][:160]}")
    total += len(sortie)
