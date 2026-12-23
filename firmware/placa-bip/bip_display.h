#ifndef BIP_DISPLAY_H
#define BIP_DISPLAY_H

#include <vector>

#include "bip_face.h"
#include "display/oled_display.h"

// Tela do Xiaozhi com o rosto do Bip no lugar do emoji. Avisos do sistema (Wi-Fi, código de
// ativação, erros) continuam aparecendo em texto; o que o Bip fala não vira legenda.
class BipDisplay : public OledDisplay {
public:
    using OledDisplay::OledDisplay;

    void SetupUI() override;
    bool SetEmotion(const char* emotion) override;
    void SetChatMessage(const char* role, const char* content) override;
    void ClearChatMessages() override;

private:
    void Tick();
    void SetCompact(bool on);
    void Draw();

    BipFace face_;
    lv_obj_t* canvas_ = nullptr;
    std::vector<uint16_t> pixels_;
    uint32_t last_tick_ = 0;
    uint32_t idle_since_ = 0;
};

#endif  // BIP_DISPLAY_H
