#ifndef SOUND_BARS_H
#define SOUND_BARS_H

#include <atomic>
#include <cstddef>
#include <cstdint>

// Mede o volume do som que passa pela placa, em blocos curtos. Quem escreve é a tarefa de áudio e
// quem lê é a tela.
class SoundMeter {
public:
    void Push(const int16_t* samples, size_t count, int sample_rate);
    // Próximo volume medido, de 0 (silêncio) a 1. Devolve false se não chegou nada novo.
    bool Pop(float& level);
    void Skip() { read_ = written_.load(); }  // esquece o que ainda não foi lido

private:
    static constexpr uint32_t kBlocks = 16;
    static constexpr int kBlockMs = 20;

    float Normalize(float rms);

    std::atomic<float> levels_[kBlocks] = {};
    std::atomic<uint32_t> written_{0};
    uint32_t read_ = 0;
    float sum_ = 0;
    int in_block_ = 0;
    float peak_db_ = -30;
};

// Visor da Sexta-feira em preto e branco: barras de som que nascem no centro.
// Não depende do ESP-IDF, para poder ser testado no computador.
class SoundBars {
public:
    static constexpr int kWidth = 128;
    static constexpr int kHeight = 64;
    static constexpr int kStatusHeight = 16;  // faixa do relógio, do Wi-Fi e dos avisos

    enum class Style { kBars, kWave };
    enum class Mode {
        kSleep,      // só três pontos no centro
        kIdle,       // linha de pontos que respira
        kThinking,   // um pulso percorre a linha
        kListening,  // o som entra: das pontas para o centro
        kSpeaking,   // o som sai: do centro para as pontas
    };

    explicit SoundBars(Style style) : style_(style) {}

    void SetMode(Mode mode);
    // Barras menores, que deixam livre a faixa de avisos no alto da tela.
    void SetCompact(bool on) { compact_ = on; }
    bool compact() const { return compact_; }

    void AddLevel(float level);  // um bloco de som, de 0 a 1
    void Step(float dt);
    bool Lit(int x, int y) const;

private:
    static constexpr int kSide = 10;  // barras de cada lado da central
    static constexpr int kBarWidth = 4;
    static constexpr int kPitch = 6;

    // O que acende em cada coluna de pixels, calculado uma vez por Step().
    struct Column {
        float middle, reach;
    };

    float Voice(int age) const;
    float Target(int distance) const;
    void Layout();

    Style style_;
    Mode mode_ = Mode::kIdle;
    bool compact_ = false;
    float time_ = 0;
    float history_[kSide + 1] = {};  // [0] é o som mais novo
    float shown_[kSide + 1] = {};    // altura de cada barra, pela distância até o centro
    Column columns_[kWidth] = {};
};

#endif  // SOUND_BARS_H
