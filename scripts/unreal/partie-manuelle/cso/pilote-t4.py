# Joueur de l'agent, lot T4 de la semaine 3 (pilote v5, copie de pilote-cf2.py v3 + relance v4) : (1) l'âge du relevé
# -StridesAnimLog est mesuré à CHAQUE décision ; relevé figé (aucune ligne neuve depuis plus de FIGE s) = on relâche la
# direction et la cadence et on ATTEND, sans décider sur une position figée ; l'arrêt (refus) se mesure en temps de JEU
# (colonne t du relevé), pas en temps mural, pour qu'une image longue ou un relevé figé ne passe pas pour un arrêt ;
# (2) refus lu au journal du jeu dès qu'il est écrit (« obstacle:refusal », sens 1) : reprise immédiate, puis relance
# franche de la cadence (v4) ; (3) fin d'épreuve lue au journal (« bilan ») : plus aucune entrée de course après.
# Changé : le pilote, pas le jeu. Avant : correction finale 2 (cf2, v3).
# Joueur de l'agent, correction finale 2 (copie de pilote-cf1.py : arrêt détecté par l'avance, reprise après refus comme au web,
# fraîcheur du relevé mesurée à part du ralentissement du jeu) ; avant : correction finale 1 (copie de pilote-m3.py), sur le modèle de a/joueur-a.py (règles du poste partagé du 27/11).
# Entrées ADRESSÉES AU SEUL PROCESSUS DU JEU (CGEventPostToPid), modificateurs à 0 sauf Alt (dérogation du 28/11 :
# kCGEventFlagMaskAlternate seulement, au pid du jeu, jeu au premier plan, aucune fenêtre système) ; jamais fn, Globe, Cmd,
# Ctrl. Avant chaque rafale (et toutes les 0,5 s d'un appui tenu), `garde <pid>` vérifie que le jeu est au premier plan et
# qu'aucune fenêtre système modale n'est ouverte, sinon tout est relâché et on attend sans rien taper. Captures et vidéos de
# la SEULE fenêtre du jeu. Aucune console, ni F8, ni autopilote du jeu, ni -StridesShots, ni -StridesScenario.
# Regard : captures de la fenêtre ; position et cap lus dans le relevé des os du paquet (-StridesAnimLog, instrumentation
# de développement en lecture seule, sans effet sur le jeu).
# Usage (job launchd) : python3.11 -I pilote-t4.py <dossier> <plan.txt> <relevé.csv>
# Commandes : front | tap <nom> | hold <nom> <s> | wait <s> | shot <nom> | rec <s> <nom> | recwait
#   | walk <x> <z> <s> (Alt + avant tenus, direction corrigée vers le point web (x, z), au plus s secondes)
#   | ride <x> <z> <cad> <r> (à cheval, cap vers (x, z), cadence visée, s'arrête à r m ; cadence ramenée à 0)
#   | course <s> (épreuve : suit le tracé du Pôle, cadence, SAUT, jusqu'à l'arrivée ou s secondes)
#   | until_log <motif> <s> (attend une ligne du journal du jeu)
import ctypes, ctypes.util, json, math, os, re, subprocess, sys, threading, time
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
GCACHE = {'ok': False, 'at': 0.0, 'run': False}
def garde_ok():
    r = subprocess.run([GARDE, str(PID)], capture_output=True, text=True)
    if r.returncode == 0: WIN[0] = int(r.stdout.split()[1])
    GCACHE['ok'] = r.returncode == 0; GCACHE['at'] = time.time()
    return r.returncode == 0, r.stdout.strip()
# Correction finale 2, pilote v3 : pendant la course, la garde tourne dans un fil à part (toutes les 0,25 s) au lieu de
# bloquer la boucle d'appel (relevé partie 3 : sous une charge ~26, l'appel au 5 est parti 0,27 s trop tard, au contact
# de la barre, refus compté). Même règle de sécurité qu'avant : aucun événement si la dernière garde a plus de 0,8 s ou
# a échoué (la boucle retombe alors sur la garde bloquante, qui relâche tout et attend).
def _garde_loop():
    while GCACHE['run']:
        garde_ok(); time.sleep(0.25)
