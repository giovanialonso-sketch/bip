#!/usr/bin/env python3
"""Junta os arquivos compilados e cria o manifesto da página de gravação.

Uso: python3 empacotar.py PASTA_BUILD PASTA_SAIDA
"""
import json
import shutil
import sys
from pathlib import Path


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    build, out = Path(sys.argv[1]), Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    flasher = json.loads((build / "flasher_args.json").read_text())
    project = json.loads((build / "project_description.json").read_text())

    parts = []
    # Em partes, e não num arquivo só, para uma atualização não apagar o Wi-Fi salvo.
    for offset, name in sorted(flasher["flash_files"].items(), key=lambda item: int(item[0], 16)):
        source = build / name
        shutil.copyfile(source, out / source.name)
        parts.append({"path": source.name, "offset": int(offset, 16)})
        print(f"{offset:>10} {source.stat().st_size:>9} {source.name}")

    manifest = {
        "name": "Sexta-feira",
        "version": project["project_version"],
        "new_install_prompt_erase": True,
        "builds": [{"chipFamily": "ESP32-S3", "parts": parts}],
    }
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()
