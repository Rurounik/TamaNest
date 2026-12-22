"""Compare uninterrupted and scheduled M!X play with locally supplied images."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import tempfile
import mix_local


def compare(label, control, scheduled, minutes):
    peak = {"edge": 0, "tone": 0}
    states = 0
    for a, b in zip(control.splitlines(), scheduled.splitlines(), strict=True):
        ref, got = a.split(), b.split()
        event = ref[0]
        assert event == got[0], (label, a, b)
        if event in peak:
            assert ref[2:] == got[2:], (label, a, b)
            delta = abs(int(ref[1]) - int(got[1]))
            assert delta <= 1000, (label, a, b)  # one host sampling interval
            peak[event] = max(peak[event], delta)
        else:
            assert a == b, (label, a, b)
            states += event == "minute"
    assert states == minutes and scheduled.splitlines()[-1].startswith("end ")
    return f"{states} samples, max LCD/stage delta {peak['edge']} us, tone {peak['tone']} us"


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("images", nargs="+", type=Path)
    ap.add_argument("--minutes", type=int, default=1440)
    ap.add_argument("--jobs", type=int, default=2)
    args = ap.parse_args()
    if args.minutes < 2 or args.jobs < 1:
        ap.error("Use at least two minutes and one job.")
    with tempfile.TemporaryDirectory() as folder:
        exe = mix_local.build(Path(folder), "mix_day.c")

        def run(pair):
            path, scheduled = pair
            return subprocess.run([exe, path.resolve(), str(args.minutes*60), str(scheduled)],
                                  cwd=folder, capture_output=True, text=True, check=True)

        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            outputs = pool.map(run, [(p, n) for p in args.images for n in (0, 1)])
            for p in args.images:
                ref, got = next(outputs), next(outputs)
                print(p.name, compare(p.name, ref.stdout, got.stdout, args.minutes),
                      got.stderr.strip(), flush=True)


if __name__ == "__main__":
    main()
