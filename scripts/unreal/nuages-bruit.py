#!/usr/bin/env python3
"""Jalon J5 (correction) : texture de bruit des nuages du portage, d'après le fbm du ciel du web (src/world/sky.js : vnoise
de hash12, cinq octaves, amplitude 0,5 puis divisée par deux, fréquence ×2).

Le web calcule le bruit dans le shader, sans période ; une texture doit se répéter. Choix du portage (plan.md, choix n° 44) :
même bruit de valeur (hash12 du web, interpolation f² (3 − 2 f)), mais périodique (cellules prises modulo la période de
chaque octave) et sans la rotation entre octaves (mat2(1,6 ; 1,2 ; −1,2 ; 1,6), qui casserait la périodicité). La texture
couvre 8 unités de p (p = position × 0,00042 du web), soit 19 km de ciel avant répétition.

Usage : python3 scripts/unreal/nuages-bruit.py <sortie.png> [taille=512]   (bibliothèque standard seule)
"""
import math
import struct
import sys
import zlib

OUT = sys.argv[1]
N = int(sys.argv[2]) if len(sys.argv) > 2 else 512
BASE = 8  # unités de p couvertes par la texture (période de la première octave)


def fract(x):
    return x - math.floor(x)


def hash12(x, y):
    # sky.js : vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z);
    p = [fract(x * 0.1031), fract(y * 0.1031), fract(x * 0.1031)]
    d = p[0] * (p[1] + 33.33) + p[1] * (p[2] + 33.33) + p[2] * (p[0] + 33.33)
    p = [v + d for v in p]
    return fract((p[0] + p[1]) * p[2])


def vnoise(x, y, period):
    ix, iy = math.floor(x), math.floor(y)
    fx, fy = x - ix, y - iy
    ux, uy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a = hash12(ix % period, iy % period)
    b = hash12((ix + 1) % period, iy % period)
    c = hash12(ix % period, (iy + 1) % period)
    d = hash12((ix + 1) % period, (iy + 1) % period)
    return (a + (b - a) * ux) + ((c + (d - c) * ux) - (a + (b - a) * ux)) * uy


rows = []
lo, hi = 1.0, 0.0
for j in range(N):
    row = bytearray([0])
    for i in range(N):
        x, y = i / N * BASE, j / N * BASE
        s, a, f = 0.0, 0.5, 1
        for _ in range(5):
            s += a * vnoise(x * f, y * f, BASE * f)
            a *= 0.5
            f *= 2
        lo, hi = min(lo, s), max(hi, s)
        row.append(max(0, min(255, round(s * 255))))
    rows.append(bytes(row))
raw = b''.join(rows)


def chunk(t, d):
    return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)


png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', N, N, 8, 0, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b'')
open(OUT, 'wb').write(png)
print(f'{OUT} : {N} × {N}, fbm de {lo:.3f} à {hi:.3f} (valeur stockée × 255, niveaux de gris linéaires)')
