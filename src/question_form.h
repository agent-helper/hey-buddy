#pragma once

#include <cstdint>

struct QuestionSpec {
    uint8_t optionCount;
    bool multi;
    bool other;
};

enum class QuestionRow { Option, Other, Back, Next, Review, ReviewQuestion, Submit, Skip, Invalid };
enum class QuestionAction { None, Handoff, Submit };

class QuestionForm {
public:
    static constexpr int MaxQuestions = 8;
    static constexpr int MaxOptions = 16;

    // An empty or unsupported form can always be handed back to the client.
    bool reset(const QuestionSpec *specs, int count) {
        *this = QuestionForm{};
        if (count < 0 || count > MaxQuestions || (count && !specs)) return false;
        for (int i = 0; i < count; ++i) {
            if (specs[i].optionCount > MaxOptions) return false;
            specs_[i] = specs[i];
        }
        count_ = count;
        return true;
    }

    int count() const { return count_; }
    int question() const { return question_; }
    int cursor() const { return cursor_; }
    bool reviewing() const { return reviewing_; }
    uint16_t selected(int question) const {
        return question >= 0 && question < count_ ? answers_[question] : 0;
    }

    int rowCount() const {
        if (!count_) return 1;
        if (reviewing_) return count_ + 2;
        const QuestionSpec &spec = specs_[question_];
        return spec.optionCount + spec.other + (question_ > 0 && !editing_) + 2;
    }

    QuestionRow row(int index) const {
        const int rows = rowCount();
        if (index < 0 || index >= rows) return QuestionRow::Invalid;
        if (index == rows - 1) return QuestionRow::Skip;
        if (reviewing_) return index < count_ ? QuestionRow::ReviewQuestion : QuestionRow::Submit;
        const QuestionSpec &spec = specs_[question_];
        if (index < spec.optionCount) return QuestionRow::Option;
        if (spec.other && index == spec.optionCount) return QuestionRow::Other;
        if (index < rows - 2) return QuestionRow::Back;
        return (editing_ || question_ + 1 == count_) ? QuestionRow::Review : QuestionRow::Next;
    }

    bool enabled(int index) const {
        switch (row(index)) {
            case QuestionRow::Next: return answers_[question_] != 0;
            case QuestionRow::Review:
            case QuestionRow::Submit:
                for (int i = 0; i < count_; ++i) {
                    if (!answers_[i]) return false;
                }
                return count_ > 0;
            case QuestionRow::Invalid: return false;
            default: return true;
        }
    }

    void move(int delta) {
        const int rows = rowCount();
        cursor_ = (cursor_ + delta % rows + rows) % rows;
    }

    QuestionAction activate(int index) {
        if (!enabled(index)) return QuestionAction::None;
        cursor_ = index;
        switch (row(index)) {
            case QuestionRow::Option: {
                const uint16_t bit = static_cast<uint16_t>(1u << index);
                if (specs_[question_].multi) answers_[question_] ^= bit;
                else answers_[question_] = bit;
                break;
            }
            case QuestionRow::Back:
                --question_;
                cursor_ = 0;
                break;
            case QuestionRow::Next:
                ++question_;
                cursor_ = 0;
                break;
            case QuestionRow::Review:
                reviewing_ = true;
                cursor_ = editing_ ? question_ : 0;
                editing_ = false;
                break;
            case QuestionRow::ReviewQuestion:
                reviewing_ = false;
                editing_ = true;
                question_ = index;
                cursor_ = 0;
                break;
            case QuestionRow::Submit: return QuestionAction::Submit;
            case QuestionRow::Other:
            case QuestionRow::Skip: return QuestionAction::Handoff;
            case QuestionRow::Invalid: break;
        }
        return QuestionAction::None;
    }

private:
    QuestionSpec specs_[MaxQuestions] = {};
    uint16_t answers_[MaxQuestions] = {};
    int count_ = 0;
    int question_ = 0;
    int cursor_ = 0;
    bool reviewing_ = false;
    bool editing_ = false;
};
