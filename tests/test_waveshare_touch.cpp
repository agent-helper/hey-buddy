#include <cassert>
#include <initializer_list>
#include "../src/boards/waveshare_touch.h"

using Contact = WaveshareTouchPoint::Contact;
using Page = WaveshareTouchGesture::Page;
using Action = InputAction;

int main() {
    WaveshareTouchGesture gesture;
    const WaveshareTouchPoint up{Contact::Released, 0, 0};
    auto touch = [&](Page page, int x, int y) {
        assert(gesture.sample(page, {Contact::Down, x, y}).action == Action::None);
    };
    auto release = [&](Page page, Action action) {
        assert(gesture.sample(page, up).action == action);
    };

    touch(Page::Home, 68, 40);
    release(Page::Home, Action::None);
    touch(Page::Usage, 68, 40);
    release(Page::Usage, Action::None);
    touch(Page::Home, 240, 40);
    release(Page::Home, Action::None);
    touch(Page::Usage, 240, 40);
    release(Page::Usage, Action::None);
    touch(Page::Home, 68, 40);
    touch(Page::Home, 108, 40);
    touch(Page::Home, 68, 40);
    release(Page::Home, Action::None);

    touch(Page::Usage, 340, 220);
    touch(Page::Usage, 160, 230);
    release(Page::Usage, Action::NextScreen);
    touch(Page::Usage, 160, 230);
    touch(Page::Usage, 340, 220);
    release(Page::Usage, Action::PreviousScreen);

    touch(Page::Usage, 240, 454);
    touch(Page::Usage, 245, 310);
    release(Page::Usage, Action::ExitUsage);
    touch(Page::Usage, 240, 360);
    auto drag = gesture.sample(Page::Usage, {Contact::Down, 240, 220});
    assert(drag.action == Action::Scroll && drag.scroll == 140);
    release(Page::Usage, Action::None);
    touch(Page::Usage, 240, 450);
    touch(Page::Usage, 370, 350);
    release(Page::Usage, Action::None);

    touch(Page::Inactive, 68, 40);
    release(Page::Home, Action::None);
    touch(Page::Home, 68, 40);
    release(Page::Inactive, Action::None);
    touch(Page::Usage, 340, 220);
    assert(gesture.sample(Page::Usage, {Contact::Multiple, 0, 0}).action == Action::None);
    touch(Page::Usage, 160, 220);
    release(Page::Usage, Action::None);
    touch(Page::Home, 340, 220);
    touch(Page::Home, 160, 230);
    release(Page::Home, Action::NextScreen);
    touch(Page::Home, 160, 230);
    touch(Page::Home, 340, 220);
    release(Page::Home, Action::PreviousScreen);
    touch(Page::Approval, 340, 220);
    touch(Page::Approval, 160, 230);
    release(Page::Approval, Action::None);

    using namespace WaveshareLayout;
    touch(Page::Menu, 240, 40);
    release(Page::Menu, Action::None);
    touch(Page::Menu, BackButton.x + 10, BackButton.y + 10);
    release(Page::Menu, Action::Back);
    touch(Page::Menu, ConfirmButton.x + 10, ConfirmButton.y + 10);
    release(Page::Menu, Action::Confirm);
    touch(Page::Volume, ConfirmButton.x + 10, ConfirmButton.y + 10);
    release(Page::Volume, Action::Confirm);
    touch(Page::Volume, BackButton.x + 10, BackButton.y + 10);
    release(Page::Volume, Action::Back);
    touch(Page::About, ConfirmButton.x + 10, ConfirmButton.y + 10);
    release(Page::About, Action::None);
    touch(Page::About, BackButton.x + 10, BackButton.y + 10);
    release(Page::About, Action::Back);

    constexpr int x = SettingsContent.x + 12, y = SettingsContent.y;
    touch(Page::Bluetooth, x, y + 10);
    auto bluetooth = gesture.sample(Page::Bluetooth, up);
    assert(bluetooth.action == Action::SelectRow && bluetooth.row == 0);
    touch(Page::Bluetooth, x, y + SettingsRowHeight + 10);
    bluetooth = gesture.sample(Page::Bluetooth, up, 0, 1);
    assert(bluetooth.action == Action::Confirm && bluetooth.row == 1);
    touch(Page::Bluetooth, x, y + 2 * SettingsRowHeight + 10);
    bluetooth = gesture.sample(Page::Bluetooth, up);
    assert(bluetooth.action == Action::SelectRow && bluetooth.row == 2);
    touch(Page::Bluetooth, x, y + 2 * SettingsRowHeight + 10);
    bluetooth = gesture.sample(Page::Bluetooth, up, 0, 2);
    assert(bluetooth.action == Action::Confirm && bluetooth.row == 2);
    touch(Page::BluetoothReset, x, y + 2 * SettingsRowHeight + 10);
    release(Page::BluetoothReset, Action::None);
    touch(Page::Bluetooth, BackButton.x + 10, BackButton.y + 10);
    release(Page::Bluetooth, Action::Back);
    touch(Page::Menu, x, y + 2 * SettingsRowHeight + 10);
    auto row = gesture.sample(Page::Menu, up);
    assert(row.action == Action::SelectRow && row.row == 2);
    touch(Page::Menu, x, y + 2 * SettingsRowHeight + 10);
    row = gesture.sample(Page::Menu, up, 0, 2);
    assert(row.action == Action::Confirm && row.row == 2);
    touch(Page::Menu, x, y + 3 * SettingsRowHeight + 10);
    row = gesture.sample(Page::Menu, up, 0, 2);
    assert(row.action == Action::SelectRow && row.row == 3);
    touch(Page::Volume, x, y + 2 * SettingsRowHeight + 10);
    row = gesture.sample(Page::Volume, up);
    assert(row.action == Action::SelectRow && row.row == 1);
    touch(Page::Volume, x, y + 3 * SettingsRowHeight + 10);
    row = gesture.sample(Page::Volume, up, 0, 2);
    assert(row.action == Action::Confirm && row.row == 2); // Exit.
    touch(Page::Volume, x, y + 4 * SettingsRowHeight + 10);
    release(Page::Volume, Action::None);
    touch(Page::Volume, x, y + 10);
    release(Page::Volume, Action::None); // Read-only volume display.
    static_assert(settingsScrollLimit((MenuRowCount + 1) * SettingsRowHeight) == 0,
                  "the battery row must fit without scrolling");
    static_assert(settingsScrollLimit(SettingsContent.height + 30) == 30);
    touch(Page::Menu, x, y + 4 * SettingsRowHeight + 10);
    row = gesture.sample(Page::Menu, up);
    assert(row.action == Action::SelectRow && row.row == 4);
    touch(Page::Menu, x, y + MenuRowCount * SettingsRowHeight + 10);
    release(Page::Menu, Action::None); // Read-only battery.
    touch(Page::Menu, x, y + 120);
    drag = gesture.sample(Page::Menu, {Contact::Down, x, y + 60});
    assert(drag.action == Action::Scroll && drag.scroll == 60);
    drag = gesture.sample(Page::Menu, {Contact::Down, x, y + 80});
    assert(drag.action == Action::Scroll && drag.scroll == -20);
    release(Page::Menu, Action::None);
    touch(Page::Menu, ConfirmButton.x + 10, ConfirmButton.y + 10);
    touch(Page::Menu, ConfirmButton.x + 80, ConfirmButton.y + 10);
    release(Page::Menu, Action::None);
    touch(Page::Menu, ConfirmButton.x + 10, ConfirmButton.y + 10);
    gesture.cancel();
    release(Page::Menu, Action::None);

    touch(Page::Menu, 240, 456);
    touch(Page::Menu, 240, 340);
    release(Page::Menu, Action::ExitUsage);
    touch(Page::Volume, 240, 456);
    touch(Page::Volume, 240, 340);
    release(Page::Volume, Action::ExitUsage);
    touch(Page::Approval, ApproveButton.x + 10, ApproveButton.y + 10);
    release(Page::Approval, Action::Approve);
    touch(Page::Approval, DenyButton.x + 10, DenyButton.y + 10);
    release(Page::Approval, Action::Deny);
    for (Page page : {Page::Approval, Page::ExtendedApproval, Page::Question}) {
        touch(page, SkipButton.x + 5, SkipButton.y + 5);
        release(page, page == Page::ExtendedApproval ? Action::Skip : Action::None);
        touch(page, ApproveButton.x + 5, ApproveButton.y + 5);
        release(page, Action::Approve);
        touch(page, DenyButton.x + 5, DenyButton.y + 5);
        release(page, Action::Deny);
    }
    touch(Page::ExtendedApproval, SkipButton.x + 5, SkipButton.y + 5);
    release(Page::Question, Action::None);
    touch(Page::Question, 200, PetY + 90);
    drag = gesture.sample(Page::Question, {Contact::Down, 200, PetY + 10});
    assert(drag.action == Action::Scroll && drag.scroll == 80);
    release(Page::Question, Action::None);
    touch(Page::Home, DenyButton.x + 10, DenyButton.y + 10);
    release(Page::Approval, Action::None);
}