def garde_recent(maxage=0.8): return GCACHE['ok'] and time.time() - GCACHE['at'] < maxage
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
SEEN = {'t': None, 'wall': 0.0}  # première fois (horloge murale) qu'une ligne de relevé neuve est lue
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
                if tr != SEEN['t']: SEEN['t'] = tr; SEEN['wall'] = now
                # « age » (cf1) mélange retard d'écriture et ralentissement du jeu (temps de jeu < temps mural quand les
                # images sont bornées) ; « fresh » = temps mural depuis la dernière ligne neuve lue (vraie fraîcheur).
                return dict(age=max(0.0, now - tr - OFF[0]), fresh=now - SEEN['wall'], t=tr, mode=d['mode'], x=float(d['ax']) / 100, z=float(d['ay']) / 100,
                            h=math.pi / 2 - math.radians(yaw), v=float(d['horse_speed'] or 0), speed=float(d['speed']), jump=d['jump'], dt=float(d['dt'] or 0.033))
            except ValueError: continue
    return None
def wrap(a): return (a + math.pi) % (2 * math.pi) - math.pi
# Lot T4 : âge du relevé. « fresh » = temps mural depuis la dernière ligne NEUVE lue. Le relevé est vidé à chaque image
# (StridesRider.cpp, hors Shipping) ; médiane des images 0,034 à 0,038 s, mais 1 à 4 % des images durent 0,10 à 0,40 s
# sous la charge du poste (relevés cf2, parties 3 à 12). Au-delà de max(FIGE, 3 images moyennes) sans ligne neuve, la
# position lue est FIGÉE : le pilote relâche direction et cadence et attend (aucune décision, aucun arrêt compté).
FIGE = float(os.environ.get('STRIDES_FIGE', '0.30'))
STALE = {'n': 0, 'dur': 0.0, 'max': 0.0, 'since': None}
def frais(s, dtn=0.035):
    ok = s is not None and s['fresh'] <= max(FIGE, 3 * dtn)
    now = time.time()
    if not ok and STALE['since'] is None: STALE['since'] = now - (s['fresh'] if s else 0.0); STALE['n'] += 1  # depuis la dernière ligne neuve
    if ok and STALE['since'] is not None:
        d = now - STALE['since']; STALE['dur'] += d; STALE['max'] = max(STALE['max'], d); STALE['since'] = None
    return ok
def neutre():
    # Direction et cadence relâchées (Alt et avant de la marche à pied restent gérés par walk).
    for k in ('a', 'd', 'w', 's'): setk(k, False)
    PULSE_STATE.clear()
# Lot T4 : journal du jeu lu par morceaux depuis un repère (refus et fin d'épreuve dès qu'ils sont écrits).
JR = {'pos': 0}
def journal_repere(): JR['pos'] = os.path.getsize(GAMELOG) if os.path.exists(GAMELOG) else 0
def journal_neuf():
    try:
        with open(GAMELOG, 'rb') as f:
            f.seek(JR['pos']); b = f.read()
    except OSError: return ''
    i = b.rfind(b'\n')
    if i < 0: return ''
    JR['pos'] += i + 1; return b[:i + 1].decode(errors='ignore')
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
        if s and not frais(s): setk('a', False); setk('d', False); setk('w', False); time.sleep(0.02); continue
        setk('w', True)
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
        if s and not frais(s): neutre(); time.sleep(0.02); continue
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
        if s and frais(s) and s['v'] < 0.2: break
        setk('s', True); time.sleep(0.1)
    setk('s', False)
    s = state(); L('ride fin : (%.1f ; %.1f) cap %.2f v %.2f' % (s['x'], s['z'], s['h'], s['v']))
    return True
def turn_to(tx, tz, tol, sec):
    # Demi-tour au clavier (« demi-tour au joystick », courses.js:264), cadence nulle : gauche ou droite tenue jusqu'au cap.
    t0 = time.time(); last = 0
    while time.time() - t0 < sec:
        if time.time() - last > 0.5:
            if not hold_ok(): return False
            last = time.time()
        s = state()
        if s and not frais(s): neutre(); time.sleep(0.02); continue
        if s:
            err = wrap(math.atan2(tx - s['x'], tz - s['z']) - s['h'])
            if abs(err) < tol: break
            setk('a', err > 0); setk('d', err < 0)
        time.sleep(0.03)
    setk('a', False); setk('d', False); return True
