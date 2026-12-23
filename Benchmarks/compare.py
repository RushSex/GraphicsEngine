"""Reproduce the CPU comparison on Linux with both unmodified source trees."""
import argparse
import csv
import os
from pathlib import Path
import statistics
import subprocess as sp
import tempfile

HERE = Path(__file__).resolve().parent
FIELDS = ["mesh_ms", "atlas_ms", "setup_ms", "static_ms", "orbit_ms",
          "pick4000_ms", "checksum", "vertices", "texels", "peak_KiB"]


def build_baseline(root, out, bench):
    """Adapt only the older single-file v5 preview to its original benchmark."""
    source = root / "Tests/Preview.cpp"
    if bench:
        classes, found, _ = source.read_text().partition("int main(")
        if not found:
            raise RuntimeError(f"No preview entry point in {source}")
        source = out.with_suffix(".cpp")
        source.write_text(classes + "\n" + (root / "Benchmarks/driver.inl").read_text())
    sp.run(["g++", "-std=gnu++20", "-O3", "-DNDEBUG", "-fopenmp",
            "-I", root, "-I", root / "Tests", source, "-o", out], check=True)


def build_current(destination):
    sp.run(["cmake", "-S", HERE.parent, "-B", destination,
            "-DCMAKE_CXX_COMPILER=g++", "-DCMAKE_BUILD_TYPE=Release",
            "-DBUILD_TESTING=OFF", "-DGE_PREVIEW=ON"], check=True)
    sp.run(["cmake", "--build", destination, "--parallel", "4"], check=True)


def measure(program):
    # The driver emits a single line of counters on stderr. wait4 isolates
    # peak RSS of this process from the compilers and previous measurements.
    with sp.Popen([program], stdout=sp.DEVNULL, stderr=sp.PIPE) as child:
        counters = child.stderr.read().decode().strip()
        _, status, usage = os.wait4(child.pid, 0)
        child.returncode = os.waitstatus_to_exitcode(status)
        if child.returncode or len(counters.split()) != len(FIELDS) - 1:
            raise RuntimeError(f"{program} failed: {counters}")
    return counters.split() + [usage.ru_maxrss]


def compare_frames(programs):
    cases = [[i, 3, 640, 1.7] for i in range(-6, 7) if i]
    cases += [[1, 4, 1280, 0, -4.95, 3.35, .075, .83, 4, .19],
              [-6, 4, 1280, 4, -.35, 10.32, .065, .71, 7.65, -.22]]
    for args in cases:
        frames = [sp.check_output([p, *map(str, args)]) for p in programs]
        if len(frames[0]) != args[1] * args[2] * (args[2]*9//16) * 3 or frames[0] != frames[1]:
            raise RuntimeError(f"RGB mismatch for {args}")
    print("44 RGB frames identical", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path, help="directory containing Graphics Engine 5 sources")
    parser.add_argument("--rounds", type=int, default=5)
    parser.add_argument("--csv", type=Path, default=Path("cpu.csv"))
    parser.add_argument("--check-frames", action="store_true")
    args = parser.parse_args()
    if args.rounds < 1:
        parser.error("--rounds must be positive")
    os.environ.update(OMP_NUM_THREADS="6", OMP_DYNAMIC="FALSE")
    baseline = args.baseline.resolve()
    rows = [[], []]
    with tempfile.TemporaryDirectory() as tmp:
        build_dir = Path(tmp) / "build"
        programs = [Path(tmp) / "surf5", build_dir / "GraphicsBenchmark"]
        build_baseline(baseline, programs[0], True)
        build_current(build_dir)
        with args.csv.open("w", newline="") as output:
            writer = csv.writer(output)
            writer.writerow(["version", "round", *FIELDS])
            for i in range(args.rounds):
                for v in (i % 2, 1 - i % 2):
                    data = measure(programs[v])
                    if any(row[6:9] != data[6:9] for group in rows for row in group):
                        raise RuntimeError("Picking or scene size changed")
                    rows[v].append(data)
                    writer.writerow([5 + v, i + 1, *data])
                    output.flush()
                    print(5 + v, i + 1, *data, flush=True)
        for k, label in enumerate(FIELDS):
            if k not in (6, 7, 8):
                a, b = [statistics.median(float(row[k]) for row in group) for group in rows]
                print(f"{label:16} {a:.3f} -> {b:.3f} ({(b/a-1)*100:+.1f}%)", flush=True)
        if args.check_frames:
            previous = Path(tmp) / "previous"
            build_baseline(baseline, previous, False)
            compare_frames([previous, build_dir / "GraphicsPreview"])


if __name__ == "__main__":
    main()
