#include "ui.h"
#include "ui_internal.h"
#include "ui_vita.h"
#include "gfx_wiiu.h"
#include "video_wiiu.h"
#include "system_wiiu.h"
#include "diagnostic.h"
#include "i18n.h"
#include "platform.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <coreinit/memory.h>
#include <math.h>
#include <png.h>
#include <stdlib.h>
#include <string.h>

/* The primitives ui_common.c builds everything from, on gfx_wiiu.h. The
 * views are the Vita's (source/vita/screens.c), so this keeps to ui_vita.h:
 * one 960x544 screen, shown on the TV and the GamePad alike. Art is the same
 * PNGs the 3DS converts to t3x, linked in as they are. */

/* ---- Regions ------------------------------------------------------------- */

static float g_ox, g_oy, g_scale = 1.0f;
static float g_dx, g_dy;
static bool g_on_bottom, g_backdrop_drawn;

#define TX(x) (g_ox + ((x) + g_dx) * g_scale)
#define TY(y) (g_oy + ((y) + g_dy) * g_scale)
#define TS(v) ((v) * g_scale)

void ui_region(float ox, float oy, float scale, float w, float h, bool lower)
{
    g_ox = ox;
    g_oy = oy;
    g_scale = scale;
    g_dx = g_dy = 0.0f;
    g_on_bottom = lower;
    g_backdrop_drawn = false;
    gfx_clip((int)ox, (int)oy, (int)(ox + w * scale + 0.5f), (int)(oy + h * scale + 0.5f));
}

void ui_screen(void)
{
    g_ox = g_oy = g_dx = g_dy = 0.0f;
    g_scale = 1.0f;
    g_on_bottom = false;
    gfx_clip(0, 0, (int)UI_SCREEN_WIDTH, (int)UI_SCREEN_HEIGHT);
}

void ui_offset(float dx, float dy)
{
    g_dx = dx;
    g_dy = dy;
}

/* ---- Art ----------------------------------------------------------------- */

#define PNG(name) extern const unsigned char _binary_##name##_png_start[];
PNG(hero) PNG(mist) PNG(enso) PNG(seal) PNG(seal40) PNG(seal16) PNG(lantern) PNG(discord)
PNG(sec_controls) PNG(sec_picture) PNG(sec_sound) PNG(sec_network) PNG(sec_system) PNG(sec_account)
PNG(no_cover) PNG(grid) PNG(look_ring) PNG(look_dot) PNG(svc_gfn) PNG(svc_xbox) PNG(svc_steam)
PNG(icon_gfn) PNG(icon_xbox) PNG(icon_steam) PNG(cover_bigpicture) PNG(cover_desktop) PNG(hub_backdrop)
PNG(bg_seiji) PNG(bg_sakura) PNG(bg_kin) PNG(bg_ai) PNG(bg_fuji)
PNG(bg_beni) PNG(bg_matcha) PNG(bg_kaki) PNG(bg_sumi) PNG(bg_shiro) PNG(bg_yuki)
PNG(glass_seiji) PNG(glass_sakura) PNG(glass_kin) PNG(glass_ai) PNG(glass_fuji)
PNG(glass_beni) PNG(glass_matcha) PNG(glass_kaki) PNG(glass_sumi) PNG(glass_shiro) PNG(glass_yuki)

static const unsigned char *const ART[UI_IMAGE_COUNT] = {
    _binary_hero_png_start, _binary_mist_png_start, _binary_enso_png_start, _binary_seal_png_start,
    _binary_seal40_png_start, _binary_seal16_png_start, _binary_lantern_png_start, _binary_discord_png_start,
    _binary_sec_controls_png_start, _binary_sec_picture_png_start, _binary_sec_sound_png_start,
    _binary_sec_network_png_start, _binary_sec_system_png_start, _binary_sec_account_png_start,
    _binary_no_cover_png_start, _binary_grid_png_start, _binary_look_ring_png_start, _binary_look_dot_png_start,
    _binary_svc_gfn_png_start, _binary_svc_xbox_png_start, _binary_svc_steam_png_start,
    _binary_icon_gfn_png_start, _binary_icon_xbox_png_start, _binary_icon_steam_png_start,
    _binary_cover_bigpicture_png_start, _binary_cover_desktop_png_start, _binary_hub_backdrop_png_start,
};

