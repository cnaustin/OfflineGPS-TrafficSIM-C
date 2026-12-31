/**
 * <summary>
 * Public interface for Web Mercator projection, cached SQLite .mbtiles
 * map tile rendering, and GPS breadcrumb/GPX trail rendering via SDL2.
 * </summary>
 * <author>Christina Austin</author>
 * <date>12/30/2026</date>
 */
#ifndef MAP_TILES_H
#define MAP_TILES_H
#include <SDL2/SDL.h>
#include <stdbool.h>

/**
 * <summary>Represents a single geographic waypoint in decimal degrees.</summary>
 */
typedef struct {
    double lat;                                    /* Latitude in decimal degrees */
    double lon;                                    /* Longitude in decimal degrees */
} GeoPoint;

/** <summary>Opens offline .mbtiles SQLite database and initializes LRU cache.</summary> */
bool map_init(SDL_Renderer *renderer, const char *mbtilesPath);

/** <summary>Renders 256x256 cached map tiles centered on (lat, lon).</summary> */
void map_render(SDL_Renderer *renderer, double lat, double lon, int zoom, int viewW, int viewH);

/**
 * <summary>
 * Draws a connected polyline trail of GeoPoints over the map viewport.
 * </summary>
 * <param name="renderer">Active SDL_Renderer.</param>
 * <param name="pts">Array of GeoPoint coordinates.</param>
 * <param name="count">Number of valid points in pts.</param>
 * <param name="centerLat">Current map center latitude.</param>
 * <param name="centerLon">Current map center longitude.</param>
 * <param name="zoom">Current slippy map zoom level.</param>
 * <param name="viewW">Map viewport width in pixels.</param>
 * <param name="viewH">Map viewport height in pixels.</param>
 * <param name="color">RGBA line color for the trail.</param>
 */
void map_render_trail(SDL_Renderer *renderer, const GeoPoint *pts, int count,
                      double centerLat, double centerLon, int zoom,
                      int viewW, int viewH, SDL_Color color);

/** <summary>Releases cached GPU textures and closes SQLite connection.</summary> */
void map_cleanup(void);
#endif
