# Joueur de l'agent, correction finale 1 (copie de pilote-m3.py, appel du SAUT refait ; paquet Development), sur le modèle de a/joueur-a.py (règles du poste partagé du 27/11).
# Entrées ADRESSÉES AU SEUL PROCESSUS DU JEU (CGEventPostToPid), modificateurs à 0 sauf Alt (dérogation du 28/11 :
# kCGEventFlagMaskAlternate seulement, au pid du jeu, jeu au premier plan, aucune fenêtre système) ; jamais fn, Globe, Cmd,
# Ctrl. Avant chaque rafale (et toutes les 0,5 s d'un appui tenu), `garde <pid>` vérifie que le jeu est au premier plan et
# qu'aucune fenêtre système modale n'est ouverte, sinon tout est relâché et on attend sans rien taper. Captures et vidéos de
# la SEULE fenêtre du jeu. Aucune console, ni F8, ni autopilote du jeu, ni -StridesShots, ni -StridesScenario.
# Regard : captures de la fenêtre ; position et cap lus dans le relevé des os du paquet (-StridesAnimLog, instrumentation
# de développement en lecture seule, sans effet sur le jeu).
# Usage (job launchd) : python3.11 -I pilote-m3.py <dossier> <plan.txt> <relevé.csv>
# Commandes : front | tap <nom> | hold <nom> <s> | wait <s> | shot <nom> | rec <s> <nom> | recwait
#   | walk <x> <z> <s> (Alt + avant tenus, direction corrigée vers le point web (x, z), au plus s secondes)
#   | ride <x> <z> <cad> <r> (à cheval, cap vers (x, z), cadence visée, s'arrête à r m ; cadence ramenée à 0)
#   | course <s> (épreuve : suit le tracé du Pôle, cadence, SAUT, jusqu'à l'arrivée ou s secondes)
#   | until_log <motif> <s> (attend une ligne du journal du jeu)
import ctypes, ctypes.util, json, math, os, re, subprocess, sys, time
cg = ctypes.CDLL(ctypes.util.find_library('CoreGraphics'))
cg.CGEventCreateKeyboardEvent.restype = ctypes.c_void_p
cg.CGEventCreateKeyboardEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint16, ctypes.c_bool]
cg.CGEventPostToPid.argtypes = [ctypes.c_int32, ctypes.c_void_p]
cg.CGEventSetFlags.argtypes = [ctypes.c_void_p, ctypes.c_uint64]
cg.CGEventSetType.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
cf = ctypes.CDLL(ctypes.util.find_library('CoreFoundation')); cf.CFRelease.argtypes = [ctypes.c_void_p]
OUT, PLAN, ANIM = sys.argv[1], sys.argv[2], sys.argv[3]
GAMELOG = os.path.expanduser('~/Library/Containers/com.strides.equestriantour/Data/Library/Logs/StridesGrandTour/StridesGrandTour.log')
PID = int(subprocess.run(['/usr/bin/pgrep', '-xn', 'StridesGrandTour'], capture_output=True, text=True).stdout.strip() or 0)
T = '/Volumes/Stockage-Qualification/Mac-Mini-Migration/Active-Projects/grand-tour-unreal/.ue-cache/travail/livraison/outils'
TRACE = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'trace-pole.json')))
os.makedirs(OUT, exist_ok=True)
log = open(os.path.join(OUT, 'drive.log'), 'a')
def L(m): log.write(time.strftime('%H:%M:%S') + ' ' + m + '\n'); log.flush()
K = {'w': 13, 'a': 0, 's': 1, 'd': 2, 'e': 14, 'enter': 36, 'space': 49, 'alt': 58}
ALT = 0x80020  # kCGEventFlagMaskAlternate + bit de l'Alt gauche (NX_DEVICELALTKEYMASK), lu par le moteur pour LeftAlt
DOWN = set()
def flags(): return ALT if K['alt'] in DOWN else 0
def key(c, d):
    if c == K['alt']:
        e = cg.CGEventCreateKeyboardEvent(None, c, d); cg.CGEventSetType(e, 12)  # kCGEventFlagsChanged
        (DOWN.add if d else DOWN.discard)(c)
        cg.CGEventSetFlags(e, flags()); cg.CGEventPostToPid(PID, e); cf.CFRelease(e); return
    e = cg.CGEventCreateKeyboardEvent(None, c, d); cg.CGEventSetFlags(e, flags()); cg.CGEventPostToPid(PID, e); cf.CFRelease(e)
    (DOWN.add if d else DOWN.discard)(c)
