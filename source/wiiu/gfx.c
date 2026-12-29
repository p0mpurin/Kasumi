#include "gfx_wiiu.h"
#include "diagnostic.h"

#include <coreinit/cache.h>
#include <gx2/clear.h>
#include <gx2/draw.h>
#include <gx2/mem.h>
#include <gx2/registers.h>
#include <gx2/sampler.h>
#include <gx2/shaders.h>
#include <gx2/surface.h>
#include <gx2/texture.h>
#include <gx2/utils.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <whb/gfx.h>

/* ---- Shaders ------------------------------------------------------------- */

/* There is no free shader compiler for the Wii U's GPU (an AMD R700), so
 * these three are written in its microcode by hand, one instruction a line.
 * Programs are little-endian and start on 256-byte boundaries. */

/* Vertex: position, colour and texture coordinate straight through. */
static const u32 VERTEX_CODE[] = {
    0x00000000, 0x09800000, /* CALL_FS                 R1..R3 = the attributes */
    0x0000A03C, 0x94000688, /* EXP_DONE POS0, R1 */
    0x00014000, 0x13800688, /* EXP      PARAM0, R2     colour */
    0x0001C001, 0x14200908, /* EXP_DONE PARAM1, R3.xy     texture coordinate; END */
};

/* Pixel: the texture's colour times the vertex's. */
static const u32 COLOR_CODE[] = {
    0x00000030, 0x80C00000, /* TEX  1 fetch at 0x180 */
    0x00000020, 0xA00C0000, /* ALU  4 instructions at 0x100 */
    0x00000000, 0x94200688, /* EXP_DONE PIX0, R0; END */
    [64] = 0x00002000, 0x00000090, /* MUL R0.x, R0.x, R1.x */
    0x00802400, 0x20000090,        /* MUL R0.y, R0.y, R1.y */
    0x01002800, 0x40000090,        /* MUL R0.z, R0.z, R1.z */
    0x81802C00, 0x60000090,        /* MUL R0.w, R0.w, R1.w (last) */
    [96] = 0x00010010, 0xF00D1001, 0x10800000, 0x00000000, /* SAMPLE R1, R1.xy, t0, s0 */
};

/* Pixel: NV12 video to RGB. t0 is luma, t1 chroma, C0-C2 the rows of the
 * matrix, each with its offset in w. */
#define DOT4(row) \
    0x00200002 | (row) << 13, 0x00002800 | ((row) == 0 ? 0x10 : 0), \
    0x00A00402 | (row) << 13, 0x20002800 | ((row) == 1 ? 0x10 : 0), \
    0x01200802 | (row) << 13, 0x40002800 | ((row) == 2 ? 0x10 : 0), \
    0x81A00C02 | (row) << 13, 0x60002800
static const u32 VIDEO_CODE[] = {
    0x00000030, 0x80C00400, /* TEX  2 fetches at 0x180 */
    0x00000020, 0xA02C0000, /* ALU  12 instructions at 0x100 */
    0x00000000, 0x94200A88, /* EXP_DONE PIX0, R0.xyz1; END */
    [64] = DOT4(0),         /* DOT4 R0.x, R2, C0 */
    DOT4(1),                /* DOT4 R0.y, R2, C1 */
    DOT4(2),                /* DOT4 R0.z, R2, C2 */
    [96] = 0x00010010, 0xF01FF002, 0x10800000, 0x00000000, /* SAMPLE R2.x___, R1.xy, t0, s0 */
    0x00010110, 0xF00C8E02, 0x10808000, 0x00000000,        /* SAMPLE R2._xyw, R1.xy, t1, s1; its map makes w 1 */
};

static GX2VertexShader g_vertex_shader;
static GX2PixelShader g_color_shader, g_video_shader;
static GX2FetchShader g_fetch_shader;

static void *load_program(const u32 *code, u32 bytes)
{
    u32 *program = memalign(GX2_SHADER_PROGRAM_ALIGNMENT, bytes);
    if (!program) return NULL;
    for (u32 i = 0; i < bytes / 4; ++i) program[i] = __builtin_bswap32(code[i]);
    GX2Invalidate(GX2_INVALIDATE_MODE_CPU_SHADER, program, bytes);
    return program;
}

