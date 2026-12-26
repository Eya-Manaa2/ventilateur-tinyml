"""Entrainement v4 : detection d'arret / blocage / ralentissement du ventilateur.

Normal   : b01, b03, b05, b10, b12 ; b08 = demarrage, exclu ; b15 = test seulement (blocs entiers, validation en laissant un bloc de cote).
Le seuil vient uniquement de donnees normales d'entrainement/validation,
jamais du bloc de test ni des anomalies.
"""
import contextlib
import io
import os
import numpy as np
import train_autoencoder as t   # copie du script d'origine : memes features que l'ESP32

ICI = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(ICI, "..", "donnees")
NORMAL = ["b01_normal", "b03_normal", "b05_normal", "b10_normal", "b12_normal"]
ANOM = ["c1_ralenti_chewinggum", "c2_ralenti_chewinggum", "c3_ralenti_chewinggum",
        "b07_ventilateur_bloque"]
INFO = ["b02_frottement", "b04_frottement", "b06_frottement_fort"]
SEEDS = range(5)

W = {n: t.load_windows(os.path.join(SRC, n + ".csv")) for n in NORMAL + ANOM + INFO}
X = {n: t.features(w) for n, w in W.items()}


def fit(blocks, seed):
    """80 % debut de chaque bloc = entrainement, 20 % fin = validation (pas de melange)."""
    tr = np.concatenate([X[b][: int(0.8 * len(X[b]))] for b in blocks])
    va = np.concatenate([X[b][int(0.8 * len(X[b])):] for b in blocks])
    mu, sd = tr.mean(0), tr.std(0) + 1e-6
    t.rng = np.random.default_rng(seed)
    ae = t.AE(tr.shape[1])
    with contextlib.redirect_stdout(io.StringIO()):
        ae.train((tr - mu) / sd, (va - mu) / sd)
    err = lambda x: np.mean((ae.predict((x - mu) / sd) - (x - mu) / sd) ** 2, axis=1)
    e_tr, e_va = err(tr), err(va)
    # meme regle que le script d'origine
    th = float(max(np.percentile(e_tr, 99), e_va.max()) * 1.2)
    return ae, mu, sd, th, err


def vote(e, th):
    """Vote 3 sur 5 comme l'ESP32 (historique vide au depart)."""
    h, out = 0, []
    for x in e:
        h = ((h << 1) | int(x > th)) & 0x1F
        out.append(bin(h).count("1") >= 3)
    return np.array(out)


def line(name, e, th):
    v = vote(e, th)
    return "  %-38s fenetres %3d/%-3d  etat ANOMALIE %3d/%-3d  erreur med %.2f max %.2f" % (
        name, (e > th).sum(), len(e), v.sum(), len(v), np.median(e), e.max())


if __name__ == "__main__":
    fp = {b: [] for b in NORMAL}
    det = {b: [] for b in ANOM + INFO}
    for held in NORMAL:
        for s in SEEDS:
            _, _, _, th, err = fit([b for b in NORMAL if b != held], s)
            if s == 0:
                print("\n== Bloc normal mis de cote : %s (seuil %.2f, graine 0)" % (held, th))
                for b in [held] + ANOM + INFO:
                    print(line(b, err(X[b]), th))
            e = err(X[held])
            fp[held].append(((e > th).sum(), vote(e, th).sum(), th))
            for b in ANOM + INFO:
                e = err(X[b])
                det[b].append(((e > th).mean(), vote(e, th).mean()))
    print("\n== Fausses alertes sur le bloc mis de cote, 5 graines (fenetres / etats apres vote, sur 60)")
    for b in NORMAL:
        print("  %-12s" % b, [(int(a), int(v)) for a, v, _ in fp[b]], "seuils", [round(h, 2) for *_, h in fp[b]])
    print("\n== Detection, 25 modeles (min / moyenne) par fenetre puis apres vote")
    for b in ANOM + INFO:
        d = np.array(det[b])
        print("  %-38s %3.0f%% / %3.0f%%    %3.0f%% / %3.0f%%" % (b, *(100 * np.array(
            [d[:, 0].min(), d[:, 0].mean(), d[:, 1].min(), d[:, 1].mean()]))))
