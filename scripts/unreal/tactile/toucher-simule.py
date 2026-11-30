# Semaine 3, lot T3b : toucher simulé dans le paquet Development (option -faketouches de Slate : bouton gauche de la
# souris = doigt 0), joué par l'agent comme un joueur. Règles du poste partagé (27/11) :
#  - événements ADRESSÉS AU SEUL PROCESSUS DU JEU (CGEventPostToPid), jamais au flux global ; modificateurs forcés à 0 ;
#    aucune touche fn, Globe, Cmd ni Ctrl ;
#  - avant chaque rafale, `garde <pid>` : jeu au premier plan et aucune fenêtre système modale, sinon attente sans rien
#    envoyer (abandon au-delà de STRIDES_PATIENCE s) ;
#  - captures de la SEULE fenêtre du jeu (screencapture -l) ; aucune autre fenêtre touchée.
# Aucune console, ni F8, ni autopilote, ni -StridesShots. Coordonnées du plan en points, relatives au CONTENU de la
# fenêtre du jeu (sous la barre de titre, hauteur lue par `garde` : hauteur de la fenêtre − hauteur demandée).
# Usage (job launchd, seul python autorisé à poster et à capturer) :
#   STRIDES_PID=<pid> STRIDES_CONTENU_H=390 python3.11 -I toucher-simule.py <dossier> <plan.txt>
# Plan, une commande par ligne :
#   toucher <x> <y> [s]          doigt posé puis levé (s : durée tenue, défaut 0,12)
#   glisser <x0> <y0> <x1> <y1> <s> [tenir_s]   doigt posé, déplacé en <s> s, tenu encore tenir_s, levé
#   touche <code> [s]            touche du clavier (code virtuel macOS), tenue s (défaut 0,07)
#   poser <x> <y> | lever <x> <y>   doigt posé (tenu pendant les commandes suivantes) puis levé
#   appuyer <code> | relacher <code>   touche tenue pendant les commandes suivantes (relâchée à la fin du plan)
#   attendre <s> | capture <nom>
import ctypes, ctypes.util, os, subprocess, sys, time
cg = ctypes.CDLL(ctypes.util.find_library('CoreGraphics'))
class P(ctypes.Structure): _fields_ = [('x', ctypes.c_double), ('y', ctypes.c_double)]
cg.CGEventCreateMouseEvent.restype = ctypes.c_void_p
cg.CGEventCreateMouseEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint32, P, ctypes.c_uint32]
cg.CGEventCreateKeyboardEvent.restype = ctypes.c_void_p
cg.CGEventCreateKeyboardEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint16, ctypes.c_bool]
cg.CGEventPostToPid.argtypes = [ctypes.c_int32, ctypes.c_void_p]
cg.CGEventSetFlags.argtypes = [ctypes.c_void_p, ctypes.c_uint64]
cf = ctypes.CDLL(ctypes.util.find_library('CoreFoundation')); cf.CFRelease.argtypes = [ctypes.c_void_p]
OUT, PLAN = sys.argv[1], sys.argv[2]
PID = int(os.environ.get('STRIDES_PID') or 0)
PATIENCE = float(os.environ.get('STRIDES_PATIENCE') or 600)
CONTENU_H = float(os.environ.get('STRIDES_CONTENU_H') or 390)
if PID and 'StridesGrandTour' not in subprocess.run(['ps', '-p', str(PID), '-o', 'comm='], capture_output=True, text=True).stdout:
    PID = 0  # le pid donné n'est pas le jeu : aucune entrée ne part
T = '/Volumes/Stockage-Qualification/Mac-Mini-Migration/Active-Projects/grand-tour-unreal/.ue-cache/travail/livraison/outils'
GARDE = os.path.join(T, 'garde')
os.makedirs(OUT, exist_ok=True)
log = open(os.path.join(OUT, 'toucher.log'), 'a')
def L(m): log.write(time.strftime('%H:%M:%S') + ' ' + m + '\n'); log.flush()
WIN = [0, 0.0, 0.0, 0.0, 0.0]  # id, x, y, largeur, hauteur (points, écran)
def front():
    t0 = time.time(); said = None
    while True:
        r = subprocess.run([GARDE, str(PID)], capture_output=True, text=True)
        out = r.stdout.strip()
        if r.returncode == 0:
            a = out.split()
            WIN[:] = [int(a[1]), float(a[2]), float(a[3]), float(a[4]), float(a[5])]
            return True, out
        if out != said: L('garde : ' + out); said = out
        if time.time() - t0 > PATIENCE: return False, out
        time.sleep(2)
