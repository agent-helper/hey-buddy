#pragma once

#include <cstdlib>
#include "../input_bindings.h"
#include "waveshare_layout.h"

struct WaveshareTouchPoint {
    enum class Contact { Released, Down, Multiple };
    Contact contact;
    int x;
    int y;
};

class WaveshareTouchGesture {
public:
    enum class Page { Inactive, Home, Usage, Approval, ExtendedApproval, Question, Menu, Bluetooth, BluetoothReset, Volume, About };

    struct Result {
        InputAction action = InputAction::None;
        int row = -1;
        int scroll = 0;
    };

    Result sample(Page page, const WaveshareTouchPoint& point, int settingsOffset = 0,
                  int touchSelectedRow = -1) {
        using Contact = WaveshareTouchPoint::Contact;
        if (point.contact == Contact::Released) {
            if (!tracking) return {};
            tracking = false;
            return rejected || page != startPage || scrolling ? Result{} : action(settingsOffset, touchSelectedRow);
        }

        if (!tracking) {
            tracking = true;
            rejected = page == Page::Inactive;
            moved = false;
            scrolling = false;
            startPage = page;
            startX = point.x;
            startY = point.y;
        }
        rejected = rejected || page != startPage || point.contact == Contact::Multiple;
        dx = point.x - startX;
        const int previousY = dy;
        dy = point.y - startY;
        moved = moved || std::abs(dx) > TapSlop || std::abs(dy) > TapSlop;
        if (!rejected && canScroll() &&
            (scrolling || (std::abs(dy) > TapSlop && vertical()))) {
            const int delta = scrolling ? previousY - dy : -dy;
            scrolling = true;
            return {InputAction::Scroll, -1, delta};
        }
        return {};
    }

    void cancel() {
        if (tracking) rejected = true;
    }

private:
    static constexpr int TapSlop = 18;
    static constexpr int SwipeDistance = 64;
    Page startPage = Page::Inactive;
    bool tracking = false;
    bool rejected = false;
    bool moved = false, scrolling = false;
    int startX = 0, startY = 0, dx = 0, dy = 0;

    bool tapped(const WaveshareLayout::TouchRect& rect) const {
        return !moved && rect.contains(startX, startY) && rect.contains(startX + dx, startY + dy);
    }

    bool vertical() const {
        return std::abs(dy) * 2 >= std::abs(dx) * 3;
    }

    bool isSettings() const {
        return startPage == Page::Menu || startPage == Page::Bluetooth || startPage == Page::BluetoothReset ||
               startPage == Page::Volume || startPage == Page::About;
    }

    bool canScroll() const {
        using namespace WaveshareLayout;
        if (isSettings()) return SettingsContent.contains(startX, startY);
        if (startPage == Page::Usage) return startY >= PetY && startY < BottomSwipeStart;
        if (startPage == Page::Question) return startY >= PetY && startY < ApproveButton.y;
        if (startPage == Page::Approval || startPage == Page::ExtendedApproval) return startY >= TextY && startY < ApproveButton.y;
        return startPage == Page::Home && startY >= TextY && startY < BottomSwipeStart;
    }

    Result action(int settingsOffset, int touchSelectedRow) const {
        using namespace WaveshareLayout;
        if (startPage == Page::Approval || startPage == Page::ExtendedApproval || startPage == Page::Question) {
            if (startPage == Page::ExtendedApproval && tapped(SkipButton)) return {InputAction::Skip};
            if (tapped(ApproveButton)) return {InputAction::Approve};
            if (tapped(DenyButton)) return {InputAction::Deny};
            return {};
        }
        if ((isSettings() || startPage == Page::Usage) && startY >= BottomSwipeStart &&
            dy <= -SwipeDistance && vertical()) return {InputAction::ExitUsage};
        if (isSettings()) {
            if (tapped(BackButton)) return {InputAction::Back};
            if (startPage == Page::About) return {};
            if (tapped(ConfirmButton)) return {InputAction::Confirm};
            if (tapped(SettingsContent)) {
                const bool volume = startPage == Page::Volume;
                const int rowCount = volume ? VolumeRowCount : startPage == Page::Menu ? MenuRowCount :
                    startPage == Page::BluetoothReset ? BluetoothResetRowCount : BluetoothRowCount;
                const int origin = SettingsContent.y - settingsOffset + (volume ? SettingsRowHeight : 0);
                const int first = startY - origin, last = startY + dy - origin;
                if (first < 0 || last < 0) return {};
                const int row = first / SettingsRowHeight;
                if (row == last / SettingsRowHeight && row < rowCount) {
                    return {row == touchSelectedRow ? InputAction::Confirm : InputAction::SelectRow, row};
                }
            }
            return {};
        }
        if (startPage != Page::Home && startPage != Page::Usage) return {};
        const int width = std::abs(dx);
        const int height = std::abs(dy);
        if (width >= SwipeDistance && width * 2 >= height * 3) {
            return {dx < 0 ? InputAction::NextScreen : InputAction::PreviousScreen};
        }
        return {};
    }
};
