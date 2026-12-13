#include "buddy_build_revision.h"
#include "boards/board.h"
#ifdef BUDDY_WAVESHARE_AMOLED_216
#include "boards/waveshare_layout.h"
#elif defined(BUDDY_FOLOTOY_AI_PASSPORT)
#include "boards/passport_layout.h"
#endif
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLESecurity.h>
#include <host/ble_store.h>
#include <host/ble_hs_id.h>
#include <host/ble_gap.h>
#include <esp_timer.h>
#include <cJSON.h>
#include <memory>
#include <atomic>
#include "text_receiver.h"
#include "ble_message.h"
#include "screen_idle.h"
#include "shake_gesture.h"
#include "input_bindings.h"
#include "buddy_controls.h"
#include "usage.h"
#include "agy_usage.h"
#ifndef BUDDY_FOLOTOY_AI_PASSPORT
#include "agent_logos.h"
#endif
#include "buddy_pairing.h"
#include "pet/buddy.h"
#include "device_services.h"
#include "device_model.h"

namespace {
constexpr char ServiceUuid[] = "a66cf7ab-0750-4f81-be98-a610a9449360";
constexpr char RxUuid[] = "a66cf7ab-0750-4f81-be98-a610a9449361";
constexpr char TxUuid[] = "a66cf7ab-0750-4f81-be98-a610a9449362";
std::atomic<bool> connected{false}, secure{false}, dirty{true}, rxOverflow{false};
std::atomic<uint32_t> connectionEpoch{0};
std::atomic<bool> resettingBluetooth{false}, pairingWindow{false}, connectionAllowed{false};
std::atomic<bool> changeIdentityAfterUnpair{false};
std::atomic<bool> bluetoothEnabled{true}, advertisingRequested{false};
bool unpairPending = false;
uint32_t unpairEpoch = 0, unpairStarted = 0;
constexpr uint32_t ResetHandshakeTimeoutMs = 5000;
String resetRequest;
uint32_t resetEpoch = 0, resetRequestedAt = 0;
BuddyPairing buddyPairing;
SemaphoreHandle_t pairingMutex;
uint32_t pairingSeconds = 0;
std::atomic<int32_t> passkey{-1};
BLECharacteristic* tx;
BLEServer* server;
QueueHandle_t messages;
SemaphoreHandle_t rxMutex;
BuddyFrameReceiver receiver;
struct Message { uint32_t epoch; char* text; };
bool negotiated = false;
bool extendedDecisions = false;
bool canApprove = true, canDeny = true;
bool questionActive = false;
QuestionForm questionForm;
using JsonOwner = std::unique_ptr<cJSON, decltype(&cJSON_Delete)>;
JsonOwner questionData(nullptr, cJSON_Delete);
String questionHeading();
String questionRowLabel();
uint32_t revision = 0;
uint32_t runningCount = 0;
String approvalId;
uint32_t approvalGeneration = 0;
String requestId;
uint32_t actionStarted = 0;
char deviceName[24];
String shownText = "";
PetState snapshotAnimation = PetState::Idle;
uint32_t heartStarted = 0;
bool showHeart = false;
std::atomic<bool> awaitingKey{false};
auto& display = Board::display();
M5Canvas statusCanvas(&display);
M5Canvas frameCanvas(&display);
#ifndef BUDDY_FOLOTOY_AI_PASSPORT
M5Canvas textCanvas(&display);
#endif
#ifdef BUDDY_WAVESHARE_AMOLED_216
constexpr int FrameX = WaveshareLayout::SideInset, FrameY = WaveshareLayout::StatusY;
constexpr int FrameWidth = WaveshareLayout::ContentWidth;
constexpr int FrameHeight = WaveshareLayout::Height - WaveshareLayout::BottomInset - FrameY;
constexpr int StatusBarHeight = WaveshareLayout::StatusHeight, StatusScale = 2;
constexpr int TextX = FrameX, TextTop = WaveshareLayout::TextY;
constexpr int TextCanvasWidth = FrameWidth, TextCanvasHeight = WaveshareLayout::TextHeight;
WaveshareTouchGesture touchGesture;
int menuScroll = 0, detailScroll = 0, aboutScrollMax = 0;
int usageScroll = 0, usageScrollMax = 0;
uint8_t usageScrollAgent = NoUsageAgent;
#elif defined(BUDDY_FOLOTOY_AI_PASSPORT)
constexpr int FrameX = PassportLayout::SideInset, FrameY = PassportLayout::StatusY;
constexpr int FrameWidth = PassportLayout::ContentWidth;
constexpr int ContentY = PassportLayout::PetY;
constexpr int FrameHeight = PassportLayout::Height - PassportLayout::BottomInset - ContentY;
constexpr int StatusBarHeight = PassportLayout::StatusHeight, StatusScale = 1;
constexpr int TextTop = PassportLayout::TextY - ContentY;
constexpr int TextCanvasHeight = PassportLayout::FooterY - PassportLayout::TextY;
constexpr const char* CancelHint = "B: Cancel";
#else
constexpr int FrameX = 0, FrameY = 0, FrameWidth = 135, FrameHeight = 240;
constexpr int StatusBarHeight = 20, StatusScale = 1;
constexpr int TextX = 8, TextTop = 108, TextCanvasWidth = 119, TextCanvasHeight = 112;
#endif
#ifndef BUDDY_FOLOTOY_AI_PASSPORT
constexpr const char* CancelHint = "B: Cancel";
#endif
constexpr uint8_t ScreenBrightness = 128;
ScreenIdle screenIdle;
bool revealAfterDraw = false;
ShakeGesture shakeGesture;
enum class View : uint8_t { Home, Usage, Menu, Bluetooth, Volume, About };
enum class MenuItem : uint8_t {
    Bluetooth, Volume, KeySound, NotifySound, About,
#ifndef BUDDY_WAVESHARE_AMOLED_216
    Back,
#endif
    Count
};
enum class VolumeItem : uint8_t {
    Increase, Decrease,
#ifndef BUDDY_WAVESHARE_AMOLED_216
    Back,
#endif
    Exit, Count
};
View view = View::Home;
enum class BluetoothItem : uint8_t {
    Toggle, ClearPairings, PairComputer,
#ifndef BUDDY_WAVESHARE_AMOLED_216
    Back,
#endif
    Count
};
constexpr int BluetoothResetItemCount = static_cast<int>(BluetoothItem::PairComputer);
MenuItem menuItem = MenuItem::Bluetooth;
BluetoothItem bluetoothItem = BluetoothItem::Toggle;
bool bluetoothResetConfirmation = false;
VolumeItem volumeItem = VolumeItem::Increase;
bool menuSaveFailed = false;
bool usageSubscribed = false;
VisibleUsageChecks visibleUsageChecks;
bool usageAvailable[UsageAgentCount]{};
constexpr uint8_t AgyAgent = 2;
constexpr const char* UsageNames[] = {"Codex", "Claude", "Antigravity"};
constexpr const char* UsageTitles[] = {"Codex usage", "Claude usage", "AGY quota left"};
inline int availableBefore(uint8_t end) {
    return std::count(usageAvailable, usageAvailable + end, true);
}
bool usageLoading = false;
bool pendingUsage[UsageAgentCount]{};
bool usageReceived = false;
struct UsagePage {
    String text;
    UsagePercentages percentages;
    int64_t fiveHourReset = 0;
    int64_t weekReset = 0;
    int64_t sampledAt = 0;
    int64_t receivedAtMs = 0;
};
UsagePage usagePages[UsageAgentCount];
AgyCountdowns agyCountdowns;
int fiveHourMinutes = -1;
int weekMinutes = -1;
uint8_t usageAgent = NoUsageAgent;
int transcriptOffset = 0;
int transcriptMaxOffset = 0;
uint32_t dizzyUntil = 0;
bool dizzy = false;
bool napping = false;

bool showUsage() {
    return view == View::Usage && passkey.load() < 0 && !pairingWindow;
}

bool questionVisible() {
    return questionActive && awaitingKey && view == View::Home && passkey.load() < 0 && !pairingWindow;
}

bool isSettingsView() {
    return view != View::Home && view != View::Usage;
}

// Frequencies and timing follow the Claude Desktop Buddy controls.
void playKeyCue(uint16_t frequency, uint8_t duration = 30) {
    if (servicesSoundEnabled(SoundKind::Key) && servicesVolume() > 0) {
        Board::playCue(frequency, duration);
    }
}

void playAudibleCue(const char* reason) {
    if (servicesVolume() == 0) return;
    const bool queued = Board::playCue();
    Serial.printf("[Audio] %s cue: %s\n", reason, queued ? "queued" : "failed to queue");
}

bool wakeScreen(uint32_t now) {
    if (!screenIdle.blanked()) {
        screenIdle.activity(now);
        return false;
    }
#if defined(BUDDY_WAVESHARE_AMOLED_216)
    display.setBrightness(0);
    display.wakeup();
#elif !defined(BUDDY_FOLOTOY_AI_PASSPORT)
    display.setBrightness(0);
    if (!Board::wakeDisplay()) return false;
#endif
    screenIdle.activity(now);
    revealAfterDraw = true;
    dirty = true;
    return true;
}

#ifdef BUDDY_WAVESHARE_AMOLED_216
WaveshareTouchGesture::Page touchPage() {
    using Page = WaveshareTouchGesture::Page;
    if (screenIdle.blanked() || passkey.load() >= 0 || pairingWindow) return Page::Inactive;
    switch (view) {
    case View::Home:
        if (!requestId.isEmpty()) return Page::Inactive;
        if (questionVisible()) return Page::Question;
        if (awaitingKey) return extendedDecisions ? Page::ExtendedApproval : Page::Approval;
        return Page::Home;
    case View::Usage: return Page::Usage;
    case View::Menu: return Page::Menu;
    case View::Bluetooth: return bluetoothResetConfirmation ? Page::BluetoothReset : Page::Bluetooth;
    case View::Volume: return Page::Volume;
    case View::About: return Page::About;
    }
    return Page::Inactive;
}
#endif

#ifndef BUDDY_FOLOTOY_AI_PASSPORT
void drawUsageHeader(M5Canvas& canvas) {
    constexpr const uint16_t* logos[] = {AgentLogos::Codex, AgentLogos::Claude, AgentLogos::Antigravity};
    canvas.setFont(&fonts::Font0);
    canvas.setTextSize(StatusScale);
    canvas.setTextColor(TFT_WHITE, TFT_BLACK);
    if (usageAgent == NoUsageAgent) {
        canvas.setCursor(8, 12);
        canvas.print("Usage");
        return;
    }
    constexpr int left = 7 * StatusScale, top = 5 * StatusScale;
    const auto* pixels = logos[usageAgent];
    for (int y = 0; y < AgentLogos::Size; ++y) {
        for (int x = 0; x < AgentLogos::Size; ++x) {
            canvas.fillRect(left + x * StatusScale, top + y * StatusScale, StatusScale, StatusScale,
                            pixels[y * AgentLogos::Size + x]);
        }
    }
    canvas.setFont(&fonts::efontCN_16);
    canvas.setCursor(left + (AgentLogos::Size + 4) * StatusScale, top + 4 * StatusScale);
    canvas.print(UsageNames[usageAgent]);
}
#endif

void drawStatusBar(M5Canvas* frame = nullptr) {
#ifndef BUDDY_FOLOTOY_AI_PASSPORT
    if (showUsage()) {
        if (frame) drawUsageHeader(*frame);
        return;
    }
#endif
    if (!statusCanvas.getBuffer()) return;
    auto& target = statusCanvas;
    constexpr int width = FrameWidth, height = StatusBarHeight, scale = StatusScale;
    target.fillRect(0, 0, width, height, TFT_BLACK);
    const bool usagePage = showUsage();
    target.setFont(&fonts::Font0);
    target.setTextSize(scale);
    target.setCursor(8 * scale, 6 * scale);
    target.setTextColor(TFT_WHITE, TFT_BLACK);
    target.print(usagePage ? usageAgent == NoUsageAgent ? "Usage" : UsageNames[usageAgent] :
        view == View::Menu ? "Menu" : view == View::Volume ? "Volume" : view == View::About ? "About" :
        view == View::Bluetooth ? (bluetoothResetConfirmation ? "Reset" : "Bluetooth") : "Buddy");
    constexpr int btX = width - 40 * scale, batteryX = width - 20 * scale;
    const uint16_t btColor = secure ? TFT_CYAN : connected ? TFT_ORANGE : TFT_DARKGREY;
    auto iconLine = [&](int origin, int x1, int y1, int x2, int y2, uint16_t color) {
        target.drawLine(origin + x1 * scale, y1 * scale,
                        origin + x2 * scale, y2 * scale, color);
    };
    iconLine(btX, 8, 4, 8, 16, btColor);
    iconLine(btX, 8, 4, 13, 7, btColor);
    iconLine(btX, 13, 7, 3, 13, btColor);
    iconLine(btX, 3, 7, 13, 13, btColor);
    iconLine(btX, 13, 13, 8, 16, btColor);
    const int level = servicesBattery();
    const uint16_t batteryColor = level < 0 ? TFT_DARKGREY :
                                  level < 20 ? TFT_RED : TFT_GREEN;
    target.drawRect(batteryX, 5 * scale, 14 * scale, 11 * scale, batteryColor);
    target.fillRect(batteryX + 14 * scale, 8 * scale, 2 * scale, 5 * scale, batteryColor);
    if (level > 0) {
        target.fillRect(batteryX + 2 * scale, 7 * scale, 10 * scale * level / 100,
                        7 * scale, batteryColor);
    }
    if (servicesCharging()) {
        iconLine(batteryX, 8, 6, 4, 11, TFT_WHITE);
        iconLine(batteryX, 4, 11, 10, 10, TFT_WHITE);
        iconLine(batteryX, 10, 10, 6, 15, TFT_WHITE);
    }
    if (frame) statusCanvas.pushSprite(frame, 0, 0);
    else statusCanvas.pushSprite(FrameX, FrameY);
}

#ifdef BUDDY_WAVESHARE_AMOLED_216
void drawScrollThumb(int top, int height, int offset, int limit);
#endif

constexpr uint16_t QuotaFillColor = 0x87D3;

void drawQuotaBar(int x, int y, int width, int height, int remaining, uint16_t color) {
    frameCanvas.fillRect(x, y, width, height, 0x2945);
    if (remaining > 0) {
        const int filled = std::max(1, width * remaining / 100);
        frameCanvas.fillRect(x, y, filled, height, color);
    }
}

#ifndef BUDDY_FOLOTOY_AI_PASSPORT

constexpr int QuotaBodyTop = 39 * StatusScale;
#ifdef BUDDY_WAVESHARE_AMOLED_216
constexpr int QuotaMessageY = WaveshareLayout::PageIndicatorY - FrameY - 22;
#else
constexpr int QuotaMessageY = FrameHeight - 17;
#endif
constexpr uint16_t QuotaColors[] = {0x75BF, 0xF48D, QuotaFillColor};

int drawQuotaWindow(int y, const char* label, int remaining, int minutes, bool single) {
    auto& canvas = frameCanvas;
    constexpr int inset = 8 * StatusScale, width = FrameWidth - 2 * inset;
    canvas.setTextWrap(false, false);
    canvas.setFont(&fonts::Font0);
    canvas.setTextSize(StatusScale);
    canvas.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    canvas.setCursor(inset, y);
    canvas.print(label);

    char value[6];
    snprintf(value, sizeof(value), "%d%%", remaining);
    canvas.setFont(single ? &fonts::FreeSansBold24pt7b : &fonts::FreeSansBold12pt7b);
    if (canvas.textWidth(value) > width) canvas.setFont(&fonts::FreeSansBold18pt7b);
    canvas.setTextColor(TFT_WHITE, TFT_BLACK);
    canvas.setCursor(inset, y + 14 * StatusScale);
    canvas.print(value);
    const int barY = y + 16 * StatusScale + canvas.fontHeight();
    const int barHeight = (single ? 10 : 7) * StatusScale;
    drawQuotaBar(inset, barY, width, barHeight, remaining, QuotaColors[usageAgent]);
    int bottom = barY + barHeight;
    canvas.setFont(&fonts::Font0);
    if (minutes >= 0) {
        char countdown[24];
        formatReset(countdown, sizeof(countdown), minutes);
        canvas.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        const int resetY = bottom + 5 * StatusScale;
        canvas.setCursor(inset, resetY);
        canvas.printf("Reset %s", countdown);
        bottom = resetY + canvas.fontHeight();
    }
    return bottom;
}

void drawPlanQuota(const UsagePercentages& usage) {
    const bool single = usage.fiveHour < 0 || usage.week < 0;
    constexpr int sectionGap = 10 * StatusScale;
    int y = QuotaBodyTop;
    if (usage.fiveHour >= 0) {
        y = drawQuotaWindow(y, "5h left", 100 - std::min(100, usage.fiveHour), fiveHourMinutes, single) + sectionGap;
    }
    if (usage.week >= 0) {
        y = drawQuotaWindow(y, "7d left", 100 - std::min(100, usage.week), weekMinutes, single) + sectionGap;
    }
    if (usage.refreshFailed) {
        frameCanvas.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        frameCanvas.setCursor(8 * StatusScale, y);
        frameCanvas.print("Refresh failed");
    }
}
#endif

bool drawAgyChart(int top, int height) {
    const auto chart = readAgyChart(usagePages[AgyAgent].text.c_str());
    if (!chart.count) return false;
    auto& canvas = frameCanvas;
    constexpr int scale = StatusScale, inset = 4 * scale;
    constexpr int labelHeight = 10 * scale, barHeight = 5 * scale;
    constexpr int rowHeight = labelHeight + barHeight + 4 * scale;
    constexpr int groupHeight = 18 * scale;
    const int width = FrameWidth - 2 * inset;
#if defined(BUDDY_WAVESHARE_AMOLED_216) || defined(BUDDY_FOLOTOY_AI_PASSPORT)
    const int content = labelHeight + chart.groups * groupHeight + chart.count * rowHeight +
                        (chart.truncated || chart.failed ? labelHeight : 0);
#endif
#ifndef BUDDY_FOLOTOY_AI_PASSPORT
    if (chart.count == 1) {
#ifdef BUDDY_WAVESHARE_AMOLED_216
        usageScroll = usageScrollMax = 0;
#endif
        const auto& window = chart.windows[0];
        canvas.setFont(&fonts::efontCN_16);
        canvas.setTextSize(scale);
        canvas.setTextColor(TFT_WHITE, TFT_BLACK);
        canvas.setCursor(8 * scale, top);
        canvas.printf("%.*s", static_cast<int>(window.group.size()), window.group.data());
        drawQuotaWindow(top + 26 * scale, window.period.empty() ? "Quota left" :
                       window.period == "5h" ? "5h left" : "7d left", window.remaining, agyCountdowns.minutes[0], true);
        if (chart.failed || chart.truncated) {
            canvas.setCursor(8, QuotaMessageY);
            canvas.print(chart.failed ? "Refresh failed" : "...");
        }
        return true;
    }
    int y = top;
#else
    int y = top + std::max(0, (height - content) / 2);
#endif
#ifdef BUDDY_WAVESHARE_AMOLED_216
    usageScrollMax = std::max(0, content - height);
    usageScroll = std::min(usageScroll, usageScrollMax);
    y -= usageScroll;
#endif
    canvas.setClipRect(0, top, FrameWidth, height);
    canvas.setTextWrap(false, false);
    canvas.setFont(&fonts::Font0);
    canvas.setTextSize(scale);
    canvas.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    canvas.setCursor(inset, y);
    canvas.print("Remaining quota");
    y += labelHeight;
    std::string_view previous;
    for (int i = 0; i < chart.count; ++i) {
        const auto& window = chart.windows[i];
        if (window.group.data() != previous.data()) {
            previous = window.group;
            canvas.setFont(&fonts::efontCN_16);
            canvas.setTextSize(scale);
            canvas.setTextColor(TFT_WHITE, TFT_BLACK);
            canvas.setCursor(inset, y);
            canvas.printf("%.*s", static_cast<int>(previous.size()), previous.data());
            canvas.setFont(&fonts::Font0);
            y += groupHeight;
        }
        canvas.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        canvas.setCursor(inset, y);
        const char* label = window.period.empty() ? "Quota" : window.period == "5h" ? "5h" : "7d";
        canvas.print(label);
        char value[6];
        snprintf(value, sizeof(value), "%d%%", window.remaining);
        if (agyCountdowns.minutes[i] >= 0) {
            char countdown[24];
            formatReset(countdown, sizeof(countdown), agyCountdowns.minutes[i]);
            const int space = width - canvas.textWidth(label) - canvas.textWidth(value);
            canvas.print(canvas.textWidth(" Reset  ") + canvas.textWidth(countdown) <= space ? " Reset " : " ");
            canvas.print(countdown);
        }
        canvas.setTextColor(TFT_WHITE, TFT_BLACK);
        canvas.setCursor(inset + width - canvas.textWidth(value), y);
        canvas.print(value);
        drawQuotaBar(inset, y + labelHeight, width, barHeight, window.remaining, QuotaFillColor);
        y += rowHeight;
    }
    if (chart.truncated || chart.failed) {
        canvas.setCursor(inset, y);
        canvas.print(chart.failed ? "Refresh failed" : "...");
    }
    canvas.clearClipRect();
#ifdef BUDDY_WAVESHARE_AMOLED_216
    drawScrollThumb(top, height, usageScroll, usageScrollMax);
#endif
    return true;
}

#if defined(BUDDY_WAVESHARE_AMOLED_216) || defined(BUDDY_FOLOTOY_AI_PASSPORT)
void drawUsage() {
    auto& canvas = frameCanvas;
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
    using namespace PassportLayout;
    constexpr int left = 0, centerY = UsageCenterY - ContentY;
    constexpr int outerRadius = UsageOuterRadius, innerRadius = UsageInnerRadius;
    constexpr int labelY = centerY - 29, percentY = centerY - 10, percentScale = 5;
    constexpr int resetY = UsageResetY - ContentY, resetStep = 12, detailScale = 1;
    constexpr int dotsY = UsageDotsY - ContentY, dotRadius = 3;
    constexpr int fallbackY = 122 - ContentY, fallbackClipY = 88 - ContentY, fallbackHeight = 160;
    canvas.setTextWrap(false, false);
#else
    using namespace WaveshareLayout;
    constexpr int top = PetY - StatusY;
    constexpr int left = 0, centerY = top + 158;
    constexpr int detailScale = StatusScale;
    constexpr int fallbackY = top + 12, fallbackClipY = fallbackY;
    constexpr int fallbackHeight = PageIndicatorY - 10 - StatusY - fallbackClipY;
    if (usageScrollAgent != usageAgent || usageAgent == NoUsageAgent ||
        usagePages[usageAgent].percentages.hasPercentages()) {
        usageScrollAgent = usageAgent;
        usageScroll = usageScrollMax = 0;
    }
#endif
    constexpr int centerX = left + ContentWidth / 2;
    if (usageAgent == NoUsageAgent) {
        const char* label = usageLoading ? "Reading usage..." : "Agent usage unavailable";
        canvas.setFont(&fonts::Font0);
        canvas.setTextSize(detailScale);
        canvas.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        canvas.setCursor(centerX - canvas.textWidth(label) / 2, centerY);
        canvas.print(label);
        return;
    }
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
    constexpr uint16_t accents[] = {0x75BF, 0xF48D, 0x87D3};
    const uint16_t accent = accents[usageAgent];
#endif
    const auto& page = usagePages[usageAgent];
    const auto& usage = page.percentages;

#ifdef BUDDY_FOLOTOY_AI_PASSPORT
    auto centerText = [&](const char* label, int y, int scale, uint16_t color,
                          const lgfx::IFont& font = fonts::Font0) {
        canvas.setFont(&font);
        canvas.setTextSize(scale);
        canvas.setTextColor(color, TFT_BLACK);
        canvas.setCursor(centerX - canvas.textWidth(label) / 2, y);
        canvas.print(label);
    };
    const auto& percentFont = fonts::Font0;
    const int chartHeight = dotsY - 8;
    const bool chartDrawn = usageAgent == AgyAgent && drawAgyChart(0, chartHeight);
#else
    constexpr int chartTop = QuotaBodyTop;
    const bool chartDrawn = usageAgent == AgyAgent &&
                            drawAgyChart(chartTop, fallbackClipY + fallbackHeight - chartTop);
#endif
    if (usage.hasPercentages()) {
#ifdef BUDDY_WAVESHARE_AMOLED_216
        drawPlanQuota(usage);
#else
        const bool weekly = usage.week >= 0;
        const int remaining = 100 - std::min(weekly ? usage.week : usage.fiveHour, 100);
        constexpr float start = 135, sweep = 270;
        canvas.fillArc(centerX, centerY, outerRadius, innerRadius, start, start + sweep, 0x2104);
        if (remaining > 0) {
            canvas.fillArc(centerX, centerY, outerRadius, innerRadius,
                           start, start + sweep * remaining / 100, accent);
        }
        centerText(weekly ? "7-day quota left" : "5h quota left", labelY, detailScale, accent);
        char percent[16];
        snprintf(percent, sizeof(percent), "%d%%", remaining);
        centerText(percent, percentY, percentScale, TFT_WHITE, percentFont);

        int y = resetY;
        auto drawReset = [&](const char* label, int minutes) {
            char countdown[24], line[48];
            formatReset(countdown, sizeof(countdown), minutes);
            snprintf(line, sizeof(line), "%s reset  %s", label, countdown);
            centerText(line, y, detailScale, TFT_LIGHTGREY);
            y += resetStep;
        };
        if (usage.fiveHour >= 0) drawReset("5h", fiveHourMinutes);
        if (weekly) drawReset("7-day", weekMinutes);
#endif
    } else if (!chartDrawn) {
        const char* text = page.text.c_str();
        const char* title = UsageTitles[usageAgent];
        if (strncmp(text, title, strlen(title)) == 0 && text[strlen(title)] == '\n') text += strlen(title) + 1;
        canvas.setFont(&fonts::efontCN_16);
        canvas.setTextSize(1);
        canvas.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        canvas.setTextWrap(true, false);
        canvas.setClipRect(left, fallbackClipY, ContentWidth, fallbackHeight);
#ifdef BUDDY_WAVESHARE_AMOLED_216
        canvas.setCursor(left, fallbackY - usageScroll);
#else
        canvas.setCursor(left, fallbackY);
#endif
        canvas.print(text);
        canvas.clearClipRect();
#ifdef BUDDY_WAVESHARE_AMOLED_216
        usageScrollMax = std::max<int>(0, canvas.getCursorY() + usageScroll - fallbackY +
                                     canvas.fontHeight() - fallbackHeight);
        drawScrollThumb(fallbackClipY, fallbackHeight, usageScroll, usageScrollMax);
#endif
        canvas.setFont(&fonts::Font0);
    }

#ifdef BUDDY_FOLOTOY_AI_PASSPORT
    const int count = availableBefore(UsageAgentCount);
    if (count > 1) for (uint8_t agent = 0; agent < UsageAgentCount; ++agent) {
        if (!usageAvailable[agent]) continue;
        const int x = centerX + (2 * availableBefore(agent) - count + 1) * 12;
        canvas.fillCircle(x, dotsY, dotRadius, agent == usageAgent ? accent : TFT_DARKGREY);
    }
    if (usage.hasPercentages() && usage.refreshFailed) {
        centerText("Refresh failed", 57 - ContentY, 1, TFT_LIGHTGREY);
    }
    centerText(count > 1 ? "A: Next  B: Agent" : "A: Next",
               UsageHintY - ContentY, 1, TFT_LIGHTGREY);
#endif
}
#endif

void drawTextContent(lgfx::LGFXBase& target) {
    target.setTextColor(TFT_WHITE, TFT_BLACK);
    const int32_t code = passkey.load();
    const bool switchingComputer = pairingWindow.load();
    if (code >= 0) {
        target.printf("Pairing code:\n%06ld", static_cast<long>(code));
    } else if (switchingComputer) {
        target.print("Pair new computer\nScan in Meerkat");
    } else if (showUsage() && usageAgent == NoUsageAgent) {
        target.print(usageLoading ? "Reading usage..." : "Agent usage unavailable");
#if !defined(BUDDY_WAVESHARE_AMOLED_216) && !defined(BUDDY_FOLOTOY_AI_PASSPORT)
    } else if (showUsage() && usagePages[usageAgent].percentages.hasPercentages()) {
        const auto& usage = usagePages[usageAgent].percentages;
        target.println(UsageTitles[usageAgent]);
        auto printWindow = [&](const char* label, int used, int minutes) {
            target.printf("%s: %d%% used\n", label, used);
            if (minutes >= 0) {
                char countdown[24];
                formatReset(countdown, sizeof(countdown), minutes);
                target.printf("Reset %s\n", countdown);
            }
        };
        if (usage.fiveHour >= 0) printWindow("5h", usage.fiveHour, fiveHourMinutes);
        if (usage.week >= 0) printWindow("7d", usage.week, weekMinutes);
        if (usage.refreshFailed) target.print("Refresh failed");
#endif
    } else if (showUsage()) {
        const char* text = usagePages[usageAgent].text.c_str();
        if (usageAgent == AgyAgent && strncmp(text, "AGY quota left\n", 15) == 0) text += 15;
        target.print(text);
    } else if (view == View::Home) {
        const int top = target.getCursorY();
#ifdef BUDDY_WAVESHARE_AMOLED_216
        const int offset = transcriptOffset;
        const int visibleHeight = awaitingKey ? WaveshareLayout::ApproveButton.y - TextTop - 8 : TextCanvasHeight;
#else
        const int offset = requestId.isEmpty() ? transcriptOffset : 0;
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
        const int visibleHeight = TextCanvasHeight - (awaitingKey && extendedDecisions ? 8 : 0);
#else
        constexpr int visibleHeight = TextCanvasHeight;
#endif
#endif
        target.setCursor(0, top - offset);
        target.print(shownText);
        transcriptMaxOffset = std::max<int>(0, target.getCursorY() + offset - top +
                                       target.fontHeight() - visibleHeight);
    }
    if (switchingComputer) {
        target.printf("\n%lu s left\n%s", static_cast<unsigned long>(pairingSeconds), CancelHint);
    }
}

#ifdef BUDDY_FOLOTOY_AI_PASSPORT
void drawText(M5Canvas* frame) {
    const int footerSpace = awaitingKey && extendedDecisions ? 8 : 0;
    frame->setClipRect(0, TextTop, FrameWidth, TextCanvasHeight - footerSpace);
    frame->setFont(&fonts::efontCN_16);
    frame->setTextSize(1);
    frame->setTextWrap(true, false);
    frame->setCursor(0, TextTop);
    drawTextContent(*frame);
    frame->clearClipRect();
}
#else
void drawText(M5Canvas* frame = nullptr) {
    if (!textCanvas.getBuffer()) return;
#ifdef BUDDY_WAVESHARE_AMOLED_216
    const bool homeDescription = passkey.load() < 0 && !pairingWindow && !awaitingKey && requestId.isEmpty();
    textCanvas.setFont(homeDescription ? &fonts::efontCN_16 : &fonts::efontCN_24);
#endif
    textCanvas.fillScreen(TFT_BLACK);
    textCanvas.setCursor(0, 0);
    drawTextContent(textCanvas);
    if (frame) textCanvas.pushSprite(frame, TextX - FrameX, TextTop - FrameY);
    else textCanvas.pushSprite(TextX, TextTop);
}
#endif

PetState currentPetState() {
    if (awaitingKey) return PetState::Attention;
    if (napping) return PetState::Sleep;
    if (dizzy) return PetState::Dizzy;
    if (showHeart) return PetState::Heart;
    if (!secure) return PetState::Sleep;
    return snapshotAnimation == PetState::Attention ? PetState::Idle : snapshotAnimation;
}

const char* bluetoothRowLabel(BluetoothItem item) {
    if (item == BluetoothItem::Toggle) return bluetoothResetConfirmation ? "Cancel" : "Bluetooth";
    if (item == BluetoothItem::ClearPairings) {
        return bluetoothResetConfirmation ? "Clear & restart" : "Clear pairings";
    }
    if (item == BluetoothItem::PairComputer) return "Pair new computer";
    return "Back";
}

bool bluetoothResetAvailable() {
    return connected && secure && negotiated && !unpairPending;
}

#ifndef BUDDY_WAVESHARE_AMOLED_216
void drawApprovalHint(lgfx::LGFXBase& target, int x, int y, const char* hint) {
    target.setFont(&fonts::Font0);
    target.setTextSize(StatusScale);
    target.setCursor(x, y);
    target.setTextColor(TFT_GREEN, TFT_BLACK);
    target.print(hint);
}

void drawApprovalKeys() {
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
    constexpr int x = 0;
    const int y = PassportLayout::FooterY - ContentY - (extendedDecisions ? 8 : 0);
    constexpr const char *approve = "Up: approve", *deny = "Down: deny", *skip = "Hold Down: skip";
#else
    constexpr int x = 8, y = FrameHeight - 16;
    constexpr const char *approve = "A: approve", *deny = "B: deny", *skip = "Hold B: skip";
#endif
    drawApprovalHint(frameCanvas, x, y, canApprove ? approve : "");
    if (canDeny) {
        if (canApprove) frameCanvas.print("  ");
        frameCanvas.print(deny);
    }
    if (extendedDecisions) drawApprovalHint(frameCanvas, x, y + 8, skip);
}
#endif

#ifdef BUDDY_WAVESHARE_AMOLED_216
void drawPageIndicator() {
    const int count = 1 + std::max(1, availableBefore(UsageAgentCount));
    const int active = view == View::Home ? 0 : usageAgent == NoUsageAgent ? 1 : 1 + availableBefore(usageAgent);
    constexpr int spacing = 20, y = WaveshareLayout::PageIndicatorY - FrameY;
    const int firstX = (FrameWidth - (count - 1) * spacing) / 2;
    for (int dot = 0; dot < count; ++dot) {
        frameCanvas.fillCircle(firstX + dot * spacing, y, 4, dot == active ? TFT_WHITE : TFT_DARKGREY);
    }
}

void drawTouchButton(const WaveshareLayout::TouchRect& rect, const char* label, uint16_t color,
                     const lgfx::IFont& font = fonts::FreeSansBold12pt7b) {
    auto& canvas = frameCanvas;
    const int x = rect.x - FrameX, y = rect.y - FrameY;
    canvas.fillRoundRect(x, y, rect.width, rect.height, 12, color);
    canvas.setFont(&font);
    canvas.setTextSize(1);
    canvas.setTextColor(TFT_WHITE, color);
    canvas.setCursor(x + (rect.width - canvas.textWidth(label)) / 2,
                     y + (rect.height - canvas.fontHeight()) / 2);
    canvas.print(label);
}

void drawScrollThumb(int top, int height, int offset, int limit) {
    if (limit <= 0) return;
    const int thumb = std::max(20, height * height / (height + limit));
    const int y = top + (height - thumb) * offset / limit;
    frameCanvas.fillRoundRect(FrameWidth - 5, y, 4, thumb, 2, TFT_LIGHTGREY);
}

void drawExitHandle() {
    constexpr int y = WaveshareLayout::BottomSwipeStart + 10 - FrameY;
    frameCanvas.fillRoundRect(FrameWidth / 2 - 30, y, 60, 5, 2, TFT_DARKGREY);
}

int settingsScrollMax() {
    using namespace WaveshareLayout;
    if (view == View::About) return aboutScrollMax;
    const int rows = view == View::Menu ? MenuRowCount + 1 : view == View::Volume ? VolumeRowCount + 1 :
                     bluetoothResetConfirmation ? BluetoothResetRowCount : BluetoothRowCount;
    return settingsScrollLimit(rows * SettingsRowHeight);
}

int& settingsScroll() {
    return view == View::Menu ? menuScroll : detailScroll;
}

void drawTouchSettings() {
    using namespace WaveshareLayout;
    static_assert(static_cast<int>(MenuItem::Count) == MenuRowCount);
    static_assert(static_cast<int>(VolumeItem::Count) == VolumeRowCount);
    static_assert(static_cast<int>(BluetoothItem::Count) == BluetoothRowCount);
    static_assert(BluetoothResetItemCount == BluetoothResetRowCount);
    auto& canvas = frameCanvas;
    drawTouchButton(BackButton, "Back", 0x2126, fonts::FreeSansBold9pt7b);
    if (view != View::About) drawTouchButton(ConfirmButton, "Confirm", 0x1371, fonts::FreeSansBold9pt7b);
    const char* title = view == View::Menu ? "Menu" : view == View::Volume ? "Volume" :
                        view == View::Bluetooth ? (bluetoothResetConfirmation ? "Reset" : "Bluetooth") : "About";
    canvas.setFont(&fonts::FreeSans12pt7b);
    canvas.setTextColor(TFT_WHITE, TFT_BLACK);
    canvas.setCursor((FrameWidth - canvas.textWidth(title)) / 2,
                     (SettingsTitleHeight - canvas.fontHeight()) / 2);
    canvas.print(title);

    const int top = SettingsContent.y - FrameY;
    const int offset = settingsScroll();
    canvas.setClipRect(0, top, FrameWidth, SettingsContent.height);
    canvas.setTextWrap(false, false);
    auto drawRow = [&](int row, const char* label, const char* value = "", bool selected = false) {
        const int y = top + row * SettingsRowHeight - offset;
        const uint16_t background = selected ? 0x2230 : TFT_BLACK;
        if (selected) canvas.fillRoundRect(0, y + 2, FrameWidth - 10, SettingsRowHeight - 4, 10, background);
        canvas.drawFastHLine(12, y + SettingsRowHeight - 1, FrameWidth - 24, 0x2104);
        canvas.setTextColor(TFT_WHITE, background);
        const int textY = y + (SettingsRowHeight - canvas.fontHeight()) / 2;
        canvas.setCursor(12, textY);
        canvas.print(label);
        constexpr int right = FrameWidth - 16;
        canvas.setTextColor(TFT_LIGHTGREY, background);
        canvas.setCursor(right - canvas.textWidth(value), textY);
        canvas.print(value);
    };
    char volume[6], battery[12];
    snprintf(volume, sizeof(volume), "%d%%", servicesVolume());
    const int level = servicesBattery();
    if (level >= 0) snprintf(battery, sizeof(battery), "%d%%", level);
    else snprintf(battery, sizeof(battery), "--");
    if (view == View::Menu) {
        drawRow(0, "Bluetooth", "", menuItem == MenuItem::Bluetooth);
        drawRow(1, "Volume", volume, menuItem == MenuItem::Volume);
        drawRow(2, "Key sound", servicesSoundEnabled(SoundKind::Key) ? "On" : "Off",
                menuItem == MenuItem::KeySound);
        drawRow(3, "Notify sound", servicesSoundEnabled(SoundKind::Notification) ? "On" : "Off",
                menuItem == MenuItem::NotifySound);
        drawRow(4, "About", "", menuItem == MenuItem::About);
        drawRow(MenuRowCount, "Battery", battery);
    } else if (view == View::Volume) {
        drawRow(0, "Volume", volume);
        drawRow(1, "Volume +", "", volumeItem == VolumeItem::Increase);
        drawRow(2, "Volume -", "", volumeItem == VolumeItem::Decrease);
        drawRow(3, "Exit", "", volumeItem == VolumeItem::Exit);
    } else if (view == View::Bluetooth) {
        const int rows = bluetoothResetConfirmation ? BluetoothResetRowCount : BluetoothRowCount;
        for (int row = 0; row < rows; ++row) {
            const auto item = static_cast<BluetoothItem>(row);
            const char* value = item == BluetoothItem::Toggle && !bluetoothResetConfirmation ?
                                (bluetoothEnabled ? "On" : "Off") : "";
            drawRow(row, bluetoothRowLabel(item), value, item == bluetoothItem);
        }
    } else {
        constexpr int gutter = 12, padding = 10;
        canvas.setClipRect(gutter, top, FrameWidth - 2 * gutter, SettingsContent.height);
        canvas.setFont(&fonts::efontCN_24);
        canvas.setTextWrap(true, false);
        canvas.setTextColor(TFT_WHITE, TFT_BLACK);
        canvas.setCursor(gutter, top + padding - offset);
        canvas.printf(BUDDY_BUILD_LABEL "\n\n%s\n\n%s\n\nMeerkat BLE v1",
                      BuddyModel, deviceName);
        aboutScrollMax = std::max<int>(0, canvas.getCursorY() + offset - top +
                                          canvas.fontHeight() + padding - SettingsContent.height);
    }
    canvas.clearClipRect();
    drawScrollThumb(top, SettingsContent.height, offset, settingsScrollMax());
    if (menuSaveFailed) {
        const char* error = "Save failed";
        if (view == View::Bluetooth && bluetoothItem == BluetoothItem::ClearPairings && !bluetoothResetAvailable()) {
            error = "Connect Meerkat";
        } else if (view == View::Bluetooth && bluetoothItem == BluetoothItem::PairComputer && !bluetoothEnabled) {
            error = "Turn Bluetooth on";
        }
        canvas.setFont(&fonts::FreeSans12pt7b);
        canvas.setTextColor(TFT_ORANGE, TFT_BLACK);
        canvas.setCursor((FrameWidth - canvas.textWidth(error)) / 2, FrameHeight - canvas.fontHeight());
        canvas.print(error);
    } else {
        drawExitHandle();
    }
}
#else

void drawMenu() {
    auto& canvas = frameCanvas;
    constexpr const char* Items[] = {
        "Bluetooth", "Volume", "Key sound", "Notify sound", "About", "Back"
    };
    constexpr int rows = static_cast<int>(MenuItem::Count);
    static_assert(sizeof(Items) / sizeof(*Items) == rows, "menu items");
    constexpr int scale = StatusScale, rowHeight = 18 * scale;
    constexpr int width = std::min(FrameWidth - 12, 144 * scale);
    constexpr int height = rows * rowHeight + 45 * scale;
    constexpr int x = (FrameWidth - width) / 2, y = (FrameHeight - height) / 2;
    constexpr uint16_t panel = 0x10A3, highlight = 0x2230;
    canvas.setFont(&fonts::Font0);
    canvas.setTextSize(scale);
    canvas.setTextWrap(false, false);
    canvas.fillRoundRect(x, y, width, height, 4 * scale, panel);
    canvas.drawRoundRect(x, y, width, height, 4 * scale, TFT_DARKGREY);
    for (int row = 0; row < rows; ++row) {
        const auto item = static_cast<MenuItem>(row);
        const bool selected = item == menuItem;
        const int top = y + (7 + 18 * row) * scale;
        if (selected) canvas.fillRect(x + 2, top, width - 4, rowHeight, highlight);
        canvas.setTextColor(selected ? TFT_WHITE : TFT_LIGHTGREY, selected ? highlight : panel);
        canvas.setCursor(x + 7 * scale, top + 5 * scale);
        canvas.print(Items[row]);
        const int valueRight = x + width - 7 * scale;
        if (item == MenuItem::Volume) {
            char value[8];
            snprintf(value, sizeof(value), "%d%%", servicesVolume());
            canvas.setCursor(valueRight - canvas.textWidth(value), top + 5 * scale);
            canvas.print(value);
        } else if (item == MenuItem::KeySound || item == MenuItem::NotifySound) {
            const bool enabled = servicesSoundEnabled(item == MenuItem::KeySound ? SoundKind::Key : SoundKind::Notification);
            const char* value = enabled ? "On" : "Off";
            canvas.setCursor(valueRight - canvas.textWidth(value), top + 5 * scale);
            canvas.print(value);
        }
    }
    const int batteryY = y + rows * rowHeight + 11 * scale;
    canvas.drawFastHLine(x + 7 * scale, batteryY - 2 * scale, width - 14 * scale, TFT_DARKGREY);
    canvas.setTextColor(TFT_LIGHTGREY, panel);
    canvas.setCursor(x + 7 * scale, batteryY + 4 * scale);
    canvas.print("Battery");
    canvas.setCursor(x + width - 30 * scale, batteryY + 4 * scale);
    const int battery = servicesBattery();
    if (battery >= 0) canvas.printf("%d%%", battery);
    else canvas.print("--");
    canvas.setTextColor(menuSaveFailed ? TFT_ORANGE : TFT_LIGHTGREY, panel);
    canvas.setCursor(x + 7 * scale, batteryY + 20 * scale);
    canvas.print(menuSaveFailed ? "Save failed" : "A Next  B Select");
}

void drawBluetooth() {
    auto& canvas = frameCanvas;
    constexpr int scale = StatusScale, rowHeight = 18 * scale;
    const int rows = bluetoothResetConfirmation ? BluetoothResetItemCount : static_cast<int>(BluetoothItem::Count);
    constexpr int width = std::min(FrameWidth - 12, 144 * scale);
    const int height = (rows + 2) * rowHeight;
    const int x = (FrameWidth - width) / 2, y = (FrameHeight - height) / 2;
    constexpr uint16_t panel = 0x10A3, highlight = 0x2230;
    canvas.setFont(&fonts::Font0);
    canvas.setTextSize(scale);
    canvas.setTextWrap(false, false);
    canvas.fillRoundRect(x, y, width, height, 4 * scale, panel);
    canvas.drawRoundRect(x, y, width, height, 4 * scale, TFT_DARKGREY);
    for (int row = 0; row < rows; ++row) {
        const auto item = static_cast<BluetoothItem>(row);
        const bool selected = item == bluetoothItem;
        const int top = y + (8 + row * 18) * scale;
        if (selected) canvas.fillRect(x + 2, top, width - 4, rowHeight, highlight);
        canvas.setTextColor(selected ? TFT_WHITE : TFT_LIGHTGREY, selected ? highlight : panel);
        canvas.setCursor(x + 7 * scale, top + 5 * scale);
        canvas.print(bluetoothRowLabel(item));
        if (item == BluetoothItem::Toggle && !bluetoothResetConfirmation) {
            canvas.setCursor(x + width - 26 * scale, top + 5 * scale);
            canvas.print(bluetoothEnabled ? "On" : "Off");
        }
    }
    canvas.setTextColor(menuSaveFailed ? TFT_ORANGE : TFT_LIGHTGREY, panel);
    canvas.setCursor(x + 7 * scale, y + (16 + rows * 18) * scale);
    if (bluetoothItem == BluetoothItem::ClearPairings && !bluetoothResetAvailable()) {
        canvas.print("Connect Meerkat");
    } else if (bluetoothItem == BluetoothItem::PairComputer && !bluetoothEnabled) {
        canvas.print("Turn Bluetooth on");
    } else {
        canvas.print(menuSaveFailed ? "Save failed" : "A Next  B Select");
    }
}

void drawVolume() {
    auto& canvas = frameCanvas;
    constexpr const char* Items[] = {"Volume +", "Volume -", "Back", "Exit"};
    constexpr int rows = static_cast<int>(VolumeItem::Count);
    static_assert(sizeof(Items) / sizeof(*Items) == rows, "volume items");
    constexpr int scale = StatusScale, width = std::min(FrameWidth - 12, 144 * scale);
    constexpr int height = (rows * 18 + 58) * scale;
    constexpr int x = (FrameWidth - width) / 2, y = (FrameHeight - height) / 2;
    constexpr uint16_t panel = 0x10A3, highlight = 0x2230;
    canvas.setFont(&fonts::Font0);
    canvas.setTextWrap(false, false);
    canvas.fillRoundRect(x, y, width, height, 4 * scale, panel);
    canvas.drawRoundRect(x, y, width, height, 4 * scale, TFT_DARKGREY);
    canvas.setTextSize(2 * scale);
    canvas.setTextColor(TFT_WHITE, panel);
    canvas.setCursor(x + 7 * scale, y + 8 * scale);
    canvas.printf("%d%%", servicesVolume());
    canvas.setTextSize(scale);
    for (int row = 0; row < rows; ++row) {
        const bool selected = row == static_cast<int>(volumeItem);
        const int top = y + (32 + row * 18) * scale;
        if (selected) canvas.fillRect(x + 2, top, width - 4, 18 * scale, highlight);
        canvas.setTextColor(selected ? TFT_WHITE : TFT_LIGHTGREY, selected ? highlight : panel);
        canvas.setCursor(x + 7 * scale, top + 5 * scale);
        canvas.print(Items[row]);
    }
    canvas.setTextColor(menuSaveFailed ? TFT_ORANGE : TFT_LIGHTGREY, panel);
    canvas.setCursor(x + 7 * scale, y + (42 + rows * 18) * scale);
    canvas.print(menuSaveFailed ? "Save failed" : "A Next  B Select");
}

void drawAbout() {
    auto& canvas = frameCanvas;
    constexpr int inset = 10 * StatusScale;
    const int y = StatusBarHeight + inset;
    canvas.setFont(&fonts::Font0);
    canvas.setTextSize(StatusScale);
    canvas.setTextColor(TFT_WHITE, TFT_BLACK);
    canvas.setTextWrap(true, false);
    canvas.setClipRect(inset, y, FrameWidth - 2 * inset, FrameHeight - y);
    canvas.setCursor(inset, y);
    canvas.printf("Hey Buddy\n" BUDDY_BUILD_LABEL "\n%s\n%s\nMeerkat BLE v1\n", BuddyModel, deviceName);
    canvas.clearClipRect();
}

#endif

// Both fields keep their own visible area so moving the cursor always reveals the new choice.
#ifdef BUDDY_WAVESHARE_AMOLED_216
constexpr int QuestionTop = WaveshareLayout::PetY - FrameY + 8;
constexpr int QuestionBottom = WaveshareLayout::ApproveButton.y - FrameY - 8;
#elif defined(BUDDY_FOLOTOY_AI_PASSPORT)
constexpr int QuestionTop = 0, QuestionBottom = PassportLayout::FooterY - ContentY - 6;
#else
constexpr int QuestionTop = StatusBarHeight + 4, QuestionBottom = FrameHeight - 20;
#endif
constexpr int QuestionMiddle = (QuestionTop + QuestionBottom) / 2;
bool questionPageDue(uint32_t now) {
#ifdef BUDDY_WAVESHARE_AMOLED_216
    return false;
#else
    static uint32_t pageStarted = 0, generation = 0;
    static int lastQuestion = -1, lastRow = -1;
    static bool reviewing = false;
    if (!awaitingKey || view != View::Home || pairingWindow || passkey.load() >= 0) {
        lastQuestion = -1;
        return false;
    }
    if (generation != approvalGeneration || lastQuestion != questionForm.question() ||
        lastRow != questionForm.cursor() || reviewing != questionForm.reviewing()) {
        generation = approvalGeneration;
        lastQuestion = questionForm.question();
        lastRow = questionForm.cursor();
        reviewing = questionForm.reviewing();
        pageStarted = now;
        return false;
    }
    if (transcriptMaxOffset <= 0 || now - pageStarted < 5000) return false;
    pageStarted = now;
    // Advance by complete lines, leaving a line of overlap between pages.
    const int height = questionActive ? QuestionMiddle - QuestionTop - 8 : TextCanvasHeight - 8;
    const int step = std::max(16, (height / 16 - 1) * 16);
    transcriptOffset = transcriptOffset >= transcriptMaxOffset ? 0 :
        std::min(transcriptOffset + step, transcriptMaxOffset);
    return true;
#endif
}

void drawQuestion() {
    auto& canvas = frameCanvas;
#ifdef BUDDY_WAVESHARE_AMOLED_216
    canvas.setFont(&fonts::efontCN_24);
#else
    canvas.setFont(&fonts::efontCN_16);
#endif
    canvas.setTextSize(1);
    canvas.setTextWrap(true, false);
    static int headingLimit = 0, rowLimit = 0;
    auto drawField = [&](const String& text, int top, int bottom, uint16_t color, int& limit) {
        const int offset = std::min(transcriptOffset, limit);
        canvas.setClipRect(2, top, FrameWidth - 10, bottom - top);
        canvas.setTextColor(color, TFT_BLACK);
        canvas.setCursor(2, top - offset);
        canvas.print(text);
        limit = std::max<int>(0, canvas.getCursorY() + offset + canvas.fontHeight() - bottom);
        canvas.clearClipRect();
    };
    drawField(questionHeading(), QuestionTop, QuestionMiddle - 4, TFT_WHITE, headingLimit);
    canvas.drawFastHLine(2, QuestionMiddle, FrameWidth - 10, TFT_DARKGREY);
    drawField(questionRowLabel(), QuestionMiddle + 5, QuestionBottom, TFT_CYAN, rowLimit);
    transcriptMaxOffset = std::max(headingLimit, rowLimit);
#ifdef BUDDY_WAVESHARE_AMOLED_216
    drawScrollThumb(QuestionTop, QuestionBottom - QuestionTop, transcriptOffset, transcriptMaxOffset);
    drawTouchButton(WaveshareLayout::ApproveButton, "Next", 0x2126);
    drawTouchButton(WaveshareLayout::DenyButton, "Select", 0x1371);
#elif defined(BUDDY_FOLOTOY_AI_PASSPORT)
    drawApprovalHint(canvas, 0, PassportLayout::FooterY - ContentY, "Up/Down: move  OK: select");
#else
    drawApprovalHint(canvas, 4, FrameHeight - 14, "A: next  B: select");
#endif
}

void draw() {
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
    drawStatusBar();
    if (!frameCanvas.getBuffer()) return;
    // Keep the current LCD content visible until the replacement is ready.
    frameCanvas.fillScreen(TFT_BLACK);
    if (view == View::Menu) {
        drawMenu();
    } else if (view == View::Bluetooth) {
        drawBluetooth();
    } else if (view == View::Volume) {
        drawVolume();
    } else if (view == View::About) {
        drawAbout();
    } else if (showUsage()) {
        drawUsage();
    } else if (questionVisible()) {
        drawQuestion();
    } else {
        drawText(&frameCanvas);
        if (passkey.load() < 0 || pairingWindow) {
            buddyDraw(currentPetState(), &frameCanvas);
        }
        if (awaitingKey && view == View::Home && passkey.load() < 0 && !pairingWindow) {
            drawApprovalKeys();
        }
    }
    frameCanvas.pushSprite(FrameX, ContentY);
#else
    if (!frameCanvas.getBuffer()) return;
    const bool pairingVisible = pairingWindow.load();
    const bool hasPasskey = passkey.load() >= 0;
    frameCanvas.fillScreen(TFT_BLACK);
#ifdef BUDDY_WAVESHARE_AMOLED_216
    if (isSettingsView()) {
        drawTouchSettings();
    } else {
        drawStatusBar(&frameCanvas);
        if (showUsage()) {
            drawUsage();
        } else if (questionVisible()) {
            drawQuestion();
        } else {
            if (awaitingKey) {
                frameCanvas.setClipRect(0, TextTop - FrameY, FrameWidth,
                                        WaveshareLayout::ApproveButton.y - TextTop - 8);
            }
            drawText(&frameCanvas);
            frameCanvas.clearClipRect();
            if (!hasPasskey || pairingVisible) buddyDraw(currentPetState(), &frameCanvas);
            if (!hasPasskey && !pairingVisible) {
                const int top = TextTop - FrameY;
                const int height = awaitingKey ? WaveshareLayout::ApproveButton.y - TextTop - 8 : TextCanvasHeight;
                drawScrollThumb(top, height, transcriptOffset, transcriptMaxOffset);
            }
        }
        if (awaitingKey && !questionActive && !hasPasskey && !pairingVisible) {
            if (canApprove) drawTouchButton(WaveshareLayout::ApproveButton, "Approve", 0x1328);
            if (canDeny) drawTouchButton(WaveshareLayout::DenyButton, "Deny", 0x6800);
            if (extendedDecisions) drawTouchButton(WaveshareLayout::SkipButton, "Skip", 0x2126);
        } else if (!awaitingKey && !hasPasskey && !pairingVisible && requestId.isEmpty()) {
            drawPageIndicator();
            if (showUsage()) drawExitHandle();
        }
    }
#else
    drawStatusBar(&frameCanvas);
    if (view == View::Menu) {
        drawMenu();
    } else if (view == View::Bluetooth) {
        drawBluetooth();
    } else if (view == View::Volume) {
        drawVolume();
    } else if (view == View::About) {
        drawAbout();
    } else if (questionVisible()) {
        drawQuestion();
    } else if (showUsage() && usageAgent < AgyAgent && usagePages[usageAgent].percentages.hasPercentages()) {
        drawPlanQuota(usagePages[usageAgent].percentages);
    } else if (!(showUsage() && usageAgent == AgyAgent &&
                 drawAgyChart(QuotaBodyTop, FrameHeight - QuotaBodyTop))) {
        drawText(&frameCanvas);
        if (!showUsage() && (!hasPasskey || pairingVisible)) buddyDraw(currentPetState(), &frameCanvas);
        if (awaitingKey && view == View::Home && passkey.load() < 0 && !pairingWindow) {
            drawApprovalKeys();
        }
    }
#endif
    // Replace the complete content area, including any pixels left by the previous page.
    frameCanvas.pushSprite(FrameX, FrameY);
#endif
}

class NotifyCallbacks : public BLECharacteristicCallbacks {
public:
    bool sent = false;