def ecran(x, y):
    # Contenu de la fenêtre : sous la barre de titre (hauteur de la fenêtre − hauteur du contenu).
    return P(WIN[1] + x, WIN[2] + (WIN[4] - CONTENU_H) + y)
def souris(kind, x, y):
    e = cg.CGEventCreateMouseEvent(None, kind, ecran(x, y), 0)
    cg.CGEventSetFlags(e, 0); cg.CGEventPostToPid(PID, e); cf.CFRelease(e)
MOVED, DOWN, UP, DRAGGED = 5, 1, 2, 6
def key(c, d):
    e = cg.CGEventCreateKeyboardEvent(None, c, d); cg.CGEventSetFlags(e, 0); cg.CGEventPostToPid(PID, e); cf.CFRelease(e)
def capture(nom):
    p = os.path.join(OUT, time.strftime('%H%M%S-') + nom + '.png')
    subprocess.run(['/usr/sbin/screencapture', '-x', '-o', '-l', str(WIN[0]), p]); L('capture ' + os.path.basename(p))
# Un job de « launchctl submit » est relancé à sa sortie : un plan déjà joué n'est jamais rejoué (verrou), et le
# processus attend ensuite que jouer-tactile.sh retire le job.
VERROU = os.path.join(OUT, '.verrou-' + os.path.basename(PLAN))
if os.path.exists(VERROU): time.sleep(3600); sys.exit(0)
open(VERROU, 'w').write('fait')
L('début du plan %s (pid du jeu %d)' % (PLAN, PID))
if not PID: L('ABANDON : jeu absent'); sys.exit(1)
down = False
HELD = set()
try:
    for line in open(PLAN):
        a = line.split('#')[0].split()
        if not a: continue
        c = a[0]; L(' '.join(a))
        if c in ('toucher', 'glisser', 'touche', 'capture', 'appuyer', 'poser'):
            ok, n = front()
            if not ok: L('ABANDON avant %s : %s' % (c, n)); break
        if c == 'toucher':
            x, y = float(a[1]), float(a[2]); s = float(a[3]) if len(a) > 3 else 0.12
            souris(MOVED, x, y); time.sleep(0.05)
            souris(DOWN, x, y); down = True; time.sleep(s)
            souris(UP, x, y); down = False; time.sleep(0.05)
        elif c == 'glisser':
            x0, y0, x1, y1, s = map(float, a[1:6]); tenir = float(a[6]) if len(a) > 6 else 0
            souris(MOVED, x0, y0); time.sleep(0.05)
            souris(DOWN, x0, y0); down = True
            n = max(2, int(s * 30))
            for i in range(1, n + 1):
                time.sleep(s / n); souris(DRAGGED, x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n)
            time.sleep(tenir)
            souris(UP, x1, y1); down = False
        elif c == 'touche':
            k = int(a[1]); key(k, True); time.sleep(float(a[2]) if len(a) > 2 else 0.07); key(k, False)
        elif c == 'poser': souris(MOVED, float(a[1]), float(a[2])); time.sleep(0.05); souris(DOWN, float(a[1]), float(a[2])); down = True
        elif c == 'lever': souris(UP, float(a[1]), float(a[2])); down = False
        elif c == 'appuyer': key(int(a[1]), True); HELD.add(int(a[1]))
        elif c == 'relacher': key(int(a[1]), False); HELD.discard(int(a[1]))
        elif c == 'attendre': time.sleep(float(a[1]))
        elif c == 'capture': capture(a[1])
finally:
    if down: souris(UP, 0, 0)
    for k in HELD: key(k, False)
    L('fin du plan')
    time.sleep(3600)
