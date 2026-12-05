#!/usr/bin/env python3
"""KOLV 1.9 – ljudputs av biblioteket (assets/library).

Ljuden var syntade och "rena": kickarna hade nästan ingen energi över 100 Hz (inget anslag,
ingen kropp), toms och subbasar var rena sinus och många ljud slutade tvärt.
Det här skriptet gör om varje fil på plats, med samma nivå (topp) som innan, så att kitens
balans i KOLV inte ändras:

  KICK  : anslag (kort brusklick + beater-svep), parallell mättnad för kropp 150 Hz–3 kHz,
          mjuk utfasning av svansen
  TOM/PERC med ren sinus : mättnad för övertoner + litet stickslag
  BAS med ren sinus      : övertoner 150–1500 Hz så att basen hörs i telefon och laptop
  HAT/CLAP/SNARE         : lätt bandmättnad
  allt                   : DC bort, tyst start trimmad, mjuk utfasning i slutet

Körs en gång:  python3 scripts/polish_library.py assets/library
Originalen ligger kvar i git-historiken.
"""
import glob, os, subprocess, sys
import numpy as np
from scipy import signal

SR = 48000


def read(p):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", p, "-f", "f32le", "-ac", "1", "-ar", str(SR), "-"],
                         capture_output=True, check=True).stdout
    return np.frombuffer(raw, np.float32).astype(np.float64)


def write(p, x):
    tmp = p + ".tmp.flac"
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "f64le", "-ar", str(SR), "-ac", "1", "-i", "-",
                    "-sample_fmt", "s32", "-bits_per_raw_sample", "24", "-compression_level", "8", tmp],
                   input=x.astype(np.float64).tobytes(), check=True)
    os.replace(tmp, p)


def bp(x, lo, hi, order=2):
    sos = signal.butter(order, [lo, hi], btype="band", fs=SR, output="sos")
    return signal.sosfilt(sos, x)


def hp(x, f, order=2):
    return signal.sosfilt(signal.butter(order, f, btype="high", fs=SR, output="sos"), x)


def spectrum_share(x, lo, hi):
    n = min(len(x), SR)
    S = np.abs(np.fft.rfft(x[:n] * np.hanning(n))) ** 2
    f = np.fft.rfftfreq(n, 1 / SR)
    return S[(f >= lo) & (f < hi)].sum() / (S.sum() + 1e-20)


def harmonics(x, pk, drive, lo, hi):
    """parallell mättnad: bara distorsionsprodukterna, bandpassade"""
    s = np.tanh(drive * x / pk) * pk / np.tanh(drive)
    return bp(s - x, lo, hi)


def fade_tail(x, pk, ms_min=12):
    env = np.abs(x)
    idx = np.where(env > pk * 10 ** (-66 / 20))[0]
    end = int(idx[-1]) + 1 if len(idx) else len(x)
    end = min(len(x), end + int(0.005 * SR))
    x = x[:max(end, int(0.02 * SR))].copy()
    n = min(len(x) // 3, max(int(ms_min / 1000 * SR), int(len(x) * 0.08)))
    x[-n:] *= 0.5 + 0.5 * np.cos(np.linspace(0, np.pi, n))
    return x


def trim_start(x, pk):
    idx = np.where(np.abs(x) > pk * 10 ** (-60 / 20))[0]
    s = max(0, int(idx[0]) - 24) if len(idx) else 0
    x = x[s:].copy()
    r = min(24, len(x))
    x[:r] *= np.linspace(0, 1, r)
    return x


def click(n_ms, lo, hi, level, seed):
    n = int(n_ms / 1000 * SR)
    rng = np.random.default_rng(seed)
    nz = bp(rng.standard_normal(n + 400), lo, hi, 2)[400:]
    nz /= np.abs(nz).max() + 1e-12
    return nz * np.exp(-np.arange(n) / (n / 4)) * level


def beater(level):
    n = int(0.006 * SR)
    t = np.arange(n) / SR
    f = 3200 * np.exp(-t / 0.0022) + 900
    ph = 2 * np.pi * np.cumsum(f) / SR
    return np.sin(ph) * np.exp(-t / 0.0015) * level


def process(name, x):
    pk0 = np.abs(x).max()
    x0 = trim_start(x.copy(), pk0) if pk0 > 1e-6 else x
    if pk0 < 1e-6:
        return x
    x = hp(x - x.mean(), 18, 2)
    x = trim_start(x, pk0)
    kind = name[0]
    pure = spectrum_share(x, 2000, 20000) < 1e-5   # ren sinus/syntad utan övertoner
    seed = sum(map(ord, name))

    if kind == "K":
        h = harmonics(x, pk0, 3.4, 150, 3500)
        x = x + 1.1 * h
        n = min(len(x), int(0.006 * SR))
        x[:n] += (click(6, 2000, 7500, 0.10, seed) + beater(0.09))[:n] * pk0
    elif kind in "PF" and pure:
        x = x + 0.9 * harmonics(x, pk0, 2.6, 200, 4000)
        n = min(len(x), int(0.004 * SR))
        x[:n] += click(4, 1500, 6000, 0.08, seed)[:n] * pk0
    elif kind == "B" and pure:
        x = x + 0.8 * harmonics(x, pk0, 2.4, 140, 1500)
    elif kind in "HC":
        s = np.tanh(1.6 * x / pk0) * pk0 / np.tanh(1.6)
        x = 0.7 * x + 0.3 * s

    x = fade_tail(x, pk0, 4 if kind in "HC" and len(x) < 0.2 * SR else 12)
    # samma upplevda nivå som innan (RMS första 300 ms), topp max 0,98: kitbalansen behålls
    n = min(len(x), len(x0), int(0.3 * SR))
    g = np.sqrt((x0[:n] ** 2).mean() / ((x[:n] ** 2).mean() + 1e-20))
    x *= min(g, 0.98 / (np.abs(x).max() + 1e-12))
    return x


def main():
    lib = sys.argv[1] if len(sys.argv) > 1 else "assets/library"
    files = sorted(glob.glob(os.path.join(lib, "*.flac")))
    only = set(sys.argv[2:])
    for p in files:
        name = os.path.basename(p)[:-5]
        if only and name not in only:
            continue
        x = read(p)
        y = process(name, x)
        write(p, y)
        print(f"{name:30s} {len(x) / SR:5.2f}s -> {len(y) / SR:5.2f}s")


if __name__ == "__main__":
    main()
