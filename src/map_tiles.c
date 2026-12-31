/**
 * <summary>
 * Web Mercator projection, SQLite .mbtiles BLOB loader, and 64-slot LRU
 * SDL_Texture cache for smooth 60 FPS offline map rendering.
 * </summary>
 * <author>Christina Austin</author>
 * <date>12/30/2026</date>
 */
#include "map_tiles.h"
#include <SDL2/SDL_image.h>
#include <sqlite3.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define TILE_CACHE_SIZE 64                         /* Holds 64 decoded 256x256 GPU textures */

/**
 * <summary>Represents a single cached map tile texture keyed by (zoom, x, y).</summary>
 */
typedef struct {
    bool valid;                                    /* True when slot holds a live texture */
    int zoom;                                      /* Slippy map zoom level */
    int x;                                         /* XYZ tile column index */
    int y;                                         /* XYZ tile row index */
    unsigned int lastUsed;                         /* Monotonic counter for LRU eviction */
    SDL_Texture *tex;                              /* Cached hardware SDL_Texture pointer */
} CachedTile;

static sqlite3 *db = NULL;                         /* Read-only SQLite .mbtiles handle */
static CachedTile cache[TILE_CACHE_SIZE];          /* Ring/LRU texture cache array */
static unsigned int useClock = 0;                  /* Monotonic access counter */

/**
 * <summary>Converts longitude in degrees to fractional Web Mercator X tile index.</summary>
 * <param name="lon">Longitude in decimal degrees [-180, 180].</param>
 * <param name="zoom">Slippy map zoom level.</param>
 * <returns>Continuous fractional X tile coordinate.</returns>
 */
static double lon_to_tile_x(double lon, int zoom) {
    return (lon + 180.0) / 360.0 * (double)(1 << zoom);
}

/**
 * <summary>Converts latitude in degrees to fractional Web Mercator Y tile index.</summary>
 * <param name="lat">Latitude in decimal degrees [-85.0511, 85.0511].</param>
 * <param name="zoom">Slippy map zoom level.</param>
 * <returns>Continuous fractional Y tile coordinate (XYZ top-left origin).</returns>
 */
static double lat_to_tile_y(double lat, int zoom) {
    double rad = lat * M_PI / 180.0;
    return (1.0 - log(tan(rad) + 1.0 / cos(rad)) / M_PI) / 2.0 * (double)(1 << zoom);
}

/**
 * <summary>Opens the offline .mbtiles SQLite database and clears the texture cache.</summary>
 * <param name="renderer">Active SDL_Renderer (unused during init).</param>
 * <param name="mbtilesPath">File path to data/map.mbtiles.</param>
 * <returns>True if SQLite opened successfully; false otherwise.</returns>
 */