static bool pixel_shader(GX2PixelShader *shader, const u32 *code, u32 bytes, u32 registers)
{
    memset(shader, 0, sizeof(*shader));
    shader->regs.sq_pgm_resources_ps = registers;
    shader->regs.sq_pgm_exports_ps = 2;
    /* Two interpolated inputs: R0 the colour, R1 the coordinate. */
    shader->regs.spi_ps_in_control_0 = 0x14000002;
    shader->regs.num_spi_ps_input_cntl = 2;
    shader->regs.spi_ps_input_cntls[0] = 0x100;
    shader->regs.spi_ps_input_cntls[1] = 0x101;
    shader->regs.cb_shader_mask = 0xF;
    shader->regs.cb_shader_control = 1;
    shader->regs.db_shader_control = 0x10;
    shader->size = bytes;
    shader->mode = GX2_SHADER_MODE_UNIFORM_REGISTER;
    return (shader->program = load_program(code, bytes)) != NULL;
}

static bool make_shaders(void)
{
    GX2VertexShader *vs = &g_vertex_shader;
    memset(vs, 0, sizeof(*vs));
    vs->regs.sq_pgm_resources_vs = 0x104; /* 4 registers, 1 stack entry */
    vs->regs.spi_vs_out_config = 2;       /* 2 parameters out */
    vs->regs.num_spi_vs_out_id = 1;
    memset(vs->regs.spi_vs_out_id, 0xFF, sizeof(vs->regs.spi_vs_out_id));
    vs->regs.spi_vs_out_id[0] = 0xFFFF0100;
    vs->regs.sq_vtx_semantic_clear = 0xFFFFFFF8;
    vs->regs.num_sq_vtx_semantic = 3;
    for (u32 i = 0; i < 32; ++i) vs->regs.sq_vtx_semantic[i] = i < 3 ? i : 0xFF;
    vs->regs.vgt_vertex_reuse_block_cntl = 0xE;
    vs->regs.vgt_hos_reuse_depth = 0x10;
    vs->size = sizeof(VERTEX_CODE);
    vs->mode = GX2_SHADER_MODE_UNIFORM_REGISTER;
    vs->program = load_program(VERTEX_CODE, sizeof(VERTEX_CODE));

    const GX2AttribStream attributes[3] = {
        { 0, 0, offsetof(GfxVertex, x), GX2_ATTRIB_FORMAT_FLOAT_32_32, GX2_ATTRIB_INDEX_PER_VERTEX, 0,
          GX2_SEL_MASK(GX2_SQ_SEL_X, GX2_SQ_SEL_Y, GX2_SQ_SEL_0, GX2_SQ_SEL_1), GX2_ENDIAN_SWAP_DEFAULT },
        { 1, 0, offsetof(GfxVertex, color), GX2_ATTRIB_FORMAT_UNORM_8_8_8_8, GX2_ATTRIB_INDEX_PER_VERTEX, 0,
          GX2_SEL_MASK(GX2_SQ_SEL_X, GX2_SQ_SEL_Y, GX2_SQ_SEL_Z, GX2_SQ_SEL_W), GX2_ENDIAN_SWAP_DEFAULT },
        { 2, 0, offsetof(GfxVertex, u), GX2_ATTRIB_FORMAT_FLOAT_32_32, GX2_ATTRIB_INDEX_PER_VERTEX, 0,
          GX2_SEL_MASK(GX2_SQ_SEL_X, GX2_SQ_SEL_Y, GX2_SQ_SEL_0, GX2_SQ_SEL_1), GX2_ENDIAN_SWAP_DEFAULT },
    };
    const u32 size = GX2CalcFetchShaderSizeEx(3, GX2_FETCH_SHADER_TESSELLATION_NONE, GX2_TESSELLATION_MODE_DISCRETE);
    void *fetch = memalign(GX2_SHADER_PROGRAM_ALIGNMENT, size);
    if (!fetch) return false;
    GX2InitFetchShaderEx(&g_fetch_shader, fetch, 3, attributes, GX2_FETCH_SHADER_TESSELLATION_NONE,
                         GX2_TESSELLATION_MODE_DISCRETE);
    GX2Invalidate(GX2_INVALIDATE_MODE_CPU_SHADER, fetch, size);

    return vs->program && pixel_shader(&g_color_shader, COLOR_CODE, sizeof(COLOR_CODE), 2) &&
           pixel_shader(&g_video_shader, VIDEO_CODE, sizeof(VIDEO_CODE), 3);
}

/* ---- Textures ------------------------------------------------------------ */

struct GfxTexture {
    GX2Texture gx2;
    bool repeat, changed;
};