static const unsigned char *const WALLPAPERS[UI_THEME_COUNT][2] = {
    { _binary_bg_seiji_png_start, _binary_glass_seiji_png_start },
    { _binary_bg_sakura_png_start, _binary_glass_sakura_png_start },
    { _binary_bg_kin_png_start, _binary_glass_kin_png_start },
    { _binary_bg_ai_png_start, _binary_glass_ai_png_start },
    { _binary_bg_fuji_png_start, _binary_glass_fuji_png_start },
    { _binary_bg_beni_png_start, _binary_glass_beni_png_start },
    { _binary_bg_matcha_png_start, _binary_glass_matcha_png_start },
    { _binary_bg_kaki_png_start, _binary_glass_kaki_png_start },
    { _binary_bg_sumi_png_start, _binary_glass_sumi_png_start },
    { _binary_bg_shiro_png_start, _binary_glass_shiro_png_start },
    { _binary_bg_yuki_png_start, _binary_glass_yuki_png_start },
};

static GfxTexture *g_art[UI_IMAGE_COUNT];
/* White copies of the celadon art, so other themes can recolour it: a tint
 * multiplies here, where citro2d's replaces. */
static GfxTexture *g_mask[UI_IMAGE_COUNT];
static GfxTexture *g_backdrop, *g_glass;
static int g_backdrop_theme = -1;

static bool recolourable(UiImage image)
{
    return image == UI_IMAGE_SEAL || image == UI_IMAGE_SEAL_40 || image == UI_IMAGE_SEAL_16 ||
           image == UI_IMAGE_ENSO || image == UI_IMAGE_LANTERN;
}

/* A linked-in PNG's length: its chunks, up to and with IEND. */
static size_t png_size(const unsigned char *png)
{
    for (size_t at = 8;;) {
        const size_t length = (size_t)png[at] << 24 | (size_t)png[at + 1] << 16 | (size_t)png[at + 2] << 8 | png[at + 3];
        const bool last = !memcmp(png + at + 4, "IEND", 4);
        at += length + 12;
        if (last) return at;
    }
}

static GfxTexture *load_png(const unsigned char *png)
{
    png_image image;
    memset(&image, 0, sizeof(image));
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&image, png, png_size(png))) return NULL;
    image.format = PNG_FORMAT_RGBA;
    GfxTexture *texture = gfx_texture_create(image.width, image.height, true);
    if (texture) {
        unsigned stride;
        u8 *pixels = gfx_texture_pixels(texture, &stride);
        if (!png_image_finish_read(&image, NULL, pixels, (png_int_32)stride, NULL)) {
            gfx_texture_free(texture);
            texture = NULL;
        }
    }
    png_image_free(&image);
    return texture;
}

static GfxTexture *white_copy(GfxTexture *source)
{
    const unsigned w = gfx_texture_width(source), h = gfx_texture_height(source);
    GfxTexture *copy = gfx_texture_create(w, h, true);
    if (!copy) return NULL;
    unsigned in_stride, out_stride;
    const u8 *in = gfx_texture_pixels(source, &in_stride);
    u8 *out = gfx_texture_pixels(copy, &out_stride);
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) {
            u8 *p = out + y * out_stride + x * 4;
            p[0] = p[1] = p[2] = 0xFF;
            p[3] = in[y * in_stride + x * 4 + 3];
        }
    return copy;
}

/* Replaced wallpapers: this frame may have drawn them, so they go once it
 * has been shown. */
static GfxTexture *g_retired[8];

static void retire(GfxTexture *texture)
{
    for (unsigned i = 0; texture && i < sizeof(g_retired) / sizeof(g_retired[0]); ++i)
        if (!g_retired[i]) {
            g_retired[i] = texture;
            return;
        }
}

