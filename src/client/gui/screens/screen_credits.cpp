// End credits: shown once per world, the first time the player goes home
// through the exit portal after killing the Ender Dragon. Scrolls the logo,
// a short closing text and the credits; hold X to speed up, O or START to skip.
// The text is our own (not the Java End Poem); Turkish is in data/lang/tr.txt.
#include <pspctrl.h>
#include <pspgu.h>

#include "client/gui/screens/screen.h"
#include "client/gui/hud.h"
#include "gpu/sprite.h"
#include "gpu/font.h"
#include "platform/time.h"
#include "platform/audio/sound.h"

bool g_creditsOpen = false;
static float s_scroll = 0.0f;
static float s_last = 0.0f;
static bool  s_fast = false;

enum { C_WHITE = 0xFFFFFFFFu, C_GRAY = 0xFFAAAAAAu, C_YELLOW = 0xFF55FFFFu, C_AQUA = 0xFFFFFF55u };

struct CreditLine { const char* text; unsigned int color; int big; };

static const CreditLine LINES[] = {
    { "You have defeated the Ender Dragon.", C_WHITE, 0 },
    { "The End is quiet once more.", C_WHITE, 0 },
    { "", 0, 0 },
    { "The egg rests above the portal,", C_GRAY, 0 },
    { "and the way home lies open.", C_GRAY, 0 },
    { "", 0, 0 },
    { "Every block you placed,", C_GRAY, 0 },
    { "every cave you lit,", C_GRAY, 0 },
    { "every night you survived", C_GRAY, 0 },
    { "led you here.", C_GRAY, 0 },
    { "", 0, 0 },
    { "But this is not really the end.", C_WHITE, 0 },
    { "The world is still out there,", C_WHITE, 0 },
    { "endless and waiting.", C_WHITE, 0 },
    { "Go home and build something new.", C_WHITE, 0 },
    { "", 0, 0 },
    { "", 0, 0 },
    { "CREDITS", C_YELLOW, 1 },
    { "", 0, 0 },
    { "Minecraft", C_AQUA, 0 },
    { "Mojang Studios", C_WHITE, 0 },
    { "Original game by Markus Persson", C_GRAY, 0 },
    { "", 0, 0 },
    { "Pocket Edition", C_AQUA, 0 },
    { "Mojang Studios", C_WHITE, 0 },
    { "", 0, 0 },
    { "PSP Port", C_AQUA, 0 },
    { "MCPSP", C_WHITE, 0 },
    { "", 0, 0 },
    { "Extended Edition", C_AQUA, 0 },
    { "Orkun Tarlac\xb4", C_WHITE, 0 },   /* \xb4 = dotless i in the font */
    { "", 0, 0 },
    { "Sounds and Textures", C_AQUA, 0 },
    { "Mojang Studios", C_WHITE, 0 },
    { "", 0, 0 },
    { "Special Thanks", C_AQUA, 0 },
    { "Everyone who plays this port", C_WHITE, 0 },
    { "", 0, 0 },
    { "", 0, 0 },
    { "", 0, 0 },
    { "Thank you for playing!", C_YELLOW, 1 },
};
static const int NLINES = (int)(sizeof(LINES) / sizeof(LINES[0]));

static const float SPEED = 22.0f;     // screen pixels per second
static const float LOGO_GAP = 30.0f;

void creditsOpen() {
    extern bool g_invOpen, g_craftOpen, g_armorOpen, g_furnaceOpen, g_enchOpen, g_tradeOpen;
    g_invOpen = g_craftOpen = g_armorOpen = g_furnaceOpen = g_enchOpen = g_tradeOpen = false;
    chestClose();
    g_creditsOpen = true;
    s_scroll = 0.0f;
    s_last = nowSeconds();
    s_fast = false;
}

static float lineH(const Font& f, int big) { return (f.lineHeight + 3) * UI_SCALE * (big ? 2.0f : 1.0f); }

struct CreditsScreen : Screen {
    float total(MenuState& s) {
        float h = 272.0f + (s.haveLogo ? s.logo.realH + LOGO_GAP : 0.0f);
        for (int i = 0; i < NLINES; i++) h += lineH(s.font, LINES[i].big);
        return h;
    }
    void renderBackground(MenuState&) {
        sceGuDisable(GU_DEPTH_TEST);
        guiFillGradient(0.0f, 0.0f, 480.0f, 272.0f, 0xFF140A0Au, 0xFF0A0505u);
    }
    void renderContent(MenuState& s) {
        float now = nowSeconds();
        float dt = now - s_last; s_last = now;
        if (dt > 0.1f) dt = 0.1f;
        s_scroll += dt * SPEED * (s_fast ? 5.0f : 1.0f);
        // Stop with "Thank you for playing!" in the middle, then close.
        float stopAt = total(s) - 272.0f / 2.0f - lineH(s.font, 1);
        if (s_scroll > stopAt + SPEED * 6.0f) { g_creditsOpen = false; return; }
        float scroll = s_scroll < stopAt ? s_scroll : stopAt;

        sceGuDisable(GU_DEPTH_TEST);
        float y = 272.0f - scroll;
        if (s.haveLogo) {
            Texture& logo = s.logo;
            float lw = (float)logo.realW, lh = (float)logo.realH;
            if (y + lh > 0.0f && y < 272.0f) {
                textureBind(&logo);
                spriteDraw(&logo, (480.0f - lw) / 2.0f, y, lw, lh,
                           0, 0, (float)logo.realW, (float)logo.realH, 0xFFFFFFFFu);
            }
            y += lh + LOGO_GAP;
        }
        if (s.haveFont) {
            for (int i = 0; i < NLINES; i++) {
                float h = lineH(s.font, LINES[i].big);
                if (LINES[i].text[0] && y + h > 0.0f && y < 272.0f) {
                    float sc = UI_SCALE * (LINES[i].big ? 2.0f : 1.0f);
                    float tw = fontTextWidth(&s.font, LINES[i].text) * sc;
                    // Big lines shrink to fit (Turkish "thank you" is long).
                    while (sc > UI_SCALE && tw > 464.0f) { sc -= 1.0f; tw = fontTextWidth(&s.font, LINES[i].text) * sc; }
                    fontDrawTextShadow(&s.font, (480.0f - tw) / 2.0f, y, LINES[i].text, LINES[i].color, sc);
                }
                y += h;
            }
        }
        // Soft fade at the top and bottom edges, as in Java's credits.
        guiFillGradient(0.0f, 0.0f, 480.0f, 24.0f, 0xFF0A0505u, 0x000A0505u);
        guiFillGradient(0.0f, 248.0f, 480.0f, 24.0f, 0x000A0505u, 0xFF0A0505u);
        sceGuEnable(GU_DEPTH_TEST);
    }
    void handleInput(MenuState&, unsigned int pressed, unsigned int held) {
        s_fast = (held & PSP_CTRL_CROSS) != 0;
        if (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) {
            soundPlay("random.click", 1.0f, 1.0f);
            g_creditsOpen = false;
        }
    }
};

static CreditsScreen s_creditsScreen;
Screen& creditsScreen() { return s_creditsScreen; }