    void onStatus(BLECharacteristic*, Status status, uint32_t) override {
        sent = status == Status::SUCCESS_NOTIFY;
    }
};
NotifyCallbacks notifyCallbacks;

bool notifyFrame(const String& frame, uint32_t epoch) {
    if (!connected || !secure) return false;
    for (size_t offset = 0; offset < frame.length(); offset += 20) {
        if (!connected || !secure || connectionEpoch != epoch) return false;
        const size_t length = std::min<size_t>(20, frame.length() - offset);
        const auto* data = reinterpret_cast<const uint8_t*>(frame.c_str() + offset);
        notifyCallbacks.sent = false;
        tx->setValue(data, length);
        tx->notify();
        tx->setValue("1");
        if (!notifyCallbacks.sent) {
            server->disconnect(server->getConnId());
            return false;
        }
    }
    return true;
}

String questionHeading() {
    if (questionForm.count() == 0) return shownText;
    if (questionForm.reviewing()) {
        const int row = questionForm.cursor();
        if (row < questionForm.count()) {
            return String("Review ") + (row + 1) + "/" + questionForm.count() + ": " +
                BleMessage::field(cJSON_GetArrayItem(questionData.get(), row), "text");
        }
        return String("Review: ") + questionForm.count() + " answered.";
    }
    const int q = questionForm.question();
    auto* item = cJSON_GetArrayItem(questionData.get(), q);
    return String(q + 1) + "/" + questionForm.count() +
        (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "multi")) ? " (pick several) " : " (pick one) ") +
        BleMessage::field(item, "text");
}