static void free_retired(void)
{
    for (unsigned i = 0; i < sizeof(g_retired) / sizeof(g_retired[0]); ++i) {
        gfx_texture_free(g_retired[i]);
        g_retired[i] = NULL;
    }
}

void ui_load_wallpaper(UiTheme theme)
{
    if ((int)theme == g_backdrop_theme || theme >= UI_THEME_COUNT) return;
    retire(g_backdrop);
    retire(g_glass);
    g_backdrop = load_png(WALLPAPERS[theme][0]);
    g_glass = load_png(WALLPAPERS[theme][1]);
    g_backdrop_theme = (int)theme;
}

bool ui_glass_ready(void) { return g_on_bottom && g_glass && g_backdrop_drawn; }

static u32 white(float alpha)
{
    const int a = (int)(alpha * 255.0f + 0.5f);
    return UI_RGBA(0xFF, 0xFF, 0xFF, a < 0 ? 0 : a > 255 ? 255 : a);
}

/* Part of a texture (in its pixels) drawn at (x, y) in view units, scaled. */
static void draw_part(const GfxTexture *tex, float x, float y, float tx, float ty, float tw, float th,
                      float sx, float sy, u32 tint)
{
    const float iw = 1.0f / (float)gfx_texture_width(tex), ih = 1.0f / (float)gfx_texture_height(tex);
    const float x0 = TX(x), y0 = TY(y), x1 = x0 + TS(tw * sx), y1 = y0 + TS(th * sy);
    const float u0 = tx * iw, v0 = ty * ih, u1 = (tx + tw) * iw, v1 = (ty + th) * ih;
    gfx_quad(tex, (const GfxVertex[4]){
        { x0, y0, u0, v0, tint }, { x1, y0, u1, v0, tint }, { x0, y1, u0, v1, tint }, { x1, y1, u1, v1, tint } });
}

bool ui_backdrop(void)
{
    if (!g_backdrop) return false;
    draw_part(g_backdrop, 0.0f, 0.0f, 0.0f, 0.0f, gfx_texture_width(g_backdrop),
              gfx_texture_height(g_backdrop), 1.0f, 1.0f, white(1.0f));
    g_backdrop_drawn = true;
    return true;
}

/* The glass image is the wallpaper at half size, blurred: take the part
 * under r and draw it back at twice the size, so it lines up. */
bool ui_glass(UiRect r)
{
    if (!g_glass || !g_on_bottom || !g_backdrop_drawn || r.w < 2.0f || r.h < 2.0f) return false;
    draw_part(g_glass, r.x, r.y, r.x / 2.0f, r.y / 2.0f, r.w / 2.0f, r.h / 2.0f, 2.0f, 2.0f, white(1.0f));
    return true;
}

bool ui_wallpaper(UiRect r)
{
    if (!g_backdrop || r.w < 1.0f || r.h < 1.0f) return false;
    draw_part(g_backdrop, r.x, r.y, r.x, r.y, r.w, r.h, 1.0f, 1.0f, white(1.0f));
    return true;
}

/* The 3DS filters its video picture on the GPU; here the decoder's
 * own output is shown as it is. */
void ui_set_video_look(unsigned sharpen, unsigned color)
{
    (void)sharpen;
    (void)color;
}

static float tex_w(UiImage image) { return (float)gfx_texture_width(g_art[image]); }
static float tex_h(UiImage image) { return (float)gfx_texture_height(g_art[image]); }

bool ui_image(UiImage image, float x, float y, float scale, float alpha)
{
    if (image >= UI_IMAGE_COUNT || !g_art[image]) return false;
    /* The seal, ensō and lantern art is celadon with transparent cut-outs,
     * so other themes recolour it wholesale. */
    const bool recolour = ui_theme() != UI_THEME_SEIJI && recolourable(image) && g_mask[image];
    const GfxTexture *tex = recolour ? g_mask[image] : g_art[image];
    const u32 tint = recolour ? ui_with_alpha(g_ui_accent, (u8)(alpha * 255.0f)) : white(alpha);
    draw_part(tex, floorf(x + 0.5f), floorf(y + 0.5f), 0.0f, 0.0f, tex_w(image), tex_h(image), scale, scale, tint);
    return true;
}

