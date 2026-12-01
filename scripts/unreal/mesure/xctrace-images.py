#!/usr/bin/env python3
"""Semaine 3, lot T1 : temps d'image EXTERNE d'une session d'endurance (Shipping compris, aucun outil dans le jeu).

Lit les traces Instruments trace-<f>s.trace d'une passe de scripts/unreal/mesure/endurance.sh (instrument « Metal
Application » attaché au pid du jeu), exporte la table ca-client-present-request (une ligne par demande de présentation
d'un CAMetalDrawable par le processus du jeu) et écrit <passe>/intervalles.csv : « t_s,ms » où t_s = <f> + instant dans
la fenêtre (secondes depuis le lancement, à quelques secondes près : démarrage de l'enregistrement) et ms = écart avec la
présentation précédente DE LA MÊME FENÊTRE (aucun écart n'enjambe deux fenêtres). Lecture seule des traces.
Usage : python3 scripts/unreal/mesure/xctrace-images.py <passe> [pid]
"""
import glob
import os
import re
import subprocess
import sys
import xml.etree.ElementTree as ET

env = dict(os.environ, DEVELOPER_DIR=os.environ.get("DEVELOPER_DIR", "/Applications/Xcode.app/Contents/Developer"))


def presentations(trace, pid):
    x = subprocess.run(["xcrun", "xctrace", "export", "--input", trace, "--xpath",
                        '/trace-toc/run[@number="1"]/data/table[@schema="ca-client-present-request"]'],
                       capture_output=True, text=True, env=env).stdout
    if "<row>" not in x:
        return []
    root = ET.fromstring(x)
    ids = {}
    for el in root.iter():
        if el.get("id") is not None:
            ids[el.get("id")] = el
    out = []
    for row in root.iter("row"):
        kids = list(row)
        st = kids[0]
        st = ids.get(st.get("ref"), st) if st.get("ref") else st
        proc = row.find("process")
        if proc is not None and proc.get("ref"):
            proc = ids.get(proc.get("ref"), proc)
        if pid and proc is not None and str(pid) not in (proc.get("fmt") or ""):
            continue
        out.append(int(st.text) / 1e9)
    return sorted(out)


def main():
    d = sys.argv[1]; pid = sys.argv[2] if len(sys.argv) > 2 else None
    if pid is None:
        m = re.findall(r" pid (\d+)$", open(os.path.join(d, "banc.log")).read(), re.M)
        pid = m[-1] if m else None
    # Début réel de chaque fenêtre : heure de la ligne « fenêtre <f> s » de xctrace.log (l'enregistrement précédent peut
    # retarder le suivant) moins l'heure du lancement (« pid » de banc.log) ; à défaut, <f>.
    def sec(h):
        a, b, c = map(int, h.split(":")); return a * 3600 + b * 60 + c
    lanc = re.findall(r"^(\d\d:\d\d:\d\d) pid \d+$", open(os.path.join(d, "banc.log")).read(), re.M)
    debut = {}
    xl = os.path.join(d, "xctrace.log")
    if lanc and os.path.exists(xl):
        for h, f in re.findall(r"^(\d\d:\d\d:\d\d) fenêtre (\d+) s$", open(xl).read(), re.M):
            debut[int(f)] = (sec(h) - sec(lanc[-1])) % 86400
    lignes = ["t_s,ms"]; bilan = []
    for tr in sorted(glob.glob(os.path.join(d, "trace-*s.trace")), key=lambda p: int(re.search(r"trace-(\d+)s", p).group(1))):
        f0 = int(re.search(r"trace-(\d+)s", tr).group(1)); f = debut.get(f0, f0)
        ts = presentations(tr, pid)
        for a, b in zip(ts, ts[1:]):
            lignes.append("%.4f,%.3f" % (f + b, (b - a) * 1000.0))
        bilan.append("fenêtre %d s (début réel ~%d s) : %d présentations sur %.1f s" % (f0, f, len(ts), (ts[-1] - ts[0]) if len(ts) > 1 else 0))
    open(os.path.join(d, "intervalles.csv"), "w").write("\n".join(lignes) + "\n")
    print("\n".join(bilan)); print("%d intervalles écrits dans %s" % (len(lignes) - 1, os.path.join(d, "intervalles.csv")))


if __name__ == "__main__":
    main()
