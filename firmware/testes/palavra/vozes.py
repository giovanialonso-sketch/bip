#!/usr/bin/env python3
"""Cria um audio-VOZ.bin para cada voz brasileira do Piper, com frases em português.

Uso: python3 vozes.py PASTA_DAS_VOZES PASTA_DE_SAIDA
Nome de cada frase: tipo/voz/velocidade/texto. Os tipos são sexta, ruido (sexta com conversa ao
fundo) e outras (nada deveria acordar).
"""
import struct
import sys
from pathlib import Path

import numpy as np
from piper_tts import PiperVoice, SynthesisConfig

RATE = 16000
PARTITION = 0xA80000  # tamanho de "audio" em partitions.csv
SEXTA = ["Sexta-feira!", "Sexta-feira, que horas são?", "Oi, Sexta-feira."]
OUTRAS = [
    "Na segunda-feira eu trabalho cedo.",
    "Quinta-feira tem reunião.",
    "A feira de frutas é na terça.",
    "Pega aquela cesta de roupa, por favor.",
    "Será que vai chover amanhã de tarde?",
    "Eu deixei a chave em cima da mesa da cozinha.",
    "Liga a televisão que o jogo já começou.",
    "Você viu a festa da Teresa?",
    "Preciso comprar café, leite e pão.",
    "Essa receita leva farinha de trigo.",
    "Hoje é sexta e amanhã é sábado.",
    "Essa fera é muito esperta.",
    "São seis da tarde, faz três dias.",
    "Ela trouxe a sexta caixa de feijão.",
    "Quarta-feira eu vou ao médico.",
    "Terça-feira tem futebol.",
    "Você já fez a lição de casa?",
]


def speak(voice: PiperVoice, text: str, speed: float) -> np.ndarray:
    config = SynthesisConfig(length_scale=1 / speed)
    pcm = np.concatenate([chunk.audio_int16_array for chunk in voice.synthesize(text, config)])
    size = int(len(pcm) * RATE / voice.config.sample_rate)
    # Filtro simples antes de reduzir a taxa, para não dobrar os agudos.
    wide = np.convolve(pcm.astype(np.float32), np.hanning(5) / np.hanning(5).sum(), "same")
    out = np.interp(np.linspace(0, len(wide) - 1, size), np.arange(len(wide)), wide)
    out *= 6000 / max(1.0, np.abs(out).max())
    # O modelo só decide depois de um tempo de silêncio, que na placa sempre existe.
    before, after = np.zeros(int(RATE * 0.5)), np.zeros(int(RATE * 2.2))
    return np.concatenate([before, out, after]).astype(np.float32)


def save(path: Path, clips: list[tuple[str, np.ndarray]], rng: np.random.Generator) -> None:
    header, body = b"", b""
    start = 4 + 64 * len(clips)
    for name, pcm in clips:
        data = np.clip(pcm + rng.normal(0, 8, len(pcm)), -32768, 32767).astype("<i2").tobytes()
        label = name.encode()[:55].decode(errors="ignore").encode()
        header += struct.pack("<56sII", label, start + len(body), len(data) // 2)
        body += data
    out = struct.pack("<I", len(clips)) + header + body
    if len(out) > PARTITION:
        sys.exit(f"{path} tem {len(out)} bytes e não cabe na partição")
    path.write_bytes(out)
    print(path, len(clips), "frases,", len(out) // 1024, "KB")


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    voices = {p.stem.split("-")[1]: PiperVoice.load(p) for p in sorted(Path(sys.argv[1]).glob("*.onnx"))}
    rng = np.random.default_rng(1)
    background = {n: np.concatenate([speak(v, t, 1) for t in OUTRAS[4:7]]) for n, v in voices.items()}
    names = list(voices)
    for index, (name, voice) in enumerate(voices.items()):
        clips = []
        for text in SEXTA:
            for speed in (0.85, 1.0, 1.2):
                clean = speak(voice, text, speed)
                clips.append((f"sexta/{name}/{speed}/{text}", clean))
                if speed == 1.0:
                    other = background[names[(index + 1) % len(names)]][: len(clean)]
                    noise = rng.normal(0, 60, len(clean))
                    clips.append((f"ruido/{name}/{speed}/{text}", clean + 0.25 * other + noise))
        for text in OUTRAS:
            clips.append((f"outras/{name}/1.0/{text}", speak(voice, text, 1.0)))
        save(Path(sys.argv[2]) / f"audio-{name}.bin", clips, rng)


if __name__ == "__main__":
    main()
