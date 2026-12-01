#!/usr/bin/env python3
"""Semaine 2, lot S5 (unreal/docs/livraison/streaming-paris.md) : lecture d'une exécution du scénario s5-paris-zone.

Rapproche le CSV de la sonde mémoire (-StridesMemProbe ; repères « scenario » toutes les 30 images, index = image) du CSV
du scénario (position par image), classe chaque repère avant / dans / après la zone de Paris (paris_gp.json site.bounds),
et donne pour chaque segment la mémoire du processus (phys_footprint) et le temps d'image. Donne aussi l'écart mémoire
et la durée entre les repères paris_obstacles_debut/fin et paris_arene_debut/fin (construction de Paris).

Usage : python3 paris-zone.py <memoire-*.csv> <s5-paris-zone-N.csv> [paris_gp.json]
"""
import csv
import json
import os
import statistics
import sys


def rows(path):
    with open(path, newline="") as f:
        return list(csv.DictReader(line for line in f if not line.startswith("#")))


def num(v):
    try:
        return float(v)
    except (TypeError, ValueError):
        return float("nan")


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    mem, scen = rows(argv[1]), rows(argv[2])
    here = os.path.dirname(os.path.abspath(__file__))
    paris = argv[3] if len(argv) > 3 else os.path.join(here, "../../../unreal/StridesGrandTour/Content/Data/paris_gp.json")
    b = json.load(open(paris))["site"]["bounds"]
    pos = {int(r["frame"]): (num(r["x"]), num(r["z"])) for r in scen}
    out = {}
    marks = {r["phase"]: r for r in mem if r["phase"].startswith("paris_")}
    for a, z in (("paris_obstacles_debut", "paris_obstacles_fin"), ("paris_arene_debut", "paris_arene_fin")):
        if a in marks and z in marks:
            d = {k: num(marks[z][k]) - num(marks[a][k]) for k in ("t_s", "phys_footprint_mb", "llm_total_mb", "llm_strides_monde_mb")
                 if k in marks[a]}
            out[a.replace("_debut", "")] = {"duree_ms": round(d["t_s"] * 1000, 1), "footprint_mb": round(d["phys_footprint_mb"], 1),
                                            "llm_total_mb": round(d.get("llm_total_mb", float("nan")), 2),
                                            "llm_strides_monde_mb": round(d.get("llm_strides_monde_mb", float("nan")), 2)}
    seg = {"avant": [], "dans": [], "apres": []}
    entered = False
    for r in mem:
        if r["phase"] != "scenario":
            continue
        f = int(r["index"])
        if f not in pos:
            continue
        x, z = pos[f]
        inside = b["x0"] <= x <= b["x1"] and b["z0"] <= z <= b["z1"]
        entered = entered or inside
        key = "dans" if inside else ("apres" if entered else "avant")
        seg[key].append((f, x, num(r["phys_footprint_mb"]), num(r["llm_total_mb"]) if "llm_total_mb" in r else float("nan")))
    # Temps du jeu, du rendu et du GPU : échantillons de la sonde (« echantillon », dernière image de chaque seconde) rangés
    # au segment du repère précédent. Le temps d'image moyen ne dit rien ici : au pas fixe (-UseFixedTimeStep) il vaut 33,33 ms.
    frame_ms = {"avant": [], "dans": [], "apres": []}
    cur = None
    for r in mem:
        if r["phase"] == "scenario" and int(r["index"]) in pos:
            f = int(r["index"])
            cur = next((k for k, v in seg.items() if any(e[0] == f for e in v)), cur)
        elif r["phase"] == "echantillon" and cur and num(r["gpu_ms"]) >= 0:
            frame_ms[cur].append((num(r["game_ms"]), num(r["render_ms"]), num(r["gpu_ms"])))
    for k, v in seg.items():
        if not v:
            out[k] = None
            continue
        out[k] = {"reperes": len(v), "x": [round(v[0][1]), round(v[-1][1])], "footprint_mb_debut": v[0][2], "footprint_mb_fin": v[-1][2],
                  "footprint_mb_max": max(e[2] for e in v), "jeu_rendu_gpu_ms_medianes": [round(statistics.median(e[i] for e in frame_ms[k]), 2) for i in range(3)] if frame_ms[k] else None}
    if seg["avant"] and seg["apres"]:
        out["retenu_apres_sortie_mb"] = round(seg["apres"][-1][2] - seg["avant"][-1][2], 1)
        if seg["dans"]:
            out["entree_mb"] = round(seg["dans"][-1][2] - seg["avant"][-1][2], 1)
    print(json.dumps(out, ensure_ascii=False, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