bool ui_image_rotated(UiImage image, float cx, float cy, float scale, float angle, float alpha)
{
    if (image >= UI_IMAGE_COUNT || !g_art[image]) return false;
    const bool recolour = ui_theme() != UI_THEME_SEIJI && image == UI_IMAGE_ENSO && g_mask[image];
    const GfxTexture *tex = recolour ? g_mask[image] : g_art[image];
    const u32 tint = recolour ? ui_with_alpha(g_ui_accent, (u8)(alpha * 255.0f)) : white(alpha);
    const float hw = TS(tex_w(image) * scale) / 2.0f, hh = TS(tex_h(image) * scale) / 2.0f;
    const float s = sinf(angle), c = cosf(angle), x = TX(cx), y = TY(cy);
    gfx_quad(tex, (const GfxVertex[4]){
        { x - hw * c + hh * s, y - hw * s - hh * c, 0.0f, 0.0f, tint },
        { x + hw * c + hh * s, y + hw * s - hh * c, 1.0f, 0.0f, tint },
        { x - hw * c - hh * s, y - hw * s + hh * c, 0.0f, 1.0f, tint },
        { x + hw * c - hh * s, y + hw * s + hh * c, 1.0f, 1.0f, tint } });
    return true;
}

/* A fade from top to bottom, drawn as bands (as on the Vita, so both
 * look alike). flip draws the image upside down, a reflection. */
#define FADE_BANDS 12

static void draw_fade(const GfxTexture *tex, float x, float y, float w, float h, float tx, float ty, float tw,
                      float th, float alpha_top, float alpha_bottom, bool flip)
{
    if (alpha_top >= 1.0f && alpha_bottom >= 1.0f && !flip) {
        draw_part(tex, x, y, tx, ty, tw, th, w / tw, h / th, white(1.0f));
        return;
    }
    for (int band = 0; band < FADE_BANDS; ++band) {
        const float t = ((float)band + 0.5f) / FADE_BANDS;
        const float alpha = alpha_top + (alpha_bottom - alpha_top) * t;
        if (alpha <= 0.004f) continue;
        const float dy = y + h * (float)band / FADE_BANDS, dh = h / FADE_BANDS;
        const float source = flip ? ty + th * (float)(FADE_BANDS - 1 - band) / FADE_BANDS : ty + th * (float)band / FADE_BANDS;
        const float sh = th / FADE_BANDS;
        if (flip) draw_part(tex, x, dy + dh, tx, source, tw, sh, w / tw, -dh / sh, white(alpha));
        else draw_part(tex, x, dy, tx, source, tw, sh, w / tw, dh / sh, white(alpha));
    }
}

bool ui_image_fade(UiImage image, float x, float y, float w, float h, float alpha_top, float alpha_bottom,
                   bool flip)
{
    if (image >= UI_IMAGE_COUNT || !g_art[image] || w < 1.0f || h < 1.0f) return false;
    draw_fade(g_art[image], x, y, w, h, 0.0f, 0.0f, tex_w(image), tex_h(image), alpha_top, alpha_bottom, flip);
    return true;
}

bool ui_image_part(UiImage image, float x, float y, float w, float h, float u0, float v0, float u1, float v1,
                   float alpha)
{
    if (image >= UI_IMAGE_COUNT || !g_art[image] || w < 1.0f || h < 1.0f) return false;
    const float tw = tex_w(image), th = tex_h(image);
    const float pw = tw * (u1 - u0), ph = th * (v1 - v0);
    if (pw <= 0.0f || ph <= 0.0f) return false;
    draw_part(g_art[image], x, y, tw * u0, th * v0, pw, ph, w / pw, h / ph, white(alpha));
    return true;
}

bool ui_icon(UiImage image, float cx, float cy, float size, u32 color)
{
    if (image >= UI_IMAGE_COUNT || !g_art[image]) return false;
    const float scale = size / tex_w(image);
    draw_part(g_art[image], cx - size / 2, cy - size / 2, 0.0f, 0.0f, tex_w(image), tex_h(image), scale, scale, color);
    return true;
}