def tap(c): key(c, True); time.sleep(0.08); key(c, False)
GARDE = os.path.join(T, 'garde')
WIN = [0]
def garde_ok():
    r = subprocess.run([GARDE, str(PID)], capture_output=True, text=True)
    if r.returncode == 0: WIN[0] = int(r.stdout.split()[1])
    return r.returncode == 0, r.stdout.strip()
def release_all():
    for c in sorted(DOWN, key=lambda c: c == K['alt']): key(c, False)
def front(patience=600):
    t0 = time.time(); said = None
    while True:
        ok, out = garde_ok()
        if ok: return True
        release_all()
        if out != said: L('garde : ' + out); said = out
        if time.time() - t0 > patience: return False
        time.sleep(2)
def rect():
    out = subprocess.run([os.path.join(T, 'wins')], capture_output=True, text=True).stdout
    m = re.search(r'^%d .*?\{\s*Height = (\d+);\s*Width = (\d+);\s*X = (-?\d+);\s*Y = (-?\d+);' % WIN[0], out, re.M | re.S)
    if not m: return None
    h, w, x, y = (int(v) for v in m.groups()); return x, y, w, h
def shot(name):
    p = os.path.join(OUT, time.strftime('%H%M%S-') + name + '.png')
    subprocess.run(['/usr/sbin/screencapture', '-x', '-o', '-l', str(WIN[0]), p]); L('shot ' + os.path.basename(p)); return p
