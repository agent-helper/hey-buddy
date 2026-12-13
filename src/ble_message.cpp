#include "ble_message.h"

#include <cstring>

namespace BleMessage {
const char* field(cJSON* json, const char* key) {
    return cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, key));
}

static bool validQuestionText(const char* text) {
    if (!text || !*text || std::strlen(text) > 120) return false;
    for (const char* p = text; *p; ++p) {
        if (static_cast<unsigned char>(*p) < 32 || *p == 127) return false;
    }
    return true;
}

bool parseQuestionForm(cJSON* questions, QuestionForm& form) {
    if (!cJSON_IsArray(questions)) return false;
    const int count = cJSON_GetArraySize(questions);
    if (count > QuestionForm::MaxQuestions) return false;
    QuestionSpec specs[QuestionForm::MaxQuestions]{};
    for (int i = 0; i < count; ++i) {
        auto* item = cJSON_GetArrayItem(questions, i);
        auto* options = cJSON_GetObjectItemCaseSensitive(item, "options");
        auto* multi = cJSON_GetObjectItemCaseSensitive(item, "multi");
        auto* other = cJSON_GetObjectItemCaseSensitive(item, "other");
        const int size = cJSON_GetArraySize(options);
        if (!validQuestionText(field(item, "text")) || !cJSON_IsArray(options) ||
            size < 1 || size > QuestionForm::MaxOptions ||
            !cJSON_IsBool(multi) || !cJSON_IsBool(other)) return false;
        for (auto* option = options->child; option; option = option->next) {
            if (!validQuestionText(cJSON_GetStringValue(option))) return false;
        }
        specs[i] = {static_cast<uint8_t>(size), bool(cJSON_IsTrue(multi)), bool(cJSON_IsTrue(other))};
    }
    return form.reset(specs, count);
}

bool validId(const char* id) {
    if (!id || !*id || std::strlen(id) > 64) return false;
    for (; *id; ++id) {
        const char c = *id;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
    }
    return true;
}

}  // namespace BleMessage
