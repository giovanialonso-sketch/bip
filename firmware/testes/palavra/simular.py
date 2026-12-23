#!/usr/bin/env python3
"""Roda o teste já compilado no simulador, uma voz por processo, e resume o resultado.

Uso: python3 simular.py QEMU PASTA_BUILD PASTA_DOS_AUDIOS
"""
import subprocess
import sys
from collections import Counter
from pathlib import Path

AUDIO_OFFSET = "0x580000"  # posição de "audio" em partitions.csv


def main() -> None:
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    qemu, build, audios = sys.argv[1], Path(sys.argv[2]).resolve(), Path(sys.argv[3]).resolve()
    runs = []
    for audio in sorted(audios.glob("audio-*.bin")):
        flash = build / f"flash-{audio.stem}.bin"
        merge = ["esptool", "--chip", "esp32s3", "merge-bin", "--pad-to-size", "16MB"]
        subprocess.run([sys.executable, "-m", *merge, "-o", str(flash), "@flash_args", AUDIO_OFFSET,
                        str(audio)], cwd=build, check=True, stdout=subprocess.DEVNULL)
        log = (build / f"{audio.stem}.log").open("w+")
        command = ["timeout", "900", qemu, "-M", "esp32s3", "-m", "8M", "-nographic", "-no-reboot",
                   "-drive", f"file={flash},if=mtd,format=raw", "-global",
                   "driver=timer.esp32s3.timg,property=wdt_disable,value=true"]
        runs.append((log, subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=log,
                                           stderr=subprocess.STDOUT)))

    total, woke = Counter(), Counter()
    finished = bool(runs)
    for log, process in runs:
        process.wait()
        log.seek(0)
        lines = log.read().splitlines()
        if "FIM" not in lines:
            finished = False
            print("\n".join(lines[-30:]))
        for line in lines:
            if line.startswith("R;"):
                print(line)
                _, name, hits, _, _ = line.split(";")
                kind = "/".join(name.split("/")[:2])
                total[kind] += 1
                woke[kind] += int(hits) > 0
    for kind in sorted(total):
        print(f"{kind}: acordou em {woke[kind]} de {total[kind]}")
    if not finished:
        sys.exit("O simulador parou antes do fim.")


if __name__ == "__main__":
    main()