String questionRowLabel() {
    const int row = questionForm.cursor();
    const auto* item = cJSON_GetArrayItem(questionData.get(), questionForm.question());
    switch (questionForm.row(row)) {
    case QuestionRow::Option: {
        const auto* options = cJSON_GetObjectItemCaseSensitive(item, "options");
        const char* label = cJSON_GetStringValue(cJSON_GetArrayItem(options, row));
        return String(questionForm.selected(questionForm.question()) & (1u << row) ? "[x] " : "[ ] ") +
            (row + 1) + ". " + label;
    }
    case QuestionRow::ReviewQuestion: {
        const auto* reviewed = cJSON_GetArrayItem(questionData.get(), row);
        const auto* options = cJSON_GetObjectItemCaseSensitive(reviewed, "options");
        String labels = "Edit: ";
        for (int i = 0; i < cJSON_GetArraySize(options); ++i) {
            if (!(questionForm.selected(row) & (1u << i))) continue;
            if (labels.length() > 6) labels += ", ";
            labels += cJSON_GetStringValue(cJSON_GetArrayItem(options, i));
        }
        return labels;
    }
    case QuestionRow::Other: return "Other (type in client)";
    case QuestionRow::Back: return "Previous question";
    case QuestionRow::Next: return questionForm.enabled(row) ? "Next question" : "Choose an answer first";
    case QuestionRow::Review: return questionForm.enabled(row) ? "Review answers" : "Choose an answer first";
    case QuestionRow::Submit: return "Submit all answers";
    case QuestionRow::Skip: return "Skip (use client)";
    default: return "";
    }
}

