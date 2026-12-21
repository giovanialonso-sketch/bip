#ifndef BIP_FACE_H
#define BIP_FACE_H

#include <cstdint>

// Rosto do Bip em preto e branco, com as mesmas expressões do app web (index.html).
// Não depende do ESP-IDF, para poder ser testado no computador.
class BipFace {
public:
    static constexpr int kWidth = 128;
    static constexpr int kHeight = 48;  // os 16 pixels de cima da tela ficam para o status

    BipFace();

    static bool Knows(const char* emotion);
    void SetEmotion(const char* emotion);  // nome desconhecido vira "neutral"
    void SetListening(bool on) { listening_ = on; }
    void SetTalking(bool on) { talking_ = on; }

    void Step(float dt);
    bool Lit(int x, int y) const;

private:
    struct Pose {
        float h, w, lid, tilt, smile, mouth, round, wink;
    };
    struct Expression {
        const char* name;
        Pose pose;
        bool has_look;
        float look_x, look_y;
    };
    // Geometria do quadro atual, calculada uma vez por Step().
    struct Eye {
        float x, y, w, h, radius, inner, outer;
        int side;
    };

    static const Expression kExpressions[];
    static const Expression* Find(const char* name);
    float Random();
    void Layout();
    bool EyeLit(const Eye& eye, float x, float y) const;
    bool MouthLit(float x, float y) const;

    const Expression* emotion_;
    Pose pose_;
    bool listening_ = false;
    bool talking_ = false;
    float look_x_ = 0, look_y_ = 0;
    float gaze_x_ = 0, gaze_y_ = 0;
    float next_gaze_ = 3, next_blink_ = 2;
    float blink_ = 1;
    float talk_phase_ = 0;
    uint32_t seed_ = 0x1234567;

    Eye eyes_[2];
    float mouth_x_ = 0, mouth_y_ = 0;
};

#endif  // BIP_FACE_H
