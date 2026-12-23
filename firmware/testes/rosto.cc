// Testa o rosto no computador e grava uma prévia das expressões em rosto.pgm.
//   g++ -std=c++20 -Wall -Wextra -Ifirmware/placa-bip firmware/testes/rosto.cc
//       firmware/placa-bip/bip_face.cc -o rosto && ./rosto
#include <cstdio>
#include <string>
#include <vector>

#include "bip_face.h"

int main() {
    const std::vector<std::string> names = {
        "neutral", "happy",     "laughing", "funny",       "loving",  "kissy",
        "relaxed", "delicious", "confident", "cool",       "sad",     "crying",
        "angry",   "surprised", "shocked",  "thinking",    "confused", "embarrassed",
        "winking", "sleepy",    "silly",    "listening",   "falando", "piscando"};
    constexpr int kCols = 4, kPad = 4;
    const int cell_w = BipFace::kWidth + kPad, cell_h = BipFace::kHeight + kPad;
    const int rows = (names.size() + kCols - 1) / kCols;
    std::vector<unsigned char> image(cell_w * kCols * cell_h * rows, 90);
    int failures = 0;

    for (size_t i = 0; i < names.size(); i++) {
        const std::string& name = names[i];
        const bool talking = name == "falando", blinking = name == "piscando";
        if (!talking && !blinking && !BipFace::Knows(name.c_str())) {
            printf("FALHOU: %s nao existe\n", name.c_str());
            failures++;
        }
        BipFace face;
        face.SetEmotion(name.c_str());
        face.SetTalking(talking);
        for (int frame = 0; frame < (blinking ? 35 : 25); frame++) {
            face.Step(0.06f);
        }
        int lit = 0, edge = 0;
        for (int y = 0; y < BipFace::kHeight; y++) {
            for (int x = 0; x < BipFace::kWidth; x++) {
                const bool on = face.Lit(x, y);
                lit += on;
                edge += on && (x == 0 || x == BipFace::kWidth - 1 || y == 0 ||
                               y == BipFace::kHeight - 1);
                image[(i / kCols * cell_h + y) * cell_w * kCols + i % kCols * cell_w + x] =
                    on ? 255 : 0;
            }
        }
        if (lit < 60 || edge > 0) {
            printf("FALHOU: %s, %d pixels acesos, %d na borda\n", name.c_str(), lit, edge);
            failures++;
        }
    }

    // Dez minutos seguidos, trocando de estado, sem sumir nem vazar da tela.
    BipFace face;
    for (int frame = 0; frame < 10000; frame++) {
        if (frame % 50 == 0) {
            face.SetEmotion(names[frame / 50 % 22].c_str());
            face.SetTalking(frame % 100 == 0);
            face.SetCompact(frame / 50 % 3 == 0);
        }
        face.Step(0.06f);
        // No modo compacto, nada pode acender na faixa de avisos.
        const int top = face.compact() ? BipFace::kStatusHeight : 0;
        int lit = 0, leaked = 0;
        for (int y = 0; y < BipFace::kHeight; y++) {
            for (int x = 0; x < BipFace::kWidth; x++) {
                const bool on = face.Lit(x, y);
                lit += on;
                leaked += on && (x == 0 || x == BipFace::kWidth - 1 || y <= top - 1 ||
                                 y == 0 || y == BipFace::kHeight - 1);
            }
        }
        if (lit < 40 || leaked > 0 || lit > 5200) {
            printf("FALHOU: quadro %d com %d pixels acesos, %d fora do lugar\n", frame, lit,
                   leaked);
            failures++;
        }
    }

    if (FILE* out = fopen("rosto.pgm", "wb")) {
        fprintf(out, "P5 %d %d 255\n", cell_w * kCols, cell_h * rows);
        fwrite(image.data(), 1, image.size(), out);
        fclose(out);
    }
    printf(failures ? "%d falhas\n" : "Rosto OK\n", failures);
    return failures != 0;
}