bool ui_image_tint(UiImage image, float x, float y, float scale, u32 color)
{
    if (image >= UI_IMAGE_COUNT || !g_art[image]) return false;
    const GfxTexture *tex = recolourable(image) && g_mask[image] ? g_mask[image] : g_art[image];
    draw_part(tex, floorf(x + 0.5f), floorf(y + 0.5f), 0.0f, 0.0f, tex_w(image), tex_h(image), scale, scale, color);
    return true;
}

/* A tiling texture anchored to the view, so it lines up wherever it is
 * drawn: the texture repeats, and its coordinates are the view's. */
void ui_texture(UiImage image, float x, float y, float w, float h, u32 color)
{
    if (image >= UI_IMAGE_COUNT || !g_art[image] || w < 1.0f || h < 1.0f) return;
    draw_part(g_art[image], floorf(x + 0.5f), floorf(y + 0.5f), x, y, w, h, 1.0f, 1.0f, color);
}

/* ---- Pictures ------------------------------------------------------------ */

struct UiPicture {
    GfxTexture *tex;
    unsigned width, height;
};

UiPicture *ui_picture_create(unsigned width, unsigned height)
{
    UiPicture *picture = calloc(1, sizeof(*picture));
    if (!picture) return NULL;
    picture->tex = gfx_texture_create(width, height, true);
    if (!picture->tex) {
        free(picture);
        return NULL;
    }
    return picture;
}

bool ui_picture_set(UiPicture *picture, const u32 *pixels, unsigned width, unsigned height, unsigned stride)
{
    if (width > gfx_texture_width(picture->tex) || height > gfx_texture_height(picture->tex)) return false;
    unsigned out_stride;
    u8 *out = gfx_texture_pixels(picture->tex, &out_stride);
    /* 0xRRGGBBAA words are R, G, B, A in memory here, as the texture is. */
    for (unsigned y = 0; y < height; ++y) memcpy(out + y * out_stride, pixels + y * stride, width * 4);
    gfx_texture_changed(picture->tex);
    picture->width = width;
    picture->height = height;
    return true;
}

void ui_picture_free(UiPicture *picture)
{
    if (!picture) return;
    gfx_texture_free(picture->tex);
    free(picture);
}

bool ui_picture_draw(const UiPicture *picture, float x, float y, float scale, float alpha)
{
    if (!picture || !picture->width) return false;
    draw_part(picture->tex, x, y, 0.0f, 0.0f, picture->width, picture->height, scale, scale, white(alpha));
    return true;
}

bool ui_picture_draw_fade(const UiPicture *picture, float x, float y, float scale, float alpha_top,
                          float alpha_bottom, bool flip)
{
    if (!picture || !picture->width) return false;
    draw_fade(picture->tex, x, y, picture->width * scale, picture->height * scale, 0.0f, 0.0f, picture->width,
              picture->height, alpha_top, alpha_bottom, flip);
    return true;
}

/* ---- Shapes -------------------------------------------------------------- */

/* Glyphs and one white block share a texture, so shapes and text go to the
 * GPU together. */
#define ATLAS 1024
#define WHITE_UV (2.0f / ATLAS)
static GfxTexture *g_atlas;

static GfxVertex vertex(float x, float y, u32 color)
{
    return (GfxVertex){ TX(x), TY(y), WHITE_UV, WHITE_UV, color };
}

void ui_rect(float x, float y, float w, float h, u32 color)
{
    ui_gradient_corners(x, y, w, h, color, color, color, color);
}

void ui_gradient_corners(float x, float y, float w, float h, u32 top_left, u32 top_right,
                         u32 bottom_left, u32 bottom_right)
{
    if (w <= 0 || h <= 0) return;
    gfx_quad(g_atlas, (const GfxVertex[4]){ vertex(x, y, top_left), vertex(x + w, y, top_right),
                                            vertex(x, y + h, bottom_left), vertex(x + w, y + h, bottom_right) });
}

