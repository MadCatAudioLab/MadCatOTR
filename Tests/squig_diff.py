"""Compara a saída do JS e do C++ de um caso. Uso: python3 squig_diff.py caso.js.out caso.cpp.out"""
import sys
def load(p):
    d = {"filter": []}
    for line in open(p):
        k, *v = line.split()
        if k == "filter": d["filter"].append((v[0], *map(float, v[1:])))
        else: d[k] = list(map(float, v))
    return d
a, b = load(sys.argv[1]), load(sys.argv[2])
ok = True
def close(x, y, tol): return abs(x - y) <= tol
for k, tol in (("offsets", 1e-6), ("smooth", 1e-6), ("preamp", 1e-6), ("geq", 1e-6)):
    m = max(abs(x - y) for x, y in zip(a[k], b[k]))
    if m > tol or len(a[k]) != len(b[k]): ok = False
    print(f"{k}: diferença máx {m:.2e}")
fa, fb = a["filter"], b["filter"]
same = len(fa) == len(fb) and all(x[0] == y[0] and all(close(p, q, 1e-9) for p, q in zip(x[1:], y[1:])) for x, y in zip(fa, fb))
print("filtros iguais" if same else f"FILTROS DIFERENTES\nJS:  {fa}\nC++: {fb}")
sys.exit(0 if ok and same else 1)
