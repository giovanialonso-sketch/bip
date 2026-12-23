#include "sexta_timers.h"

#include <algorithm>

#include <cJSON.h>
#include <esp_err.h>

#include "application.h"
#include "assets/lang_config.h"
#include "board.h"
#include "display.h"
#include "mcp_server.h"

namespace {
constexpr size_t kMaxTimers = 10;
constexpr int kRings = 6;
constexpr int64_t kTickUs = 2 * 1000 * 1000;
}  // namespace

void SextaTimers::RegisterTools() {
    esp_timer_create_args_t args = {};
    args.callback = [](void* self) {
        Application::GetInstance().Schedule([self]() { static_cast<SextaTimers*>(self)->Tick(); });
    };
    args.arg = this;
    args.name = "sexta_timers";
    ESP_ERROR_CHECK(esp_timer_create(&args, &clock_));

    auto& mcp = McpServer::GetInstance();
    mcp.AddTool("self.timer.start",
                "Start a countdown on this device that rings when it ends. Use it for timers, "
                "alarms, reminders ('remind me in 20 minutes to...') and focus or pomodoro "
                "sessions (25 minutes unless the user says otherwise).\n"
                "Args:\n"
                "  `seconds`: total duration in seconds.\n"
                "  `label`: short text shown when it rings, in the user's language.",
                PropertyList({Property("seconds", kPropertyTypeInteger, 1, 86400),
                              Property("label", kPropertyTypeString, std::string("Timer"))}),
                [this](const PropertyList& properties) -> ToolResult {
                    int id = Add(properties["seconds"].value<int>(),
                                 properties["label"].value<std::string>());
                    if (id < 0) {
                        return std::unexpected("Too many timers. Cancel one first.");
                    }
                    return ReturnValue("Timer started, id " + std::to_string(id));
                });
    mcp.AddTool("self.timer.list", "List the running timers and the seconds left on each one.",
                PropertyList(),
                [this](const PropertyList&) -> ToolResult { return ReturnValue(List()); });
    mcp.AddTool("self.timer.cancel",
                "Cancel a running timer. Call `self.timer.list` first if the id is unknown.",
                PropertyList({Property("id", kPropertyTypeInteger)}),
                [this](const PropertyList& properties) -> ToolResult {
                    if (!Cancel(properties["id"].value<int>())) {
                        return std::unexpected("There is no timer with this id.");
                    }
                    return ReturnValue(true);
                });
}

int SextaTimers::Add(int seconds, const std::string& label) {
    if (timers_.size() >= kMaxTimers) {
        return -1;
    }
    timers_.push_back({next_id_, label, esp_timer_get_time() + seconds * 1000000LL});
    UpdateClock();
    return next_id_++;
}

std::string SextaTimers::List() const {
    cJSON* list = cJSON_CreateArray();
    for (const auto& timer : timers_) {
        cJSON* item = cJSON_CreateObject();
        cJSON_AddNumberToObject(item, "id", timer.id);
        cJSON_AddStringToObject(item, "label", timer.label.c_str());
        const int64_t left = (timer.due_us - esp_timer_get_time()) / 1000000;
        cJSON_AddNumberToObject(item, "seconds_left", std::max<int64_t>(left, 0));
        cJSON_AddItemToArray(list, item);
    }
    char* text = cJSON_PrintUnformatted(list);
    std::string result = text != nullptr ? text : "[]";
    cJSON_free(text);
    cJSON_Delete(list);
    return result;
}

bool SextaTimers::Cancel(int id) {
    const bool found = std::erase_if(timers_, [id](const Timer& t) { return t.id == id; }) > 0;
    UpdateClock();
    return found;
}

bool SextaTimers::StopRinging() {
    if (rings_left_ == 0) {
        return false;
    }
    rings_left_ = 0;
    UpdateClock();
    Application::GetInstance().DismissAlert();
    return true;
}

void SextaTimers::Tick() {
    const int64_t now = esp_timer_get_time();
    for (auto it = timers_.begin(); it != timers_.end();) {
        if (it->due_us <= now) {
            ringing_label_ = it->label;
            rings_left_ = kRings;
            it = timers_.erase(it);
        } else {
            ++it;
        }
    }

    if (rings_left_ > 0) {
        auto& app = Application::GetInstance();
        if (app.GetDeviceState() == kDeviceStateIdle) {
            app.Alert("Timer", ringing_label_.c_str(), "happy", Lang::Sounds::OGG_SUCCESS);
        } else {
            // No meio de uma conversa, só avisa no topo da tela para não atrapalhar.
            Board::GetInstance().GetDisplay()->ShowNotification(ringing_label_);
            app.PlaySound(Lang::Sounds::OGG_SUCCESS);
            rings_left_ = 1;
        }
        if (--rings_left_ == 0) {
            app.Schedule([&app]() { app.DismissAlert(); });
        }
    }
    UpdateClock();
}

void SextaTimers::UpdateClock() {
    const bool needed = !timers_.empty() || rings_left_ > 0;
    const bool active = esp_timer_is_active(clock_);
    if (needed && !active) {
        ESP_ERROR_CHECK(esp_timer_start_periodic(clock_, kTickUs));
    } else if (!needed && active) {
        esp_timer_stop(clock_);
    }
}
