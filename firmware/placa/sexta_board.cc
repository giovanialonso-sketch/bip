// Placa da Sexta-feira: ESP32-S3 + INMP441 + MAX98357A + OLED SSD1306 128x64.
// Derivada de main/boards/bread-compact-wifi do Xiaozhi (licença MIT).

#include <driver/i2c_master.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_log.h>

#include <algorithm>

#include "application.h"
#include "assets/lang_config.h"
#include "sexta_display.h"
#include "sexta_timers.h"
#include "sound_bars.h"
#include "button.h"
#include "codecs/no_audio_codec.h"
#include "config.h"
#include "led/single_led.h"
#include "wifi_board.h"

#define TAG "Sexta"

// Som da placa, com um medidor em cada ponta para o visor acompanhar o áudio de verdade.
class MeteredCodec : public NoAudioCodecSimplex {
public:
    MeteredCodec(SoundMeter& microphone, SoundMeter& speaker)
        : NoAudioCodecSimplex(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
                              AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK,
                              AUDIO_I2S_SPK_GPIO_DOUT, AUDIO_I2S_MIC_GPIO_SCK,
                              AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN),
          microphone_(microphone),
          speaker_(speaker) {}

protected:
    int Read(int16_t* dest, int samples) override {
        const int count = NoAudioCodecSimplex::Read(dest, samples);
        microphone_.Push(dest, count, input_sample_rate());
        return count;
    }

    int Write(const int16_t* data, int samples) override {
        speaker_.Push(data, samples, output_sample_rate());
        return NoAudioCodecSimplex::Write(data, samples);
    }

private:
    SoundMeter& microphone_;
    SoundMeter& speaker_;
};

class SextaBoard : public WifiBoard {
private:
    Button boot_button_;
    Button volume_up_button_;
    Button volume_down_button_;
    Display* display_ = nullptr;
    SextaTimers timers_;
    SoundMeter microphone_meter_;
    SoundMeter speaker_meter_;

    void InitializeDisplay() {
        i2c_master_bus_config_t bus_config = {};
        bus_config.i2c_port = static_cast<i2c_port_t>(0);
        bus_config.sda_io_num = DISPLAY_SDA_PIN;
        bus_config.scl_io_num = DISPLAY_SCL_PIN;
        bus_config.clk_source = I2C_CLK_SRC_DEFAULT;
        bus_config.glitch_ignore_cnt = 7;
        bus_config.flags.enable_internal_pullup = 1;
        i2c_master_bus_handle_t bus = nullptr;
        ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus));

        esp_lcd_panel_io_i2c_config_t io_config = {};
        io_config.dev_addr = 0x3C;
        io_config.scl_speed_hz = 400 * 1000;
        io_config.control_phase_bytes = 1;
        io_config.dc_bit_offset = 6;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        esp_lcd_panel_io_handle_t panel_io = nullptr;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(bus, &io_config, &panel_io));

        esp_lcd_panel_ssd1306_config_t ssd1306_config = {};
        ssd1306_config.height = DISPLAY_HEIGHT;
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = GPIO_NUM_NC;
        panel_config.bits_per_pixel = 1;
        panel_config.vendor_config = &ssd1306_config;
        esp_lcd_panel_handle_t panel = nullptr;
        ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1306(panel_io, &panel_config, &panel));

        ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
        if (esp_lcd_panel_init(panel) != ESP_OK) {
            // Sem tela a Sexta-feira ainda ouve e fala, o que ajuda a achar erro de ligação.
            ESP_LOGE(TAG, "OLED nao respondeu; confira SDA=41, SCL=42, 3V3 e GND");
            display_ = new NoDisplay();
            return;
        }
        ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, false));
        ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
        display_ = new SextaDisplay(panel_io, panel, DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_MIRROR_X,
                                    DISPLAY_MIRROR_Y, DISPLAY_STYLE, microphone_meter_,
                                    speaker_meter_);
    }

    void ChangeVolume(int delta) {
        auto codec = GetAudioCodec();
        const int volume = std::clamp(codec->output_volume() + delta, 0, 100);
        codec->SetOutputVolume(volume);
        GetDisplay()->ShowNotification(Lang::Strings::VOLUME + std::to_string(volume));
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.Schedule([this, &app]() {
                if (!timers_.StopRinging()) {
                    app.ToggleChatState();
                }
            });
        });
        volume_up_button_.OnClick([this]() { ChangeVolume(10); });
        volume_down_button_.OnClick([this]() { ChangeVolume(-10); });
    }

public:
    SextaBoard()
        : boot_button_(BOOT_BUTTON_GPIO),
          volume_up_button_(VOLUME_UP_BUTTON_GPIO),
          volume_down_button_(VOLUME_DOWN_BUTTON_GPIO) {
        InitializeDisplay();
        InitializeButtons();
        timers_.RegisterTools();
    }

    Led* GetLed() override {
        static SingleLed led(BUILTIN_LED_GPIO);
        return &led;
    }

    AudioCodec* GetAudioCodec() override {
        static MeteredCodec codec(microphone_meter_, speaker_meter_);
        return &codec;
    }

    Display* GetDisplay() override { return display_; }
};

DECLARE_BOARD(SextaBoard);
