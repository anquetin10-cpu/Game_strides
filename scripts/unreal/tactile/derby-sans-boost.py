# Lot T3 (semaine 3) : modèle 1-D SIMPLIFIÉ du Derby de la Touques (règles de EventRun::moveRivals et aiHorseStep du
# portage, Epreuves.cpp:424-437 et 163-180 ; données de Content/Data/mission_events.json), pour estimer si un joueur
# SANS BOOST (aucun bouton tactile « gallop » tenu dans le portage) peut finir dans le top 3. Hypothèses favorables au
# joueur : départ au même instant, accélération des chevaux de l'IA (4,5 puis 3,6 m/s²), aucune perte en virage, aucune
# sortie de piste, vitesse de pointe tenue jusqu'à l'arrivée. Ce n'est PAS une reproduction du jeu : niveau [C].
# Usage : python3 -I derby-sans-boost.py [mission_events.json]
import json, sys, os
J = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '../../../unreal/StridesGrandTour/Content/Data/mission_events.json')
R = json.load(open(J))['race']
def run(vmax, draw, dt=1 / 60):
    rivals = [{'base': b * R['gallop'] * (0.98 + draw * 0.04), 'prog': R['startS'], 'v': 0.0, 'done': None} for b in R['base']]
    p, pv, t, pdone = R['startS'], 0.0, 0.0, None
    while pdone is None and t < R['timeLimit']:
        t += dt
        for r in rivals:
            lead = r['prog'] - p
            k = 0.9 if lead > 45 else 1.06 if lead < -45 else 1
            surge = 1.06 if r['prog'] > R['finishS'] - 220 else 1
            want = r['base'] * k * surge
            acc = (4.5 if r['v'] < 5 else 3.6) if want > r['v'] else 9
            r['v'] += max(-acc * dt, min(acc * dt, want - r['v']))
            r['prog'] += r['v'] * dt
            if r['done'] is None and r['prog'] >= R['finishS']: r['done'] = t
        acc = 4.5 if pv < 5 else 3.6
        pv += max(-acc * dt, min(acc * dt, vmax - pv))
        p += pv * dt
        if p >= R['finishS']: pdone = t
    ahead = sum(1 for r in rivals if r['done'] is not None and (pdone is None or r['done'] < pdone))
    return pdone, ahead + 1, [round(r['base'], 2) for r in rivals]
for label, vmax in (('sans BOOST, galop allongé 9,72 m/s (plafond du portage en course sans BOOST)', 9.72), ('BOOST tenu sans épuisement, 14 m/s (borne haute)', 14.0)):
    for draw in (0.0, 0.5, 1.0):
        t, pos, bases = run(vmax, draw)
        print('%s ; tirage %.1f (bases %s) : arrivée %s s, place %d/6%s' % (label, draw, bases, '%.1f' % t if t else 'hors délai', pos, '  -> HORS TOP 3' if pos > 3 else ''))