def last_refusal():
    try:
        with open(GAMELOG, 'rb') as f:
            f.seek(0, 2); n = f.tell(); f.seek(max(0, n - 65536)); txt = f.read().decode(errors='ignore')
    except OSError: return None
    m = re.findall(r'obstacle:refusal (\S+) \(sens (-?1)', txt)
    return m[-1] if m else None
def reprise(nxt, s):
    release_all()
    L('arret au %s (%.1f ; %.1f), v %.2f : reprise' % (TRACE['fences'][nxt]['label'], s['x'], s['z'], s['v']))
def goto(bx, bz, r, want, sec):
    t0 = time.time(); last = 0
    while time.time() - t0 < sec:
        if time.time() - last > 0.5:
            if not hold_ok(): return False
            last = time.time()
        s = state()
        if s and not frais(s): neutre(); time.sleep(0.02); continue
        if s:
            if math.hypot(bx - s['x'], bz - s['z']) < r: break
            err = wrap(math.atan2(bx - s['x'], bz - s['z']) - s['h'])
            steer(err, 0.08); cadence(s['v'], want if abs(err) < 0.5 else 1.5)
        time.sleep(0.03)
    setk('a', False); setk('d', False); return True
def reprise_go(pts, idx, f):
    # Reprise comme le demande le jeu (« Fais demi-tour, reprends ta cadence et représente l'obstacle », courses.js:252) :
    # demi-tour, retour au trot PAR LE CÔTÉ (point décalé de 9 m du tracé, du côté le plus loin des obstacles : on ne
    # repasse pas dans les barres d'un A ou d'un obstacle précédent), puis le point du tracé ~24 m avant l'obstacle, arrêt,
    # demi-tour face à l'obstacle ; la boucle reprend ensuite le tracé (cadence et appel normaux).
    bx, bz = pts[idx][0], pts[idx][1]
    px, pz = -f['nz'], f['nx']
    side = []
    for sg in (1, -1):
        wx, wz = bx + sg * 9 * px, bz + sg * 9 * pz
        side.append((min(math.hypot(wx - g['x'], wz - g['z']) for g in TRACE['fences']), wx, wz))
    side.sort(reverse=True); _, wx, wz = side[0]
    L('reprise : par (%.1f ; %.1f) puis (%.1f ; %.1f)' % (wx, wz, bx, bz))
    turn_to(wx, wz, 0.35, 6)
    goto(wx, wz, 4, 3.5, 20)
    goto(bx, bz, 3, 2.5, 12)
    setk('w', False)
    t1 = time.time()
    while time.time() - t1 < 5:
        s = state()
        if s and frais(s) and s['v'] < 0.3: break
        setk('s', True); time.sleep(0.1)
    setk('s', False); PULSE_STATE.clear()
    turn_to(f['x'], f['z'], 0.3, 6)
    s = state(); L('reprise : face au %s depuis (%.1f ; %.1f), %.1f m' % (f['label'], s['x'], s['z'], math.hypot(f['x'] - s['x'], f['z'] - s['z'])))
    # Relance franche de la cadence (pilote v4, repris au lot T4) : avant tenu, cap vers l'obstacle, jusqu'à 4,5 m/s ou
    # 6 m de l'obstacle. Relevé cf2 partie 6 : avec les seules impulsions de cadence, le cheval représenté à 12,9 m n'avait
    # que 3,1 m/s à 2,6 m de la barre, a ralenti seul et a refusé sans appel (2e refus compté : éliminé).
    t1 = time.time(); last = 0
    while time.time() - t1 < 5:
        if time.time() - last > 0.5:
            if not hold_ok(): return
            last = time.time()
        s = state()
        if not s: time.sleep(0.02); continue
        if not frais(s): neutre(); time.sleep(0.02); continue
        if s['v'] > 4.5 or math.hypot(f['x'] - s['x'], f['z'] - s['z']) < 6: break
        setk('w', True); steer(wrap(math.atan2(f['x'] - s['x'], f['z'] - s['z']) - s['h']), 0.08)
        time.sleep(0.03)
    neutre(); setk('a', False); setk('d', False)
    s = state(); L('reprise : relance %.2f m/s a %.1f m' % (s['v'], math.hypot(f['x'] - s['x'], f['z'] - s['z'])))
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
    tpress = [0.0]; moved = [False]; lastrow = [None]; dts = []; hist = []
    fs = {'1': 11.0, '2': 84.7, '3': 106.7, '4A': 182.3, '4B': 193.7, '5': 212.1, '6A': 303.0, '6B': 310.8, '7': 336.4, '8': 358.4}  # abscisse du tracé
    sjump = {'1': -1.57, '2': -2.07, '3': -1.75, '4A': -1.86, '4B': -1.93, '5': -1.69, '6A': -1.69, '6B': -2.03, '7': -1.86, '8': -2.06}
    t0 = time.time(); ages = []
    journal_repere(); tj = [0.0]; nref = {'journal': 0, 'arret': 0}; fin = [None]
    if not GCACHE['run']: GCACHE['run'] = True; threading.Thread(target=_garde_loop, daemon=True).start()
    while time.time() - t0 < sec:
        if not garde_recent():
            if not hold_ok(): GCACHE['run'] = False; return False
        s = state()
        if not s: time.sleep(0.02); continue
        ages.append(s['fresh'])
        # Lot T4 : refus et fin d'épreuve lus au journal du jeu (toutes les 0,2 s).
        refus = None
        if time.time() - tj[0] > 0.2:
            tj[0] = time.time(); txt = journal_neuf()
            if 'bilan «' in txt:
                fin[0] = re.findall(r'bilan « ([^»]*)»', txt)[-1].strip(); L('journal : fin d\'epreuve (%s)' % fin[0]); break
            rr = [lab for lab, sg in re.findall(r'obstacle:refusal (\S+) \(sens (-?1)', txt) if sg == '1']
            if rr: refus = rr[-1]; L('journal : refus au %s' % refus)
        # Lot T4 : relevé figé = on attend, sans décider (ni direction, ni cadence, ni appel, ni arrêt compté).
        if refus is None and not frais(s, sum(dts) / len(dts) if dts else 0.035):
            neutre(); time.sleep(0.01); continue
        while idx + 1 < len(pts) and math.hypot(pts[idx + 1][0] - s['x'], pts[idx + 1][1] - s['z']) <= math.hypot(pts[idx][0] - s['x'], pts[idx][1] - s['z']): idx += 1
        ti = idx
        while ti + 1 < len(pts) and pts[ti][2] < pts[idx][2] + 5: ti += 1
        tx, tz = pts[ti][0], pts[ti][1]
        if ti + 1 >= len(pts): tx, tz = pts[-1][0] + 15, pts[-1][1]
        err = wrap(math.atan2(tx - s['x'], tz - s['z']) - s['h'])
        steer(err, 0.05)
        # Correction finale 2 : arrêt détecté par l'AVANCE (moins de 0,8 m en 2 s, hors saut), pas par la vitesse
        # instantanée : contre la barre après un refus, les impulsions de cadence faisaient osciller la vitesse entre 0 et
        # 0,5 m/s et le minuteur de cf1 (v < 0,2 pendant 2,5 s) ne partait jamais (contrôle final : ~100 s immobile).
        # Lot T4 : avance mesurée en temps de JEU (colonne t), une entrée par ligne neuve : une image longue ou un relevé
        # figé ne compte plus comme un arrêt (avant : temps mural).
        now = s['t']
        if not hist or hist[-1][0] != now: hist.append((now, s['x'], s['z']))
        while len(hist) > 2 and now - hist[1][0] >= 2.0: hist.pop(0)
        if s['v'] > 2: moved[0] = True
        stuck = moved[0] and s['jump'] in ('0', '') and now - hist[0][0] >= 2.0 and math.hypot(s['x'] - hist[0][1], s['z'] - hist[0][2]) < 0.8
        if refus is not None:
            ix = [i for i, g in enumerate(fences) if g['label'] == refus]
            if ix: nxt = ix[0]
        if nxt < len(fences) and (stuck or refus is not None):
            nref['journal' if refus is not None else 'arret'] += 1
            reprise(nxt, s); hist.clear()
            # Refus dans un double (courses.js:252-258) : l'épreuve reprend au A ; la reprise vise donc le A.
            # Seulement si le DERNIER refus du journal du jeu (l'équivalent du message « Refus au 4B » affiché à l'écran)
            # est celui de ce B dans son sens : un refus non compté ne ramène pas l'épreuve au A, et resauter le A serait
            # alors une erreur de parcours.
            lr = (refus, '1') if refus is not None else last_refusal()
            L('dernier refus au journal : %s' % (lr,))
            if fences[nxt]['label'].endswith('B') and lr == (fences[nxt]['label'], '1'):
                a = [i for i, g in enumerate(fences) if g['label'] == fences[nxt]['label'][:-1] + 'A']
                if a: nxt = a[0]
            press.pop(nxt, None); press.pop(nxt + 1, None)
            # Point de reprise ~24 m avant l'obstacle sur le tracé, mais au moins 5 m après l'obstacle précédent (ne pas le
            # resauter : un saut d'un autre obstacle dans son sens est une erreur de parcours, courses.js:239).
            back = fs[fences[nxt]['label']] - 24
            if nxt > 0: back = max(back, fs[fences[nxt - 1]['label']] + 5)
            idx = min(range(len(pts)), key=lambda i: abs(pts[i][2] - back))
            reprise_go(pts, idx, fences[nxt]); lastrow[0] = None; dts.clear(); continue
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
                L('SAUT %s (s %.2f, s1 visé %.2f / %.2f, image %.3f s, fraîcheur %.3f s, v %.2f)' % (f['label'], sv, s1, sj, dtn, s['fresh'], s['v']))
            elif n == 1 and near and s['v'] > 2 and time.time() - tpress[0] > max(0.25, 2.5 * dtn) and s1 < sj + 0.45:
                tap(K['space']); press[nxt] = 2
                L('SAUT %s rattrapage (s %.2f, s1 %.2f, image %.3f s, v %.2f)' % (f['label'], sv, s1, dtn, s['v']))
            if pts[idx][2] > fs[f['label']] + 3: nxt += 1  # passé sur le tracé
        else:
            cadence(s['v'], 6.0)
            if s['x'] > 380: break
        time.sleep(0.01)
    GCACHE['run'] = False; release_all()
    s = state(); ages.sort(); frais(s)
    L('course fin : (%.1f ; %.1f) v %.2f, obstacle suivant %d ; fraîcheur du relevé médiane %.3f s, p95 %.3f s' % (s['x'], s['z'], s['v'], nxt, ages[len(ages) // 2] if ages else -1, ages[int(len(ages) * 0.95)] if ages else -1))
    L('T4 : relevé figé %d fois, %.1f s au total, plus long %.2f s (seuil %.2f s) ; reprises sur refus au journal %d, sur arrêt %d ; fin %s'
      % (STALE['n'], STALE['dur'], STALE['max'], FIGE, nref['journal'], nref['arret'], fin[0]))
    return True
LOG0 = os.path.getsize(GAMELOG) if os.path.exists(GAMELOG) else 0  # taille du journal au début du plan
def until_log(pat, sec, since_plan=False):
    # since_plan : cherche depuis le début du plan (la ligne a pu être écrite avant l'appel), sinon depuis l'appel.
    t0 = time.time(); start = LOG0 if since_plan else (os.path.getsize(GAMELOG) if os.path.exists(GAMELOG) else 0)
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
        elif c == 'until_log_plan': until_log(a[1].replace('_', ' '), float(a[2]), since_plan=True)  # lot T4 : la course lit déjà le bilan
        elif c == 'require_log':
            # Correction finale 2 (contrôle 2) : l'épreuve doit être LANCÉE avant de courir. Sans cette garde, une
            # présentation manquée (cheval coincé au départ) donnait un parcours libre, sans chrono ni bilan, compté à
            # tort comme une partie (cf2 partie 1). Départ manqué = échec du pilote, pas une partie de l'épreuve.
            if not until_log(a[1].replace('_', ' '), float(a[2]), since_plan=True): L('DEPART MANQUE : %s absent' % a[1]); break
        elif c == 'state':
            s = state(); L('etat %s' % s)
finally:
    release_all()
    for pr in RECS: pr.wait()
    L('fin du plan')
    time.sleep(900)
