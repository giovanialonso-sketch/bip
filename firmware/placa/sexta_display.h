#ifndef SEXTA_DISPLAY_H
#define SEXTA_DISPLAY_H

#include <vector>

#include "display/oled_display.h"
#include "sound_bars.h"

// Tela do Xiaozhi com as barras de som no lugar do emoji. Avisos do sistema (Wi-Fi, código de
// ativação, erros) continuam aparecendo em texto; o que a Sexta-feira fala não vira legenda.
class SextaDisplay : public OledDisplay {
public:
    SextaDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel, int width,
                 int height, bool mirror_x, bool mirror_y, SoundBars::Style style,
                 SoundMeter& microphone, SoundMeter& speaker);

    void SetupUI() override;
    void SetChatMessage(const char* role, const char* content) override;
    void ClearChatMessages() override;

private:
    void Tick();
    void FeedSound(SoundMeter& meter);
    void SetCompact(bool on);
    void Draw();

    SoundBars bars_;
    SoundMeter& microphone_;
    SoundMeter& speaker_;
    lv_obj_t* canvas_ = nullptr;
    std::vector<uint16_t> pixels_;
    uint32_t last_tick_ = 0;
    uint32_t idle_since_ = 0;
    int ticks_without_sound_ = 0;
};

#endif  // SEXTA_DISPLAY_H
