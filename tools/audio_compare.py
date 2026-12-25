#!/usr/bin/env python3
"""Compare two recordings of the same music roughly (docs/PORTING.md, phase 4).

usage: audio_compare.py A.wav B.wav

Meant for the music of the host build (POD_WAV) against the original in
FS-UAE (tools/uae_hd.sh with UAE_WAV).  Each file is cut at its first sound;
then:
  - tempo: the onsets (rises of the loudness, 10 ms steps) of B are aligned
    with those of A in windows of 8 s; the lag of each window stays the same
    when the tempo is the same, and the drift of the lag gives the ratio;
  - spectrum: the mean power in bands, relative to the maximum of each file
    (the filters, the sample rates of the instruments);
  - pitch: the shift of the log-frequency spectrum of B that matches A best.
Reads 16-bit PCM and 32-bit float WAV files (FS-UAE through OpenAL writes
float), any rate, mono or stereo.  Needs numpy.
"""
import struct
import sys

import numpy as np

HOP = 0.01                              # seconds per loudness step
WINDOW = 8.0                            # seconds of a window of the tempo test
MAX_LAG = 150                           # steps


def load(path):
    """(rate, samples as float -1..1, one row per frame)"""
    with open(path, 'rb') as f:
        b = f.read()
    if b[:4] != b'RIFF' or b[8:12] != b'WAVE':
        raise SystemExit('%s: not a WAV file' % path)
    p, fmt, data = 12, None, None
    while p + 8 <= len(b):
        cid, size = b[p:p + 4], struct.unpack('<I', b[p + 4:p + 8])[0]
        if cid == b'fmt ':
            tag, ch, rate, _, _, bits = struct.unpack('<HHIIHH', b[p + 8:p + 24])
            if tag == 0xfffe:           # WAVE_FORMAT_EXTENSIBLE: the real tag
                tag = struct.unpack('<H', b[p + 32:p + 34])[0]
            fmt = (tag, ch, rate, bits)
        elif cid == b'data':
            # (a writer killed before the end leaves the size 0 or wrong)
            data = b[p + 8:] if size in (0, 0xffffffff) else b[p + 8:p + 8 + size]
            break
        p += 8 + size + (size & 1)
    if fmt is None or data is None:
        raise SystemExit('%s: no fmt or data chunk' % path)
    tag, ch, rate, bits = fmt
    if tag == 3 and bits == 32:
        a = np.frombuffer(data[:len(data) // 4 * 4], dtype='<f4').astype(np.float64)
    elif tag == 1 and bits == 16:
        a = np.frombuffer(data[:len(data) // 2 * 2], dtype='<i2') / 32768.0
    else:
        raise SystemExit('%s: format %r not handled' % (path, fmt))
    return rate, a[:len(a) // ch * ch].reshape(-1, ch)


def loudness(mono, rate):
    h = int(rate * HOP)
    n = len(mono) // h
    return np.sqrt((mono[:n * h].reshape(n, h) ** 2).mean(axis=1))


def onsets(env):
    d = np.diff(np.log(env + 1e-4))
    d[d < 0] = 0
    return d - d.mean()


def spectrum(mono, rate, seconds=30):
    x = mono[:int(seconds * rate)]
    n = 8192
    win = np.hanning(n)
    acc = np.zeros(n // 2 + 1)
    for i in range(0, len(x) - n, n // 2):
        acc += np.abs(np.fft.rfft(x[i:i + n] * win)) ** 2
    return np.fft.rfftfreq(n, 1.0 / rate), acc


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    tracks = []
    for path in sys.argv[1:]:
        rate, a = load(path)
        mono = a.mean(axis=1)
        env = loudness(mono, rate)
        start = int(np.argmax(env > 0.005))
        print('%s: %d Hz, %d channels, %.1f s, sound from %.2f s, rms %.4f' %
              (path, rate, a.shape[1], len(a) / rate, start * HOP,
               np.sqrt((mono[int(start * HOP * rate):] ** 2).mean())))
        tracks.append((rate, mono[int(start * HOP * rate):], onsets(env[start:])))
    (ra, ma, fa), (rb, mb, fb) = tracks

    print('tempo: lag of B against A in windows of %g s (the same lag: the same tempo)' % WINDOW)
    w = int(WINDOW / HOP)
    times, lags = [], []
    for t0 in range(0, min(len(fa), len(fb)) - w - MAX_LAG, int(WINDOW / 2 / HOP)):
        seg = fa[t0:t0 + w]
        best, best_lag = -1.0, 0
        for lag in range(-MAX_LAG, MAX_LAG + 1):
            if t0 + lag < 0 or t0 + lag + w > len(fb):
                continue
            other = fb[t0 + lag:t0 + lag + w]
            c = np.dot(seg, other) / (np.linalg.norm(seg) * np.linalg.norm(other) + 1e-12)
            if c > best:
                best, best_lag = c, lag
        print('  %6.1f s: lag %+5d ms, correlation %.2f%s' %
              (t0 * HOP, best_lag * 10, best, '' if best >= 0.5 else ' (weak, not used)'))
        if best >= 0.5:
            times.append(t0 * HOP)
            lags.append(best_lag * HOP)
    if len(lags) >= 3:
        print('tempo ratio B/A: %.4f' % (1 + np.polyfit(times, lags, 1)[0]))

    (f_a, s_a), (f_b, s_b) = spectrum(ma, ra), spectrum(mb, rb)
    print('spectrum of the first 30 s (dB against the maximum of each file):')
    grid = np.arange(50, 8000, 5.0)
    pa, pb = np.interp(grid, f_a, s_a), np.interp(grid, f_b, s_b)
    for lo, hi in [(50, 200), (200, 500), (500, 1000), (1000, 2000), (2000, 3000),
                   (3000, 4000), (4000, 6000), (6000, 8000)]:
        sel = (grid >= lo) & (grid < hi)
        print('  %5d-%5d Hz: A %6.1f  B %6.1f' %
              (lo, hi, 10 * np.log10(pa[sel].mean() / pa.max()),
               10 * np.log10(pb[sel].mean() / pb.max())))
    logf = np.exp(np.linspace(np.log(80), np.log(4000), 3000))
    la = np.log(np.interp(logf, f_a, s_a) + 1e-9)
    lb = np.log(np.interp(logf, f_b, s_b) + 1e-9)
    la -= la.mean()
    lb -= lb.mean()
    step = np.log(logf[1] / logf[0])
    shift = max(range(-60, 61), key=lambda k: np.dot(la[60:-60], lb[60 + k:len(lb) - 60 + k]))
    print('pitch of B against A: %+.2f %% (steps of %.2f %%)' %
          ((np.exp(shift * step) - 1) * 100, (np.exp(step) - 1) * 100))


if __name__ == '__main__':
    main()
