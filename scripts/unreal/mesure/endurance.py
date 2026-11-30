#!/usr/bin/env python3
"""Semaine 3, lot T1 (unreal/docs/livraison/endurance-semaine3.md) : bilan d'une session d'endurance du paquet Mac.

Lecture seule. Lit le dossier d'une passe de scripts/unreal/memoire/mesure-paquet.sh (footprint-<t>s.txt, banc.log,
memoire-*.csv de la sonde si présent) et une série de temps d'image, puis compare aux seuils du plan (iPhone 13, donnés
pour référence sur Mac) : 0 plantage / fermeture, i/s moyen, p95 <= 33,3 ms, p99 <= 50 ms, pic et pente mémoire.

Sources de temps d'image (une seule) :
  --csvprof <Profile(...).csv>   profileur CSV du moteur (Development, -csvCaptureFrames) : colonne FrameTime (ms) ;
  --intervalles <fichier.csv>    une ligne « t_s,ms » par image (t_s = secondes depuis le lancement), ex. produite par
                                 xctrace-images.py à partir d'une trace Instruments (Shipping, mesure externe).
Exclusions : --exclure <a>-<b> (secondes depuis le lancement, répétable) retire des statistiques d'images ET de la pente
mémoire une période (reconnexion HDMI, chargement) ; --depuis <s> (défaut 120) ignore le démarrage.
Sortie : JSON sur la sortie standard (et --sortie <fichier.json>) ; rien d'autre n'est écrit.
Aucun chiffre n'est inventé : une valeur absente vaut null.
"""
import argparse
import csv
import glob
import json
import math
import os
import re
import sys

SEUILS = {"p95_ms": 33.3, "p99_ms": 50.0, "ips_min": 30.0}


def footprint_series(d):
    pts = []
    for p in glob.glob(os.path.join(d, "footprint-*s.txt")):
        t = int(re.search(r"footprint-(\d+)s\.txt$", p).group(1))
        m = re.search(r"Footprint:\s*([\d.]+)\s*(KB|MB|GB)", open(p, errors="replace").read())
        if m:
            v = float(m.group(1)) * {"KB": 1 / 1024, "MB": 1, "GB": 1024}[m.group(2)]
            pts.append((t, v))
    return sorted(pts)


def pente(pts):
    """Régression linéaire, Mo/min."""
    if len(pts) < 3:
        return None
    n = len(pts); mx = sum(t for t, _ in pts) / n; my = sum(v for _, v in pts) / n
    sxx = sum((t - mx) ** 2 for t, _ in pts)
    if sxx == 0:
        return None
    return sum((t - mx) * (v - my) for t, v in pts) / sxx * 60.0


def centile(xs, q):
    if not xs:
        return None
    s = sorted(xs); k = (len(s) - 1) * q; f = math.floor(k); c = math.ceil(k)
    return s[f] if f == c else s[f] + (s[c] - s[f]) * (k - f)


def lire_csvprof(p):
    with open(p, newline="", errors="replace") as f:
        r = csv.reader(f)
        head = next(r)
        if "FrameTime" not in head:
            sys.exit("pas de colonne FrameTime dans " + p)
        i = head.index("FrameTime")
        out = []
        for row in r:
            if len(row) <= i or not row[0] or row[0] in ("EVENTS", "[HasHeaderRowAtEnd]") or row[0].startswith("["):
                continue
            try:
                out.append(float(row[i]))
            except ValueError:
                pass
    # Le profileur CSV n'horodate pas les images : temps reconstitué par cumul des FrameTime (début de capture = 0).
    t = 0.0; res = []
    for ms in out:
        t += ms / 1000.0; res.append((t, ms))
    return res


def lire_intervalles(p):
    res = []
    for line in open(p):
        a = line.strip().split(",")
        if len(a) >= 2 and not a[0].startswith(("#", "t_s")):
            res.append((float(a[0]), float(a[1])))
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("passe")
    ap.add_argument("--csvprof"); ap.add_argument("--intervalles")
    ap.add_argument("--decalage", type=float, default=0.0, help="secondes ajoutées aux t des images (début de capture)")
    ap.add_argument("--exclure", action="append", default=[])
    ap.add_argument("--depuis", type=float, default=120.0)
    ap.add_argument("--sortie")
    a = ap.parse_args()
    excl = [tuple(float(x) for x in e.split("-")) for e in a.exclure]
    hors = lambda t: not any(lo <= t <= hi for lo, hi in excl)
    r = {"passe": os.path.abspath(a.passe), "exclusions_s": excl, "depuis_s": a.depuis, "seuils_iphone13": SEUILS}
    banc = open(os.path.join(a.passe, "banc.log"), errors="replace").read() if os.path.exists(os.path.join(a.passe, "banc.log")) else ""
    r["arret_seul"] = bool(re.search(r"s'est arrêté seul", banc))
    r["plantage_signale"] = bool(re.search(r"ATTENTION : (rapport de plantage|CrashReportClient lancé)", banc))
    fp = footprint_series(a.passe)
    r["footprint_releves"] = len(fp)
    if fp:
        r["footprint_pic_mo"] = round(max(v for _, v in fp), 1)
        r["footprint_debut_mo"] = round(fp[0][1], 1); r["footprint_fin_mo"] = round(fp[-1][1], 1)
        r["duree_releves_s"] = fp[-1][0]
        utile = [(t, v) for t, v in fp if t >= a.depuis and hors(t)]
        p = pente(utile)
        r["footprint_pente_mo_min"] = None if p is None else round(p, 2)
        r["footprint_pic_utile_mo"] = round(max(v for _, v in utile), 1) if utile else None
    fr = None
    if a.csvprof:
        fr = lire_csvprof(a.csvprof); r["source_images"] = "profileur CSV " + os.path.basename(a.csvprof)
    elif a.intervalles:
        fr = lire_intervalles(a.intervalles); r["source_images"] = "intervalles " + os.path.basename(a.intervalles)
    if fr:
        fr = [(t + a.decalage, ms) for t, ms in fr]
        ut = [ms for t, ms in fr if t >= a.depuis and hors(t)]
        r["images_total"] = len(fr); r["images_retenues"] = len(ut)
        if ut:
            tot = sum(ut) / 1000.0
            r["ips_moyen"] = round(len(ut) / tot, 2)
            r["temps_image_ms"] = {k: round(centile(ut, q), 2) for k, q in (("p50", .5), ("p95", .95), ("p99", .99))}
            r["temps_image_ms"]["max"] = round(max(ut), 2)
            r["images_sup_50ms"] = sum(1 for x in ut if x > 50.0)
            r["images_sup_100ms"] = sum(1 for x in ut if x > 100.0)
            r["verdict"] = {
                "p95": r["temps_image_ms"]["p95"] <= SEUILS["p95_ms"],
                "p99": r["temps_image_ms"]["p99"] <= SEUILS["p99_ms"],
                "ips_30": r["ips_moyen"] >= SEUILS["ips_min"],
            }
            # Tranches de 60 s : repère les chutes durables (ex. ~2 i/s après une reconnexion HDMI).
            tr = {}
            for t, ms in fr:
                b = int(t // 60); tr.setdefault(b, []).append(ms)
            r["ips_par_minute"] = {str(b): round(len(v) / (sum(v) / 1000.0), 1) for b, v in sorted(tr.items()) if sum(v) > 0}
    js = json.dumps(r, ensure_ascii=False, indent=1)
    if a.sortie:
        open(a.sortie, "w").write(js + "\n")
    print(js)


if __name__ == "__main__":
    main()
