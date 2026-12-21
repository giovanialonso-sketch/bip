#include "bip_face.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
constexpr float kUnit = 28.0f;  // tamanho base do olho
constexpr float kMouthWidth = kUnit * 0.42f;
constexpr float kStroke = 2.4f;
constexpr float kBlinkHalf = 0.12f;  // meia piscada, em segundos
}  // namespace

// altura, largura, pálpebra, inclinação, sorriso dos olhos, boca, redondo, piscadela
const BipFace::Expression BipFace::kExpressions[] = {
    {"neutral", {1, 1, 0, 0, 0, .15f, 0, 0}, false, 0, 0},
    {"happy", {1, 1.05f, 0, 0, .55f, .6f, 0, 0}, false, 0, 0},
    {"laughing", {.9f, 1.1f, 0, 0, .7f, .9f, 0, 0}, false, 0, 0},
    {"funny", {.9f, 1.05f, .1f, 0, .5f, .7f, 0, 0}, false, 0, 0},
    {"loving", {1, 1.05f, 0, 0, .5f, .5f, 0, 0}, false, 0, 0},
    {"kissy", {1, 1.05f, 0, 0, .5f, 0, 0, 1}, false, 0, 0},
    {"relaxed", {.8f, 1, .3f, 0, .3f, .3f, 0, 0}, false, 0, 0},
    {"delicious", {.9f, 1.05f, 0, 0, .5f, .8f, 0, 0}, false, 0, 0},
    {"confident", {.8f, 1.1f, .25f, 0, 0, .4f, 0, 0}, false, 0, 0},
    {"cool", {.6f, 1.15f, .35f, 0, 0, .3f, 0, 0}, false, 0, 0},
    {"sad", {.9f, .95f, .25f, -.35f, 0, -.4f, 0, 0}, false, 0, 0},
    {"crying", {.85f, .95f, .3f, -.4f, 0, -.6f, 0, 0}, false, 0, 0},
    {"angry", {.85f, 1, .25f, .45f, 0, -.3f, 0, 0}, false, 0, 0},
    {"surprised", {1.2f, 1.1f, 0, 0, 0, 0, 1, 0}, false, 0, 0},
    {"shocked", {1.3f, .9f, 0, 0, 0, 0, 1, 0}, false, 0, 0},
    {"thinking", {.8f, 1, .15f, .1f, 0, 0, 0, 0}, true, .35f, -.35f},
    {"confused", {.9f, 1, .1f, -.2f, 0, -.1f, 0, 0}, true, -.2f, 0},
    {"embarrassed", {.8f, 1, .2f, -.15f, .3f, .2f, 0, 0}, true, 0, .3f},
    {"winking", {1, 1, 0, 0, .4f, .5f, 0, 1}, false, 0, 0},
    {"sleepy", {.5f, 1, .55f, 0, 0, 0, 0, 0}, false, 0, 0},
    {"silly", {1.1f, 1.05f, 0, 0, .3f, .7f, 0, 0}, true, .2f, .1f},
    {"listening", {1.15f, 1.05f, 0, 0, 0, 0, 0, 0}, false, 0, 0},
};

BipFace::BipFace() : emotion_(&kExpressions[0]), pose_(kExpressions[0].pose) { Layout(); }

const BipFace::Expression* BipFace::Find(const char* name) {
    if (name != nullptr) {
        for (const auto& expression : kExpressions) {
            if (strcmp(expression.name, name) == 0) {
                return &expression;
            }
        }
    }
    return nullptr;
}

bool BipFace::Knows(const char* emotion) { return Find(emotion) != nullptr; }

void BipFace::SetEmotion(const char* emotion) {
    auto found = Find(emotion);
    emotion_ = found != nullptr ? found : &kExpressions[0];
}

float BipFace::Random() {
    seed_ = seed_ * 1664525u + 1013904223u;
    return static_cast<float>(seed_ >> 8) / static_cast<float>(1u << 24);
}

void BipFace::Step(float dt) {
    static const Expression* const listening = Find("listening");
    const Expression& target = listening_ ? *listening : *emotion_;

    const float k = 1.0f - std::pow(0.0005f, dt);
    auto approach = [k](float& value, float goal) { value += (goal - value) * k; };
    approach(pose_.h, target.pose.h);
    approach(pose_.w, target.pose.w);
    approach(pose_.lid, target.pose.lid);
    approach(pose_.tilt, target.pose.tilt);
    approach(pose_.smile, target.pose.smile);
    approach(pose_.mouth, target.pose.mouth);
    approach(pose_.round, target.pose.round);
    approach(pose_.wink, target.pose.wink);

    next_gaze_ -= dt;
    if (next_gaze_ < 0) {
        bool center = Random() < 0.4f;
        gaze_x_ = center ? 0 : Random() * 1.2f - 0.6f;
        gaze_y_ = center ? 0 : Random() * 0.6f - 0.3f;
        next_gaze_ = 1.5f + Random() * 3;
    }
    const float follow = std::min(1.0f, dt * 8);
    look_x_ += ((target.has_look ? target.look_x : gaze_x_) - look_x_) * follow;
    look_y_ += ((target.has_look ? target.look_y : gaze_y_) - look_y_) * follow;

    next_blink_ -= dt;
    if (next_blink_ < 0) {
        blink_ = -kBlinkHalf;
        next_blink_ = 2.5f + Random() * 4;
    } else if (blink_ < kBlinkHalf) {
        blink_ += dt;
    }

    if (talking_) {
        talk_phase_ = std::fmod(talk_phase_ + dt * 14, 628.3185f);
    }
    Layout();
}

