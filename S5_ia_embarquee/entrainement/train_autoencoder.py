"""Fonctions communes : lecture des fenetres, spectre par bandes et autoencodeur 96-24-6-24-96."""
import csv
import numpy as np

N = 512
BANDS = 32
BIN_PER_BAND = (N // 2) // BANDS
H1, H2 = 24, 6
rng = np.random.default_rng(0)


def load_windows(path):
    data = {}
    with open(path, newline="") as f:
        r = csv.reader(f)
        header = next(r)
        for row in r:
            if len(row) < 4:
                continue
            try:
                w = int(row[0]); v = [float(row[1]), float(row[2]), float(row[3])]
            except ValueError:
                continue
            data.setdefault(w, []).append(v)
    wins = [np.array(v, dtype=np.float64) for k, v in sorted(data.items()) if len(v) == N]
    return np.stack(wins) if wins else np.zeros((0, N, 3))


def features(wins):
    k = np.arange(N)
    hann = 0.5 * (1 - np.cos(2 * np.pi * k / (N - 1)))
    feats = []
    for w in wins:
        f = []
        for a in range(3):
            x = (w[:, a] - w[:, a].mean()) * hann
            mag = np.abs(np.fft.fft(x))[: N // 2]
            bands = mag.reshape(BANDS, BIN_PER_BAND).mean(axis=1)
            f.append(np.log10(bands + 1e-4))
        feats.append(np.concatenate(f))
    return np.array(feats, dtype=np.float64)


def relu(x): return np.maximum(x, 0)


class AE:
    def __init__(self, d):
        dims = [d, H1, H2, H1, d]
        self.W = [rng.normal(0, np.sqrt(2 / dims[i]), (dims[i], dims[i + 1])) for i in range(4)]
        self.b = [np.zeros(dims[i + 1]) for i in range(4)]

    def forward(self, x):
        acts = [x]
        for i in range(4):
            z = acts[-1] @ self.W[i] + self.b[i]
            acts.append(z if i == 3 else relu(z))
        return acts

    def predict(self, x): return self.forward(x)[-1]

    def train(self, X, Xval, epochs=400, lr=1e-3, bs=32):
        params = self.W + self.b
        m = [np.zeros_like(p) for p in params]; v = [np.zeros_like(p) for p in params]
        t = 0
        for ep in range(epochs):
            idx = rng.permutation(len(X))
            for s in range(0, len(X), bs):
                xb = X[idx[s:s + bs]]
                acts = self.forward(xb)
                grad = 2 * (acts[-1] - xb) / xb.size
                gW, gb = [None] * 4, [None] * 4
                for i in reversed(range(4)):
                    if i < 3:
                        grad = grad * (acts[i + 1] > 0)
                    gW[i] = acts[i].T @ grad; gb[i] = grad.sum(0)
                    grad = grad @ self.W[i].T
                grads = gW + gb
                t += 1
                for j, (p, g) in enumerate(zip(params, grads)):
                    m[j] = 0.9 * m[j] + 0.1 * g
                    v[j] = 0.999 * v[j] + 0.001 * g * g
                    p -= lr * (m[j] / (1 - 0.9 ** t)) / (np.sqrt(v[j] / (1 - 0.999 ** t)) + 1e-8)
            if ep % 50 == 0 or ep == epochs - 1:
                tr = np.mean((self.predict(X) - X) ** 2)
                va = np.mean((self.predict(Xval) - Xval) ** 2)
                print(f"  epoque {ep:4d}  erreur train {tr:.4f}  validation {va:.4f}")


def c_array(name, arr):
    flat = ", ".join(f"{x:.7e}f" for x in np.asarray(arr).ravel())
    return f"const float {name}[{np.asarray(arr).size}] = {{{flat}}};\n"
