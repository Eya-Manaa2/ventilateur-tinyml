"""Modele final v4 : autoencodeur (b01+b03+b05+b10+b12) + indicateur d'energie de rotation.
Les deux seuils viennent uniquement des blocs normaux. Ecrit model_data.h pour l'ESP32."""
import os
import re
import sys
import numpy as np
import train_v4 as v

K0, K1 = 34, 56                       # raies FFT 66,4 a 109,4 Hz incluses
SEED = 0                              # fixee d'avance, pas choisie sur les resultats
hann = np.hanning(512)
N3 = v.NORMAL


def rot(w):
    c = w - w.mean(1, keepdims=True)
    S = np.abs(np.fft.rfft(c * hann[None, :, None], axis=1)) ** 2
    return np.log10(S[:, K0:K1 + 1].sum((1, 2)))


R = {b: rot(w) for b, w in v.W.items()}


def th_rot(blocks):                   # 20 % sous la plus faible amplitude normale
    return min(R[b].min() for b in blocks) - 2 * np.log10(1.2)


def oof_max(blocks):                  # erreur max sur un bloc normal non vu a l'entrainement
    m = 0
    for h in blocks:
        rest = [b for b in blocks if b != h]
        *_, err = v.fit(rest, SEED)
        m = max(m, err(v.X[h]).max())
    return m


def states(b, err, ta, tr):
    a = (err(v.X[b]) > ta) | (R[b] < tr)
    return a, v.vote(a.astype(float), 0.5)


if __name__ == "__main__":
    print("== Verification croisee du systeme complet (seuils sans le bloc mis de cote)")
    for h in N3:
        rest = [b for b in N3 if b != h]
        *_, err = v.fit(rest, SEED)
        ta, tr = 1.2 * oof_max(rest), th_rot(rest)
        print(" mis de cote %s : seuil AE %.2f, seuil rotation %.2f" % (h, ta, tr))
        for b in [h] + v.ANOM + v.INFO:
            a, s = states(b, err, ta, tr)
            print("   %-38s alertes %3d/%-3d AE seul %3d  rotation seule %3d  apres vote %3d" % (
                b, a.sum(), len(a), (err(v.X[b]) > ta).sum(), (R[b] < tr).sum(), s.sum()))

    ae, mu, sd, _, err = v.fit(N3, SEED)
    ta, tr = float(1.2 * oof_max(N3)), float(th_rot(N3))
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, "model_data.h")
    c = v.t.c_array
    with open(path, "w") as f:
        f.write("// Genere par export_v4.py : autoencodeur 96-24-6-24-96 + energie de rotation\n#pragma once\n")
        f.write("#define AE_IN 96\n#define AE_H1 24\n#define AE_H2 6\n#define AE_BANDS 32\n#define AE_BIN_PER_BAND 8\n")
        f.write("#define ROT_K0 %d\n#define ROT_K1 %d\n" % (K0, K1))
        f.write("const float AE_THRESHOLD = %.7ef;\nconst float ROT_THRESHOLD = %.7ef;\n" % (ta, tr))
        f.write(c("AE_MU", mu)); f.write(c("AE_SD", sd))
        for i in range(4):
            f.write(c("AE_W%d" % i, ae.W[i])); f.write(c("AE_B%d" % i, ae.b[i]))
    print("\n== Modele final (5 blocs) : seuil AE %.3f, seuil rotation %.3f" % (ta, tr))
    for b in N3 + v.ANOM + v.INFO:
        a, s = states(b, err, ta, tr)
        print("   %-38s alertes %3d/%-3d  apres vote %3d" % (b, a.sum(), len(a), s.sum()))

    # relit le .h et refait le calcul de l'ESP32 en float32
    txt = open(path).read()
    A = {m[0]: np.array([float(x.strip().rstrip("f")) for x in m[1].split(",")], np.float32)
         for m in re.findall(r"const float (\w+)\[\d+\] = \{([^}]*)\}", txt)}
    d = [96, 24, 6, 24, 96]
    dm = 0.0
    for b in v.W:
        x = ((v.X[b].astype(np.float32) - A["AE_MU"]) / A["AE_SD"]); y = x
        for i in range(4):
            y = y @ A["AE_W%d" % i].reshape(d[i], d[i + 1]) + A["AE_B%d" % i]
            if i < 3:
                y = np.maximum(y, 0)
        dm = max(dm, np.abs(((y - x) ** 2).mean(1) - err(v.X[b])).max())
    print("Ecart max erreur .h (float32) contre Python : %.2g" % dm)
