// Rendering helpers adapted from claude-desktop-buddy (MIT).
// See third_party/claude-desktop-buddy/LICENSE.
#include "buddy.h"
#include "buddy_common.h"
#include "../boards/board.h"
#ifdef BUDDY_WAVESHARE_AMOLED_216
#include "../boards/waveshare_layout.h"
#elif defined(BUDDY_FOLOTOY_AI_PASSPORT)
#include "../boards/passport_layout.h"
#endif
#include <string.h>

static M5Canvas spr(&Board::display());

// Mirrors PersonaState in main.cpp
enum { B_SLEEP, B_IDLE, B_BUSY, B_ATTENTION, B_CELEBRATE, B_DIZZY, B_HEART };

// ──────────────── shared geometry ────────────────
#ifdef BUDDY_WAVESHARE_AMOLED_216
const int BUDDY_CANVAS_W = 272;
static constexpr int PetX = (WaveshareLayout::Width - BUDDY_CANVAS_W) / 2;
static constexpr int PetY = WaveshareLayout::PetY;
static constexpr int PetHeight = WaveshareLayout::TextY - WaveshareLayout::PetY - 2;
static constexpr uint8_t Scale = 2;
#elif defined(BUDDY_FOLOTOY_AI_PASSPORT)
const int BUDDY_CANVAS_W = PassportLayout::PetWidth;
static constexpr int PetX = (PassportLayout::Width - BUDDY_CANVAS_W) / 2, PetY = PassportLayout::PetY;
static constexpr int PetHeight = PassportLayout::PetHeight;
static constexpr uint8_t Scale = 2;
#else
const int BUDDY_CANVAS_W = 135;
static constexpr int PetX = 0, PetY = 20;
static constexpr int PetHeight = 88;
static constexpr uint8_t Scale = 1;
#endif
const int BUDDY_X_CENTER = BUDDY_CANVAS_W / 2;
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
const int BUDDY_Y_BASE   = 18;
#else
const int BUDDY_Y_BASE   = 30;
#endif
const int BUDDY_Y_OVERLAY = 6;
const int BUDDY_CHAR_W   = 6;
const int BUDDY_CHAR_H   = 8;

// ──────────────── shared colors ────────────────
const uint16_t BUDDY_BG     = 0x0000;
const uint16_t BUDDY_HEART  = 0xF810;
const uint16_t BUDDY_DIM    = 0x8410;
const uint16_t BUDDY_YEL    = 0xFFE0;
const uint16_t BUDDY_WHITE  = 0xFFFF;
const uint16_t BUDDY_CYAN   = 0x07FF;
const uint16_t BUDDY_GREEN  = 0x07E0;
const uint16_t BUDDY_PURPLE = 0xA01F;
const uint16_t BUDDY_RED    = 0xF800;
const uint16_t BUDDY_BLUE   = 0x041F;

// ──────────────── shared rendering helpers ────────────────
// Render target indirection: defaults to the sprite, but can retarget to
// M5.Lcd for landscape clock mode (both inherit TFT_eSPI). Coords stay
// fixed — species hardcode BUDDY_X_CENTER/BUDDY_Y_OVERLAY in their
// particle calls, so retargeting position would only move the body.
static lgfx::LGFXBase* _tgt = &spr;
// 2× on home screen, 1× in peek (PET/INFO) and landscape clock. Species
// art is space-padded to a fixed width for alignment at 1×; at 2× we trim
// and re-center per line so the padding doesn't push ink off-screen.
static constexpr uint8_t _scale = Scale;

void buddyPrintLine(const char* line, int yPx, uint16_t color, int xOff) {
  int len = strlen(line);
  if (_scale > 1) {
    while (len && line[len-1] == ' ') len--;
    while (len && *line == ' ')       { line++; len--; }
  }
  int w = len * BUDDY_CHAR_W * _scale;
  int x = BUDDY_X_CENTER - w / 2 + xOff * _scale;
  _tgt->setTextColor(color, BUDDY_BG);
  _tgt->setCursor(x, yPx);
  for (int i = 0; i < len; i++) _tgt->print(line[i]);
}

void buddyPrintSprite(const char* const* lines, uint8_t nLines, int yOffset, uint16_t color, int xOff) {
  _tgt->setTextSize(_scale);
  int yBase = BUDDY_Y_BASE * _scale - (_scale - 1) * 14;
  for (uint8_t i = 0; i < nLines; i++) {
    buddyPrintLine(lines[i], yBase + (yOffset + i * BUDDY_CHAR_H) * _scale, color, xOff);
  }
}

// Species pass 1× coords (relative to BUDDY_X_CENTER / BUDDY_Y_OVERLAY);
// transform here so all 18 species files stay scale-agnostic.
void buddySetCursor(int x, int y) {
  _tgt->setCursor(BUDDY_X_CENTER + (x - BUDDY_X_CENTER) * _scale, y * _scale);
}
void buddySetColor(uint16_t fg)   { _tgt->setTextColor(fg, BUDDY_BG); }
void buddyPrint(const char* s)    { _tgt->setTextSize(_scale); _tgt->print(s); }


extern const Species CAT_SPECIES;
static uint32_t nextTick = 0;
static uint32_t tick = 0;
static uint8_t lastState = 0xff;
static bool ready = false;

bool buddyInit() {
#ifdef BUDDY_FOLOTOY_AI_PASSPORT
    spr.setColorDepth(8);
#else
    spr.setColorDepth(16);
#endif
    ready = spr.createSprite(BUDDY_CANVAS_W, PetHeight) != nullptr;
    spr.setFont(&fonts::Font0);
    spr.setTextWrap(false, false);
    return ready;
}

static bool renderBuddy(uint8_t state) {
    if (state >= 7) state = 1;
    const uint32_t now = millis();
    if (static_cast<int32_t>(now - nextTick) < 0 && lastState == state) return false;
    if (static_cast<int32_t>(now - nextTick) >= 0) {
        nextTick = now + 200;
        ++tick;
    }
    lastState = state;
    spr.fillScreen(TFT_BLACK);
    spr.setTextSize(Scale);
    CAT_SPECIES.states[state](tick);
    return true;
}

void buddyTick(uint8_t state) {
    if (!ready || !renderBuddy(state)) return;
    spr.pushSprite(PetX, PetY);
}

void buddyDraw(uint8_t state, M5Canvas* frame) {
    if (!ready) return;
    renderBuddy(state);
    if (!frame) {
        spr.pushSprite(PetX, PetY);
        return;
    }
#ifdef BUDDY_WAVESHARE_AMOLED_216
    spr.pushSprite(frame, PetX - WaveshareLayout::SideInset, PetY - WaveshareLayout::StatusY);
#elif defined(BUDDY_FOLOTOY_AI_PASSPORT)
    spr.pushSprite(frame, PetX - PassportLayout::SideInset, 0);
#else
    spr.pushSprite(frame, PetX, PetY);
#endif
}