String answerIndices() {
    String result;
    // The largest supported group occupies fewer than 400 bytes of index arrays.
    if (!result.reserve(400)) return result;
    result += '[';
    for (int q = 0; q < questionForm.count(); ++q) {
        if (q) result += ',';
        result += '[';
        bool first = true;
        for (int i = 0; i < QuestionForm::MaxOptions; ++i) {
            if ((questionForm.selected(q) & (1u << i)) == 0) continue;
            if (!first) result += ',';
            result += String(i);
            first = false;
        }
        result += ']';
    }
    result += ']';
    return result;
}

uint64_t peerIdentity(const ble_addr_t& address);

bool applyBluetoothAddress(uint8_t (&address)[6]) {
    return BLEDevice::setOwnAddr(address) && BLEDevice::setOwnAddrType(BLE_OWN_ADDR_RANDOM);
}

void handleUnpair(const Message& message, const char* request, uint32_t now) {
    if (!BleMessage::validId(request)) return;
    ble_gap_conn_desc connection{};
    const auto handle = server->getConnId();
    xSemaphoreTake(pairingMutex, portMAX_DELAY);
    const bool cleared = secure && connectionEpoch == message.epoch &&
        ble_gap_conn_find(handle, &connection) == 0 &&
        buddyPairing.forget(peerIdentity(connection.peer_id_addr), [&] {
            return ble_store_util_delete_peer(&connection.peer_id_addr) == 0 &&
                servicesSaveCurrentBluetoothPeer(0);
        });
    if (cleared) {
        connectionAllowed = false;
        // With no other bonds, a new identity also bypasses a stale OS bond.
        ble_addr_t remaining{}, identity{};
        int count = 0;
        changeIdentityAfterUnpair = ble_store_util_bonded_peers(&remaining, &count, 1) == 0 &&
            count == 0 && ble_hs_id_gen_rnd(0, &identity) == 0 &&
            servicesSaveBluetoothAddress(identity.val);
        unpairPending = true;
        unpairEpoch = message.epoch;
        unpairStarted = now;
        awaitingKey = false;
    }
    xSemaphoreGive(pairingMutex);
    String reply = String("{\"type\":\"unpair.result\",\"request_id\":\"") + request +
        "\",\"cleared\":" + (cleared ? "true" : "false") +
        ",\"new_identity\":" + (changeIdentityAfterUnpair ? "true" : "false") + "}\n";
    notifyFrame(reply, message.epoch);
}

