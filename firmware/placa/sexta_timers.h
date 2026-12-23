#ifndef SEXTA_TIMERS_H
#define SEXTA_TIMERS_H

#include <esp_timer.h>

#include <cstdint>
#include <string>
#include <vector>

// Timers e lembretes por voz. Contam na própria placa, então tocam mesmo sem internet, mas se
// perdem se a placa for desligada. Tudo aqui roda na tarefa principal do aplicativo.
class SextaTimers {
public:
    void RegisterTools();
    bool StopRinging();  // true se havia um alarme tocando

private:
    struct Timer {
        int id;
        std::string label;
        int64_t due_us;
    };

    int Add(int seconds, const std::string& label);
    std::string List() const;
    bool Cancel(int id);
    void Tick();
    void UpdateClock();

    std::vector<Timer> timers_;
    int next_id_ = 1;
    int rings_left_ = 0;
    std::string ringing_label_;
    esp_timer_handle_t clock_ = nullptr;
};

#endif  // SEXTA_TIMERS_H