void ui_gradient(float x, float y, float w, float h, u32 top, u32 bottom)
{
    ui_gradient_corners(x, y, w, h, top, top, bottom, bottom);
}

void ui_circle(float cx, float cy, float r, u32 color)
{
    if (r <= 0) return;
    /* More sides for larger circles: corners stay under a third of a pixel. */
    int sides = 8 + (int)(TS(r) * 1.2f);
    if (sides > 64) sides = 64;
    GfxVertex v[64 * 3];
    float px = cx + r, py = cy;
    for (int i = 0; i < sides; ++i) {
        const float angle = (float)(i + 1) / (float)sides * 2.0f * (float)M_PI;
        const float nx = cx + r * cosf(angle), ny = cy + r * sinf(angle);
        v[i * 3] = vertex(cx, cy, color);
        v[i * 3 + 1] = vertex(px, py, color);
        v[i * 3 + 2] = vertex(nx, ny, color);
        px = nx;
        py = ny;
    }
    gfx_triangles(g_atlas, v, (unsigned)sides * 3);
}

void ui_triangle(float x0, float y0, float x1, float y1, float x2, float y2, u32 color)
{
    gfx_triangles(g_atlas, (const GfxVertex[3]){ vertex(x0, y0, color), vertex(x1, y1, color), vertex(x2, y2, color) },
                  3);
}

void ui_line(float x0, float y0, float x1, float y1, float thickness, u32 color)
{
    const float dx = x1 - x0, dy = y1 - y0, length = sqrtf(dx * dx + dy * dy);
    if (length <= 0.0f) return;
    /* A quad thickness wide along the line. */
    const float nx = -dy / length * thickness / 2.0f, ny = dx / length * thickness / 2.0f;
    gfx_quad(g_atlas, (const GfxVertex[4]){ vertex(x0 + nx, y0 + ny, color), vertex(x1 + nx, y1 + ny, color),
                                            vertex(x0 - nx, y0 - ny, color), vertex(x1 - nx, y1 - ny, color) });
}

/* ---- Text ---------------------------------------------------------------- */

/* The console's own font, which has Latin and Japanese. Sizes are line
 * heights in view pixels, like the 3DS's. Glyphs are drawn once at the TV's
 * resolution, kept in the atlas and reused. */
static FT_Library g_freetype;
static FT_Face g_font;
static bool g_has_japanese;
/* The line height whose capitals are as tall as the 3DS font's, in ems: the
 * views were laid out around that font. */
static float g_line = 1.2f;
/* A 3DS capital's height, as a share of the line. */
#define CAPITAL 0.60f
/* Where the baseline sits below the top of a line, as a share of it. */
#define FONT_ASCENT 0.80f

typedef struct {
    u32 key; /* 0: free */
    s16 left, top;
    u16 x, y, width, height;
} Glyph;
#define GLYPHS 8192 /* a power of two */
static Glyph g_glyphs[GLYPHS];
static unsigned g_glyph_count;
/* The atlas fills in rows. */
static unsigned g_pen_x, g_pen_y, g_row_height;
static bool g_atlas_full;
/* Advances in font units; 0xFFFF until looked up. */
static u16 *g_advances;

static void clear_atlas(void)
{
    unsigned stride;
    u8 *pixels = gfx_texture_pixels(g_atlas, &stride);
    memset(pixels, 0, stride * ATLAS);
    for (unsigned y = 0; y < 4; ++y) memset(pixels + y * stride, 0xFF, 4);
    gfx_texture_changed(g_atlas);
    memset(g_glyphs, 0, sizeof(g_glyphs));
    g_glyph_count = 0;
    g_pen_x = 6;
    g_pen_y = 0;
    g_row_height = 6;
    g_atlas_full = false;
}

static u32 next_character(const char **text)
{
    const unsigned char *p = (const unsigned char *)*text;
    u32 c = *p++;
    unsigned more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (more) c &= 0x3Fu >> more;
    while (more-- && (*p & 0xC0) == 0x80) c = c << 6 | (*p++ & 0x3F);
    *text = (const char *)p;
    return c;
}

