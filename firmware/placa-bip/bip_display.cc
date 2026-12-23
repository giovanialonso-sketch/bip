#include "bip_display.h"

#include <algorithm>
#include <cstring>

#include "application.h"

namespace {
constexpr uint32_t kFrameMs = 60;
constexpr uint32_t kSleepAfterMs = 5 * 60 * 1000;
// Nesta tela o driver acende os pixels pretos e apaga os brancos.
constexpr uint16_t kOn = 0x0000;
constexpr uint16_t kOff = 0xFFFF;
}  // namespace

void BipDisplay::SetupUI() {
    if (setup_ui_called_) {
        return;
    }
    OledDisplay::SetupUI();

    DisplayLockGuard lock(this);
    pixels_.assign(BipFace::kWidth * BipFace::kHeight, kOff);
    canvas_ = lv_canvas_create(lv_screen_active());
    lv_canvas_set_buffer(canvas_, pixels_.data(), BipFace::kWidth, BipFace::kHeight,
                         LV_COLOR_FORMAT_RGB565);
    lv_obj_align(canvas_, LV_ALIGN_BOTTOM_MID, 0, 0);
    if (low_battery_popup_ != nullptr) {
        lv_obj_move_foreground(low_battery_popup_);
    }
    last_tick_ = idle_since_ = lv_tick_get();
    lv_timer_create(
        [](lv_timer_t* timer) {
            static_cast<BipDisplay*>(lv_timer_get_user_data(timer))->Tick();
        },
        kFrameMs, this);
}

bool BipDisplay::SetEmotion(const char* emotion) {
    if (!BipFace::Knows(emotion)) {
        // Ícones do sistema (Wi-Fi, nuvem, engrenagem...) aparecem ao lado do texto do aviso.
        return OledDisplay::SetEmotion(emotion);
    }
    OledDisplay::SetEmotion(emotion);
    DisplayLockGuard lock(this);
    face_.SetEmotion(emotion);
    return true;
}

void BipDisplay::SetChatMessage(const char* role, const char* content) {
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

void BipDisplay::ClearChatMessages() { SetChatMessage("system", ""); }

// Roda na tarefa do LVGL, que já está com a trava da tela.
void BipDisplay::Tick() {
    const uint32_t now = lv_tick_get();
    const float dt = std::min<uint32_t>(now - last_tick_, 200) / 1000.0f;
    last_tick_ = now;

    const DeviceState state = Application::GetInstance().GetDeviceState();
    if (state != kDeviceStateIdle) {
        idle_since_ = now;
    } else if (now - idle_since_ > kSleepAfterMs) {
        face_.SetEmotion("sleepy");
    }
    face_.SetListening(state == kDeviceStateListening);
    face_.SetTalking(state == kDeviceStateSpeaking || state == kDeviceStateNotifying);
    // Só durante a conversa e o descanso os olhos ocupam a tela inteira. Nos outros estados, e
    // quando chega um aviso (timer, por exemplo), a faixa de cima volta a aparecer.
    const bool full = state == kDeviceStateIdle || state == kDeviceStateConnecting ||
                      state == kDeviceStateListening || state == kDeviceStateSpeaking ||
                      state == kDeviceStateNotifying;
    const bool notice = notification_label_ != nullptr &&
                        !lv_obj_has_flag(notification_label_, LV_OBJ_FLAG_HIDDEN);
    SetCompact(!full || notice);
    face_.Step(dt);

    if (!lv_obj_has_flag(canvas_, LV_OBJ_FLAG_HIDDEN)) {
        Draw();
    }
}

// O canvas é opaco: para mostrar a faixa de avisos, ele passa a cobrir só a parte de baixo.
void BipDisplay::SetCompact(bool on) {
    if (face_.compact() == on) {
        return;
    }
    face_.SetCompact(on);
    const int top = on ? BipFace::kStatusHeight : 0;
    lv_canvas_set_buffer(canvas_, pixels_.data() + top * BipFace::kWidth, BipFace::kWidth,
                         BipFace::kHeight - top, LV_COLOR_FORMAT_RGB565);
    lv_obj_align(canvas_, LV_ALIGN_BOTTOM_MID, 0, 0);
}

void BipDisplay::Draw() {
    bool changed = false;
    for (int y = 0; y < BipFace::kHeight; y++) {
        for (int x = 0; x < BipFace::kWidth; x++) {
            uint16_t& pixel = pixels_[y * BipFace::kWidth + x];
            const uint16_t color = face_.Lit(x, y) ? kOn : kOff;
            changed |= pixel != color;
            pixel = color;
        }
    }
    if (changed) {
        lv_obj_invalidate(canvas_);
    }
}
