// Passa as frases de audio.bin pelos mesmos modelos que a placa usa e mostra o que acordaria.
#include <cJSON.h>
#include <esp_mn_iface.h>
#include <esp_mn_models.h>
#include <esp_mn_speech_commands.h>
#include <esp_partition.h>
#include <esp_system.h>
#include <esp_wn_iface.h>
#include <esp_wn_models.h>
#include <model_path.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

extern const char words_json[] asm("_binary_palavras_json_start");

namespace {
struct Clip {
    char name[56];
    uint32_t offset;  // em bytes, a partir do começo da partição
    uint32_t samples;
};
}  // namespace

extern "C" void app_main() {
    srmodel_list_t* models = esp_srmodel_init("model");
    char* mn_name = esp_srmodel_filter(models, ESP_MN_PREFIX, ESP_MN_ENGLISH);
    char* wn_name = esp_srmodel_filter(models, ESP_WN_PREFIX, nullptr);
    printf("modelos: %s %s\n", mn_name, wn_name);

    cJSON* words = cJSON_Parse(words_json);
    esp_mn_iface_t* mn = esp_mn_handle_from_name(mn_name);
    model_iface_data_t* mn_data =
        mn->create(mn_name, cJSON_GetObjectItem(words, "duration")->valueint);
    mn->set_det_threshold(mn_data, cJSON_GetObjectItem(words, "threshold")->valuedouble);
    esp_mn_commands_clear();
    int id = 0;
    const cJSON* word = nullptr;
    cJSON_ArrayForEach(word, cJSON_GetObjectItem(words, "commands")) {
        const char* command = cJSON_GetObjectItem(word, "command")->valuestring;
        if (esp_mn_commands_phoneme_add(++id, command, command) != ESP_OK) {
            printf("FALHOU: comando %s\n", command);
        }
    }
    esp_mn_commands_update();
    mn->print_active_speech_commands(mn_data);

    const esp_wn_iface_t* wn = esp_wn_handle_from_name(wn_name);
    const int mn_chunk = mn->get_samp_chunksize(mn_data);

    const esp_partition_t* part =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "audio");
    uint32_t count = 0;
    ESP_ERROR_CHECK(esp_partition_read(part, 0, &count, sizeof(count)));
    printf("INICIO %lu frases, bloco %d\n", static_cast<unsigned long>(count), mn_chunk);

    std::vector<int16_t> samples;
    for (uint32_t i = 0; i < count; i++) {
        Clip clip;
        ESP_ERROR_CHECK(
            esp_partition_read(part, sizeof(count) + i * sizeof(clip), &clip, sizeof(clip)));
        samples.resize(clip.samples);
        ESP_ERROR_CHECK(esp_partition_read(part, clip.offset, samples.data(), clip.samples * 2));

        // Sexta-feira
        int hits = 0;
        float best = 0;
        std::string heard;
        const char* matched = "-";
        mn->clean(mn_data);
        for (size_t at = 0; at + mn_chunk <= samples.size(); at += mn_chunk) {
            const esp_mn_state_t state = mn->detect(mn_data, &samples[at]);
            if (state == ESP_MN_STATE_DETECTING) {
                continue;
            }
            esp_mn_results_t* result = mn->get_results(mn_data);
            heard += std::string("|") + result->raw_string;
            if (state == ESP_MN_STATE_DETECTED) {
                hits++;
                if (result->prob[0] > best) {
                    best = result->prob[0];
                    const cJSON* list = cJSON_GetObjectItem(words, "commands");
                    matched = cJSON_GetObjectItem(cJSON_GetArrayItem(list, result->command_id[0] - 1),
                                                  "command")->valuestring;
                }
            }
            mn->clean(mn_data);
        }

        // Jarvis
        int jarvis = 0;
        model_iface_data_t* wn_data = wn->create(wn_name, DET_MODE_90);
        const int wn_chunk = wn->get_samp_chunksize(wn_data);
        for (size_t at = 0; at + wn_chunk <= samples.size(); at += wn_chunk) {
            jarvis += wn->detect(wn_data, &samples[at]) == WAKENET_DETECTED;
        }
        wn->destroy(wn_data);

        printf("R;%s;sexta=%d;p=%.3f;%s;jarvis=%d;%s\n", clip.name, hits, best, matched, jarvis,
               heard.c_str());
    }
    printf("FIM\n");
    fflush(stdout);
    esp_restart();  // com -no-reboot, encerra o simulador
}