void handleMessage(const Message& message, uint32_t now) {
    std::unique_ptr<cJSON, decltype(&cJSON_Delete)> json(
        cJSON_ParseWithOpts(message.text, nullptr, true), cJSON_Delete);
    const char* type = BleMessage::field(json.get(), "type");
    if (!type) return;
    if (strlen(message.text) > 512) {
        const char* state = BleMessage::field(json.get(), "state");
        if (!extendedDecisions || strcmp(type, "state.snapshot") != 0 ||
            !state || strcmp(state, "waiting_question") != 0) return;
    }
    if (strcmp(type, "hello") == 0 && !negotiated) {
        const auto* version = cJSON_GetObjectItemCaseSensitive(json.get(), "version");
        if (cJSON_IsNumber(version) && version->valuedouble == 1) {
            std::unique_ptr<cJSON, decltype(&cJSON_Delete)> hello(cJSON_CreateObject(), cJSON_Delete);
            char frame[160];
            extendedDecisions = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(json.get(), "questions"));
            if (hello && cJSON_AddStringToObject(hello.get(), "type", "hello") &&
                cJSON_AddNumberToObject(hello.get(), "version", 1) &&
                cJSON_AddBoolToObject(hello.get(), "questions", true) &&
                cJSON_AddStringToObject(hello.get(), "model", BuddyModel) &&
                cJSON_PrintPreallocated(hello.get(), frame, sizeof(frame), false)) {
                negotiated = notifyFrame(String(frame) + '\n', message.epoch);
            }
        } else {
            notifyFrame("{\"type\":\"error\",\"code\":\"unsupported_version\"}\n", message.epoch);
        }
        return;
    }
    if (!negotiated) return;
    if (strcmp(type, "unpair") == 0) {
        handleUnpair(message, BleMessage::field(json.get(), "request_id"), now);
    } else if (strcmp(type, "unpair.ready") == 0) {
        const auto* id = BleMessage::field(json.get(), "request_id");
        if (id && !resetRequest.isEmpty() && resetRequest == id && message.epoch == resetEpoch &&
            now - resetRequestedAt < ResetHandshakeTimeoutMs && bluetoothResetAvailable()) {
            resettingBluetooth = true;
            connectionAllowed = false;
            BLEDevice::getAdvertising()->stop();
        }
    } else if (strcmp(type, "usage.state") == 0 || strcmp(type, "usage.agy") == 0) {
        const bool agyUpdate = strcmp(type, "usage.agy") == 0;
        const char* agy = BleMessage::field(json.get(), "agy");
        const char* codex = BleMessage::field(json.get(), "codex");
        const char* claude = BleMessage::field(json.get(), "claude");
        const cJSON* available[] = {cJSON_GetObjectItemCaseSensitive(json.get(), "codex_available"),
                                    cJSON_GetObjectItemCaseSensitive(json.get(), "claude_available"),
                                    cJSON_GetObjectItemCaseSensitive(json.get(), "agy_available")};
        const auto validAvailability = [](const cJSON* value) {
            return cJSON_IsBool(value) || cJSON_IsNull(value);
        };
        const bool valid = agyUpdate
            ? agy && strlen(agy) <= 120 && validAvailability(available[AgyAgent])
            : codex && claude && strlen(codex) <= 120 && strlen(claude) <= 120 &&
              validAvailability(available[0]) && validAvailability(available[1]);
        if (usageSubscribed && valid) {
            auto timestamp = [](const cJSON* value) -> int64_t {
                if (!cJSON_IsNumber(value) || !(value->valuedouble > 0 &&
                                               value->valuedouble <= 9007199254740991.0)) return 0;
                const auto seconds = static_cast<int64_t>(value->valuedouble);
                return static_cast<double>(seconds) == value->valuedouble ? seconds : 0;
            };
            const char* pages[] = {codex, claude, agy};
            const char* resets[] = {"codex_resets", "claude_resets"};
            usageReceived = true;
            const int64_t sampledAt = timestamp(cJSON_GetObjectItemCaseSensitive(json.get(), "sampled_at"));
            const int64_t receivedAtMs = esp_timer_get_time() / 1000;
#ifdef BUDDY_WAVESHARE_AMOLED_216
            const int previousCount = availableBefore(UsageAgentCount);
#endif
            for (uint8_t agent = agyUpdate ? AgyAgent : 0; agent < (agyUpdate ? UsageAgentCount : AgyAgent); ++agent) {
                pendingUsage[agent] = cJSON_IsNull(available[agent]);
                if (pendingUsage[agent]) {
                    continue; // Keep the last known quotas during refresh.
                }
                usageAvailable[agent] = cJSON_IsTrue(available[agent]);
#ifdef BUDDY_WAVESHARE_AMOLED_216
                if (usageScrollAgent == agent && usagePages[agent].text != pages[agent]) {
                    usageScroll = usageScrollMax = 0;
                }
#endif
                const auto* reset = agyUpdate ? nullptr : cJSON_GetObjectItemCaseSensitive(json.get(), resets[agent]);
                usagePages[agent] = {String(pages[agent]), agyUpdate ? UsagePercentages{} : readUsagePercentages(pages[agent]),
                                     timestamp(cJSON_GetObjectItemCaseSensitive(reset, "five_hour")),
                                     timestamp(cJSON_GetObjectItemCaseSensitive(reset, "weekly")),
                                     sampledAt, receivedAtMs};
                if (agyUpdate) {
                    agyCountdowns.at.fill(0);
                    const auto* times = cJSON_GetObjectItemCaseSensitive(json.get(), "agy_resets");
                    const int count = readAgyChart(agy).count;
                    if (cJSON_IsArray(times) && cJSON_GetArraySize(times) == count) {
                        for (int i = 0; i < count; ++i) {
                            agyCountdowns.at[i] = timestamp(cJSON_GetArrayItem(times, i));
                        }
                    }
                    agyCountdowns.update(sampledAt, 0);
                }
            }
            usageLoading = std::count(pendingUsage, pendingUsage + UsageAgentCount, true) > 0;
            if (usageAgent == NoUsageAgent || !usageAvailable[usageAgent]) {
                usageAgent = nextUsageAgent(usageAvailable, 0, 1);
            }
            if (view == View::Usage) dirty = true;
#ifdef BUDDY_WAVESHARE_AMOLED_216
            if (view == View::Home && previousCount != availableBefore(UsageAgentCount)) dirty = true;
#endif
        }
    } else if (strcmp(type, "bindings.get") == 0 || strcmp(type, "bindings.set") == 0) {
        const auto* value = cJSON_GetObjectItemCaseSensitive(json.get(), "bindings");
        bool saved = true;
        if (strcmp(type, "bindings.set") == 0) {
            saved = cJSON_IsNumber(value) && value->valuedouble >= 0 &&
                value->valuedouble <= 0xffffff && value->valuedouble == value->valueint &&
                servicesSetBindings(static_cast<uint32_t>(value->valueint));
        }
        String response = String("{\"type\":\"bindings.state\",\"bindings\":") + servicesBindings();
        if (!saved) response += ",\"error\":true";
        notifyFrame(response + "}\n", message.epoch);
    } else if (strcmp(type, "volume.get") == 0 || strcmp(type, "volume.set") == 0) {
        const bool setting = strcmp(type, "volume.set") == 0;
        const auto* requested = cJSON_GetObjectItemCaseSensitive(json.get(), "volume");
        if (setting && (!cJSON_IsNumber(requested) || requested->valuedouble < 0 ||
            requested->valuedouble > 100 || requested->valuedouble != requested->valueint)) {
            notifyFrame("{\"type\":\"volume.state\",\"error\":\"invalid_volume\"}\n", message.epoch);
            return;
        }
        const int previousVolume = servicesVolume();
        const bool saved = !setting || servicesSetVolume(requested->valueint);
        if (setting && saved && servicesVolume() > 0 && servicesVolume() != previousVolume) {
            wakeScreen(now);
            if (!screenIdle.blanked()) playAudibleCue("volume preview");
        }
        String response = String("{\"type\":\"volume.state\",\"volume\":") + servicesVolume();
        if (!saved) response += ",\"error\":\"storage_failed\"";
        notifyFrame(response + "}\n", message.epoch);
    } else if (strcmp(type, "state.snapshot") == 0) {
        const auto* next = cJSON_GetObjectItemCaseSensitive(json.get(), "revision");
        const char* state = BleMessage::field(json.get(), "state");
        const char* text = BleMessage::field(json.get(), "text");
        const char* id = BleMessage::field(json.get(), "approval_id");
        if (!cJSON_IsNumber(next) || next->valuedouble <= revision ||
            next->valuedouble > UINT32_MAX || !state || !text || strlen(text) > 120) return;
        const auto nextRevision = static_cast<uint32_t>(next->valuedouble);
        if (nextRevision != next->valuedouble) return;
        const auto animation = buddySnapshotAnimation(state);
        const bool pending = animation == PetState::Attention;
        if (animation == PetState::Sleep || (pending && !BleMessage::validId(id))) return;
        const auto* count = cJSON_GetObjectItemCaseSensitive(json.get(), "running_count");
        uint32_t nextRunningCount = 0;
        if (count) {
            if (!cJSON_IsNumber(count) || !(count->valuedouble >= 0 && count->valuedouble <= UINT32_MAX)) return;
            nextRunningCount = static_cast<uint32_t>(count->valuedouble);
            if (nextRunningCount != count->valuedouble) return;
        }
        const bool question = strcmp(state, "waiting_question") == 0;
        auto* questions = cJSON_GetObjectItemCaseSensitive(json.get(), "questions");
        QuestionForm nextForm;
        if (question && (!extendedDecisions || !BleMessage::parseQuestionForm(questions, nextForm))) return;
        const auto* allow = cJSON_GetObjectItemCaseSensitive(json.get(), "can_approve");
        const auto* deny = cJSON_GetObjectItemCaseSensitive(json.get(), "can_deny");
        if ((allow && !cJSON_IsBool(allow)) || (deny && !cJSON_IsBool(deny))) return;
        const bool nextCanApprove = !extendedDecisions || !cJSON_IsFalse(allow);
        const bool nextCanDeny = !extendedDecisions || !cJSON_IsFalse(deny);
        const bool sameApproval = pending && approvalId == id && question == questionActive &&
            nextCanApprove == canApprove && nextCanDeny == canDeny &&
            (!question || cJSON_Compare(questions, questionData.get(), true));
        canApprove = nextCanApprove;
        canDeny = nextCanDeny;
        if (!sameApproval) {
            if (pending || questionActive) transcriptOffset = 0;
            questionActive = question;
            requestId = "";
            questionForm = nextForm;
            questionData.reset(question ? cJSON_DetachItemViaPointer(json.get(), questions) : nullptr);
        }
        revision = nextRevision;
        runningCount = nextRunningCount;
        snapshotAnimation = animation;
        approvalId = pending ? id : "";
        awaitingKey = pending && requestId.isEmpty();
        if (requestId.isEmpty()) {
            if (shownText != text) transcriptOffset = 0;
            shownText = text;
        }
        if (pending && !sameApproval) {
            ++approvalGeneration;
#ifdef BUDDY_WAVESHARE_AMOLED_216
            touchGesture.cancel();
#endif
            view = View::Home;
        }
        const auto* wake = cJSON_GetObjectItemCaseSensitive(json.get(), "wake");
        if (buddySnapshotWakesScreen(animation, cJSON_IsTrue(wake))) wakeScreen(now);
        const auto* sound = cJSON_GetObjectItemCaseSensitive(json.get(), "sound");
        if (!screenIdle.blanked() && servicesSoundEnabled(SoundKind::Notification)) {
            if (pending && !sameApproval && (!sound || cJSON_IsTrue(sound))) {
                playAudibleCue("approval");
            } else if (animation == PetState::Celebrate && cJSON_IsTrue(sound)) {
                playAudibleCue("completion");
            }
        }
        showHeart = false;
        dirty = true;
    } else if (strcmp(type, "action.result") == 0) {
        const char* id = BleMessage::field(json.get(), "request_id");
        const auto* accepted = cJSON_GetObjectItemCaseSensitive(json.get(), "accepted");
        if (!id || requestId.isEmpty() || requestId != id || !cJSON_IsBool(accepted)) return;
        const char* resultText = BleMessage::field(json.get(), "text");
        transcriptOffset = 0;
        shownText = resultText && strlen(resultText) <= 120 ? resultText :
                    cJSON_IsTrue(accepted) ? "Action confirmed" : "Action rejected";
        requestId = "";
        approvalId = "";
        questionActive = false;
        questionData.reset();
        showHeart = cJSON_IsTrue(accepted);
        heartStarted = now;
        wakeScreen(now);
        dirty = true;
    }
}

