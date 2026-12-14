"""Confere a curva do MadCatOTR contra uma reimplementação independente do Equalizer APO.

Reproduz BiQuad::BiQuad, BiQuadFilter::initialize (ajuste de canto de LS/HS) e
BiQuad::gainAt do código do APO 1.4 (fórmula com phi = sin^2(w/2), diferente da
avaliação complexa usada no app). Uso:  ./eq_tests --dump | python3 check_apo.py
"""
import math
import sys

TYPES = {"PK": "PEAKING", "LSC": "LOW_SHELF", "HSC": "HIGH_SHELF", "LS": "LOW_SHELF",
         "HS": "HIGH_SHELF", "LPQ": "LOW_PASS", "HPQ": "HIGH_PASS", "NO": "NOTCH", "AP": "ALL_PASS", "BP": "BAND_PASS"}


def apo_biquad(t, gain, freq, srate, q):
    if t in ("PEAKING", "LOW_SHELF", "HIGH_SHELF"):
        A = 10 ** (gain / 40)
    else:
        A = 10 ** (gain / 20)
    omega = 2 * math.pi * freq / srate
    sn, cs = math.sin(omega), math.cos(omega)
    alpha = sn / (2 * q)
    beta = 2 * math.sqrt(A) * alpha
    if t == "LOW_PASS":
        b0, b1, b2, a0, a1, a2 = (1 - cs) / 2, 1 - cs, (1 - cs) / 2, 1 + alpha, -2 * cs, 1 - alpha
    elif t == "HIGH_PASS":
        b0, b1, b2, a0, a1, a2 = (1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + alpha, -2 * cs, 1 - alpha
    elif t == "BAND_PASS":
        b0, b1, b2, a0, a1, a2 = alpha, 0, -alpha, 1 + alpha, -2 * cs, 1 - alpha
    elif t == "NOTCH":
        b0, b1, b2, a0, a1, a2 = 1, -2 * cs, 1, 1 + alpha, -2 * cs, 1 - alpha
    elif t == "ALL_PASS":
        b0, b1, b2, a0, a1, a2 = 1 - alpha, -2 * cs, 1 + alpha, 1 + alpha, -2 * cs, 1 - alpha
    elif t == "PEAKING":
        b0, b1, b2, a0, a1, a2 = 1 + alpha * A, -2 * cs, 1 - alpha * A, 1 + alpha / A, -2 * cs, 1 - alpha / A
    elif t == "LOW_SHELF":
        b0 = A * ((A + 1) - (A - 1) * cs + beta)
        b1 = 2 * A * ((A - 1) - (A + 1) * cs)
        b2 = A * ((A + 1) - (A - 1) * cs - beta)
        a0 = (A + 1) + (A - 1) * cs + beta
        a1 = -2 * ((A - 1) + (A + 1) * cs)
        a2 = (A + 1) + (A - 1) * cs - beta
    else:
        b0 = A * ((A + 1) + (A - 1) * cs + beta)
        b1 = -2 * A * ((A - 1) + (A + 1) * cs)
        b2 = A * ((A + 1) + (A - 1) * cs - beta)
        a0 = (A + 1) - (A - 1) * cs + beta
        a1 = 2 * ((A - 1) - (A + 1) * cs)
        a2 = (A + 1) - (A - 1) * cs - beta
    return b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0


def gain_at(c, freq, srate):
    b0, b1, b2, a1, a2 = c
    a0 = 1.0
    phi = math.sin(math.pi * freq / srate) ** 2
    num = (b0 + b1 + b2) ** 2 - 4 * (b0 * b1 + 4 * b0 * b2 + b1 * b2) * phi + 16 * b0 * b2 * phi * phi
    den = (a0 + a1 + a2) ** 2 - 4 * (a0 * a1 + 4 * a0 * a2 + a1 * a2) * phi + 16 * a0 * a2 * phi * phi
    return 10 * math.log10(max(num, 1e-300)) - 10 * math.log10(den)


worst = 0.0
n = 0
for line in sys.stdin:
    name, fc, gain, q, fs, f, ours = line.split()
    fc, gain, q, fs, f, ours = map(float, (fc, gain, q, fs, f, ours))
    t = TYPES[name]
    freq = fc
    if name in ("LS", "HS"):  # isCornerFreq com Q
        a = 10 ** (gain / 40)
        s = 1.0 / ((1.0 / (q * q) - 2.0) / (a + 1.0 / a) + 1.0)
        factor = 10.0 ** (abs(gain) / 80.0 / s)
        freq = freq * factor if name == "LS" else freq / factor
    g = 0.0 if t in ("LOW_PASS", "HIGH_PASS", "BAND_PASS", "NOTCH", "ALL_PASS") else gain
    ref = gain_at(apo_biquad(t, g, freq, fs, q), f, fs)
    d = abs(ref - ours)
    if ref < -100:  # fundo do notch: só precisa ser muito baixo nos dois
        d = 0.0 if ours < -100 else d
    worst = max(worst, d)
    n += 1

print(f"{n} pontos comparados; maior diferença: {worst:.2e} dB")
sys.exit(0 if worst < 1e-6 else 1)
