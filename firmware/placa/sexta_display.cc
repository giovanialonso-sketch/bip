#include "sexta_display.h"

#include <algorithm>
#include <cstring>

#include "application.h"

namespace {
constexpr uint32_t kFrameMs = 50;
constexpr uint32_t kSleepAfterMs = 5 * 60 * 1000;
// Nesta tela o driver acende os pixels pretos e apaga os brancos.
constexpr uint16_t kOn = 0x0000;
constexpr uint16_t kOff = 0xFFFF;
}  // namespace

SextaDisplay::SextaDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel,
                           int width, int height, bool mirror_x, bool mirror_y,
                           SoundBars::Style style, SoundMeter& microphone, SoundMeter& speaker)
    : OledDisplay(panel_io, panel, width, height, mirror_x, mirror_y),
      bars_(style),
      microphone_(microphone),
      speaker_(speaker) {}

void SextaDisplay::SetupUI() {
    if (setup_ui_called_) {
        return;
    }
    OledDisplay::SetupUI();

    DisplayLockGuard lock(this);
    pixels_.assign(SoundBars::kWidth * SoundBars::kHeight, kOff);
    canvas_ = lv_canvas_create(lv_screen_active());
    lv_canvas_set_buffer(canvas_, pixels_.data(), SoundBars::kWidth, SoundBars::kHeight,
                         LV_COLOR_FORMAT_RGB565);
    lv_obj_align(canvas_, LV_ALIGN_BOTTOM_MID, 0, 0);
    if (low_battery_popup_ != nullptr) {
        lv_obj_move_foreground(low_battery_popup_);
    }
    last_tick_ = idle_since_ = lv_tick_get();
    lv_timer_create(
        [](lv_timer_t* timer) {
            static_cast<SextaDisplay*>(lv_timer_get_user_data(timer))->Tick();
        },
        kFrameMs, this);
}

void SextaDisplay::SetChatMessage(const char* role, const char* content) {
    if (role == nullptr || strcmp(role, "system") != 0) {
        return;
    }
    if (content == nullptr) {
        content = "";
    }
    OledDisplay::SetChatMessage(role, content);

    DisplayLockGuard lock(this);
    if (canvas_ == nullptr) {
        return;
    }
    if (content[0] == '\0') {
        lv_obj_remove_flag(canvas_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(canvas_, LV_OBJ_FLAG_HIDDEN);
    }
}

void SextaDisplay::ClearChatMessages() { SetChatMessage("system", ""); }

// Roda na tarefa do LVGL, que já está com a trava da tela.
void SextaDisplay::Tick() {
    const uint32_t now = lv_tick_get();
    const float dt = std::min<uint32_t>(now - last_tick_, 200) / 1000.0f;
    last_tick_ = now;

    const DeviceState state = Application::GetInstance().GetDeviceState();
    if (state != kDeviceStateIdle) {
        idle_since_ = now;
    }
    if (state == kDeviceStateListening) {
        bars_.SetMode(SoundBars::Mode::kListening);
        FeedSound(microphone_);
        speaker_.Skip();
    } else if (state == kDeviceStateSpeaking || state == kDeviceStateNotifying) {
        bars_.SetMode(SoundBars::Mode::kSpeaking);
        FeedSound(speaker_);
        microphone_.Skip();
    } else {
        const bool sleeping = state == kDeviceStateIdle && now - idle_since_ > kSleepAfterMs;
        bars_.SetMode(sleeping                    ? SoundBars::Mode::kSleep
                      : state == kDeviceStateIdle ? SoundBars::Mode::kIdle
                                                  : SoundBars::Mode::kThinking);
        microphone_.Skip();
        speaker_.Skip();
    }
    // Só durante a conversa e o descanso as barras ocupam a tela inteira. Nos outros estados, e
    // quando chega um aviso (timer, por exemplo), a faixa de cima volta a aparecer.
    const bool full = state == kDeviceStateIdle || state == kDeviceStateConnecting ||
                      state == kDeviceStateListening || state == kDeviceStateSpeaking ||
                      state == kDeviceStateNotifying;
    const bool notice = notification_label_ != nullptr &&
                        !lv_obj_has_flag(notification_label_, LV_OBJ_FLAG_HIDDEN);
    SetCompact(!full || notice);
    bars_.Step(dt);

    if (!lv_obj_has_flag(canvas_, LV_OBJ_FLAG_HIDDEN)) {
        Draw();
    }
}

void SextaDisplay::FeedSound(SoundMeter& meter) {
    float level = 0;
    bool any = false;
    while (meter.Pop(level)) {
        bars_.AddLevel(level);
        any = true;
    }
    // O som chega em pacotes de 60 ms, então um quadro vazio é normal; vários são silêncio.
    ticks_without_sound_ = any ? 0 : ticks_without_sound_ + 1;
    if (ticks_without_sound_ > 2) {
        bars_.AddLevel(0);
        bars_.AddLevel(0);
    }
}

// O canvas é opaco: para mostrar a faixa de avisos, ele passa a cobrir só a parte de baixo.
void SextaDisplay::SetCompact(bool on) {
    if (bars_.compact() == on) {
        return;
    }
    bars_.SetCompact(on);
    const int top = on ? SoundBars::kStatusHeight : 0;
    lv_canvas_set_buffer(canvas_, pixels_.data() + top * SoundBars::kWidth, SoundBars::kWidth,
                         SoundBars::kHeight - top, LV_COLOR_FORMAT_RGB565);
    lv_obj_align(canvas_, LV_ALIGN_BOTTOM_MID, 0, 0);
}

void SextaDisplay::Draw() {
    bool changed = false;
    for (int y = 0; y < SoundBars::kHeight; y++) {
        for (int x = 0; x < SoundBars::kWidth; x++) {
            uint16_t& pixel = pixels_[y * SoundBars::kWidth + x];
            const uint16_t color = bars_.Lit(x, y) ? kOn : kOff;
            changed |= pixel != color;
            pixel = color;
        }
    }
    if (changed) {
        lv_obj_invalidate(canvas_);
    }
}
