#pragma once

#include <cJSON.h>
#include "question_form.h"

namespace BleMessage {
const char* field(cJSON* json, const char* key);
bool validId(const char* id);
bool parseQuestionForm(cJSON* questions, QuestionForm& form);
}  // namespace BleMessage