bool map_init(SDL_Renderer *renderer, const char *mbtilesPath) {
    (void)renderer;

    for(int i = 0; i < TILE_CACHE_SIZE; i++) {
        cache[i].valid = false;
        cache[i].tex = NULL;
    }

    if(sqlite3_open_v2(mbtilesPath, &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) {
        if(db != NULL) {
            sqlite3_close(db);
            db = NULL;
        }
        return false;
    }
    return true;
}

/**
 * <summary>Decodes one PNG/JPG tile BLOB from SQLite into a new SDL_Texture.</summary>
 * <param name="renderer">Active SDL_Renderer.</param>
 * <param name="zoom">Map zoom level.</param>
 * <param name="x">XYZ tile column index.</param>
 * <param name="y">XYZ tile row index (flipped to TMS row internally).</param>
 * <returns>Newly created SDL_Texture, or NULL if tile is not in database.</returns>
 */
static SDL_Texture *query_tile_from_db(SDL_Renderer *renderer, int zoom, int x, int y) {
    if(db == NULL)
        return NULL;

    int tmsY = ((1 << zoom) - 1) - y;              /* MBTiles uses flipped TMS Y-axis */
    const char *sql = "SELECT tile_data FROM tiles WHERE zoom_level=? AND tile_column=? AND tile_row=?;";
    sqlite3_stmt *stmt = NULL;

    if(sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
        return NULL;

    sqlite3_bind_int(stmt, 1, zoom);
    sqlite3_bind_int(stmt, 2, x);
    sqlite3_bind_int(stmt, 3, tmsY);

    SDL_Texture *tex = NULL;

    if(sqlite3_step(stmt) == SQLITE_ROW) {
        const void *blob = sqlite3_column_blob(stmt, 0);
        int bytes = sqlite3_column_bytes(stmt, 0);

        if(blob != NULL && bytes > 0) {
            SDL_RWops *rw = SDL_RWFromConstMem(blob, bytes);

            if(rw != NULL) {
                SDL_Surface *surf = IMG_Load_RW(rw, 1);

                if(surf != NULL) {
                    tex = SDL_CreateTextureFromSurface(renderer, surf);
                    SDL_FreeSurface(surf);
                }
            }
        }
    }
    sqlite3_finalize(stmt);
    return tex;
}

/**
 * <summary>Returns a cached SDL_Texture for (zoom, x, y), loading from SQLite on cache miss.</summary>
 * <param name="renderer">Active SDL_Renderer.</param>
 * <param name="zoom">Slippy map zoom level.</param>
 * <param name="x">XYZ tile column index.</param>
 * <param name="y">XYZ tile row index.</param>
 * <returns>Borrowed SDL_Texture pointer owned by the cache, or NULL if unavailable.</returns>
 */
static SDL_Texture *get_cached_tile(SDL_Renderer *renderer, int zoom, int x, int y) {
    useClock++;

    /* 1. Fast path: return existing GPU texture if (zoom, x, y) is already cached */
    for(int i = 0; i < TILE_CACHE_SIZE; i++) {
        if(cache[i].valid && cache[i].zoom == zoom && cache[i].x == x && cache[i].y == y) {
            cache[i].lastUsed = useClock;
            return cache[i].tex;
        }
    }

    /* 2. Cache miss: decode tile from SQLite */
    SDL_Texture *newTex = query_tile_from_db(renderer, zoom, x, y);

    if(newTex == NULL)
        return NULL;

    /* 3. Find an empty slot or evict the least-recently-used (LRU) slot */
    int targetIdx = 0;
    unsigned int oldestUse = cache[0].lastUsed;

    for(int i = 0; i < TILE_CACHE_SIZE; i++) {
        if(!cache[i].valid) {
            targetIdx = i;
            break;
        }
        if(cache[i].lastUsed < oldestUse) {
            oldestUse = cache[i].lastUsed;
            targetIdx = i;
        }
    }

    if(cache[targetIdx].valid && cache[targetIdx].tex != NULL)
        SDL_DestroyTexture(cache[targetIdx].tex);

    cache[targetIdx].valid = true;
    cache[targetIdx].zoom = zoom;
    cache[targetIdx].x = x;
    cache[targetIdx].y = y;
    cache[targetIdx].lastUsed = useClock;
    cache[targetIdx].tex = newTex;
    return newTex;
}

/**
 * <summary>Renders a 5x5 neighborhood of cached 256x256 map tiles centered on (lat, lon).</summary>
 * <param name="renderer">Active SDL_Renderer.</param>
 * <param name="lat">Center latitude in decimal degrees.</param>
 * <param name="lon">Center longitude in decimal degrees.</param>
 * <param name="zoom">Current slippy map zoom level.</param>
 * <param name="viewW">Viewport width in pixels (720).</param>
 * <param name="viewH">Viewport height in pixels (580).</param>
 */
void map_render(SDL_Renderer *renderer, double lat, double lon, int zoom, int viewW, int viewH) {
    double exactX = lon_to_tile_x(lon, zoom);
    double exactY = lat_to_tile_y(lat, zoom);
    int cx = (int)floor(exactX);
    int cy = (int)floor(exactY);
    int offX = (int)((exactX - cx) * 256.0);
    int offY = (int)((exactY - cy) * 256.0);

    SDL_SetRenderDrawColor(renderer, 232, 236, 230, 255);
    SDL_Rect bg = {0, 0, viewW, viewH};
    SDL_RenderFillRect(renderer, &bg);

    /* Render 5x5 tile grid centered on current coordinates using LRU texture cache */
    for(int dx = -2; dx <= 2; dx++) {
        for(int dy = -2; dy <= 2; dy++) {
            SDL_Rect dst = {
                (viewW / 2) - offX + (dx * 256),
                (viewH / 2) - offY + (dy * 256),
                256,
                256
            };
            SDL_Texture *tex = get_cached_tile(renderer, zoom, cx + dx, cy + dy);

            if(tex != NULL) {
                SDL_RenderCopy(renderer, tex, NULL, &dst);
            }
            else {
                SDL_SetRenderDrawColor(renderer, 205, 212, 202, 255);
                SDL_RenderDrawRect(renderer, &dst);
            }
        }
    }
}

/**
 * <summary>Destroys all cached GPU textures and closes the SQLite .mbtiles handle.</summary>
 */
void map_cleanup(void) {
    for(int i = 0; i < TILE_CACHE_SIZE; i++) {
        if(cache[i].valid && cache[i].tex != NULL) {
            SDL_DestroyTexture(cache[i].tex);
            cache[i].tex = NULL;
            cache[i].valid = false;
        }
    }

    if(db != NULL) {
        sqlite3_close(db);
        db = NULL;
    }
}

/**
 * <summary>
 * Projects an array of geographic coordinates onto the 720x580 map viewport
 * and draws a thick connected breadcrumb/GPX trail line.
 * </summary>
 * <param name="renderer">Active SDL_Renderer.</param>
 * <param name="pts">Array of GeoPoint waypoints.</param>
 * <param name="count">Number of points in pts.</param>
 * <param name="centerLat">Current map center latitude.</param>
 * <param name="centerLon">Current map center longitude.</param>
 * <param name="zoom">Current zoom level.</param>
 * <param name="viewW">Viewport width in pixels.</param>
 * <param name="viewH">Viewport height in pixels.</param>
 * <param name="color">RGBA polyline color.</param>
 */
void map_render_trail(SDL_Renderer *renderer, const GeoPoint *pts, int count,
                      double centerLat, double centerLon, int zoom,
                      int viewW, int viewH, SDL_Color color) {
    if(pts == NULL || count < 2)
        return;

    /* Compute center pixel coordinates in global Web Mercator pixel space */
    double centerPxX = lon_to_tile_x(centerLon, zoom) * 256.0;
    double centerPxY = lat_to_tile_y(centerLat, zoom) * 256.0;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);

    for(int i = 1; i < count; i++) {
        int x1 = (viewW / 2) + (int)(lon_to_tile_x(pts[i - 1].lon, zoom) * 256.0 - centerPxX);
        int y1 = (viewH / 2) + (int)(lat_to_tile_y(pts[i - 1].lat, zoom) * 256.0 - centerPxY);
        int x2 = (viewW / 2) + (int)(lon_to_tile_x(pts[i].lon, zoom) * 256.0 - centerPxX);
        int y2 = (viewH / 2) + (int)(lat_to_tile_y(pts[i].lat, zoom) * 256.0 - centerPxY);

        /* Draw 3px-wide line so the route trail stands out clearly on the 4" screen */
        SDL_RenderDrawLine(renderer, x1, y1, x2, y2);
        SDL_RenderDrawLine(renderer, x1 + 1, y1, x2 + 1, y2);
        SDL_RenderDrawLine(renderer, x1, y1 + 1, x2, y2 + 1);
    }
}
