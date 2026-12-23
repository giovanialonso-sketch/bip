#include "sound_bars.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>

namespace {
constexpr float kRangeDb = 32.0f;       // do som mais fraco ao mais forte que as barras mostram
constexpr float kQuietPeakDb = -38.0f;  // abaixo disso é ruído da sala, não voz
constexpr float kPeakFallDb = 0.06f;    // quanto a referência cai por bloco: uns 3 dB por segundo
constexpr float kRise = 30.0f;          // velocidade de subida e de descida das barras
constexpr float kFall = 11.0f;
constexpr float kTau = 6.2831853f;
}  // namespace

void SoundMeter::Push(const int16_t* samples, size_t count, int sample_rate) {
    const int block = sample_rate * kBlockMs / 1000;
    for (size_t i = 0; i < count; i++) {
        const float value = samples[i] / 32768.0f;
        sum_ += value * value;
        if (++in_block_ >= block) {
            const uint32_t index = written_.load(std::memory_order_relaxed);
            levels_[index % kBlocks].store(Normalize(std::sqrt(sum_ / in_block_)),
                                           std::memory_order_relaxed);
            written_.store(index + 1, std::memory_order_release);
            sum_ = 0;
            in_block_ = 0;
        }
    }
}

// Escala em decibéis, como o ouvido percebe. A referência acompanha a voz mais forte dos últimos
// segundos, para as barras funcionarem igual com alguém perto ou longe do microfone.
float SoundMeter::Normalize(float rms) {
    const float db = 20.0f * std::log10(std::max(rms, 1e-5f));
    peak_db_ = std::max({db, peak_db_ - kPeakFallDb, kQuietPeakDb});
    return std::clamp((db - peak_db_ + kRangeDb) / kRangeDb, 0.0f, 1.0f);
}

bool SoundMeter::Pop(float& level) {
    const uint32_t written = written_.load(std::memory_order_acquire);
    if (read_ == written) {
        return false;
    }
    // Se a tela ficou parada, pula para o som mais recente.
    if (written - read_ > kBlocks / 2) {
        read_ = written - 1;
    }
    level = levels_[read_++ % kBlocks].load(std::memory_order_relaxed);
    return true;
}

void SoundBars::SetMode(Mode mode) {
    if (mode == mode_) {
        return;
    }
    mode_ = mode;
    std::fill(std::begin(history_), std::end(history_), 0.0f);
}

void SoundBars::AddLevel(float level) {
    std::copy_backward(history_, history_ + kSide, history_ + kSide + 1);
    history_[0] = std::clamp(level, 0.0f, 1.0f);
}

// O volume manda na altura. A variação entre vizinhas é só desenho: sem ela, a voz vira um bloco.
float SoundBars::Voice(int age) const {
    const float level = history_[age];
    const float ripple = std::fabs(std::sin(age * 2.2f + time_ * 5));
    return level * level * (0.4f + 0.6f * ripple);
}

float SoundBars::Target(int distance) const {
    const float edge = static_cast<float>(distance) / kSide;
    switch (mode_) {
        case Mode::kSleep:
            return 0;
        case Mode::kIdle:
            return 0.05f * (1 + std::sin(time_ * kTau / 4 - edge * 2)) * (1 - edge);
        case Mode::kThinking:
            return 0.35f * std::exp(-30 * std::pow(edge - std::fmod(time_ * 0.9f, 1.3f), 2.0f));
        case Mode::kListening:
            return 0.7f * Voice(kSide - distance) * (1 - 0.3f * edge);
        case Mode::kSpeaking:
            return Voice(distance) * (1 - 0.55f * edge);
    }
    return 0;
}

void SoundBars::Step(float dt) {
    time_ = std::fmod(time_ + dt, 3600.0f);
    for (int i = 0; i <= kSide; i++) {
        const float target = Target(i);
        const float speed = target > shown_[i] ? kRise : kFall;
        shown_[i] += (target - shown_[i]) * std::min(1.0f, dt * speed);
    }
    Layout();
}

void SoundBars::Layout() {
    const float top = compact_ ? kStatusHeight : 0;
    const float middle = (top + kHeight) / 2;
    const float half = middle - top - 2;  // meia altura da barra mais alta

    for (int x = 0; x < kWidth; x++) {
        columns_[x] = {middle, 0};
        if (mode_ == Mode::kSleep && std::abs(x - kWidth / 2) > kPitch + kBarWidth / 2) {
            continue;
        }
        if (style_ == Style::kWave) {
            const float distance = std::min(std::fabs(x + 0.5f - kWidth / 2) / kPitch, kSide - 0.01f);
            const int i = static_cast<int>(distance);
            const float level = shown_[i] + (shown_[i + 1] - shown_[i]) * (distance - i);
            const float height = level * (half - 3);
            const float phase = (x - kWidth / 2) * kTau / 24 + time_ * 9;
            // O traço engrossa nas subidas para não ficar pontilhado.
            columns_[x] = {middle + height * std::sin(phase),
                           1 + height * kTau / 48 * std::fabs(std::cos(phase))};
            continue;
        }
        const int offset = x - (kWidth / 2 - kBarWidth / 2) + kSide * kPitch;
        const int bar = offset / kPitch, column = offset % kPitch;
        if (offset < 0 || bar > 2 * kSide || column >= kBarWidth) {
            continue;
        }
        const bool corner = column == 0 || column == kBarWidth - 1;
        const float reach = std::max(2.0f, shown_[std::abs(bar - kSide)] * half);
        columns_[x].reach = corner ? reach - 1 : reach;
    }
}

bool SoundBars::Lit(int x, int y) const {
    return std::fabs(y + 0.5f - columns_[x].middle) < columns_[x].reach;
}