uint64_t peerIdentity(const ble_addr_t& address) {
    // Preserve the address type alongside the resolved six-octet identity.
    uint64_t key = 1 + address.type;
    for (auto octet : address.val) key = (key << 8) | octet;
    return key;
}

class ConnectionCallbacks : public BLEServerCallbacks {
    void onConnect(BLEServer* source, ble_gap_conn_desc* connection) override {
        xSemaphoreTake(pairingMutex, portMAX_DELAY);
        connected = true; secure = false; passkey = -1; awaitingKey = false;
        const bool accept = bluetoothEnabled && !resettingBluetooth && !changeIdentityAfterUnpair &&
            buddyPairing.accepts(peerIdentity(connection->peer_id_addr));
        connectionAllowed = accept;
        xSemaphoreGive(pairingMutex);
        if (!accept) source->disconnect(connection->conn_handle);
        dirty = true;
    }
    void onDisconnect(BLEServer*) override {
        connectionAllowed = false;
        secure = false; passkey = -1; awaitingKey = false;
        xSemaphoreTake(rxMutex, portMAX_DELAY);
        receiver.reset();
        Message discarded{};
        while (xQueueReceive(messages, &discarded, 0) == pdTRUE) free(discarded.text);
        rxOverflow = false;
        ++connectionEpoch;
        xSemaphoreGive(rxMutex);
        connected = false;
        advertisingRequested = true;
        dirty = true;
    }
};
class SecurityCallbacks : public BLESecurityCallbacks {
    void onPassKeyNotify(uint32_t key) override {
        xSemaphoreTake(pairingMutex, portMAX_DELAY);
        if (connectionAllowed) { passkey = key; dirty = true; }
        xSemaphoreGive(pairingMutex);
    }
    bool onConfirmPIN(uint32_t) override { return false; }
    void onAuthenticationComplete(ble_gap_conn_desc* connection, int status) override {
        const auto& state = connection->sec_state;
        xSemaphoreTake(pairingMutex, portMAX_DELAY);
        secure = bluetoothEnabled && !resettingBluetooth && connectionAllowed && status == 0 && state.encrypted &&
            state.authenticated && state.bonded &&
            buddyPairing.authenticate(peerIdentity(connection->peer_id_addr),
                                      servicesSaveCurrentBluetoothPeer);
        pairingWindow = buddyPairing.open();
        xSemaphoreGive(pairingMutex);
        passkey = -1; dirty = true;
        Serial.printf("[BLE] authentication: %s (status=%d)\n", secure ? "OK" : "FAILED", status);
        if (!secure) server->disconnect(connection->conn_handle);
    }
};
class ReceiveCallbacks : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic* characteristic) override {
        if (!secure || !connectionAllowed || rxOverflow) return;
        const String value = characteristic->getValue();
        xSemaphoreTake(rxMutex, portMAX_DELAY);
        for (size_t i = 0; i < value.length(); ++i) {
            const auto result = receiver.feed(value[i]);
            if (result == decltype(receiver)::Complete) {
                Message message{};
                message.epoch = connectionEpoch;
                message.text = strdup(receiver.text());
                if (!message.text || xQueueSend(messages, &message, 0) != pdTRUE) {
                    free(message.text);
                    rxOverflow = true;
                    break;
                }
                receiver.reset();
            } else if (result == decltype(receiver)::Rejected) {
                receiver.reset();
            }
        }
        xSemaphoreGive(rxMutex);
    }
};
}

void setup() {
    Serial.begin(115200);
    Board::begin();
#ifdef BUDDY_WAVESHARE_AMOLED_216
    display.setBrightness(ScreenBrightness);
#endif
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
    constexpr int RegionColorDepth = 8;
#else
    constexpr int RegionColorDepth = 16;
#endif
    statusCanvas.setColorDepth(RegionColorDepth);
    if (!statusCanvas.createSprite(FrameWidth, StatusBarHeight)) {
        Serial.println("[Display] status canvas allocation failed");
    }
#ifndef BUDDY_FOLOTOY_AI_PASSPORT
    textCanvas.setColorDepth(16);
    if (!textCanvas.createSprite(TextCanvasWidth, TextCanvasHeight)) {
        Serial.println("[Display] text canvas allocation failed");
    }
#ifdef BUDDY_WAVESHARE_AMOLED_216
    textCanvas.setFont(&fonts::efontCN_24);
    textCanvas.setTextSize(1);
#else
    textCanvas.setFont(&fonts::efontCN_16);
    textCanvas.setTextSize(StatusScale);
#endif
    textCanvas.setTextWrap(true, false);
    frameCanvas.setPsram(true);
#endif
    frameCanvas.setColorDepth(RegionColorDepth);
    if (!frameCanvas.createSprite(FrameWidth, FrameHeight)) {
        Serial.println("[Display] frame canvas allocation failed");
    }
#ifdef BUDDY_WAVESHARE_AMOLED_216
    // Only setup shows this screen. A display wake resumes the current view.
    const auto drawStartup = [](const char* message) {
        if (!frameCanvas.getBuffer()) return;
        frameCanvas.fillScreen(TFT_BLACK);
        frameCanvas.setFont(&fonts::efontCN_24);
        frameCanvas.setTextColor(TFT_WHITE, TFT_BLACK);
        frameCanvas.drawCenterString("Hey Buddy", FrameWidth / 2, FrameHeight / 2 - 36);
        const int x = (FrameWidth - frameCanvas.textWidth("Starting up...")) / 2;
        frameCanvas.drawString(message, x, FrameHeight / 2);
        frameCanvas.pushSprite(FrameX, FrameY);
    };
    drawStartup("Starting up.");
    const uint32_t startupShownAt = millis();
#endif
    if (!buddyInit()) Serial.println("[Pet] canvas allocation failed");
    messages = xQueueCreate(4, sizeof(Message));
    rxMutex = xSemaphoreCreateMutex();
    pairingMutex = xSemaphoreCreateMutex();
    snprintf(deviceName, sizeof(deviceName), "Hey Buddy-%04X",
             static_cast<unsigned>((ESP.getEfuseMac() >> 32) & 0xffff));
    servicesBegin();
    bluetoothEnabled = servicesBluetoothEnabled();
    BLEDevice::init(deviceName);
    uint8_t bluetoothAddress[6];
    if (servicesLoadBluetoothAddress(bluetoothAddress) && !applyBluetoothAddress(bluetoothAddress)) {
        Serial.println("[BLE] could not apply saved Bluetooth identity");
    }
    uint64_t currentPeer = 0;
    if (!servicesLoadCurrentBluetoothPeer(currentPeer)) {
        ble_addr_t bond{};
        int count = 0;
        if (ble_store_util_bonded_peers(&bond, &count, 1) == 0 && count == 1) {
            currentPeer = peerIdentity(bond);
            servicesSaveCurrentBluetoothPeer(currentPeer);
        }
    }
    buddyPairing.load(currentPeer);
    BLEDevice::setSecurityCallbacks(new SecurityCallbacks());
    server = BLEDevice::createServer();
    server->setCallbacks(new ConnectionCallbacks());
    auto* service = server->createService(ServiceUuid);
    tx = service->createCharacteristic(TxUuid, BLECharacteristic::PROPERTY_READ |
                                      BLECharacteristic::PROPERTY_READ_AUTHEN |
                                      BLECharacteristic::PROPERTY_NOTIFY);
    tx->setValue("1");
    tx->setCallbacks(&notifyCallbacks);
    auto* rx = service->createCharacteristic(RxUuid, BLECharacteristic::PROPERTY_WRITE |
                                            BLECharacteristic::PROPERTY_WRITE_AUTHEN);
    rx->setCallbacks(new ReceiveCallbacks());
    BLESecurity::setAuthenticationMode(true, true, true);
    BLESecurity::setCapability(ESP_IO_CAP_OUT);
    BLESecurity::setPassKey();
    BLESecurity::regenPassKeyOnConnect(true);
    BLESecurity::setKeySize(16);
    BLESecurity::setInitEncryptionKey();
    BLESecurity::setRespEncryptionKey();
    service->start();
    auto* advertising = BLEDevice::getAdvertising();
    advertising->addServiceUUID(ServiceUuid); advertising->setScanResponse(true);
    Board::primeSpeaker();
    if (bluetoothEnabled) advertising->start();
    servicesTick();
#ifdef BUDDY_WAVESHARE_AMOLED_216
    const uint32_t firstFrameMs = millis() - startupShownAt;
    if (firstFrameMs < 400) delay(400 - firstFrameMs);
    drawStartup("Starting up..");
    delay(400);
    drawStartup("Starting up...");
    delay(400);
#endif
    draw();
#ifndef BUDDY_WAVESHARE_AMOLED_216
    // Reveal the LCD only after the first complete frame reaches GRAM.
    display.setBrightness(ScreenBrightness);
#endif
    screenIdle.activity(millis());
}

