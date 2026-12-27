#include "gfn_client.h"
#include <jansson.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* What the library code needs from the rest of the app. */
#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
typedef int PlatLock;
#define PLAT_LOCK_INIT 0
static void plat_lock(PlatLock *lock) { assert(!*lock); *lock = 1; }
static void plat_unlock(PlatLock *lock) { assert(*lock); *lock = 0; }
typedef struct { long status; char *body; size_t size; char error[160]; } HttpResponse;
static const char *GFN_UA = "test";
static char g_authorization_header[8300];
static void diagnostic_log(const char *tag, const char *format, ...) { (void)tag; (void)format; }
static const char *i18n_text(const char *text) { return text; }
static bool steam_link_selected(void) { return false; }
static bool xcloud_selected(void) { return false; }
bool provider_is_nvidia(void) { return true; }
void provider_active(GfnProvider *out) { memset(out, 0, sizeof(*out)); }
void provider_base_url(char *out, size_t size) { snprintf(out, size, "https://provider.example"); }
bool gfn_has_session(const GfnClient *client) { (void)client; return true; }
const char *gfn_bearer_token(const GfnClient *client) { (void)client; return "token"; }
static bool refresh_session(GfnClient *client) { (void)client; return true; }
static void copy_json_string(char *out, size_t size, json_t *object, const char *key)
{
    const char *text = json_string_value(json_object_get(object, key));
    snprintf(out, size, "%s", text ? text : "");
}
static void http_response_free(HttpResponse *r) { free(r->body); r->body = NULL; }
static json_t *parse_response(HttpResponse *r, GfnClient *client, const char *operation)
{
    (void)client; (void)operation;
    return json_loadb(r->body, r->size, 0, NULL);
}

static const char *g_pages[4];
static unsigned g_page;
static char g_sent_cursor[4096];
static bool http_request(const char *method, const char *url, const char *agent, const char *const *headers,
                         size_t header_count, const char *body, size_t limit, HttpResponse *r)
{
    (void)method; (void)url; (void)agent; (void)headers; (void)header_count; (void)limit;
    json_t *root = json_loads(body, 0, NULL);
    copy_json_string(g_sent_cursor, sizeof(g_sent_cursor), json_object_get(root, "variables"), "cursor");
    json_decref(root);
    memset(r, 0, sizeof(*r));
    assert(g_page < ARRAY_SIZE(g_pages) && g_pages[g_page]);
    r->status = 200;
    r->size = strlen(g_pages[g_page]);
    r->body = malloc(r->size + 1);
    memcpy(r->body, g_pages[g_page++], r->size + 1);
    return true;
}

#include "gfn_library_under_test.inc"

#define GAME(id, title, status) "{\"id\":\"cms-" id "\",\"title\":\"" title "\",\"variants\":[{\"id\":\"" id \
    "\",\"appStore\":\"STEAM\",\"gfn\":{\"library\":{\"status\":\"" status "\"}}}]}"
#define PAGE(items, info) "{\"data\":{\"apps\":{\"items\":[" items "],\"pageInfo\":{" info "}}}}"
#define LAST "\"hasNextPage\":false"

static void answer(const char *first, const char *second)
{
    memset(g_pages, 0, sizeof(g_pages));
    g_pages[0] = first;
    g_pages[1] = second;
    g_page = 0;
}

int main(void)
{
    GfnClient *client = calloc(1, sizeof(*client));
    assert(client);
    strcpy(client->catalog_vpc, "vpc");
    client->catalog_vpc_expires_at = (int64_t)time(NULL) + 600;

    /* A library saved before the store sync that added game 200. */
    answer(PAGE(GAME("100", "Old Game", "PLATFORM_SYNC"), LAST), NULL);
    assert(fetch_catalog(client, NULL, true) && client->game_count == 1);
    library_remember(client);
    answer(PAGE(GAME("100", "Old Game", "PLATFORM_SYNC"), LAST), NULL);
    assert(fetch_catalog(client, "old", false));
    assert(gfn_in_library(&client->games[0]) && !gfn_library_stale());
    answer(PAGE(GAME("300", "Not Owned", "NOT_OWNED"), LAST), NULL);
    assert(fetch_catalog(client, "not", false));
    assert(!gfn_in_library(&client->games[0]) && !gfn_library_stale());
    answer(PAGE(GAME("200", "New Game", "PLATFORM_SYNC"), LAST), NULL);
    assert(fetch_catalog(client, "new", false));
    assert(gfn_in_library(&client->games[0]) && gfn_library_stale());

    /* A long cursor reaches the next page whole. */
    static char cursor[1001], first[4096];
    memset(cursor, 'c', sizeof(cursor) - 1);
    snprintf(first, sizeof(first), PAGE(GAME("100", "Old Game", "MANUAL"),
             "\"hasNextPage\":true,\"endCursor\":\"%s\""), cursor);
    answer(first, PAGE(GAME("200", "New Game", "PLATFORM_SYNC"), LAST));
    assert(fetch_catalog(client, NULL, true) && client->game_count == 2);
    assert(!strcmp(g_sent_cursor, cursor));

    /* The last game of a full library, every store listed, is still known. */
    for (unsigned i = 0; i < GFN_MAX_GAMES; ++i) {
        GfnGame *game = &client->games[i];
        memset(game, 0, sizeof(*game));
        snprintf(game->app_id, sizeof(game->app_id), "%u", 10000 + i * 10);
        game->variant_count = GFN_MAX_VARIANTS;
        for (unsigned v = 0; v < GFN_MAX_VARIANTS; ++v)
            snprintf(game->variants[v].id, sizeof(game->variants[v].id), "%u", 10000 + i * 10 + v);
    }
    client->game_count = GFN_MAX_GAMES;
    library_remember(client);
    assert(gfn_in_library(&client->games[GFN_MAX_GAMES - 1]));
    free(client);
    puts("GFN library tests passed");
    return 0;
}
