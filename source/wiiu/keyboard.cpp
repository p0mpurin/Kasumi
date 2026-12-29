#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <string>

#include <coreinit/filesystem.h>
#include <coreinit/mcp.h>
#include <nn/swkbd.h>
#include <padscore/kpad.h>
#include <vpad/input.h>

extern "C" {
#include "diagnostic.h"
#include "gfx_wiiu.h"
#include "platform.h"
}

/* The Wii U's own keyboard (nn::swkbd, a C++ library): typing on the
 * GamePad's screen or with any controller, in the console's languages. It
 * speaks UTF-16. */

#define TEXT_MAX 256

static std::u16string to_utf16(const char *text)
{
    std::u16string out;
    const unsigned char *p = (const unsigned char *)(text ? text : "");
    while (*p) {
        uint32_t c = *p++;
        unsigned more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) c &= 0x3Fu >> more;
        while (more-- && (*p & 0xC0) == 0x80) c = c << 6 | (*p++ & 0x3Fu);
        if (c >= 0x10000) {
            out += (char16_t)(0xD800 + ((c - 0x10000) >> 10));
            c = 0xDC00 + ((c - 0x10000) & 0x3FF);
        }
        out += (char16_t)c;
    }
    return out;
}

static std::string to_utf8(const char16_t *text)
{
    std::string out;
    for (; *text; ++text) {
        uint32_t c = *text;
        if (c >= 0xD800 && c < 0xDC00 && text[1] >= 0xDC00 && text[1] < 0xE000)
            c = 0x10000 + ((c - 0xD800) << 10) + (*++text - 0xDC00u);
        if (c < 0x80) {
            out += (char)c;
            continue;
        }
        const int more = c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
        out += (char)((more == 1 ? 0xC0 : more == 2 ? 0xE0 : 0xF0) | c >> (6 * more));
        for (int i = more - 1; i >= 0; --i) out += (char)(0x80 | ((c >> (6 * i)) & 0x3F));
    }
    return out;
}

/* The keyboard's data is the console's region's own. */
static nn::swkbd::RegionType region()
{
    nn::swkbd::RegionType type = nn::swkbd::RegionType::Europe;
    const int mcp = MCP_Open();
    if (mcp < 0) return type;
    alignas(0x40) MCPSysProdSettings settings;
    memset(&settings, 0, sizeof(settings));
    if (MCP_GetSysProdSettings(mcp, &settings) >= 0) {
        switch (settings.product_area) {
        case MCP_REGION_JAPAN: type = nn::swkbd::RegionType::Japan; break;
        case MCP_REGION_USA: type = nn::swkbd::RegionType::USA; break;
        case MCP_REGION_CHINA: type = nn::swkbd::RegionType::China; break;
        case MCP_REGION_KOREA: type = nn::swkbd::RegionType::Korea; break;
        case MCP_REGION_TAIWAN: type = nn::swkbd::RegionType::Taiwan; break;
        default: break;
        }
    }
    MCP_Close(mcp);
    return type;
}

static void draw_tv() { nn::swkbd::DrawTV(); }
static void draw_gamepad() { nn::swkbd::DrawDRC(); }

/* One frame of it; false once it is answered or the app must close. */
static bool frame(bool *confirmed)
{
    if (!plat_main_loop()) return false;
    VPADStatus vpad;
    VPADReadError vpad_error = VPAD_READ_SUCCESS;
    memset(&vpad, 0, sizeof(vpad));
    VPADRead(VPAD_CHAN_0, &vpad, 1, &vpad_error);
    /* Its touches are read from the calibrated point. */
    VPADGetTPCalibratedPoint(VPAD_CHAN_0, &vpad.tpNormal, &vpad.tpNormal);
    KPADStatus kpad[4];
    nn::swkbd::ControllerInfo controllers;
    controllers.vpad = &vpad;
    memset(kpad, 0, sizeof(kpad));
    for (int i = 0; i < 4; ++i) {
        KPADError error = KPAD_ERROR_OK;
        if (KPADReadEx((KPADChan)i, &kpad[i], 1, &error) > 0 && error == KPAD_ERROR_OK) controllers.kpad[i] = &kpad[i];
    }
    nn::swkbd::Calc(controllers);
    if (nn::swkbd::IsNeedCalcSubThreadFont()) nn::swkbd::CalcSubThreadFont();
    if (nn::swkbd::IsNeedCalcSubThreadPredict()) nn::swkbd::CalcSubThreadPredict();
    *confirmed = nn::swkbd::IsDecideOkButton(nullptr);
    const bool answered = *confirmed || nn::swkbd::IsDecideCancelButton(nullptr);
    /* A black screen behind it. */
    gfx_begin();
    gfx_end_with(draw_tv, draw_gamepad);
    return !answered;
}