static void setup_texture(GX2Texture *texture, unsigned width, unsigned height, GX2SurfaceFormat format, u32 components)
{
    memset(texture, 0, sizeof(*texture));
    texture->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
    texture->surface.use = GX2_SURFACE_USE_TEXTURE;
    texture->surface.width = width;
    texture->surface.height = height;
    texture->surface.depth = 1;
    texture->surface.mipLevels = 1;
    texture->surface.format = format;
    texture->surface.tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
    texture->viewNumMips = 1;
    texture->viewNumSlices = 1;
    texture->compMap = components;
    GX2CalcSurfaceSizeAndAlignment(&texture->surface);
}

GfxTexture *gfx_texture_create(unsigned width, unsigned height, bool rgba)
{
    GfxTexture *texture = calloc(1, sizeof(*texture));
    if (!texture) return NULL;
    setup_texture(&texture->gx2, width, height,
                  rgba ? GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8 : GX2_SURFACE_FORMAT_UNORM_R8,
                  rgba ? GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_B, GX2_SQ_SEL_A)
                       : GX2_COMP_MAP(GX2_SQ_SEL_1, GX2_SQ_SEL_1, GX2_SQ_SEL_1, GX2_SQ_SEL_R));
    GX2Surface *surface = &texture->gx2.surface;
    surface->image = memalign(surface->alignment, surface->imageSize);
    if (!surface->image) {
        free(texture);
        return NULL;
    }
    memset(surface->image, 0, surface->imageSize);
    GX2InitTextureRegs(&texture->gx2);
    texture->changed = true;
    return texture;
}

void gfx_texture_free(GfxTexture *texture)
{
    if (!texture) return;
    free(texture->gx2.surface.image);
    free(texture);
}

u8 *gfx_texture_pixels(GfxTexture *texture, unsigned *stride)
{
    *stride = texture->gx2.surface.pitch * (texture->gx2.surface.format == GX2_SURFACE_FORMAT_UNORM_R8 ? 1 : 4);
    return texture->gx2.surface.image;
}

void gfx_texture_changed(GfxTexture *texture) { texture->changed = true; }
unsigned gfx_texture_width(const GfxTexture *texture) { return texture->gx2.surface.width; }
unsigned gfx_texture_height(const GfxTexture *texture) { return texture->gx2.surface.height; }
void gfx_texture_repeat(GfxTexture *texture) { texture->repeat = true; }

/* ---- Recording ----------------------------------------------------------- */

/* A busy menu frame is some 30,000 vertices (wave patterns, rounded
 * corners, text). */
#define MAX_VERTICES (3 * 65536)
#define MAX_BATCHES 2048

typedef struct {
    const GfxTexture *texture; /* NULL: the video frame */
    int left, top, right, bottom;
    u32 first, count;
} Batch;

static GfxVertex *g_vertices;
static u32 g_vertex_count;
static Batch *g_batches;
static u32 g_batch_count;
static int g_left, g_top, g_right, g_bottom;
static GX2Sampler g_clamp, g_repeat;

static GX2Texture g_luma, g_chroma;
static float g_matrix[3][4];

bool gfx_init(void)
{
    if (!WHBGfxInit()) return false;
    g_vertices = memalign(GX2_VERTEX_BUFFER_ALIGNMENT, MAX_VERTICES * sizeof(*g_vertices));
    g_batches = malloc(MAX_BATCHES * sizeof(*g_batches));
    if (!g_vertices || !g_batches || !make_shaders()) return false;
    GX2InitSampler(&g_clamp, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_LINEAR);
    GX2InitSampler(&g_repeat, GX2_TEX_CLAMP_MODE_WRAP, GX2_TEX_XY_FILTER_MODE_LINEAR);
    return true;
}

void gfx_exit(void)
{
    WHBGfxShutdown();
    free(g_vertex_shader.program);
    free(g_color_shader.program);
    free(g_video_shader.program);
    free(g_fetch_shader.program);
    free(g_vertices);
    free(g_batches);
    g_vertices = NULL;
    g_batches = NULL;
}

float gfx_sharpness(void) { return (float)WHBGfxGetTVColourBuffer()->surface.width / GFX_WIDTH; }

void gfx_begin(void)
{
    g_vertex_count = g_batch_count = 0;
    gfx_clip(0, 0, (int)GFX_WIDTH, (int)GFX_HEIGHT);
}

void gfx_clip(int left, int top, int right, int bottom)
{
    const int width = (int)GFX_WIDTH, height = (int)GFX_HEIGHT;
    g_left = left < 0 ? 0 : left > width ? width : left;
    g_top = top < 0 ? 0 : top > height ? height : top;
    g_right = right < g_left ? g_left : right > width ? width : right;
    g_bottom = bottom < g_top ? g_top : bottom > height ? height : bottom;
}