void BipFace::Layout() {
    const float cx = kWidth / 2.0f + look_x_ * kUnit * 0.25f;
    const float cy = kHeight * 0.41f + look_y_ * kUnit * 0.2f;
    const float closed = std::max(0.0f, 1.0f - std::fabs(blink_) / kBlinkHalf);

    for (int i = 0; i < 2; i++) {
        Eye& eye = eyes_[i];
        eye.side = i == 0 ? -1 : 1;
        eye.w = kUnit * 0.78f * pose_.w;
        eye.h = kUnit * pose_.h * (1 - 0.92f * closed);
        if (i == 1) {
            eye.h *= 1 - 0.9f * pose_.wink;
        }
        eye.h = std::max(eye.h, 2.5f);
        eye.x = cx + eye.side * kUnit * 0.72f - eye.w / 2;
        eye.y = cy - eye.h / 2;
        eye.radius = std::min(eye.w, eye.h) / 2 * (0.45f + 0.55f * pose_.round);
        eye.inner = eye.y + eye.h * (pose_.lid + std::max(0.0f, pose_.tilt) * 0.6f);
        eye.outer = eye.y + eye.h * (pose_.lid + std::max(0.0f, -pose_.tilt) * 0.6f);
    }
    mouth_x_ = cx;
    mouth_y_ = std::min(cy + kUnit * 0.76f, kHeight - 6.0f);
}

bool BipFace::EyeLit(const Eye& eye, float x, float y) const {
    if (x < eye.x || x > eye.x + eye.w || y < eye.y || y > eye.y + eye.h) {
        return false;
    }
    // cantos arredondados
    const float dx = std::max({eye.x + eye.radius - x, x - (eye.x + eye.w - eye.radius), 0.0f});
    const float dy = std::max({eye.y + eye.radius - y, y - (eye.y + eye.h - eye.radius), 0.0f});
    if (dx * dx + dy * dy > eye.radius * eye.radius) {
        return false;
    }
    // Com o olho quase fechado, pálpebra e sorriso apagariam o risco que sobra.
    if (eye.h < 6) {
        return true;
    }
    const float across = (x - eye.x) / eye.w;
    const float to_inner = eye.side < 0 ? across : 1 - across;
    if (y < eye.outer + (eye.inner - eye.outer) * to_inner) {
        return false;
    }
    if (pose_.smile > 0.01f) {
        const float ex = (x - (eye.x + eye.w / 2)) / (eye.w * 0.75f);
        const float ey = (y - (eye.y + eye.h + eye.h * (1 - pose_.smile) * 0.9f)) / (eye.h * 0.75f);
        if (ex * ex + ey * ey < 1) {
            return false;
        }
    }
    return true;
}

bool BipFace::MouthLit(float x, float y) const {
    const float dx = x - mouth_x_;
    if (talking_) {
        const float open = (0.25f + 0.75f * std::fabs(std::sin(talk_phase_)) *
                                        (0.6f + 0.4f * std::sin(talk_phase_ * 0.37f))) *
                           kUnit * 0.17f;
        const float ex = dx / (kMouthWidth * 0.55f);
        const float ey = (y - mouth_y_) / std::max(kStroke / 2, open);
        return ex * ex + ey * ey < 1;
    }
    if (std::fabs(pose_.mouth) > 0.05f) {
        const float t = dx / (kMouthWidth / 2);
        if (std::fabs(t) > 1) {
            return false;
        }
        const float depth = pose_.mouth * kUnit * 0.2f;
        return std::fabs(y - (mouth_y_ + depth * (0.4f - t * t))) < kStroke / 2;
    }
    const float dy = y - mouth_y_;
    return dx * dx + dy * dy < 4;
}

bool BipFace::Lit(int px, int py) const {
    const float x = px + 0.5f;
    const float y = py + 0.5f;
    return EyeLit(eyes_[0], x, y) || EyeLit(eyes_[1], x, y) || MouthLit(x, y);
}
