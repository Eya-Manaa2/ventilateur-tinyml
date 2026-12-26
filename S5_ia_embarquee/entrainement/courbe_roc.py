"""Courbes ROC en validation croisee, et effet du seuil.

Pour chacun des 5 essais normaux de reglage : modele et limites recalcules sans lui, puis
indice calcule sur cet essai (fausses alertes) et sur les defauts (detections).
Indice = plus grand des trois criteres divises par leur limite, comme sur l'ESP32. Seuil retenu : 1.
Le reseau est celui de la graine 0, comme dans export_v6.py.
Ecrit roc_points.csv (toutes les courbes) et affiche les tableaux du compte rendu."""
import csv, os
from multiprocessing import Pool
import numpy as np
import train_v4 as v
import export_v6 as x6

DEFAUTS = {"frottement appuye": ["b14_frottement_appuye", "b17_frottement_appuye", "b19_frottement_appuye"],
           "dont b19 (test)": ["b19_frottement_appuye"],
           "bloque": ["b07_ventilateur_bloque"],
           "ralenti": ["c1_ralenti_chewinggum", "c2_ralenti_chewinggum", "c3_ralenti_chewinggum"],
           "frottement leger": ["b02_frottement", "b04_frottement", "b06_frottement_fort"]}
TOUS = sorted(set(v.NORMAL + sum(DEFAUTS.values(), [])))
F = {n: v.t.features(v.t.load_windows(os.path.join(v.SRC, n + ".csv"))) for n in TOUS}
ROT = {n: x6.rot(n) for n in TOUS}


def erreurs(a):
    mis, graine = a
    err = v.fit([b for b in v.NORMAL if b != mis], graine)[-1]
    return a, {n: err(F[n]) for n in TOUS}


def auc(d, n):
    return (d[:, None] > n).mean() + 0.5 * (d[:, None] == n).mean()


if __name__ == "__main__":
    with Pool() as p:
        E = dict(p.map(erreurs, [(b, g) for b in v.NORMAL for g in range(3)]))
    normal, defaut, votes = [], {k: [] for k in DEFAUTS}, {}
    for mis in v.NORMAL:
        bl = [b for b in v.NORMAL if b != mis]
        la = 1.2 * np.percentile(np.concatenate([E[b, g][b] for g in range(3) for b in bl]), 99)
        le = np.max([F[b].max(0) for b in bl], axis=0) + x6.MARGE
        lr = min(ROT[b].min() for b in bl) - 2 * np.log10(1.2)

        def indice(n):
            ae = E[mis, 0][n] / la
            return np.c_[np.maximum(np.maximum(10 ** (lr - ROT[n]), 10 ** (F[n] - le).max(1)), ae), ae]

        normal.append(indice(mis))
        for k, noms in DEFAUTS.items():
            defaut[k].append(np.concatenate([indice(n) for n in noms]))
    seuils = [0.5, 0.7, 1, 1.25, 1.5, 2]
    apres = [sum(int(v.vote(n[:, 0], s).sum()) for n in normal) for s in seuils]
    N = np.concatenate(normal)
    D = {k: np.concatenate(x) for k, x in defaut.items()}

    print("AUC                    systeme  autoencodeur seul")
    for k, d in D.items():
        print("%-20s %8.2f %8.2f" % (k, auc(d[:, 0], N[:, 0]), auc(d[:, 1], N[:, 1])))
    print("\nSeuil : fausses alertes / 300, apres vote / 300, puis part detectee")
    for s, a in zip(seuils, apres):
        print("%.2f  %3d  %3d " % (s, (N[:, 0] > s).sum(), a),
              "  ".join("%s %.1f%%" % (k, 100 * (d[:, 0] > s).mean()) for k, d in D.items()))
    with open(os.path.join(v.ICI, "roc_points.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["detecteur", "defaut", "seuil", "fausses_alertes", "detections"])
        for j, nom in enumerate(["systeme", "autoencodeur"]):
            for k, d in D.items():
                w.writerow([nom, k, "inf", 0, 0])
                for s in np.unique(N[:, j])[::-1]:
                    w.writerow([nom, k, "%.4f" % s, "%.4f" % (N[:, j] >= s).mean(), "%.4f" % (d[:, j] >= s).mean()])
                w.writerow([nom, k, 0, 1, 1])