static GfxVertex *reserve(const GfxTexture *texture, u32 count)
{
    if (g_vertex_count + count > MAX_VERTICES) return NULL;
    Batch *batch = g_batch_count ? &g_batches[g_batch_count - 1] : NULL;
    if (!batch || batch->texture != texture || batch->left != g_left || batch->top != g_top ||
        batch->right != g_right || batch->bottom != g_bottom) {
        if (g_batch_count == MAX_BATCHES) return NULL;
        batch = &g_batches[g_batch_count++];
        *batch = (Batch){ texture, g_left, g_top, g_right, g_bottom, g_vertex_count, 0 };
    }
    GfxVertex *out = g_vertices + g_vertex_count;
    batch->count += count;
    g_vertex_count += count;
    return out;
}

static void put(GfxVertex *out, const GfxVertex *in)
{
    /* The GPU's own units: -1..1, up positive. */
    out->x = in->x * (2.0f / GFX_WIDTH) - 1.0f;
    out->y = 1.0f - in->y * (2.0f / GFX_HEIGHT);
    out->u = in->u;
    out->v = in->v;
    /* UI_RGBA has red in the low byte; in memory it comes first. */
    out->color = __builtin_bswap32(in->color);
}

void gfx_triangles(const GfxTexture *texture, const GfxVertex *vertices, unsigned count)
{
    GfxVertex *out = texture ? reserve(texture, count) : NULL;
    if (!out) return;
    for (unsigned i = 0; i < count; ++i) put(&out[i], &vertices[i]);
}

static const u8 QUAD[6] = { 0, 1, 2, 2, 1, 3 };

void gfx_quad(const GfxTexture *texture, const GfxVertex corners[4])
{
    GfxVertex *out = texture ? reserve(texture, 6) : NULL;
    if (!out) return;
    for (unsigned i = 0; i < 6; ++i) put(&out[i], &corners[QUAD[i]]);
}

/* RGB = M * (Y, Cb, Cr) + offset, for samples read as 0..1. */
static void set_matrix(bool bt709, bool full_range)
{
    const float kr = bt709 ? 0.2126f : 0.299f, kb = bt709 ? 0.0722f : 0.114f, kg = 1.0f - kr - kb;
    const float y = full_range ? 1.0f : 255.0f / 219.0f, c = full_range ? 1.0f : 255.0f / 224.0f;
    const float black = full_range ? 0.0f : 16.0f / 255.0f, grey = 128.0f / 255.0f;
    const float rows[3][3] = {
        { y, 0.0f, 2.0f * (1.0f - kr) * c },
        { y, -2.0f * (1.0f - kb) * kb / kg * c, -2.0f * (1.0f - kr) * kr / kg * c },
        { y, 2.0f * (1.0f - kb) * c, 0.0f },
    };
    for (unsigned i = 0; i < 3; ++i) {
        for (unsigned j = 0; j < 3; ++j) g_matrix[i][j] = rows[i][j];
        g_matrix[i][3] = -rows[i][0] * black - (rows[i][1] + rows[i][2]) * grey;
    }
}

static void video_plane(GX2Texture *texture, const u8 *data, unsigned width, unsigned height, unsigned pitch,
                        GX2SurfaceFormat format, u32 components)
{
    setup_texture(texture, width, height, format, components);
    texture->surface.pitch = pitch;
    texture->surface.imageSize = pitch * height * (format == GX2_SURFACE_FORMAT_UNORM_R8 ? 1 : 2);
    texture->surface.image = (void *)(uintptr_t)data;
    GX2InitTextureRegs(texture);
}

void gfx_video(const GfxVideo *video, float x, float y, float w, float h, float u0, float v0, float u1, float v1)
{
    video_plane(&g_luma, video->luma, video->width, video->height, video->stride, GX2_SURFACE_FORMAT_UNORM_R8,
                GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_0, GX2_SQ_SEL_0, GX2_SQ_SEL_1));
    video_plane(&g_chroma, video->chroma, video->width / 2, video->height / 2, video->stride / 2,
                GX2_SURFACE_FORMAT_UNORM_R8_G8, GX2_COMP_MAP(GX2_SQ_SEL_R, GX2_SQ_SEL_G, GX2_SQ_SEL_0, GX2_SQ_SEL_1));
    set_matrix(video->bt709, video->full_range);
    GfxVertex *out = reserve(NULL, 6);
    if (!out) return;
    const GfxVertex corners[4] = {
        { x, y, u0, v0, 0xFFFFFFFF }, { x + w, y, u1, v0, 0xFFFFFFFF },
        { x, y + h, u0, v1, 0xFFFFFFFF }, { x + w, y + h, u1, v1, 0xFFFFFFFF },
    };
    for (unsigned i = 0; i < 6; ++i) put(&out[i], &corners[QUAD[i]]);
}