RECS = []
def rec(sec, name):
    r = rect()
    if not r: L('rec : fenetre du jeu introuvable'); return
    p = os.path.join(OUT, time.strftime('%H%M%S-') + name + '.mov')
    RECS.append(subprocess.Popen(['/usr/sbin/screencapture', '-x', '-v', '-V', str(sec), '-R', '%d,%d,%d,%d' % r, p], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
    L('rec %s %s s rect=%s' % (os.path.basename(p), sec, r))
COLS = None
OFF = [1e18]
def state():
    # Dernière ligne complète du relevé : (t, mode, x web, z web, cap web, vitesse du cheval, saut)
    global COLS
    with open(ANIM, 'rb') as f:
        if COLS is None: COLS = f.readline().decode().strip().split(',')
        f.seek(0, 2); n = f.tell(); f.seek(max(0, n - 8192))
        lines = f.read().decode(errors='ignore').split('\n')
    for ln in reversed(lines[:-1]):
        v = ln.split(',')
        if len(v) == len(COLS):
            d = dict(zip(COLS, v))
            try:
                yaw = float(d['yaw'])
                tr = float(d['t']); now = time.time()
                # Relevé écrit par blocs (tampon du fichier) : âge estimé de la ligne = (horloge − t) − minimum observé.
                OFF[0] = min(OFF[0], now - tr)
                return dict(age=max(0.0, now - tr - OFF[0]), t=tr, mode=d['mode'], x=float(d['ax']) / 100, z=float(d['ay']) / 100,
                            h=math.pi / 2 - math.radians(yaw), v=float(d['horse_speed'] or 0), speed=float(d['speed']), jump=d['jump'], dt=float(d['dt'] or 0.033))
            except ValueError: continue
    return None
def wrap(a): return (a + math.pi) % (2 * math.pi) - math.pi
def hold_ok():
    ok, out = garde_ok()
    if not ok:
        release_all(); L('garde en cours de rafale : ' + out + ' ; tout relache')
        return front()
    return True
def setk(name, on):
    c = K[name]
    if on and c not in DOWN: key(c, True)
    if not on and c in DOWN: key(c, False)
def steer(err, band):
    # Gauche (A) augmente le cap web, droite (D) le diminue.
    setk('a', err > band); setk('d', err < -band)
def walk(tx, tz, sec):
    t0 = time.time(); last = 0
    setk('alt', True); setk('w', True)
    while time.time() - t0 < sec:
        if time.time() - last > 0.5:
            if not hold_ok(): return False
            setk('alt', True); setk('w', True); last = time.time()
        s = state()
        if s and s['mode'] != 'selle':
            if math.hypot(tx - s['x'], tz - s['z']) < 2.0: break
            steer(wrap(math.atan2(tx - s['x'], tz - s['z']) - s['h']), 0.25)
        time.sleep(0.05)
    setk('a', False); setk('d', False); setk('w', False); setk('alt', False)
    s = state(); L('walk fin : %s' % (s and '(%.1f ; %.1f) v %.2f' % (s['x'], s['z'], s['speed'])))
    return True
PULSE = [0.0]
def cadence(v, want):
    # Cadence retenue du concours : impulsions courtes (0,15 s) puis observation (0,45 s), sans dépassement dû au retard du relevé.
    now = time.time()
    if now < PULSE[0]: return
    if 'w_on' in PULSE_STATE or 's_on' in PULSE_STATE:
        setk('w', False); setk('s', False); PULSE_STATE.clear(); PULSE[0] = now + 0.45; return
    if v < want - 0.3: setk('w', True); PULSE_STATE.add('w_on'); PULSE[0] = now + 0.15
    elif v > want + 0.4: setk('s', True); PULSE_STATE.add('s_on'); PULSE[0] = now + 0.15
PULSE_STATE = set()
def ride(tx, tz, want, r):
    s = state()
    if not s or s['mode'] != 'selle': L('ride : pas en selle (%s)' % s); return False
    t0 = time.time(); last = 0
    while time.time() - t0 < 120:
        if time.time() - last > 0.5:
            if not hold_ok(): return False
            last = time.time()
        s = state()
        if s:
            d = math.hypot(tx - s['x'], tz - s['z'])
            if d < r: break
            err = wrap(math.atan2(tx - s['x'], tz - s['z']) - s['h'])
            steer(err, 0.08); cadence(s['v'], want if abs(err) < 0.4 else 1.5)
        time.sleep(0.05)
    setk('a', False); setk('d', False); setk('w', False)
    t1 = time.time()
    while time.time() - t1 < 6:
        s = state()
        if s and s['v'] < 0.2: break
        setk('s', True); time.sleep(0.1)
    setk('s', False)
    s = state(); L('ride fin : (%.1f ; %.1f) cap %.2f v %.2f' % (s['x'], s['z'], s['h'], s['v']))
    return True
def course(sec):
    # Correction finale 1 : UN appui SAUT par obstacle, à l'instant estimé de l'abscisse d'appel (relevé vidé à chaque image,
    # StridesRider.cpp), plus au plus un appui de rattrapage si le saut n'est pas parti et que la barre avant est encore à
    # plus de ~1,4 m. Jamais d'appui répété : un appui loin de l'obstacle (< 1,9 longueurs) FAIT partir le saut (trop tôt,
    # le cheval retombe avant la barre : faute « short ») et un appui tout contre la barre provoque un refus
    # (horse.js startJump, zone « refuse » ; CsoHorse.cpp).
    s = state()
    if not s or s['mode'] != 'selle': L('course : pas en selle (%s)' % s); return False
    OFF[0] = 1e18  # horloge du relevé recalée (le jeu a pu être en pause sur les cartes)
    pts = TRACE['pts']; fences = TRACE['fences']
    idx = 0; nxt = 0; last = 0
    press = {}  # rang de l'obstacle -> nombre d'appuis
    tpress = [0.0]; stall = [0.0]; moved = [False]; lastrow = [None]; dts = []
    fs = {'1': 11.0, '2': 84.7, '3': 106.7, '4A': 182.3, '4B': 193.7, '5': 212.1, '6A': 303.0, '6B': 310.8, '7': 336.4, '8': 358.4}  # abscisse du tracé
    sjump = {'1': -1.57, '2': -2.07, '3': -1.75, '4A': -1.86, '4B': -1.93, '5': -1.69, '6A': -1.69, '6B': -2.03, '7': -1.86, '8': -2.06}
    t0 = time.time(); ages = []
    while time.time() - t0 < sec:
        if time.time() - last > 0.5:
            if not hold_ok(): return False
            last = time.time()
        s = state()
        if not s: time.sleep(0.02); continue
        ages.append(s['age'])
        while idx + 1 < len(pts) and math.hypot(pts[idx + 1][0] - s['x'], pts[idx + 1][1] - s['z']) <= math.hypot(pts[idx][0] - s['x'], pts[idx][1] - s['z']): idx += 1
        ti = idx
        while ti + 1 < len(pts) and pts[ti][2] < pts[idx][2] + 5: ti += 1
        tx, tz = pts[ti][0], pts[ti][1]
        if ti + 1 >= len(pts): tx, tz = pts[-1][0] + 15, pts[-1][1]
        err = wrap(math.atan2(tx - s['x'], tz - s['z']) - s['h'])
        steer(err, 0.05)
        # Cheval arrêté plus de 2,5 s (refus, compté ou non) : demi-tour sur les hanches, éloignement, reprise du tracé.
        if s['v'] > 2: moved[0] = True
        if moved[0] and s['v'] < 0.2 and s['jump'] in ('0', ''):
            if stall[0] == 0.0: stall[0] = time.time()
        else: stall[0] = 0.0
        if nxt < len(fences) and stall[0] and time.time() - stall[0] > 2.5:
            L('arret au %s : volte' % fences[nxt]['label']); release_all()
            for k, d in (('a', 4.0), ('w', 1.2)):
                key(K[k], True); time.sleep(d); key(K[k], False)
            t2 = time.time()
            while time.time() - t2 < 6:
                s2 = state(); time.sleep(0.05)
                if s2: cadence(s2['v'], 4.0)
            release_all(); press.pop(nxt, None); stall[0] = 0.0; idx = max(0, idx - 60); continue
        if nxt < len(fences):
            f = fences[nxt]
            want = 6.8 if f['kind'] == 'o' else 5.9
            cadence(s['v'], want)
            # Décision image par image (correction finale 1, partie 2 : sous charge, le jeu tombe à 2,5 i/s, images de 0,4 s) :
            # à chaque NOUVELLE ligne du relevé (fin de l'image k, position s0), l'appui posté maintenant est lu à l'image
            # k+1, où le cheval sera à s1 = s0 + v·dt ; attendre une image le ferait partir de s2 = s0 + 2·v·dt. On appuie
            # maintenant si s1 est plus près de l'abscisse d'appel que s2. Point 0,4 m devant le centre (étalonnage M3).
            if s['t'] == lastrow[0]: time.sleep(0.005); continue
            lastrow[0] = s['t']
            dts.append(min(max(s['dt'], 0.01), 0.4)); del dts[:-3]
            dtn = sum(dts) / len(dts)
            px, pz = s['x'] + math.sin(s['h']) * 0.4, s['z'] + math.cos(s['h']) * 0.4
            sv = (px - f['x']) * f['nx'] + (pz - f['z']) * f['nz']
            sj = sjump[f['label']]
            n = press.get(nxt, 0)
            # Seulement à l'abord de CET obstacle : sur le tracé à moins de 12 m avant lui et à moins de 3 m de son axe en
            # travers (partie 4 : le tracé recoupe le plan du 6A loin de l'obstacle, l'appui y était perdu).
            u = abs((px - f['x']) * f['nz'] - (pz - f['z']) * f['nx'])
            near = fs[f['label']] - 12 < pts[idx][2] and u < 3.0
            s1 = sv + s['v'] * dtn; s2 = sv + 2 * s['v'] * dtn
            if s['jump'] not in ('0', ''): press[nxt] = max(n, 9)  # saut parti
            elif n == 0 and near and s['v'] > 2 and sj - 6 < sv < sj + 1.0 and abs(s1 - sj) <= abs(s2 - sj):
                tap(K['space']); press[nxt] = 1; tpress[0] = time.time()
                L('SAUT %s (s %.2f, s1 visé %.2f / %.2f, image %.3f s, âge %.3f s, v %.2f)' % (f['label'], sv, s1, sj, dtn, s['age'], s['v']))
            elif n == 1 and near and time.time() - tpress[0] > max(0.25, 2.5 * dtn) and s1 < sj + 0.45:
                tap(K['space']); press[nxt] = 2
                L('SAUT %s rattrapage (s %.2f, s1 %.2f, image %.3f s, v %.2f)' % (f['label'], sv, s1, dtn, s['v']))
            if pts[idx][2] > fs[f['label']] + 3: nxt += 1  # passé sur le tracé
        else:
            cadence(s['v'], 6.0)
            if s['x'] > 380: break
        time.sleep(0.01)
    release_all()
    s = state(); ages.sort()
    L('course fin : (%.1f ; %.1f) v %.2f, obstacle suivant %d ; âge du relevé médiane %.3f s, p95 %.3f s' % (s['x'], s['z'], s['v'], nxt, ages[len(ages) // 2] if ages else -1, ages[int(len(ages) * 0.95)] if ages else -1))
    return True
def until_log(pat, sec):
    t0 = time.time(); start = os.path.getsize(GAMELOG) if os.path.exists(GAMELOG) else 0
    while time.time() - t0 < sec:
        with open(GAMELOG, 'rb') as f:
            f.seek(start); txt = f.read().decode(errors='ignore')
        if re.search(pat, txt): L('journal : ' + pat); return True
        time.sleep(0.5)
    L('journal : %s absent apres %s s' % (pat, sec)); return False
L('debut plan %s (pid du jeu %d)' % (PLAN, PID))
if not PID: L('ABANDON : jeu absent'); sys.exit(1)
try:
    for line in open(PLAN):
        a = line.split()
        if not a or a[0].startswith('#'): continue
        c = a[0]; L(' '.join(a))
        if c in ('tap', 'hold', 'shot', 'rec', 'front', 'walk', 'ride', 'course'):
            if not front(): L('ABANDON avant %s' % c); break
        if c == 'tap': tap(K[a[1]])
        elif c == 'hold':
            key(K[a[1]], True); t1 = time.time()
            while time.time() - t1 < float(a[2]):
                time.sleep(0.25)
                if not hold_ok(): break
            key(K[a[1]], False)
        elif c == 'wait': time.sleep(float(a[1]))
        elif c == 'shot': shot(a[1])
        elif c == 'rec': rec(float(a[1]), a[2])
        elif c == 'recwait':
            for pr in RECS: pr.wait()
            RECS.clear(); L('videos terminees')
        elif c == 'walk':
            if not walk(float(a[1]), float(a[2]), float(a[3])): L('ABANDON walk'); break
        elif c == 'ride':
            if not ride(float(a[1]), float(a[2]), float(a[3]), float(a[4])): L('ABANDON ride'); break
        elif c == 'course':
            if not course(float(a[1])): L('ABANDON course'); break
        elif c == 'until_log': until_log(a[1].replace('_', ' '), float(a[2]))
        elif c == 'state':
            s = state(); L('etat %s' % s)
finally:
    release_all()
    for pr in RECS: pr.wait()
    L('fin du plan')
    time.sleep(900)
