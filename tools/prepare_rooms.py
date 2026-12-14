"""Prepara as salas embutidas do MadCatOTR a partir do RealRoomBRIRs (Universidade de Surrey, licença MIT).

Uso:  python tools/prepare_rooms.py <pasta do RealRoomBRIRs> Resources/rooms
      (git clone https://github.com/IoSR-Surrey/RealRoomBRIRs)

Para cada sala:
  1. Pega as BRIRs das caixas a ±30° (no conjunto, 330° = caixa esquerda, 30° = caixa direita; canal 0 = ouvido esquerdo).
  2. Corta o silêncio antes do som direto (deixa 1 ms).
  3. Compensa o timbre: a BRIR traz a coloração da cabeça/orelha do manequim, que o target do fone já inclui.
     Mede a resposta dos dois ouvidos a um sinal no centro (L+R), suaviza em 1/3 de oitava, normaliza em 1 kHz e aplica
     o inverso (cortes até 12 dB, reforços até 6 dB; constante abaixo de 60 Hz e acima de 16 kHz) como filtro de fase mínima.
  4. Grava WAV float 48 kHz com 4 canais: caixa E -> ouvido E, caixa E -> ouvido D, caixa D -> ouvido E, caixa D -> ouvido D.
O nível (comparação A/B nivelada) e a quantidade de sala são feitos no app, em tempo real.
"""
import sys, json, wave, struct
import numpy as np
import h5py

ROOMS = [("A", "small"), ("B", "medium"), ("D", "large")]
FS = 48000

def smooth_third_octave(f, p):
    out = np.empty_like(p)
    for i, fc in enumerate(f):
        if fc <= 0:
            out[i] = p[i]; continue
        lo, hi = fc / 2 ** (1 / 6), fc * 2 ** (1 / 6)
        m = (f >= lo) & (f <= hi)
        out[i] = p[m].mean() if m.any() else p[i]
    return out

def min_phase_fir(mag, n):
    # mag: magnitude em n//2+1 bins -> FIR de fase mínima (cepstro real)
    full = np.concatenate([mag, mag[-2:0:-1]])
    c = np.fft.ifft(np.log(np.maximum(full, 1e-8))).real
    w = np.zeros(n); w[0] = 1; w[1:n // 2] = 2; w[n // 2] = 1
    h = np.fft.ifft(np.exp(np.fft.fft(c * w))).real
    return h[: n // 2]

def write_wav_float(path, data, fs):
    # data: (canais, amostras) float32 -> WAVE_FORMAT_IEEE_FLOAT
    ch, n = data.shape
    inter = data.T.astype("<f4").tobytes()
    with open(path, "wb") as fo:
        fo.write(b"RIFF" + struct.pack("<I", 4 + 26 + 12 + 8 + len(inter)) + b"WAVE")
        fo.write(b"fmt " + struct.pack("<IHHIIHHH", 18, 3, ch, fs, fs * ch * 4, ch * 4, 32, 0))
        fo.write(b"fact" + struct.pack("<II", 4, n))
        fo.write(b"data" + struct.pack("<I", len(inter)) + inter)

def main(src, dst):
    meta = []
    for room, size in ROOMS:
        f = h5py.File(f"{src}/UniS_Room_{room}_BRIR_48k.sofa", "r")
        az = f["SourcePosition"][:, 0]
        ir = f["Data.IR"][:].astype(np.float64)
        assert int(f["Data.SamplingRate"][0]) == FS
        l = ir[int(np.where(np.isclose(az, 330))[0][0])]
        r = ir[int(np.where(np.isclose(az, 30))[0][0])]
        h = np.stack([l[0], l[1], r[0], r[1]])           # LE, LD, RE, RD

        env = np.abs(h).max(axis=0)
        onset = int(np.argmax(env > 0.1 * env.max()))
        start = max(0, onset - FS // 1000)
        h = h[:, start:]

        n = 1 << int(np.ceil(np.log2(h.shape[1] * 2)))
        freqs = np.fft.rfftfreq(n, 1 / FS)
        he = np.fft.rfft(h[0] + h[2], n); hd = np.fft.rfft(h[1] + h[3], n)
        p = (np.abs(he) ** 2 + np.abs(hd) ** 2) / 2
        ps = smooth_third_octave(freqs, p)
        db = 10 * np.log10(np.maximum(ps, 1e-20))
        db -= np.interp(1000, freqs, db)
        lo, hi = np.interp(60, freqs, db), np.interp(16000, freqs, db)
        db = np.where(freqs < 60, lo, np.where(freqs > 16000, hi, db))
        comp_db = np.clip(-db, -12, 6)   # cortes até 12 dB, reforços até 6 dB (não estoura a margem)
        nf = 8192
        comp_f = np.interp(np.fft.rfftfreq(nf, 1 / FS), freqs, comp_db)
        fir = min_phase_fir(10 ** (comp_f / 20), nf)
        hc = np.stack([np.convolve(x, fir)[: h.shape[1]] for x in h])
        hc /= np.abs(hc).max()

        name = f"room_{room}.wav"
        write_wav_float(f"{dst}/{name}", hc.astype(np.float32), FS)
        meta.append({"id": room, "size": size, "file": name, "direct": FS // 1000, "length": int(hc.shape[1])})
        print(room, hc.shape, "compensação de", round(comp_db.min(), 1), "a", round(comp_db.max(), 1), "dB")
    json.dump(meta, open(f"{dst}/rooms.json", "w"), indent=1)

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