/* ---- Drawing ------------------------------------------------------------- */

static void replay(const GX2ColorBuffer *target)
{
    const u32 width = target->surface.width, height = target->surface.height;
    GX2SetShaderMode(GX2_SHADER_MODE_UNIFORM_REGISTER);
    GX2SetFetchShader(&g_fetch_shader);
    GX2SetVertexShader(&g_vertex_shader);
    GX2SetAttribBuffer(0, g_vertex_count * sizeof(*g_vertices), sizeof(*g_vertices), g_vertices);
    GX2SetDepthOnlyControl(FALSE, FALSE, GX2_COMPARE_FUNC_ALWAYS);
    GX2SetCullOnlyControl(GX2_FRONT_FACE_CCW, FALSE, FALSE);
    GX2SetColorControl(GX2_LOGIC_OP_COPY, 0xFF, FALSE, TRUE);
    GX2SetBlendControl(GX2_RENDER_TARGET_0, GX2_BLEND_MODE_SRC_ALPHA, GX2_BLEND_MODE_INV_SRC_ALPHA,
                       GX2_BLEND_COMBINE_MODE_ADD, TRUE, GX2_BLEND_MODE_ONE, GX2_BLEND_MODE_INV_SRC_ALPHA,
                       GX2_BLEND_COMBINE_MODE_ADD);
    const GX2PixelShader *shader = NULL;
    for (u32 i = 0; i < g_batch_count; ++i) {
        const Batch *batch = &g_batches[i];
        const u32 left = (u32)batch->left * width / (u32)GFX_WIDTH, top = (u32)batch->top * height / (u32)GFX_HEIGHT;
        const u32 right = ((u32)batch->right * width + (u32)GFX_WIDTH - 1) / (u32)GFX_WIDTH;
        const u32 bottom = ((u32)batch->bottom * height + (u32)GFX_HEIGHT - 1) / (u32)GFX_HEIGHT;
        if (right <= left || bottom <= top) continue;
        const GX2PixelShader *wanted = batch->texture ? &g_color_shader : &g_video_shader;
        if (wanted != shader) GX2SetPixelShader(shader = wanted);
        if (batch->texture) {
            GX2SetPixelTexture(&batch->texture->gx2, 0);
            GX2SetPixelSampler(batch->texture->repeat ? &g_repeat : &g_clamp, 0);
        } else {
            GX2SetPixelTexture(&g_luma, 0);
            GX2SetPixelTexture(&g_chroma, 1);
            GX2SetPixelSampler(&g_clamp, 0);
            GX2SetPixelSampler(&g_clamp, 1);
            GX2SetPixelUniformReg(0, 12, g_matrix);
        }
        GX2SetScissor(left, top, right - left, bottom - top);
        GX2DrawEx(GX2_PRIMITIVE_MODE_TRIANGLES, batch->count, batch->first, 1);
    }
    /* The next frame's clear, and whoever draws after us, get it all. */
    GX2SetScissor(0, 0, width, height);
}

void gfx_end_with(void (*draw_tv)(void), void (*draw_gamepad)(void))
{
    GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, g_vertices, g_vertex_count * sizeof(*g_vertices));
    for (u32 i = 0; i < g_batch_count; ++i) {
        GfxTexture *texture = (GfxTexture *)(uintptr_t)g_batches[i].texture;
        if (!texture) {
            /* The decoder writes memory itself; only the GPU's cache is old. */
            GX2Invalidate(GX2_INVALIDATE_MODE_TEXTURE, g_luma.surface.image, g_luma.surface.imageSize);
            GX2Invalidate(GX2_INVALIDATE_MODE_TEXTURE, g_chroma.surface.image, g_chroma.surface.imageSize);
        } else if (texture->changed) {
            GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE, texture->gx2.surface.image, texture->gx2.surface.imageSize);
            texture->changed = false;
        }
    }
    WHBGfxBeginRender();
    WHBGfxBeginRenderTV();
    WHBGfxClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    replay(WHBGfxGetTVColourBuffer());
    if (draw_tv) draw_tv();
    WHBGfxFinishRenderTV();
    WHBGfxBeginRenderDRC();
    WHBGfxClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    replay(WHBGfxGetDRCColourBuffer());
    if (draw_gamepad) draw_gamepad();
    WHBGfxFinishRenderDRC();
    WHBGfxFinishRender();
}

void gfx_end(void) { gfx_end_with(NULL, NULL); }
