#!/usr/bin/env python3
"""Coloca a placa do Bip dentro de uma cópia do código do Xiaozhi.

Uso: python3 instalar_placa.py CAMINHO_DO_XIAOZHI
"""
import shutil
import sys
from pathlib import Path


def insert_before(path: Path, anchor: str, text: str) -> None:
    content = path.read_text(encoding="utf-8")
    if content.count(anchor) != 1:
        sys.exit(f"{path}: esperava achar uma vez {anchor!r}; a versão do Xiaozhi mudou?")
    path.write_text(content.replace(anchor, text + anchor), encoding="utf-8")


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    root = Path(sys.argv[1])
    source = Path(__file__).resolve().parent / "placa-bip"
    shutil.copytree(source, root / "main/boards/bip")

    kconfig = root / "main/Kconfig.projbuild"
    insert_before(
        kconfig,
        "    config BOARD_TYPE_BREAD_COMPACT_WIFI\n",
        '    config BOARD_TYPE_BIP\n        bool "Bip"\n        depends on IDF_TARGET_ESP32S3\n',
    )
    # Libera a escolha do modelo de OLED também para a placa do Bip.
    insert_before(
        kconfig,
        "BOARD_TYPE_BREAD_COMPACT_WIFI || BOARD_TYPE_BREAD_COMPACT_ML307 ||",
        "BOARD_TYPE_BIP || ",
    )
    insert_before(
        root / "main/CMakeLists.txt",
        "elseif(CONFIG_BOARD_TYPE_BREAD_COMPACT_ML307)\n",
        "elseif(CONFIG_BOARD_TYPE_BIP)\n"
        '    set(BOARD_DIR "bip")\n'
        "    set(BUILTIN_TEXT_FONT font_noto_sans_basic_14_1)\n"
        "    set(BUILTIN_ICON_FONT font_material_symbols_14_1)\n",
    )


if __name__ == "__main__":
    main()
