// Testa o visor no computador e grava uma prévia de cada modo em visor.pgm.
//   g++ -std=c++20 -Wall -Wextra -Ifirmware/placa firmware/testes/visor.cc
//       firmware/placa/sound_bars.cc -o visor && ./visor
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "sound_bars.h"

namespace {
using Mode = SoundBars::Mode;
using Style = SoundBars::Style;

int failures = 0;

void Check(bool ok, const char* what) {
    if (!ok) {
        printf("FALHOU: %s\n", what);
        failures++;
    }
}

// Um segundo de som com volume que sobe e desce, como sílabas.
std::vector<int16_t> Voice(int rate, float volume) {
    std::vector<int16_t> samples(rate);
    for (int i = 0; i < rate; i++) {
        const float t = static_cast<float>(i) / rate;
        const float syllable = std::pow(std::fabs(std::sin(t * 9)), 2.0f);
        samples[i] = static_cast<int16_t>(32767 * volume * syllable * std::sin(t * 1300));
    }
    return samples;
}

float Loudest(SoundMeter& meter, const std::vector<int16_t>& samples, int rate) {
    float loudest = 0, level = 0;
    for (size_t at = 0; at + rate / 20 <= samples.size(); at += rate / 20) {
        meter.Push(&samples[at], rate / 20, rate);
        while (meter.Pop(level)) {
            loudest = std::max(loudest, level);
        }
    }
    return loudest;
}

int CountLit(const SoundBars& bars, int from = 0, int to = SoundBars::kHeight) {
    int lit = 0;
    for (int y = from; y < to; y++) {
        for (int x = 0; x < SoundBars::kWidth; x++) {
            lit += bars.Lit(x, y);
        }
    }
    return lit;
}

// Quantas linhas da tela têm algo aceso.
int LitRows(const SoundBars& bars) {
    int rows = 0;
    for (int y = 0; y < SoundBars::kHeight; y++) {
        rows += CountLit(bars, y, y + 1) > 0;
    }
    return rows;
}
}  // namespace

int main() {
    // Medidor: voz forte e voz baixa enchem as barras; ruído da sala não.
    for (int rate : {16000, 24000}) {
        SoundMeter loud, quiet, noise;
        Check(Loudest(loud, Voice(rate, 0.5f), rate) > 0.9f, "voz forte deveria encher as barras");
        Check(Loudest(quiet, Voice(rate, 0.05f), rate) > 0.8f, "voz baixa deveria aparecer");
        Check(Loudest(noise, Voice(rate, 0.0005f), rate) < 0.2f, "ruído não deveria mexer");
    }

    constexpr int kModes = 5, kPad = 4;
    const int cell_w = SoundBars::kWidth + kPad, cell_h = SoundBars::kHeight + kPad;
    const int columns = kModes + 1;
    std::vector<unsigned char> image(cell_w * columns * cell_h * 2, 90);

    for (Style style : {Style::kBars, Style::kWave}) {
        const int row = style == Style::kWave;
        for (int m = 0; m < columns; m++) {
            const bool compact = m == kModes;
            const Mode mode = compact ? Mode::kSpeaking : static_cast<Mode>(m);
            SoundBars bars(style);
            SoundMeter meter;
            bars.SetMode(mode);
            bars.SetCompact(compact);
            const auto voice = Voice(24000, 0.4f);
            int least = 1 << 20, lowest = SoundBars::kHeight, highest = 0;
            for (int frame = 0; frame < 400; frame++) {
                meter.Push(&voice[(frame % 20) * 1200], 1200, 24000);
                float level = 0;
                while (meter.Pop(level)) {
                    bars.AddLevel(level);
                }
                bars.Step(0.05f);
                least = std::min(least, CountLit(bars));
                if (frame > 20) {
                    lowest = std::min(lowest, LitRows(bars));
                    highest = std::max(highest, LitRows(bars));
                }
                Check(CountLit(bars, 0, 1) + CountLit(bars, 63, 64) == 0, "desenho na borda");
                Check(!compact || CountLit(bars, 0, SoundBars::kStatusHeight) == 0,
                      "barras por cima da faixa de avisos");
                if (frame == 45) {
                    for (int y = 0; y < SoundBars::kHeight; y++) {
                        for (int x = 0; x < SoundBars::kWidth; x++) {
                            image[(row * cell_h + y) * cell_w * columns + m * cell_w + x] =
                                bars.Lit(x, y) ? 255 : 0;
                        }
                    }
                }
            }
            Check(least > 20, "visor apagado");
            if (mode == Mode::kSpeaking || mode == Mode::kListening) {
                Check(highest > lowest * 1.5f && highest > 25, "barras não acompanham o som");
            }
        }
    }

    if (FILE* out = fopen("visor.pgm", "wb")) {
        fprintf(out, "P5 %d %d 255\n", cell_w * columns, cell_h * 2);
        fwrite(image.data(), 1, image.size(), out);
        fclose(out);
    }
    printf(failures ? "%d falhas\n" : "Visor OK\n", failures);
    return failures != 0;
}
