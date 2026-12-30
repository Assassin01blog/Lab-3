#!/usr/bin/env python3
"""
bench.py — замеры трёх методов выбора k ближайших (Р3).
Читает время из stderr программы (строки «Выбор k ближайших» и «Подсчёт расстояний»),
считает медиану и IQR по REPEATS повторов.
"""
import subprocess
import re
import statistics
import sys
from pathlib import Path

SOLUTION = "solution.exe"        # путь к собранной программе
SIZES = [2000, 4000, 8000, 16000, 32000, 64000, 128000]
METHODS = ["sort", "heap", "select"]
REPEATS = 7
TIMEOUT = 300                    # сек на один запуск
OUT_TMP = Path("_bench_tmp.out")

RE_SELECT = re.compile(r"Выбор k ближайших:\s+([\d.]+)\s*мс")
RE_DIST   = re.compile(r"Подсчёт расстояний:\s+([\d.]+)\s*мс")


def run_once(method, inp):
    try:
        r = subprocess.run(
            [SOLUTION, "--method", method, str(inp), str(OUT_TMP)],
            capture_output=True, text=True, timeout=TIMEOUT,
            encoding="utf-8", errors="replace",
        )
    except subprocess.TimeoutExpired:
        return None, None
    except FileNotFoundError:
        print(f"ОШИБКА: не найдена программа {SOLUTION!r}", file=sys.stderr)
        sys.exit(1)
    if r.returncode != 0:
        return None, None
    ms = RE_SELECT.search(r.stderr)
    md = RE_DIST.search(r.stderr)
    return (float(ms.group(1)) if ms else None,
            float(md.group(1)) if md else None)


def stats(vals):
    vals = [v for v in vals if v is not None]
    if not vals:
        return None, None
    med = statistics.median(vals)
    if len(vals) >= 4:
        q = statistics.quantiles(vals, n=4)
        iqr = q[2] - q[0]
    else:
        iqr = 0.0
    return med, iqr


def bench(title, pattern):
    print(f"\n=== {title} ===")
    print(f"{'n':>7} {'method':>7} {'s_med,мс':>10} {'s_IQR,мс':>10} {'d_med,мс':>10}")
    for n in SIZES:
        inp = Path(pattern.format(n=n))
        if not inp.exists():
            print(f"{n:>7} файла нет: {inp}")
            continue
        for method in METHODS:
            sels, dists = [], []
            for _ in range(REPEATS):
                s, d = run_once(method, inp)
                if s is not None: sels.append(s)
                if d is not None: dists.append(d)
            smed, siqr = stats(sels)
            dmed, _ = stats(dists)
            if smed is None:
                print(f"{n:>7} {method:>7} FAIL")
            else:
                print(f"{n:>7} {method:>7} {smed:>10.3f} {siqr:>10.3f} {dmed:>10.3f}")


if __name__ == "__main__":
    bench("k = 10 (фиксированное)", "bench_{n}.in")
    bench("k = n/10", "bench_k_{n}.in")