static float advance(u32 c)
{
    if (c > 0xFFFF) c = 0xFFFD;
    if (g_advances[c] == 0xFFFF)
        g_advances[c] = FT_Load_Char(g_font, c, FT_LOAD_NO_SCALE) ? 0 : (u16)g_font->glyph->advance.x;
    return (float)g_advances[c] / (float)g_font->units_per_EM;
}

static const Glyph *glyph(u32 c, unsigned pixels)
{
    const u32 key = pixels << 21 | c;
    unsigned slot = (key * 2654435761u) >> 19;
    for (; g_glyphs[slot].key; slot = (slot + 1) % GLYPHS)
        if (g_glyphs[slot].key == key) return &g_glyphs[slot];
    if (g_atlas_full) return NULL;
    FT_Set_Pixel_Sizes(g_font, 0, pixels);
    if (FT_Load_Char(g_font, c, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT)) return NULL;
    const FT_Bitmap *bitmap = &g_font->glyph->bitmap;
    if (g_pen_x + bitmap->width + 1 > ATLAS) {
        g_pen_x = 0;
        g_pen_y += g_row_height;
        g_row_height = 0;
    }
    if (g_pen_y + bitmap->rows + 1 > ATLAS || g_glyph_count > GLYPHS / 2) {
        /* This frame already uses what is there: start over on the next. */
        g_atlas_full = true;
        return NULL;
    }
    unsigned stride;
    u8 *out = gfx_texture_pixels(g_atlas, &stride);
    for (unsigned y = 0; y < bitmap->rows; ++y)
        memcpy(out + (g_pen_y + y) * stride + g_pen_x, bitmap->buffer + (int)y * bitmap->pitch, bitmap->width);
    gfx_texture_changed(g_atlas);
    g_glyphs[slot] = (Glyph){ key, (s16)g_font->glyph->bitmap_left, (s16)g_font->glyph->bitmap_top,
                              (u16)g_pen_x, (u16)g_pen_y, (u16)bitmap->width, (u16)bitmap->rows };
    ++g_glyph_count;
    g_pen_x += bitmap->width + 1;
    if (bitmap->rows + 1 > g_row_height) g_row_height = bitmap->rows + 1;
    return &g_glyphs[slot];
}

/* TV pixels to a screen pixel, for the glyphs. */
static float raster(void)
{
    const float sharpness = gfx_sharpness();
    return sharpness < 1.0f ? 1.0f : sharpness > 1.5f ? 1.5f : sharpness;
}

/* The em, in whole TV pixels, that gives this line height. Measures use it
 * too, so centred and right-aligned text lines up. */
static unsigned em_pixels(float size)
{
    const float pixels = TS(size) * raster() / g_line + 0.5f;
    return pixels < 4.0f ? 4 : pixels > 400.0f ? 400 : (unsigned)pixels;
}

float ui_text_width(const char *text, float size)
{
    if (!text || !g_font) return 0.0f;
    text = i18n_text(text);
    /* One line, like the 3DS measure. */
    float width = 0.0f;
    while (*text && *text != '\n') width += advance(next_character(&text));
    return width * (float)em_pixels(size) / raster() / g_scale;
}

bool ui_has_japanese(void) { return g_has_japanese; }

float ui_text(float x, float y, float size, u32 color, UiAlign align, const char *text)
{
    if (!text || !text[0] || !g_font) return 0.0f;
    text = i18n_text(text);
    const float width = ui_text_width(text, size);
    if (align == UI_ALIGN_CENTER) x -= width / 2.0f;
    else if (align == UI_ALIGN_RIGHT) x -= width;
    const unsigned em = em_pixels(size);
    const float r = raster(), left = TX(x) * r;
    float pen = left, baseline = floorf((TY(y) + TS(size) * FONT_ASCENT) * r + 0.5f);
    while (*text) {
        const u32 c = next_character(&text);
        if (c == '\n') {
            pen = left;
            baseline += floorf(TS(size) * r + 0.5f);
            continue;
        }
        const Glyph *g = c == ' ' ? NULL : glyph(c, em);
        if (g && g->width) {
            const float gx = floorf(pen + 0.5f) + g->left, gy = baseline - g->top;
            const float x0 = gx / r, y0 = gy / r, x1 = (gx + g->width) / r, y1 = (gy + g->height) / r;
            const float u0 = (float)g->x / ATLAS, v0 = (float)g->y / ATLAS;
            const float u1 = (float)(g->x + g->width) / ATLAS, v1 = (float)(g->y + g->height) / ATLAS;
            gfx_quad(g_atlas, (const GfxVertex[4]){
                { x0, y0, u0, v0, color }, { x1, y0, u1, v0, color }, { x0, y1, u0, v1, color }, { x1, y1, u1, v1, color } });
        }
        pen += advance(c) * (float)em;
    }
    return width;
}

