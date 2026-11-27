"""Measure a real-time, hardware-rendered Windows match and retain its shots and resource samples."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import threading
import time

from PIL import Image
import psutil

PROJECT = Path(__file__).resolve().parents[2]
MIB = 1024 ** 2


def sample_process(binary, interval, stop, samples):
    while not stop.wait(interval):
        for proc in psutil.process_iter(["name", "exe"]):
            try:
                if proc.info["name"] != binary.name or not proc.info["exe"] or Path(proc.info["exe"]) != binary:
                    continue
                mem = proc.memory_info()
                sample = {"wallTime": time.time(), "workingSetMiB": round(mem.rss / MIB, 1),
                          "privateMiB": round(mem.private / MIB, 1)}
                samples.append(sample)
                try:
                    result = subprocess.check_output(["nvidia-smi", "--query-gpu=memory.used,utilization.gpu",
                                                      "--format=csv,noheader,nounits"], text=True, timeout=2,
                                                     creationflags=subprocess.CREATE_NO_WINDOW)
                    used, usage = result.splitlines()[0].split(",")
                    sample.update(adapterUsedMiB=int(used), adapterUtilPercent=int(usage))
                except (OSError, subprocess.SubprocessError, ValueError, IndexError):
                    pass
            except (psutil.Error, OSError):
                continue


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--renderer", choices=("d3d11", "d3d12"), default="d3d12")
    parser.add_argument("--graphics", default="performance")
    parser.add_argument("--arena", default="CinderBasin")
    args = parser.parse_args()
    exe = args.build.resolve(strict=True)
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    spec = importlib.util.spec_from_file_location("match_check", PROJECT / "Tools/playtest-windows.py")
    qa = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(qa)
    binary = exe.parent / "DustCircuit/Binaries/Win64/DustCircuit-Win64-Shipping.exe"
    with binary.open("rb") as stream:
        signature = hashlib.file_digest(stream, "sha256").hexdigest()
    samples = []
    stop = threading.Event()
    worker = threading.Thread(target=sample_process, args=(binary, 2, stop, samples), daemon=True)
    worker.start()
    try:
        data = qa.run(79741, 1920, 1080, executable=exe, arena=args.arena, offscreen=True,
                      renderer=args.renderer, simulation_rate=1, graphics=args.graphics, mode="solo")
    finally:
        stop.set()
        worker.join()
    for name in ("horizon", "grid-reveal", "menu", "drive", "result", "engagement", "atlas", "turn", "contracting"):
        source = data / (name + ".png")
        if source.is_file():
            with Image.open(source) as shot:
                shot.convert("RGB").save(out / (name + ".jpg"), quality=95)
    shutil.copyfile(data / "match.json", out / "match.json")
    report = dict(shippingSha256=signature, renderer=args.renderer, quality=args.graphics,
                  width=1920, height=1080, simulationRate=1, seed=79741, source=str(data), samples=samples)
    (out / "resources.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"Recorded {len(samples)} resource samples and a completed match in {out}")


if __name__ == "__main__":
    main()
