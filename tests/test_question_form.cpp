#include <cassert>
#include "../src/question_form.h"

static void testNavigationAndReview() {
    QuestionForm form;
    QuestionSpec specs[] = {{2, false, true}, {16, true, false}};
    assert(form.reset(specs, 2));
    assert(form.count() == 2);
    assert(form.rowCount() == 5);
    assert(form.row(2) == QuestionRow::Other);
    assert(form.activate(2) == QuestionAction::Handoff);
    assert(form.row(3) == QuestionRow::Next && !form.enabled(3));
    assert(form.activate(3) == QuestionAction::None && form.question() == 0);
    form.activate(0);
    form.activate(1);
    assert(form.selected(0) == 2);
    assert(form.enabled(3));
    form.activate(3);
    assert(form.question() == 1 && form.cursor() == 0);
    form.move(-1);
    assert(form.row(form.cursor()) == QuestionRow::Skip);
    assert(form.activate(form.cursor()) == QuestionAction::Handoff);
    form.move(1);
    assert(form.cursor() == 0);
    form.activate(0);
    form.activate(15);
    assert(form.selected(1) == 0x8001);
    form.activate(0);
    assert(form.selected(1) == 0x8000);
    assert(form.row(16) == QuestionRow::Back);
    form.activate(16);
    assert(form.question() == 0 && form.selected(0) == 2);
    form.activate(3);
    assert(form.selected(1) == 0x8000);
    assert(form.row(17) == QuestionRow::Review);
    assert(form.activate(17) == QuestionAction::None && form.reviewing());
    assert(form.rowCount() == 4 && form.cursor() == 0);
    assert(form.row(0) == QuestionRow::ReviewQuestion);
    assert(form.row(1) == QuestionRow::ReviewQuestion);
    assert(form.row(3) == QuestionRow::Skip);
    assert(form.activate(3) == QuestionAction::Handoff);
    form.activate(0);
    assert(!form.reviewing() && form.question() == 0);
    form.activate(0);
    assert(form.row(3) == QuestionRow::Review);
    form.activate(3);
    assert(form.reviewing() && form.selected(0) == 1 && form.selected(1) == 0x8000);
    form.activate(1);
    assert(!form.reviewing() && form.question() == 1);
    form.activate(15);
    assert(form.row(16) == QuestionRow::Review && !form.enabled(16));
    for (int i = 0; i < form.rowCount(); ++i) {
        assert(form.row(i) != QuestionRow::Back && form.row(i) != QuestionRow::Submit);
    }
    assert(form.activate(16) == QuestionAction::None);
    assert(!form.reviewing() && form.question() == 1 && form.selected(1) == 0);
    assert(form.activate(17) == QuestionAction::Handoff);
    form.activate(8);
    form.activate(16);
    assert(form.reviewing() && form.cursor() == 1);
    assert(form.selected(0) == 1 && form.selected(1) == 0x100);
    assert(form.row(2) == QuestionRow::Submit);
    assert(form.activate(2) == QuestionAction::Submit);
    assert(form.reset(specs, 2));
    assert(!form.reviewing() && form.cursor() == 0 && form.selected(1) == 0);
}

static void testClientOnlyAndBounds() {
    QuestionForm form;
    QuestionSpec large[8] = {};
    for (auto &spec : large) spec = {16, true, false};
    assert(form.reset(large, 8));
    assert(!form.reset(large, 9));
    large[7].optionCount = 17;
    assert(!form.reset(large, 8));
    assert(!form.reset(nullptr, 1));
    assert(form.reset(nullptr, 0));
    assert(form.count() == 0 && form.rowCount() == 1);
    form.move(10);
    assert(form.cursor() == 0 && form.row(0) == QuestionRow::Skip);
    assert(form.activate(0) == QuestionAction::Handoff);
    assert(form.row(-1) == QuestionRow::Invalid && !form.enabled(1));
    assert(form.activate(1) == QuestionAction::None);
}

int main() {
    testNavigationAndReview();
    testClientOnlyAndBounds();
}
