import subprocess
from pathlib import Path

SIZES = [2000, 4000, 8000, 16000, 32000, 64000, 128000]
SEED = 43342

for n in SIZES:
    for tag, k in [("", 10), ("k_", n // 10)]:
        out = Path(f"bench_{tag}{n}.in")
        r = subprocess.run(
            ["python", "gen.py", str(n), str(SEED), "--queries", "20", "--k", str(k)],
            capture_output=True, text=True, encoding="utf-8",
        )
        if r.returncode != 0:
            print(f"gen.py упал на n={n}: {r.stderr[:200]}")
            continue
        out.write_text(r.stdout, encoding="utf-8")
        print(f"записан {out}: {out.stat().st_size} байт, первые байты: {out.read_bytes()[:6].hex()}")