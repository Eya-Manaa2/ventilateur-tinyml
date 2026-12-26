"""Evalue le modele deja exporte (seuils figes dans model_data.h) sur des fichiers nouveaux."""
import re, sys, os
import numpy as np
import train_autoencoder as t
ICI = os.path.dirname(os.path.abspath(__file__))
H = open(os.path.join(ICI, "..", "code", "etape5_detection_v6", "model_data.h")).read()
A = {m[0]: np.array([float(x.strip().rstrip("f")) for x in m[1].split(",")], np.float32)
     for m in re.findall(r"const float (\w+)\[\d+\] = \{([^}]*)\}", H)}
TA, TR = (float(re.search(k + r" = ([-\d.e+]+)f", H)[1]) for k in ("AE_THRESHOLD", "ROT_THRESHOLD"))
K0, K1 = (int(re.search(k + r" (\d+)", H)[1]) for k in ("ROT_K0", "ROT_K1"))
h = np.hanning(512); d = [96, 24, 6, 24, 96]
print("seuils figes : AE %.3f, rotation %.3f, enveloppe 96 bandes" % (TA, TR))
for p in sys.argv[1:]:
    w = t.load_windows(p); F = t.features(w).astype(np.float32); x = (F - A["AE_MU"]) / A["AE_SD"]; y = x
    for i in range(4):
        y = y @ A["AE_W%d" % i].reshape(d[i], d[i + 1]) + A["AE_B%d" % i]
        if i < 3: y = np.maximum(y, 0)
    e = ((y - x) ** 2).mean(1); c = w - w.mean(1, keepdims=True)
    P = np.abs(np.fft.rfft(c * h[None, :, None], axis=1)) ** 2
    r = np.log10(P[:, K0:K1 + 1].sum((1, 2))); f = (F > A["ENV_MAX"]).any(1)
    a = (e > TA) | (r < TR) | f; hist = 0; v = []
    for q in a: hist = ((hist << 1) | int(q)) & 31; v.append(bin(hist).count("1") >= 3)
    print("%-34s alertes %2d/%-2d (AE %2d, rotation %2d, enveloppe %2d) apres vote %2d ; par 10 fenetres %s" % (
        os.path.basename(p), a.sum(), len(a), (e > TA).sum(), (r < TR).sum(), f.sum(), sum(v), [int(a[i:i+10].sum()) for i in range(0, len(a), 10)]))