static bool load_font(void)
{
    void *data = NULL;
    uint32_t size = 0;
    if (!OSGetSharedData(OS_SHAREDDATATYPE_FONT_STANDARD, 0, &data, &size) || !data) return false;
    if (FT_Init_FreeType(&g_freetype)) return false;
    if (FT_New_Memory_Face(g_freetype, data, (FT_Long)size, 0, &g_font)) {
        g_font = NULL;
        return false;
    }
    g_advances = malloc(0x10000 * sizeof(*g_advances));
    if (!g_advances) return false;
    memset(g_advances, 0xFF, 0x10000 * sizeof(*g_advances));
    if (!FT_Load_Char(g_font, 'H', FT_LOAD_NO_SCALE) && g_font->glyph->metrics.horiBearingY > 0)
        g_line = (float)g_font->glyph->metrics.horiBearingY / (float)g_font->units_per_EM / CAPITAL;
    g_has_japanese = FT_Get_Char_Index(g_font, 0x971E) != 0;
    return true;
}

/* ---- Frames -------------------------------------------------------------- */

void ui_frame_begin(void)
{
    if (g_atlas_full) clear_atlas();
    gfx_begin();
    ui_screen();
    ui_frame_tick();
    /* Once, after the log opens. */
    static unsigned frames;
    if (++frames == 120)
        diagnostic_log("UI", "TV %.2fx, font line %.2f em, Japanese %s", (double)gfx_sharpness(), (double)g_line,
                       g_has_japanese ? "yes" : "no");
}

/* The GPU gets the whole frame at its end. */
void ui_frame_finish(void) {}

void ui_frame_end(void)
{
    gfx_end();
    free_retired();
}

bool ui_init(void)
{
    /* First of all in main(): the system side comes up here, because the
     * settings are read from the SD card right after this. */
    if (!system_wiiu_start() || !gfx_init()) return false;
    g_atlas = gfx_texture_create(ATLAS, ATLAS, false);
    if (!g_atlas || !load_font()) return false;
    clear_atlas();
    for (int i = 0; i < UI_IMAGE_COUNT; ++i) {
        g_art[i] = load_png(ART[i]);
        if (g_art[i] && recolourable((UiImage)i)) g_mask[i] = white_copy(g_art[i]);
    }
    /* The backdrop grid tiles. */
    if (g_art[UI_IMAGE_GRID]) gfx_texture_repeat(g_art[UI_IMAGE_GRID]);
    /* The video frames too, while memory is whole. */
    video_wiiu_prepare();
    ui_common_init();
    return true;
}

void ui_exit(void)
{
    system_wiiu_leave();
    free_retired();
    for (int i = 0; i < UI_IMAGE_COUNT; ++i) {
        gfx_texture_free(g_art[i]);
        gfx_texture_free(g_mask[i]);
        g_art[i] = g_mask[i] = NULL;
    }
    gfx_texture_free(g_backdrop);
    gfx_texture_free(g_glass);
    gfx_texture_free(g_atlas);
    g_backdrop = g_glass = g_atlas = NULL;
    if (g_font) FT_Done_Face(g_font);
    if (g_freetype) FT_Done_FreeType(g_freetype);
    g_font = NULL;
    g_freetype = NULL;
    free(g_advances);
    g_advances = NULL;
    gfx_exit();
    system_wiiu_stop();
}
