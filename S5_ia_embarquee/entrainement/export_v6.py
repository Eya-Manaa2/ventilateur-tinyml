"""v6 = autoencodeur (poids v4) + energie de rotation (v4) + enveloppe des 96 bandes (remplace HF 400-450 Hz).
Regles, calculees sur les seuls normaux de reglage :
 - enveloppe : maximum par bande, amplitude x 2 (cote haut seulement) ; alerte si au moins 1 bande depasse
 - autoencodeur : 1,2 x centile 99 des erreurs hors apprentissage (blocs mis de cote, 3 graines)
 - rotation : inchangee
Honnetete : le choix de ces methodes a ete fait APRES avoir vu b14 et b17. Preuve = b18 et b19."""
import os, re
from multiprocessing import Pool
import numpy as np
import train_v4 as v
ICI = os.path.dirname(os.path.abspath(__file__))
MARGE = np.log10(2.0)
N = v.NORMAL
h = np.hanning(512)


def rot(n):
    w = v.t.load_windows(os.path.join(v.SRC, n + ".csv")); c = w - w.mean(1, keepdims=True)
    return np.log10((np.abs(np.fft.rfft(c * h[None, :, None], axis=1)) ** 2)[:, 34:57].sum((1, 2)))


def plis(g):
    return {x: v.fit([b for b in N if b != x], g)[-1](v.X[x]) for x in N}


if __name__ == "__main__":
    with Pool(3) as p: E = p.map(plis, range(3))
    TR = {n: rot(n) for n in N}
    regle = lambda bl: 1.2 * np.percentile(np.concatenate([e[b] for e in E for b in bl]), 99)
    env = lambda bl: np.max([v.X[b].max(0) for b in bl], axis=0) + MARGE
    tot = np.zeros(2, int)
    for x in N:
        bl = [b for b in N if b != x]
        ae = E[0][x] > regle(bl); en = (v.X[x] > env(bl)).any(1); ro = TR[x] < min(TR[b].min() for b in bl) - 2 * np.log10(1.2)
        al = ae | en | ro; vo = v.vote(al * 1.0, .5).sum(); tot += [al.sum(), vo]
        print("mis de cote %-11s seuil AE %6.2f | AE %2d enveloppe %2d rotation %2d | total %2d/60, apres vote %2d" % (x, regle(bl), ae.sum(), en.sum(), ro.sum(), al.sum(), vo))
    print("fausses alertes en validation croisee : %d/300, apres vote %d/300" % tuple(tot))
    T, M = regle(N), env(N)
    s = open(os.path.join(ICI, "modele_base_v5.h")).read().replace("export_v5.py", "export_v6.py").replace("energie de rotation", "energie de rotation + enveloppe", 1)
    s, k = re.subn(r"#define HF_K0.*?const float HF_THRESHOLD[^\n]*\n", "const float ENV_MAX[96] = {" + ", ".join("%.7ef" % z for z in M) + "};\n", s, flags=re.S); assert k == 1
    s, k = re.subn(r"AE_THRESHOLD = [^;]*;", "AE_THRESHOLD = %.7ef;" % T, s); assert k == 1
    open(os.path.join(ICI, "model_data.h"), "w").write(s)
    print("seuil AE final %.3f" % T)
