# Lot S2 (mesure) : P1 « ~2 i/s après reconfiguration HDMI ». Lit ou fixe l'attribut AXFullScreen de la fenêtre du
# SEUL processus du jeu (pid donné) par l'API d'accessibilité (AXUIElementCreateApplication(pid) : aucune autre
# application n'est touchée). Aucun clic, aucune touche. Refuse d'agir si le pid n'est pas StridesGrandTour.
# Usage (python autorisé du banc, via launchctl) : python3 -I ax-pleinecran.py <pid> <journal> [0|1]
import ctypes, ctypes.util, subprocess, sys, time

pid = int(sys.argv[1]); out = sys.argv[2]
want = int(sys.argv[3]) if len(sys.argv) > 3 else None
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
CF.CFBooleanGetValue.restype = ctypes.c_bool; CF.CFBooleanGetValue.argtypes = [vp]
kTrue = vp.in_dll(CF, 'kCFBooleanTrue'); kFalse = vp.in_dll(CF, 'kCFBooleanFalse')
log(f'AX autorisé : {AS.AXIsProcessTrusted()}')
app = AS.AXUIElementCreateApplication(pid)
wins = vp()
e = AS.AXUIElementCopyAttributeValue(app, S('AXWindows'), ctypes.byref(wins))
if e != 0 or not wins.value:
    log(f'fenêtres du jeu illisibles (erreur AX {e})'); sys.exit(1)
def fs(w):
    v = vp()
    return CF.CFBooleanGetValue(v) if AS.AXUIElementCopyAttributeValue(w, S('AXFullScreen'), ctypes.byref(v)) == 0 and v.value else None
w = CF.CFArrayGetValueAtIndex(wins, 0)
log(f'fenêtre 0 du jeu : AXFullScreen {fs(w)}')
if want is not None:
    e = AS.AXUIElementSetAttributeValue(w, S('AXFullScreen'), kTrue if want else kFalse)
    time.sleep(2)
    log(f'AXFullScreen demandé {want} : erreur AX {e} ; relu {fs(w)}')
