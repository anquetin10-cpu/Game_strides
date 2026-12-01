# Lot M4 (mesure) : P1 « ~1,9 i/s après Viewport Size Mismatch 1920 x 1050 ». Lit ou fixe la taille de la fenêtre du
# SEUL processus du jeu (pid donné) par l'API d'accessibilité (AXUIElementCreateApplication(pid) : aucune autre
# application n'est touchée). Aucun clic, aucune touche. Refuse d'agir si le pid n'est pas StridesGrandTour.
# Usage (python autorisé du banc, via launchctl) : python3 -I ax-taille.py <pid> <journal> [largeur hauteur]
import ctypes, ctypes.util, subprocess, sys, time

pid = int(sys.argv[1]); out = sys.argv[2]
want = (float(sys.argv[3]), float(sys.argv[4])) if len(sys.argv) > 4 else None
def log(s):
    with open(out, 'a') as f: f.write(time.strftime('%H:%M:%S ') + s + '\n')
name = subprocess.run(['ps', '-p', str(pid), '-o', 'comm='], capture_output=True, text=True).stdout.strip()
if not name.endswith('StridesGrandTour'):
    log(f'REFUS : pid {pid} n\'est pas le jeu ({name!r})'); sys.exit(2)
AS = ctypes.cdll.LoadLibrary('/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices')
CF = ctypes.cdll.LoadLibrary(ctypes.util.find_library('CoreFoundation'))
vp = ctypes.c_void_p
AS.AXIsProcessTrusted.restype = ctypes.c_bool
AS.AXUIElementCreateApplication.restype = vp; AS.AXUIElementCreateApplication.argtypes = [ctypes.c_int]
AS.AXUIElementCopyAttributeValue.restype = ctypes.c_int; AS.AXUIElementCopyAttributeValue.argtypes = [vp, vp, ctypes.POINTER(vp)]
AS.AXUIElementSetAttributeValue.restype = ctypes.c_int; AS.AXUIElementSetAttributeValue.argtypes = [vp, vp, vp]
AS.AXValueCreate.restype = vp; AS.AXValueCreate.argtypes = [ctypes.c_int, vp]
AS.AXValueGetValue.restype = ctypes.c_bool; AS.AXValueGetValue.argtypes = [vp, ctypes.c_int, vp]
CF.CFStringCreateWithCString.restype = vp; CF.CFStringCreateWithCString.argtypes = [vp, ctypes.c_char_p, ctypes.c_uint32]
CF.CFArrayGetCount.restype = ctypes.c_long; CF.CFArrayGetCount.argtypes = [vp]
CF.CFArrayGetValueAtIndex.restype = vp; CF.CFArrayGetValueAtIndex.argtypes = [vp, ctypes.c_long]
S = lambda s: CF.CFStringCreateWithCString(None, s.encode(), 0x08000100)
class CGSize(ctypes.Structure): _fields_ = [('w', ctypes.c_double), ('h', ctypes.c_double)]
class CGPoint(ctypes.Structure): _fields_ = [('x', ctypes.c_double), ('y', ctypes.c_double)]
kSize, kPoint = 2, 1
log(f'AX autorisé : {AS.AXIsProcessTrusted()}')
app = AS.AXUIElementCreateApplication(pid)
wins = vp()
e = AS.AXUIElementCopyAttributeValue(app, S('AXWindows'), ctypes.byref(wins))
if e != 0 or not wins.value:
    log(f'fenêtres du jeu illisibles (erreur AX {e})'); sys.exit(1)
n = CF.CFArrayGetCount(wins)
def geom(w):
    v = vp(); sz = CGSize(); pt = CGPoint()
    if AS.AXUIElementCopyAttributeValue(w, S('AXSize'), ctypes.byref(v)) == 0: AS.AXValueGetValue(v, kSize, ctypes.byref(sz))
    if AS.AXUIElementCopyAttributeValue(w, S('AXPosition'), ctypes.byref(v)) == 0: AS.AXValueGetValue(v, kPoint, ctypes.byref(pt))
    return pt.x, pt.y, sz.w, sz.h
for i in range(n):
    w = CF.CFArrayGetValueAtIndex(wins, i)
    log(f'fenêtre {i} du jeu : position et taille {geom(w)}')
if want and n:
    w = CF.CFArrayGetValueAtIndex(wins, 0)
    sz = CGSize(*want)
    e = AS.AXUIElementSetAttributeValue(w, S('AXSize'), AS.AXValueCreate(kSize, ctypes.byref(sz)))
    time.sleep(1)
    log(f'taille demandée {want} : erreur AX {e} ; relue {geom(w)}')
