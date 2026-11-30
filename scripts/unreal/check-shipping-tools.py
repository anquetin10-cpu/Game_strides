#!/usr/bin/env python3
"""Contrôle J1-F : les outils de développement sont absents du binaire Shipping.

Usage : python3 scripts/unreal/check-shipping-tools.py <binaire ou .app Shipping> [<binaire ou .app Development>]

Mac ou iOS (lot M2) : chaque argument est soit l'exécutable Mach-O, soit un dossier .app (Mac : Contents/Info.plist ;
iOS : Info.plist à la racine), dont l'exécutable est lu dans CFBundleExecutable.

Cherche, dans le binaire, les chaînes des outils de capture, de démonstration et des options -Strides* de débogage,
encodées comme le moteur les range (TCHAR : UTF-16LE ou UTF-32LE selon la version du moteur) et en UTF-8. Sortie 0 si aucune n'est trouvée dans le
Shipping. Le binaire Development, s'il est donné, sert de témoin : les mêmes chaînes doivent y être (sinon la recherche
ne prouve rien).
"""
import os
import plistlib
import sys

CHAINES = [
    'StridesShotsDir', 'StridesShots=', 'StridesPerfSansCapture', 'StridesPerfWarm', 'StridesMontePoses',
    'StridesHorseView=', 'StridesHorseScale=', 'StridesMonte=', 'StridesRider=', 'StridesTack=',
    # Étape A : relevé des os (-StridesAnimLog), réglages des écarts volontaires (-StridesPieds, -StridesBassin).
    'StridesAnimLog=', 'StridesPieds=', 'StridesBassin=',
    'Démo parcours', 'DÉMONSTRATION AUTOMATIQUE', 'F5 sauvegarder', 'Strides souris',
    # Jalon J3 (correction après contrôle adverse) : boutons tactiles d'outils du portage, non construits en Shipping.
    # Libellés courts cherchés comme chaînes ENTIÈRES (zéro final et initial) : « MISSION » est aussi dans des chaînes
    # du moteur en UTF-8 (« ADMISSIONS », « U_NO_WRITE_PERMISSION »).
    '\0SAUVER\0', '\0CHARGER\0', '\0MISSION\0',
    # Jalon J5 : mode de capture « nuit » et relevé des appels de dessin du moteur de rendu (outils hors Shipping).
    'Strides shot nuit', 'dessins du rendu',
    # Lot M1 : sonde mémoire (-StridesMemProbe, -StridesMemProbeDir) et interrupteur de diagnostic du relief, hors Shipping.
    'StridesMemProbe', 'StridesTerrainCollision=', 'strides-memoire v1', 'Strides sonde m',
    # Lot M3 : exécuteur de scénario déterministe (-StridesScenario, enregistrement par le guide), hors Shipping.
    'StridesScenario=', 'StridesScenarioRecord', 'Strides scénario', 'strides_scenario',
    # Lot M4 : relevés de mesure des P1 (marée, véhicule au volant, redimensionnement de la fenêtre), hors Shipping.
    'Strides mesure mar', 'Strides mesure v', 'Strides mesure fen',
    # Semaine 2, lot S1 : rejeu en boucle des scénarios (mesure mémoire en jeu) ; la sonde, inerte sans -StridesMemProbe,
    # est déjà cherchée plus haut (« StridesMemProbe », « strides-memoire v1 », « Strides sonde m »).
    'StridesScenarioLoop', 'rejeu en boucle',
    # Semaine 2, lot S2 : diagnostic de la présentation Metal et simulation du changement d'écran, hors Shipping. Le nom
    # nu « StridesDisplayDiag » n'est pas cherché : il figure en Shipping comme NOM DU FICHIER SOURCE (StridesDisplayDiag.mm,
    # unité vide) dans la table de symboles de débogage, sans code ; on cherche l'option et le message d'activation.
    'StridesDisplayDiag=', 'diagnostic actif (simulation', 'StridesSimEcran', 'StridesEcranRemede', 'Strides mesure écran', 'nextDrawable lent',
    # Semaine 2, lot S4 : interrupteur de diagnostic du plantage au lancement (course LLM), Mac hors Shipping ; l'option est
    # lue dans argv brut, donc en UTF-8 (cherchée aussi en UTF-16/32) ; message du bilan au journal.
    '-StridesCourseLLM', 'Strides course LLM',
    # Semaine 2, lot S5 : repères de la sonde autour de la construction de Paris (Mark vide en Shipping).
    'paris_arene_debut', 'paris_obstacles_debut',
]


def trouve(data, s):
    return [enc for enc in ('utf-16-le', 'utf-32-le', 'utf-8') if s.encode(enc) in data]



def executable(path):
    """Exécutable Mach-O d'un argument : le fichier lui-même, ou celui d'un .app Mac ou iOS (CFBundleExecutable)."""
    if not os.path.isdir(path):
        return path
    for plist, base in (('Contents/Info.plist', 'Contents/MacOS'), ('Info.plist', '')):
        f = os.path.join(path, plist)
        if os.path.isfile(f):
            with open(f, 'rb') as h:
                return os.path.join(path, base, plistlib.load(h)['CFBundleExecutable'])
    raise SystemExit(f'{path} : aucun Info.plist (ni Contents/Info.plist ni Info.plist)')


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    ship = open(executable(sys.argv[1]), 'rb').read()
    dev = open(executable(sys.argv[2]), 'rb').read() if len(sys.argv) > 2 else None
    mauvais = 0
    for s in CHAINES:
        t = trouve(ship, s)
        temoin = '' if dev is None else (' ; Development : ' + (','.join(trouve(dev, s)) or 'absente'))
        print(f'{s!r:32} Shipping : {",".join(t) or "absente"}{temoin}')
        mauvais += bool(t)
    print(f'{mauvais} chaîne(s) d\'outils trouvée(s) dans le Shipping sur {len(CHAINES)}')
    return 1 if mauvais else 0


if __name__ == '__main__':
    sys.exit(main())
