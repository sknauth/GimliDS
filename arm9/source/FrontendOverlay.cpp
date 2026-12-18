#include "FrontendOverlay.h"
#include "MacroMode.h"

#include <nds.h>
#include <libmacro/hotkeys.h>

namespace frontend {
namespace {

static_assert(KEY_A == libmacro::key::A && KEY_B == libmacro::key::B &&
              KEY_SELECT == libmacro::key::Select && KEY_START == libmacro::key::Start &&
              KEY_UP == libmacro::key::Up && KEY_DOWN == libmacro::key::Down &&
              KEY_L == libmacro::key::L && KEY_R == libmacro::key::R &&
              KEY_TOUCH == libmacro::key::Touch && KEY_LID == libmacro::key::Lid);

constexpr int SpriteWidth = 64;
constexpr int SpriteHeight = 32;
constexpr int TilesPerSprite = SpriteWidth * SpriteHeight / 64;
constexpr int Columns = libmacro::PanelWidth / SpriteWidth;
constexpr int Rows = libmacro::PanelHeight / SpriteHeight;
constexpr int OamWords = 128 * 4;
constexpr u16 OamDisabled = 1u << 9;
constexpr u16 OamWide = 1u << 14;
constexpr u16 OamWide64x32 = 3u << 14;
constexpr u16 Colors[] = {
    0, RGB15(3, 5, 9), RGB15(31, 31, 31), RGB15(5, 12, 21), RGB15(17, 18, 19), RGB15(9, 18, 24),
};

struct DisplayState {
    volatile u32 *control;
    volatile u16 *brightness;
    volatile u16 *palette;
    volatile u16 *oam;
    volatile u16 *tileData;
    volatile u8 *bank;
    u32 savedControl;
    u16 savedBrightness;
    u8 savedBank;
    u16 savedOam[OamWords];
    u16 savedPalette[sizeof(Colors) / sizeof(*Colors)];
};

DisplayState state;
volatile bool visible = false;

std::uint32_t Held() { return keysCurrent(); }

void Present(const std::uint8_t *pixels)
{
    swiWaitForVBlank();
    auto *dest = state.tileData;
    for (int spriteY = 0; spriteY < Rows; ++spriteY) {
        for (int spriteX = 0; spriteX < Columns; ++spriteX) {
            for (int tileY = 0; tileY < SpriteHeight; tileY += 8) {
                for (int tileX = 0; tileX < SpriteWidth; tileX += 8) {
                    for (int row = 0; row < 8; ++row) {
                        const auto *src = pixels + (spriteY * SpriteHeight + tileY + row) * libmacro::PanelWidth +
                                          spriteX * SpriteWidth + tileX;
                        // OBJ tiles store four 4-bit pixels in each VRAM halfword.
                        *dest++ = src[0] | (src[1] << 4) | (src[2] << 8) | (src[3] << 12);
                        *dest++ = src[4] | (src[5] << 4) | (src[6] << 8) | (src[7] << 12);
                    }
                }
            }
        }
    }
    *state.control = (state.savedControl & ~DISPLAY_SPRITE_ATTR_MASK) |
                     DISPLAY_SPR_1D_LAYOUT | DISPLAY_SPR_ACTIVE;
}

}

Overlay::Overlay()
{
    // Keep the current lower-screen view in Macro Mode. In dual-screen mode
    // use the sub engine, which already owns the native keyboard and menus.
    const bool sub = !macroMode || (REG_POWERCNT & POWER_SWAP_LCDS);
    visible = true;
    swiWaitForVBlank();

    state.control = sub ? &REG_DISPCNT_SUB : &REG_DISPCNT;
    state.brightness = sub ? &REG_MASTER_BRIGHT_SUB : &REG_MASTER_BRIGHT;
    state.palette = sub ? SPRITE_PALETTE_SUB : SPRITE_PALETTE;
    state.oam = reinterpret_cast<volatile u16 *>(sub ? OAM_SUB : OAM);
    state.tileData = sub ? SPRITE_GFX_SUB : SPRITE_GFX;
    state.bank = sub ? &VRAM_D_CR : &VRAM_E_CR;

    state.savedControl = *state.control;
    state.savedBrightness = *state.brightness;
    state.savedBank = *state.bank;
    *state.control &= ~DISPLAY_SPR_ACTIVE;
    *state.brightness = 0;
    // Neither bank has a native consumer. The original mapping is restored on exit.
    if (sub) vramSetBankD(VRAM_D_SUB_SPRITE);
    else vramSetBankE(VRAM_E_MAIN_SPRITE);

    for (int index = 0; index < OamWords; ++index) state.savedOam[index] = state.oam[index];
    for (int index = 0; index < OamWords; index += 4) state.oam[index] = OamDisabled;
    for (unsigned index = 0; index < sizeof(Colors) / sizeof(*Colors); ++index) {
        state.savedPalette[index] = state.palette[index];
        state.palette[index] = Colors[index];
    }

    for (int row = 0; row < Rows; ++row) {
        for (int column = 0; column < Columns; ++column) {
            const int sprite = row * Columns + column;
            const int x = (256 - libmacro::PanelWidth) / 2 + column * SpriteWidth;
            const int y = (192 - libmacro::PanelHeight) / 2 + row * SpriteHeight;
            state.oam[4 * sprite] = OamWide | y;
            state.oam[4 * sprite + 1] = OamWide64x32 | x;
            state.oam[4 * sprite + 2] = sprite * TilesPerSprite;
        }
    }
}

Overlay::~Overlay()
{
    swiWaitForVBlank();
    *state.control &= ~DISPLAY_SPR_ACTIVE;
    for (int index = 0; index < OamWords; ++index) state.oam[index] = state.savedOam[index];
    for (unsigned index = 0; index < sizeof(Colors) / sizeof(*Colors); ++index)
        state.palette[index] = state.savedPalette[index];
    *state.bank = state.savedBank;
    *state.brightness = state.savedBrightness;
    *state.control = state.savedControl;
    visible = false;
}

const libmacro::MenuUi &Ui()
{
    static const libmacro::MenuUi ui{Held, swiWaitForVBlank, Present};
    return ui;
}

bool Visible() { return visible; }

}
