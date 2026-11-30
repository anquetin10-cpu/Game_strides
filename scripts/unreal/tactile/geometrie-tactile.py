# Lot T3 (semaine 3) : oracle STATIQUE de la mise en page tactile du portage, sans moteur ni appareil.
# Recalcule, à partir des mêmes données que UStridesTouchControls (Content/Data/cso_controls_style.json pour SAUT, pause
# et joystick ; constantes de Build() pour les boutons du portage ; strides::safeAreaShift ; mini-carte de
# AStridesHUD::DrawMinimap), les boîtes en points d'écran (px CSS) pour un format donné, puis contrôle : cible >= 44 pt,
# dans la zone sûre, sans chevauchement, hors mini-carte et joystick. Niveau de preuve : [C] (relecture du code, pas
# un rendu). Le rendu réel reste celui de l'Automation Strides.Mobile.TouchLayout [M] et de l'appareil [H].
# Usage : python3 -I geometrie-tactile.py [chemin du json]  (sortie texte, code 1 si un défaut)
import json, sys, os
J = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '../../../unreal/StridesGrandTour/Content/Data/cso_controls_style.json')
views = json.load(open(J))['views']
# Constantes recopiées de StridesTouchControls.cpp (Build) : nom, ancre (x, y), position, taille, alignement, Shipping ?
PORT = [
    ('Interact', (1, 1), (-34, -112), (72, 72), (1, 1), True),
    ('GaitUp', (1, 1), (-116, -14), (68, 68), (1, 1), True),
    ('GaitDown', (1, 1), (-124, -96), (56, 56), (1, 1), True),
    ('Phone', (1, 0), (-68, 10), (76, 48), (1, 0), True),
    ('Save', (.5, 0), (4, 10), (76, 36), (0, 0), False),
    ('Load', (.5, 0), (-4, 10), (76, 36), (1, 0), False),
    ('Mission', (.5, 0), (0, 52), (76, 36), (.5, 0), False),
]
def ex(i, m): return i - m if i > m else 0.0
def layout(W, H, ins, shipping):
    L, T, R, B = ins
    EL, ET, ER, EB = ex(L, 16), ex(T, 10), ex(R, 16), ex(B, 10)
    v = min(views, key=lambda o: abs(o['viewport'][1] - H))  # relevé de hauteur la plus proche (ApplyStyle)
    V0 = v['viewport']; b = v['buttons']
    jr, pr, rb = b['jump']['rect'], b['pause']['rect'], v['rest']['base']['rect']
    box = {
        'Jump': (W - (V0[0] - jr[0]) - ER, H - (V0[1] - jr[1]) - EB, jr[2], jr[3]),
        'Pause': (W - (V0[0] - pr[0]) - ER, pr[1] + ET, pr[2], pr[3]),
    }
    for n, a, p, s, al, ship in PORT:
        if shipping and not ship: continue
        dx = -ER if a[0] >= 1 else EL if a[0] <= 0 else 0
        dy = -EB if a[1] >= 1 else ET if a[1] <= 0 else 0
        box[n] = (a[0] * W + p[0] + dx - al[0] * s[0], a[1] * H + p[1] + dy - al[1] * s[1], s[0], s[1])
    joy = (rb[0] + EL, H - (V0[1] - rb[1]) - EB, rb[2], rb[3])
    ms = 104 if H < 420 else 132
    mm = (W - ms - 16 - ER, 66 + ET, ms, ms)
    return v['viewport'], box, joy, mm
def over(a, b): return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]
FORMATS = [
    # nom, largeur, hauteur (points), insets paysage (gauche, haut, droite, bas)
    ('iPhone 13 (encoche, insets 47/0/47/21, à confirmer sur appareil)', 844, 390, (47, 0, 47, 21)),
    ('iPhone 13 sans insets (fenêtre Mac 844 x 390 points)', 844, 390, (0, 0, 0, 0)),
    ('iPhone 13 mini (812 x 375, insets 50/0/50/21, à confirmer)', 812, 375, (50, 0, 50, 21)),
]
bad_total = 0
for name, W, H, ins in FORMATS:
    for shipping in (True, False):
        V0, box, joy, mm = layout(W, H, ins, shipping)
        L, T, R, B = ins[0], ins[1], W - ins[2], H - ins[3]
        bad = []
        for n, x in box.items():
            if x[0] < L - 1e-3 or x[1] < T - 1e-3 or x[0] + x[2] > R + 1e-3 or x[1] + x[3] > B + 1e-3: bad.append(n + ' hors zone sûre')
            if min(x[2], x[3]) < 44 - 1e-3: bad.append('%s sous 44 pt (%.0f x %.0f)' % (n, x[2], x[3]))
            if over(x, joy): bad.append(n + ' sur le joystick')
            if over(x, mm): bad.append(n + ' sur la mini-carte')
            for m, y in box.items():
                if m > n and over(x, y): bad.append(n + ' sur ' + m)
        if joy[0] < L - 1e-3 or joy[1] + joy[3] > B + 1e-3: bad.append('joystick hors zone sûre')
        print('%s, %s (relevé %dx%d) :' % (name, 'Shipping' if shipping else 'Development', V0[0], V0[1]))
        for n, x in sorted(box.items()): print('  %-9s x=%6.1f y=%6.1f  %5.1f x %5.1f' % (n, *x))
        print('  joystick  x=%6.1f y=%6.1f  %5.1f ; zone du doigt : x < %.0f, y > %.0f' % (joy[0], joy[1], joy[2], W * .45, H * .3))
        print('  mini-carte x=%6.1f y=%6.1f  %5.1f' % mm[:3])
        print('  défauts : ' + (', '.join(bad) if bad else 'aucun'))
        bad_total += len(bad)
sys.exit(1 if bad_total else 0)