void loop() {
    Board::update();
    const uint32_t now = millis();
    const uint32_t approvalAtStart = approvalGeneration;
    const auto& keyA = Board::buttonA();
    const auto& keyB = Board::buttonB();
    static MenuHold aHold;
    static String aApproval, bApproval;
    static bool aCanTap = false, aCanApprove = false;
    static bool bCanTap = false, bCanDeny = false, bCancelsPairing = false;
    static bool bReset = false;
    static uint32_t bEpoch = 0;
    const bool startedBlanked = screenIdle.blanked();
    if (keyA.wasPressed()) {
        wakeScreen(now);
        aHold.press(now, startedBlanked || keyB.isPressed());
        aCanApprove = awaitingKey && view == View::Home;
        aApproval = aCanApprove ? approvalId : "";
        aCanTap = (!awaitingKey || view != View::Home) && requestId.isEmpty();
    }
    if (keyB.wasPressed()) {
        wakeScreen(now);
        bCancelsPairing = !startedBlanked && pairingWindow;
        bCanDeny = !bCancelsPairing && !startedBlanked && awaitingKey && view == View::Home;
        bCanTap = !bCancelsPairing && !startedBlanked && (!awaitingKey || view != View::Home) &&
            requestId.isEmpty();
        bApproval = bCanDeny ? approvalId : "";
        bEpoch = connectionEpoch.load();
        bReset = startedBlanked;
    }
    if (keyA.isPressed() || keyB.isPressed()) wakeScreen(now);
#ifdef BUDDY_WAVESHARE_AMOLED_216
    static View menuReturnView = View::Home;
    static uint8_t menuReturnAgent = NoUsageAgent;
#endif
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
    const auto& keyMenu = Board::buttonMenu();
    static bool menuWakeOnly = false;
    static String menuQuestion;
    if (keyMenu.wasPressed()) {
        menuWakeOnly = wakeScreen(now) || startedBlanked;
        menuQuestion = awaitingKey && questionActive && view == View::Home ? approvalId : "";
    }
    if (keyMenu.isPressed()) wakeScreen(now);
#endif
    bool pairingCountdownChanged = false;
    if (pairingWindow) {
        const bool cancel = bCancelsPairing && keyB.wasReleased() && !bReset &&
            !keyB.wasReleaseFor(600);
        xSemaphoreTake(pairingMutex, portMAX_DELAY);
        const bool closed = cancel ? buddyPairing.cancel() : buddyPairing.expire(now);
        const uint32_t seconds = (buddyPairing.remainingMs(now) + 999) / 1000;
        const bool disconnect = closed && connected;
        const auto connectionId = disconnect ? server->getConnId() : 0;
        if (closed) {
            connectionAllowed = false;
            passkey = -1;
        }
        pairingWindow = buddyPairing.open();
        xSemaphoreGive(pairingMutex);
        if (disconnect) server->disconnect(connectionId);
        if (pairingSeconds != seconds) {
            pairingSeconds = seconds;
            pairingCountdownChanged = true;
        }
        if (closed) dirty = true;
    }
    if (!resettingBluetooth && !resetRequest.isEmpty() &&
        (!bluetoothResetAvailable() || connectionEpoch != resetEpoch ||
         now - resetRequestedAt >= ResetHandshakeTimeoutMs)) {
        resetRequest = "";
        shownText = "Meerkat did not confirm";
        dirty = true;
    }
    if (resettingBluetooth) {
        static bool resetCommitted = false;
        static uint32_t resetCommittedAt = 0;
        if (!resetCommitted) {
            ble_addr_t identity{};
            int result = bluetoothResetAvailable() && connectionEpoch == resetEpoch ?
                         ble_hs_id_gen_rnd(0, &identity) : BLE_HS_ENOTCONN;
            if (result == 0) result = ble_store_clear();
            if (result == 0 && servicesSaveCurrentBluetoothPeer(0) &&
                servicesSaveBluetoothAddress(identity.val)) {
                Serial.println("[BLE] pairing reset complete");
                resetCommitted = true;
                resetCommittedAt = now;
                notifyFrame(String("{\"type\":\"unpair.cleared\",\"request_id\":\"") +
                            resetRequest + "\"}\n", resetEpoch);
            } else {
                Serial.printf("[BLE] pairing reset failed (NimBLE status=%d)\n", result);
                resettingBluetooth = false;
                resetRequest = "";
                shownText = "Pairing reset failed";
                dirty = true;
                advertisingRequested = true;
                if (connected) server->disconnect(server->getConnId());
            }
        }
        if (resetCommitted) {
            // Give the bridge time to consume the notification and close the old link.
            if (!connected || now - resetCommittedAt >= 2000) {
                Serial.flush();
                ESP.restart();
            }
            delay(5);
            return;
        }
    }
    const bool bReleased = keyB.wasReleased() && !bReset &&
        !keyB.wasReleaseFor(600) && bEpoch == connectionEpoch.load();
    const bool bKeyPressed = bReleased && bCanDeny && bApproval == approvalId;

    const bool pairing = passkey.load() >= 0 || pairingWindow;
    if (pairing || (awaitingKey && screenIdle.blanked())) wakeScreen(now);
    bool powerBlank = false;
#ifndef BUDDY_FOLOTOY_AI_PASSPORT
#ifdef BUDDY_WAVESHARE_AMOLED_216
    const auto powerPress = Board::readPowerPress();
    if (powerPress == Board::PowerPress::ShutdownCue) playKeyCue(600, 120);
    if (powerPress == Board::PowerPress::Short) {
#else
    if (Board::powerClicked()) {
#endif
        wakeScreen(now);
        powerBlank = !startedBlanked && !pairing && !awaitingKey;
#ifdef BUDDY_WAVESHARE_AMOLED_216
        if (powerBlank) playKeyCue(800, 60);
        else if (startedBlanked) playKeyCue(1800);
#endif
    }
#endif
    if (servicesTick() && !screenIdle.blanked() && !revealAfterDraw) {
        if (isSettingsView()) dirty = true;
        else drawStatusBar();
    }
    static uint32_t activeEpoch = 0;
    const auto epoch = connectionEpoch.load();
    if (unpairPending) {
        if (unpairEpoch != epoch) {
            if (!changeIdentityAfterUnpair) {
                unpairPending = false;
            } else if (!connected) {
                // The link is closed and advertising is paused. Keep the display
                // running while the controller switches to the new BLE address.
                uint8_t address[6];
                if (!servicesLoadBluetoothAddress(address) || !applyBluetoothAddress(address)) {
                    Serial.println("[BLE] could not switch identity live; restarting");
                    ESP.restart();
                }
                unpairPending = false;
                changeIdentityAfterUnpair = false;
                advertisingRequested = true;
                Serial.println("[BLE] switched identity after unpair");
            }
        } else if (now - unpairStarted >= 8000 && connected) {
            server->disconnect(server->getConnId());
        }
    }
    if (epoch != activeEpoch) {
        activeEpoch = epoch;
        negotiated = false;
        extendedDecisions = questionActive = false;
        questionData.reset();
        usageSubscribed = false;
        for (auto& page : usagePages) page = {};
        for (auto& available : usageAvailable) available = false;
        for (auto& pending : pendingUsage) pending = false;
        usageAgent = NoUsageAgent;
        usageLoading = false;
        usageReceived = false;
#ifdef BUDDY_WAVESHARE_AMOLED_216
        touchGesture.cancel();
#endif
        aHold.cancel();
        bCanDeny = false;
        transcriptOffset = 0;
        bCanTap = false;
        revision = 0;
        runningCount = 0;
        approvalId = "";
        requestId = "";
        shownText = "";
        snapshotAnimation = PetState::Idle;
        awaitingKey = false;
        showHeart = false;
        dirty = true;
    }
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
    const bool menuPressed = keyMenu.wasReleased() && !menuWakeOnly &&
        !keyMenu.wasReleaseFor(600);
#else
    const bool menuPressed = (keyA.isPressed() || keyA.wasReleased()) && aHold.menu(now);
#endif
    const bool aShort = keyA.wasReleased() && aHold.release();
    const bool aKeyPressed = aShort && aCanApprove && aApproval == approvalId;
    bool skipPressed = extendedDecisions && keyB.wasReleased() && keyB.wasReleaseFor(600) &&
        !bReset && bCanDeny && bEpoch == epoch && bApproval == approvalId;
    bool aPressed = aKeyPressed;
    bool bPressed = bKeyPressed;
#ifdef BUDDY_WAVESHARE_AMOLED_216
    static int touchSelectedRow = -1;
    const auto touchView = view;
    const auto page = startedBlanked ? WaveshareTouchGesture::Page::Inactive : touchPage();
    if (page == WaveshareTouchGesture::Page::Inactive) touchGesture.cancel();
    WaveshareTouchGesture::Result touchResult;
    WaveshareTouchPoint touchPoint;
    if (Board::readTouch(touchPoint)) {
        touchResult = touchGesture.sample(page, touchPoint, settingsScroll(), touchSelectedRow);
        if (touchPoint.contact == WaveshareTouchPoint::Contact::Down) wakeScreen(now);
    }
    skipPressed |= extendedDecisions && touchResult.action == InputAction::Skip;
    aPressed = aPressed || touchResult.action == InputAction::Approve;
    bPressed = bPressed || touchResult.action == InputAction::Deny;
#endif
    if (!unpairPending && (rxOverflow || (!requestId.isEmpty() && now - actionStarted >= 15000))) {
        // Reset the byte stream and reconcile any in-flight action on reconnect.
        if (connected) server->disconnect(server->getConnId());
    } else if (!unpairPending) {
        const char* decision = nullptr;
        if (awaitingKey && !pairing && view == View::Home) {
            if (skipPressed && !aPressed && !bPressed) decision = "skip";
            else if (questionActive && !skipPressed) {
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
                if (aPressed != bPressed) questionForm.move(aPressed ? -1 : 1);
                const bool select = menuPressed && menuQuestion == approvalId && !aPressed && !bPressed;
#else
                if (aPressed && !bPressed) questionForm.move(1);
                const bool select = bPressed && !aPressed;
#endif
                if (select) {
                    const auto action = questionForm.activate(questionForm.cursor());
                    if (action == QuestionAction::Handoff) decision = "skip";
                    if (action == QuestionAction::Submit) decision = "answer";
                }
                if (aPressed || bPressed || select) {
                    transcriptOffset = 0;
                    dirty = true;
                }
            } else if (!skipPressed && aPressed != bPressed) {
                if (aPressed && canApprove) decision = "approve";
                if (bPressed && canDeny) decision = "deny";
            }
        }
        if (decision) {
            char token[33];
            snprintf(token, sizeof(token), "%08lx%08lx%08lx%08lx",
                     (unsigned long)esp_random(), (unsigned long)esp_random(),
                     (unsigned long)esp_random(), (unsigned long)esp_random());
            String frame = String("{\"type\":\"action.request\",\"request_id\":\"") + token +
                "\",\"approval_id\":\"" + approvalId + "\",\"decision\":\"" +
                decision + "\"";
            if (strcmp(decision, "answer") == 0) {
                const String answers = answerIndices();
                if (answers.isEmpty()) return;
                frame += ",\"answers\":" + answers;
            }
            frame += "}\n";
            if (notifyFrame(frame, epoch)) {
                if (aPressed ? aKeyPressed : bKeyPressed) playKeyCue(aPressed ? 2400 : 600, 60);
                requestId = token;
                actionStarted = now;
                awaitingKey = false;
                transcriptOffset = 0;
                shownText = strcmp(decision, "skip") == 0 ? "Skipping on Buddy..." : "Waiting for Host...";
                dirty = true;
            }
        }
        Message message{};
        if (xQueueReceive(messages, &message, 0) == pdTRUE) {
            if (secure && message.epoch == epoch) handleMessage(message, now);
            free(message.text);
        }
    }
    if (approvalGeneration != approvalAtStart) {
        bCanDeny = false;
        aHold.cancel();
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
        if (keyMenu.isPressed()) menuWakeOnly = true;
#endif
    }
    auto setView = [&](View next) {
        if (next == view) return;
        const bool returning = view == View::Bluetooth || view == View::Volume || view == View::About;
        view = next;
        if (next == View::Menu && !returning) menuItem = MenuItem::Bluetooth;
        if (next == View::Volume) volumeItem = VolumeItem::Increase;
        if (next == View::Bluetooth) {
            bluetoothItem = BluetoothItem::Toggle;
            bluetoothResetConfirmation = false;
        }
#ifdef BUDDY_WAVESHARE_AMOLED_216
        touchGesture.cancel();
        touchSelectedRow = -1;
        if (next == View::Menu && !returning) menuScroll = 0;
        if (next == View::Bluetooth || next == View::Volume || next == View::About) detailScroll = 0;
        if (next == View::Usage) usageScroll = usageScrollMax = 0;
#endif
        menuSaveFailed = false;
        if (next == View::Usage) usageAgent = nextUsageAgent(usageAvailable, 0, 1);
        wakeScreen(now);
        dirty = true;
    };
    auto selectMenu = [&] {
        menuSaveFailed = false;
        switch (menuItem) {
        case MenuItem::Volume: setView(View::Volume); break;
        case MenuItem::About: setView(View::About); break;
#ifndef BUDDY_WAVESHARE_AMOLED_216
        case MenuItem::Back: setView(View::Home); break;
#endif
        case MenuItem::KeySound:
            menuSaveFailed = !servicesToggleSound(SoundKind::Key);
            break;
        case MenuItem::NotifySound:
            menuSaveFailed = !servicesToggleSound(SoundKind::Notification);
            break;
        case MenuItem::Bluetooth: setView(View::Bluetooth); break;
        case MenuItem::Count: break;
        }
        dirty = true;
    };
    auto showBluetoothResetConfirmation = [&](bool show) {
        bluetoothResetConfirmation = show;
        bluetoothItem = BluetoothItem::Toggle;
        menuSaveFailed = false;
#ifdef BUDDY_WAVESHARE_AMOLED_216
        touchGesture.cancel();
        touchSelectedRow = -1;
        detailScroll = 0;
#endif
        dirty = true;
    };
    auto selectBluetooth = [&] {
        menuSaveFailed = false;
        if (bluetoothResetConfirmation && bluetoothItem == BluetoothItem::Toggle) {
            showBluetoothResetConfirmation(false);
            return;
        }
        switch (bluetoothItem) {
        case BluetoothItem::Toggle: {
            const bool enabled = !bluetoothEnabled;
            menuSaveFailed = !servicesSetBluetoothEnabled(enabled);
            if (menuSaveFailed) break;
            bluetoothEnabled = enabled;
            if (enabled) {
                advertisingRequested = true;
            } else {
                connectionAllowed = false;
                secure = false;
                awaitingKey = false;
                BLEDevice::getAdvertising()->stop();
                if (connected) server->disconnect(server->getConnId());
            }
            break;
        }
        case BluetoothItem::ClearPairings:
            if (!bluetoothResetAvailable()) {
                menuSaveFailed = true;
            } else if (!bluetoothResetConfirmation) {
                showBluetoothResetConfirmation(true);
            } else {
                char token[17];
                snprintf(token, sizeof(token), "%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
                if (!notifyFrame(String("{\"type\":\"unpair.prepare\",\"request_id\":\"") + token + "\"}\n", epoch)) {
                    menuSaveFailed = true;
                    break;
                }
                resetRequest = token;
                resetEpoch = epoch;
                resetRequestedAt = now;
                setView(View::Home);
                transcriptOffset = 0;
                shownText = "Waiting for Meerkat...";
            }
            break;
        case BluetoothItem::PairComputer:
            if (!bluetoothEnabled || unpairPending) {
                menuSaveFailed = true;
                break;
            }
            xSemaphoreTake(pairingMutex, portMAX_DELAY);
            buddyPairing.begin(now);
            pairingSeconds = BuddyPairing::WindowMs / 1000;
            pairingWindow = true;
            connectionAllowed = false;
            passkey = -1;
            secure = false;
            xSemaphoreGive(pairingMutex);
            if (connected) server->disconnect(server->getConnId());
            setView(View::Home);
            break;
#ifndef BUDDY_WAVESHARE_AMOLED_216
        case BluetoothItem::Back: setView(View::Menu); break;
#endif
        case BluetoothItem::Count: break;
        }
        dirty = true;
    };
    auto selectVolume = [&] {
        switch (volumeItem) {
        case VolumeItem::Increase:
        case VolumeItem::Decrease:
            menuSaveFailed = !servicesStepVolume(volumeItem == VolumeItem::Increase);
            if (!menuSaveFailed && negotiated) {
                notifyFrame(String("{\"type\":\"volume.state\",\"volume\":") +
                            servicesVolume() + "}\n", epoch);
            }
            dirty = true;
            break;
#ifndef BUDDY_WAVESHARE_AMOLED_216
        case VolumeItem::Back: setView(View::Menu); break;
#endif
        case VolumeItem::Exit: setView(View::Home); break;
        case VolumeItem::Count: break;
        }
    };
    auto cycleMainScreens = [&](int direction) {
        const uint8_t current = view == View::Home ? UsageHomeScreen : usageAgent;
        const auto next = nextUsageScreen(usageAvailable, current, direction);
        if (next == UsageHomeScreen) setView(View::Home);
        else {
            setView(View::Usage);
            usageAgent = next;
            dirty = true;
        }
    };
#ifdef BUDDY_WAVESHARE_AMOLED_216
    auto revealSettingsSelection = [&](int row) {
        using namespace WaveshareLayout;
        const int top = row * SettingsRowHeight;
        auto& offset = settingsScroll();
        offset = std::clamp(offset, std::max(0, top + SettingsRowHeight - SettingsContent.height), top);
    };
#endif
    auto nextScreen = [&] {
        playKeyCue(1800);
        switch (view) {
        case View::Home:
        case View::Usage:
            cycleMainScreens(1);
            break;
        case View::Menu:
            menuItem = static_cast<MenuItem>((static_cast<int>(menuItem) + 1) %
                                            static_cast<int>(MenuItem::Count));
#ifdef BUDDY_WAVESHARE_AMOLED_216
            touchSelectedRow = -1;
            revealSettingsSelection(static_cast<int>(menuItem));
#endif
            menuSaveFailed = false;
            dirty = true;
            break;
        case View::Bluetooth:
            bluetoothItem = static_cast<BluetoothItem>((static_cast<int>(bluetoothItem) + 1) %
                (bluetoothResetConfirmation ? BluetoothResetItemCount : static_cast<int>(BluetoothItem::Count)));
#ifdef BUDDY_WAVESHARE_AMOLED_216
            touchSelectedRow = -1;
            revealSettingsSelection(static_cast<int>(bluetoothItem));
#endif
            menuSaveFailed = false;
            dirty = true;
            break;
        case View::Volume:
            volumeItem = static_cast<VolumeItem>((static_cast<int>(volumeItem) + 1) %
                                                static_cast<int>(VolumeItem::Count));
#ifdef BUDDY_WAVESHARE_AMOLED_216
            touchSelectedRow = -1;
            revealSettingsSelection(static_cast<int>(volumeItem) + 1);
#endif
            menuSaveFailed = false;
            dirty = true;
            break;
        case View::About:
            setView(View::Home);
            break;
        }
    };
    auto switchUsageAgent = [&](int step) {
        if (view != View::Usage || usageAgent == NoUsageAgent) return;
        auto next = nextUsageAgent(usageAvailable, usageAgent + step, step);
        if (next == NoUsageAgent) {
            next = nextUsageAgent(usageAvailable, step > 0 ? 0 : UsageAgentCount - 1, step);
        }
        if (next != usageAgent) {
            usageAgent = next;
            dirty = true;
        }
    };
    enum class ControlSource { Key, Touch };
    auto openMenu = [&] {
        if (view == View::Menu) return;
#ifdef BUDDY_WAVESHARE_AMOLED_216
        if (view == View::Home || view == View::Usage) {
            menuReturnView = view;
            menuReturnAgent = usageAgent;
        }
#endif
        playKeyCue(800, 60);
        setView(View::Menu);
    };
#ifdef BUDDY_WAVESHARE_AMOLED_216
    auto closeMenu = [&](ControlSource source) {
        if (source == ControlSource::Key) playKeyCue(800, 60);
        setView(menuReturnView);
        if (view == View::Usage && menuReturnAgent != NoUsageAgent &&
            usageAvailable[menuReturnAgent]) usageAgent = menuReturnAgent;
    };
#endif
    auto confirmSettings = [&](ControlSource source) {
#ifdef BUDDY_WAVESHARE_AMOLED_216
        if (source == ControlSource::Key) touchSelectedRow = -1;
#endif
        const bool changingAudio = (view == View::Menu && menuItem == MenuItem::KeySound) ||
            (view == View::Volume && (volumeItem == VolumeItem::Increase || volumeItem == VolumeItem::Decrease));
        if (source == ControlSource::Key && !changingAudio) playKeyCue(2400);
        if (view == View::Menu) selectMenu();
        else if (view == View::Bluetooth) selectBluetooth();
        else selectVolume();
        if (source == ControlSource::Key && changingAudio) playKeyCue(2400);
    };
    if (!pairing && !screenIdle.blanked() && approvalGeneration == approvalAtStart &&
        requestId.isEmpty() && resetRequest.isEmpty()) {
        if (menuPressed && !(awaitingKey && questionActive && view == View::Home)) {
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
            if (isSettingsView()) {
                playKeyCue(800, 60);
                setView(View::Home);
            } else {
                openMenu();
            }
#elif defined(BUDDY_WAVESHARE_AMOLED_216)
            if (view == View::Menu) closeMenu(ControlSource::Key);
            else openMenu();
#else
            openMenu();
#endif
        } else if (aShort && aCanTap) nextScreen();
        const bool bImmediate = view != View::Home && keyB.wasPressed() && !bReset && !keyA.isPressed();
        if ((bReleased || bImmediate) && bCanTap) {
            if (bImmediate) bReset = true;
            switch (view) {
            case View::Menu:
            case View::Bluetooth:
            case View::Volume: confirmSettings(ControlSource::Key); break;
            case View::Usage: playKeyCue(2400); switchUsageAgent(1); break;
            case View::About: playKeyCue(2400); break;
            case View::Home:
                playKeyCue(2400);
                if (!awaitingKey) {
                    transcriptOffset = transcriptOffset >= transcriptMaxOffset ? 0 :
                        std::min(transcriptOffset + TextCanvasHeight / 2, transcriptMaxOffset);
                    dirty = true;
                }
                break;
            }
        }
    }

    static uint32_t lastMotionSample = 0;
    static int faceDownSamples = 0;
    const bool canNap = !pairing && !awaitingKey && requestId.isEmpty() &&
                       view == View::Home;
    if (now - lastMotionSample >= 20) {
        lastMotionSample = now;
        float x, y, z;
        if (Board::readAccel(x, y, z)) {
            const bool down = z < -0.7f && std::fabs(x) < 0.4f && std::fabs(y) < 0.4f;
            if (canNap && down && (napping || !screenIdle.blanked())) {
                faceDownSamples = std::min(20, faceDownSamples + 1);
            } else {
                faceDownSamples = std::max(-10, faceDownSamples - 1);
            }
            if (!napping && faceDownSamples >= 15 && canNap) {
                napping = true;
                display.setBrightness(8);
                dirty = true;
            }
            if (canNap && !napping && !screenIdle.blanked() &&
                shakeGesture.sample(now, x, y, z)) {
                dizzy = true;
                dizzyUntil = now + 2400;
                dirty = true;
            }
        }
    }
    if (napping && (!canNap || faceDownSamples <= -8 || keyA.wasPressed() || keyB.wasPressed())) {
        napping = false;
        faceDownSamples = 0;
        wakeScreen(now);
        if (!revealAfterDraw && !screenIdle.blanked()) display.setBrightness(ScreenBrightness);
        dirty = true;
    }
    if (dizzy && (awaitingKey || static_cast<int32_t>(now - dizzyUntil) >= 0)) {
        dizzy = false;
        dirty = true;
    }
#ifdef BUDDY_WAVESHARE_AMOLED_216
    if (view == touchView && approvalGeneration == approvalAtStart && requestId.isEmpty() && resetRequest.isEmpty()) {
        switch (touchResult.action) {
        case InputAction::ExitUsage:
            if (view == View::Usage) setView(View::Home);
            else closeMenu(ControlSource::Touch);
            break;
        case InputAction::NextScreen: cycleMainScreens(1); break;
        case InputAction::PreviousScreen: cycleMainScreens(-1); break;
        case InputAction::Back:
            if (view == View::Menu) closeMenu(ControlSource::Touch);
            else if (view == View::Bluetooth && bluetoothResetConfirmation) showBluetoothResetConfirmation(false);
            else setView(View::Menu);
            break;
        case InputAction::Confirm:
            if (touchResult.row < 0 || touchResult.row == touchSelectedRow) confirmSettings(ControlSource::Touch);
            break;
        case InputAction::SelectRow:
            touchSelectedRow = touchResult.row;
            menuSaveFailed = false;
            dirty = true;
            if (view == View::Menu) {
                menuItem = static_cast<MenuItem>(touchResult.row);
            } else if (view == View::Bluetooth) {
                bluetoothItem = static_cast<BluetoothItem>(touchResult.row);
            } else {
                volumeItem = static_cast<VolumeItem>(touchResult.row);
                if (volumeItem == VolumeItem::Increase || volumeItem == VolumeItem::Decrease) {
                    confirmSettings(ControlSource::Touch);
                }
            }
            break;
        case InputAction::Scroll: {
            const bool settings = isSettingsView();
            int& offset = settings ? settingsScroll() : view == View::Usage ? usageScroll : transcriptOffset;
            const int limit = settings ? settingsScrollMax() : view == View::Usage ? usageScrollMax : transcriptMaxOffset;
            const int next = std::clamp(offset + touchResult.scroll, 0, limit);
            if (next != offset) {
                offset = next;
                dirty = true;
            }
            break;
        }
        default: break;
        }
    }
#endif
    const bool shouldBlank = (powerBlank && !awaitingKey) ||
        screenIdle.shouldBlank(now, pairing || awaitingKey);
    if (pairing && view != View::Home) setView(View::Home);
    if (showHeart && millis() - heartStarted >= 3000) showHeart = false;
    if (shouldBlank) {
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
        display.setBrightness(0);
#elif defined(BUDDY_WAVESHARE_AMOLED_216)
        display.sleep();
#else
        Board::sleepDisplay();
#endif
        screenIdle.blank();
        revealAfterDraw = false;
    }
    if (!screenIdle.blanked()) {
        if (view == View::Usage && usageAgent != NoUsageAgent) {
            const auto& page = usagePages[usageAgent];
            const uint64_t elapsed = esp_timer_get_time() / 1000 - page.receivedAtMs;
            if (usageAgent == AgyAgent && agyCountdowns.update(page.sampledAt, elapsed)) dirty = true;
            const int fiveHour = resetMinutes(page.fiveHourReset, page.sampledAt, elapsed);
            const int week = resetMinutes(page.weekReset, page.sampledAt, elapsed);
            if (fiveHour != fiveHourMinutes || week != weekMinutes) {
                fiveHourMinutes = fiveHour;
                weekMinutes = week;
                dirty = true;
            }
        }
        if (questionPageDue(now)) dirty = true;
        if (dirty.exchange(false)) {
            draw();
            if (revealAfterDraw) {
                revealAfterDraw = false;
                display.setBrightness(napping ? 8 : ScreenBrightness);
            }
        } else if (pairingCountdownChanged && pairingWindow) {
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
            draw();
#else
            drawText();
#endif
        }
    }
    if (!screenIdle.blanked() && (passkey < 0 || pairingWindow) && !napping &&
        view == View::Home && !(questionActive && awaitingKey)) {
        buddyTick(currentPetState());
    }
    const bool mainScreen = view == View::Usage ||
        (view == View::Home && !awaitingKey && requestId.isEmpty());
    const bool wantUsage = negotiated && secure && mainScreen && !pairing && !screenIdle.blanked();
    if (wantUsage != usageSubscribed) {
        usageSubscribed = wantUsage;
        if (wantUsage && !usageReceived) {
            usageLoading = true;
            if (view == View::Usage) dirty = true;
        }
        if (negotiated && secure) {
            notifyFrame(wantUsage ? "{\"type\":\"usage.open\"}\n" :
                                    "{\"type\":\"usage.close\"}\n", epoch);
        }
    }
    const uint8_t visible = wantUsage && showUsage() ? usageAgent : NoUsageAgent;
    int64_t recentReset = 0;
    if (visible < UsageAgentCount) {
        const auto& page = usagePages[visible];
        const int64_t elapsedMs = esp_timer_get_time() / 1000 - page.receivedAtMs;
        const int64_t cutoff = page.sampledAt + elapsedMs / 1000 - 5;
        auto consider = [&](int64_t reset) {
            if (page.sampledAt > 0 && reset <= cutoff) recentReset = std::max(recentReset, reset);
        };
        if (visible == AgyAgent) {
            for (auto reset : agyCountdowns.at) consider(reset);
        } else {
            consider(page.fiveHourReset);
            consider(page.weekReset);
        }
    }
    if (visibleUsageChecks.due(visible, now, recentReset)) {
        constexpr const char* agents[] = {"codex", "claude", "agy"};
        notifyFrame(String("{\"type\":\"usage.visible\",\"agent\":\"") + agents[visible] + "\"}\n", epoch);
    }
    if (advertisingRequested.exchange(false) && bluetoothEnabled && !connected &&
        !resettingBluetooth && !changeIdentityAfterUnpair) {
        BLEDevice::getAdvertising()->start();
    }
    if (!bluetoothEnabled && ble_gap_adv_active()) BLEDevice::getAdvertising()->stop();
    if (screenIdle.blanked() && !rxOverflow) {
        // Wake as soon as a BLE frame arrives. The timeout keeps buttons and
        // the IMU polled at the motion sampling interval.
        Message next{};
        xQueuePeek(messages, &next, pdMS_TO_TICKS(20));
    } else {
        delay(5);
    }
}