static bool blank(const char *text)
{
    for (; *text; ++text)
        if (*text != ' ') return false;
    return true;
}

static bool ask(const PlatKeyboard *keyboard, char *text, size_t size)
{
    const std::u16string hint = to_utf16(keyboard->hint), initial = to_utf16(text), ok = to_utf16(keyboard->ok);
    unsigned max = keyboard->max_length ? keyboard->max_length : TEXT_MAX;
    if (max > TEXT_MAX) max = TEXT_MAX;
    if (max > size - 1) max = (unsigned)(size - 1);
    nn::swkbd::AppearArg arg;
    nn::swkbd::ConfigArg &config = arg.keyboardArg.configArg;
    /* An IP address needs the dot, which the number pad lacks by itself. */
    if (keyboard->numbers) {
        config.keyboardMode = nn::swkbd::KeyboardMode::Numpad;
        config.numpadCharLeft = u'.';
    }
    if (!ok.empty()) config.okString = ok.c_str();
    config.showWordSuggestions = keyboard->predictive;
    config.disableNewLine = true;
    arg.inputFormArg.initialText = initial.c_str();
    arg.inputFormArg.hintText = hint.c_str();
    arg.inputFormArg.maxTextLength = (int32_t)max;
    if (!nn::swkbd::AppearInputForm(arg)) return false;
    bool confirmed = false;
    while (frame(&confirmed)) {}
    const char16_t *typed = confirmed ? nn::swkbd::GetInputFormString() : nullptr;
    const std::string result = typed ? to_utf8(typed) : "";
    nn::swkbd::DisappearInputForm();
    /* Let it slide away. */
    bool ignored;
    for (int i = 0; i < 60 && nn::swkbd::GetStateInputForm() != nn::swkbd::State::Hidden; ++i) {
        frame(&ignored);
    }
    if (!confirmed || blank(result.c_str())) return false;
    /* Too long only when the letters take several bytes: cut between two. */
    size_t length = result.size() < size ? result.size() : size - 1;
    while (length < result.size() && length > 0 && ((unsigned char)result[length] & 0xC0) == 0x80) --length;
    memcpy(text, result.data(), length);
    text[length] = '\0';
    return true;
}

extern "C" bool plat_keyboard(const PlatKeyboard *keyboard, char *text, size_t size)
{
    FSClient *client = (FSClient *)memalign(0x40, sizeof(FSClient));
    void *memory = memalign(0x40, nn::swkbd::GetWorkMemorySize(0));
    bool confirmed = false;
    if (client && memory && FSAddClient(client, FS_ERROR_FLAG_NONE) == FS_STATUS_OK) {
        nn::swkbd::CreateArg create;
        create.regionType = region();
        create.workMemory = memory;
        create.fsClient = client;
        if (nn::swkbd::Create(create)) {
            /* Its key sounds need an audio system it can't share. */
            nn::swkbd::MuteAllSound(true);
            confirmed = ask(keyboard, text, size);
            nn::swkbd::Destroy();
        } else {
            diagnostic_log("KEYBOARD", "the system keyboard did not start");
        }
        FSDelClient(client, FS_ERROR_FLAG_NONE);
    }
    free(memory);
    free(client);
    return confirmed;
}
