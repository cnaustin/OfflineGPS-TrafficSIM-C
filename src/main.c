/**
 * <summary>
 * 720x720 SDL2 main loop for the Hackberry Pi CM5 Offline GPS Tracker.
 * Renders cached offline map tiles, live breadcrumb trail, centered heading
 * marker, touch zoom controls, and bottom coordinate/local-time HUD bar.
 * </summary>
 * <author>Christina Austin</author>
 * <date>12/30/2026</date>
 */
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>
#include "gps.h"
#include "map_tiles.h"
#include "gpx.h"

#define WINDOW_WIDTH  720                          /* Native Hackberry Pi CM5 width */
#define WINDOW_HEIGHT 720                          /* Native Hackberry Pi CM5 height */
#define HUD_HEIGHT    140                          /* Bottom status bar height */
#define MAP_HEIGHT    (WINDOW_HEIGHT - HUD_HEIGHT) /* Top map viewport height (580 px) */
#define MAX_TRAIL_PTS 2048                         /* Maximum stored breadcrumb points */

/**
 * <summary>Renders an anti-aliased UTF-8 string at (x, y) using SDL2_ttf.</summary>
 * <param name="renderer">SDL2 renderer.</param>
 * <param name="font">TrueType font handle.</param>
 * <param name="text">UTF-8 string.</param>
 * <param name="x">Left X pixel.</param>
 * <param name="y">Top Y pixel.</param>
 * <param name="color">RGBA color.</param>
 */
static void draw_text(SDL_Renderer *renderer, TTF_Font *font, const char *text, int x, int y, SDL_Color color) {
    if(font == NULL || text == NULL)
        return;

    SDL_Surface *surf = TTF_RenderText_Blended(font, text, color);

    if(surf != NULL) {
        SDL_Texture *tex = SDL_CreateTextureFromSurface(renderer, surf);
        SDL_Rect dst = {x, y, surf->w, surf->h};
        SDL_RenderCopy(renderer, tex, NULL, &dst);
        SDL_DestroyTexture(tex);
        SDL_FreeSurface(surf);
    }
}

/**
 * <summary>Draws centered red dot, translucent accuracy halo, and heading pointer.</summary>
 * <param name="renderer">SDL2 renderer.</param>
 * <param name="cx">Center X pixel.</param>
 * <param name="cy">Center Y pixel.</param>
 * <param name="headingDeg">Compass bearing in degrees (0 = North).</param>
 */
static void draw_marker(SDL_Renderer *renderer, int cx, int cy, double headingDeg) {
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 220, 45, 45, 55);

    for(int r = 18; r <= 32; r++) {
        for(int a = 0; a < 360; a += 4) {
            double rad = a * 3.14159265 / 180.0;
            SDL_RenderDrawPoint(renderer, cx + (int)(cos(rad) * r), cy + (int)(sin(rad) * r));
        }
    }

    SDL_SetRenderDrawColor(renderer, 225, 40, 40, 255);

    for(int dy = -12; dy <= 12; dy++) {
        for(int dx = -12; dx <= 12; dx++) {
            if(dx * dx + dy * dy <= 144)
                SDL_RenderDrawPoint(renderer, cx + dx, cy + dy);
        }
    }

    double hRad = (headingDeg - 90.0) * 3.14159265 / 180.0;
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderDrawLine(renderer, cx, cy, cx + (int)(cos(hRad) * 26.0), cy + (int)(sin(hRad) * 26.0));
}

/**
 * <summary>Application entry point; runs 60 FPS GPS tracking and UI loop.</summary>
 * <param name="argc">CLI argument count.</param>
 * <param name="argv">CLI arguments (--port, --gpx).</param>
 * <returns>0 on clean exit, or 1 if SDL2 fails to initialize.</returns>
 */
int main(int argc, char *argv[]) {
    bool useSim = true;
    const char *portName = "COM3";
    const char *gpxPath = "data/route.gpx";
    static GeoPoint gpxRoute[8192];
    int gpxCount = 0;
    bool showGpx = false;

    for(int i = 1; i < argc; i++) {
        if(strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            portName = argv[++i];
            useSim = false;
        }
        else if(strcmp(argv[i], "--gpx") == 0 && i + 1 < argc) {
            gpxPath = argv[++i];
        }
    }

    if(SDL_Init(SDL_INIT_VIDEO) != 0)
        return 1;

    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    TTF_Init();

    SDL_Window *window = SDL_CreateWindow("Offline GPS Tracker Simulator (C)",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_SHOWN);
    SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

#ifdef _WIN32
    const char *fontPath = "C:\\Windows\\Fonts\\consola.ttf";
#else
    const char *fontPath = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf";
#endif

    TTF_Font *fontLarge = TTF_OpenFont(fontPath, 24);
    TTF_Font *fontSmall = TTF_OpenFont(fontPath, 16);

    /* Initialize GPS serial/simulator backend, SQLite map cache, and GPX overlay */
    gps_init(portName, 9600, useSim);
    map_init(renderer, "data/map.mbtiles");
    gpxCount = gpx_load_file(gpxPath, gpxRoute, 8192);
    showGpx = (gpxCount > 1);

    GpsState gps = {33.448400, -112.074000, 0.0, 0.0, 0, false, "--:--:-- --", "--/--/----"};
    GeoPoint trail[MAX_TRAIL_PTS];                  /* Ring buffer of recorded GPS trackpoints */
    int trailCount = 0;

    int zoom = 15;
    bool running = true;
    unsigned int lastTicks = SDL_GetTicks();

    SDL_Rect zoomInBtn = {WINDOW_WIDTH - 64, 16, 48, 48};
    SDL_Rect zoomOutBtn = {WINDOW_WIDTH - 64, 72, 48, 48};

    while(running) {
        unsigned int now = SDL_GetTicks();
        unsigned int deltaMs = now - lastTicks;
        lastTicks = now;

        SDL_Event e;

        while(SDL_PollEvent(&e)) {
            if(e.type == SDL_QUIT)
                running = false;
            else if(e.type == SDL_KEYDOWN) {
                if(e.key.keysym.sym == SDLK_ESCAPE)
                    running = false;
                else if(e.key.keysym.sym == SDLK_c)
                    trailCount = 0;
                else if(e.key.keysym.sym == SDLK_g && gpxCount > 1)
                    showGpx = !showGpx;
                else if((e.key.keysym.sym == SDLK_EQUALS || e.key.keysym.sym == SDLK_PLUS) && zoom < 18)
                    zoom++;
                else if(e.key.keysym.sym == SDLK_MINUS && zoom > 4)
                    zoom--;
            }
            else if(e.type == SDL_MOUSEBUTTONDOWN) {
                int mx = e.button.x, my = e.button.y;

                if(mx >= zoomInBtn.x && mx <= zoomInBtn.x + zoomInBtn.w && my >= zoomInBtn.y && my <= zoomInBtn.y + zoomInBtn.h && zoom < 18)
                    zoom++;

                if(mx >= zoomOutBtn.x && mx <= zoomOutBtn.x + zoomOutBtn.w && my >= zoomOutBtn.y && my <= zoomOutBtn.y + zoomOutBtn.h && zoom > 4)
                    zoom--;
            }
        }

        /* Step circular route simulator or parse incoming NMEA 0183 serial sentences */
        gps_update(&gps, deltaMs);

        /* Record new breadcrumb point when position moves by ~2 meters */
        if(gps.hasFix) {
            bool shouldAdd = (trailCount == 0);

            if(!shouldAdd) {
                double dLat = fabs(gps.latitude - trail[trailCount - 1].lat);
                double dLon = fabs(gps.longitude - trail[trailCount - 1].lon);
                shouldAdd = (dLat > 0.00002 || dLon > 0.00002);
            }

            if(shouldAdd) {
                if(trailCount >= MAX_TRAIL_PTS) {
                    memmove(trail, trail + 1, sizeof(GeoPoint) * (MAX_TRAIL_PTS - 1));
                    trailCount = MAX_TRAIL_PTS - 1;
                }
                trail[trailCount].lat = gps.latitude;
                trail[trailCount].lon = gps.longitude;
                trailCount++;
            }
        }

        SDL_RenderClear(renderer);
        map_render(renderer, gps.latitude, gps.longitude, zoom, WINDOW_WIDTH, MAP_HEIGHT);

        /* Draw blue breadcrumb trail behind the centered position marker */
        if(showGpx && gpxCount > 1) { SDL_Color gpxOrange = {255, 130, 0, 210}; map_render_trail(renderer, gpxRoute, gpxCount, gps.latitude, gps.longitude, zoom, WINDOW_WIDTH, MAP_HEIGHT, gpxOrange); }
        SDL_Color trailBlue = {25, 115, 232, 230};
        map_render_trail(renderer, trail, trailCount, gps.latitude, gps.longitude, zoom, WINDOW_WIDTH, MAP_HEIGHT, trailBlue);
        draw_marker(renderer, WINDOW_WIDTH / 2, MAP_HEIGHT / 2, gps.headingDeg);

        SDL_SetRenderDrawColor(renderer, 35, 38, 42, 220);
        SDL_RenderFillRect(renderer, &zoomInBtn);
        SDL_RenderFillRect(renderer, &zoomOutBtn);

        SDL_Color white = {245, 245, 245, 255}, cyan = {80, 220, 245, 255};
        SDL_Color green = {90, 230, 120, 255}, muted = {170, 175, 180, 255};

        draw_text(renderer, fontLarge, "+", zoomInBtn.x + 17, zoomInBtn.y + 10, white);
        draw_text(renderer, fontLarge, "-", zoomOutBtn.x + 17, zoomOutBtn.y + 10, white);

        /* Bottom 140px HUD Bar */
        SDL_Rect hudRect = {0, MAP_HEIGHT, WINDOW_WIDTH, HUD_HEIGHT};
        SDL_SetRenderDrawColor(renderer, 24, 27, 31, 255);
        SDL_RenderFillRect(renderer, &hudRect);

        char latBuf[48], lonBuf[48], statusBuf[64];
        snprintf(latBuf, sizeof(latBuf), "LAT: %10.6f %c", fabs(gps.latitude), (gps.latitude >= 0.0) ? 'N' : 'S');
        snprintf(lonBuf, sizeof(lonBuf), "LON: %10.6f %c", fabs(gps.longitude), (gps.longitude >= 0.0) ? 'E' : 'W');
        snprintf(statusBuf, sizeof(statusBuf), "%s | %d SATS | %.1f MPH | Z%d | %d PTS",
                 useSim ? "SIM MODE" : (gps.hasFix ? "GPS LOCK" : "SEARCHING"), gps.satellites, gps.speedMph, zoom, trailCount);

        draw_text(renderer, fontLarge, latBuf, 20, MAP_HEIGHT + 18, cyan);
        draw_text(renderer, fontLarge, lonBuf, 20, MAP_HEIGHT + 54, cyan);
        draw_text(renderer, fontSmall, statusBuf, 20, MAP_HEIGHT + 98, green);
        draw_text(renderer, fontLarge, gps.localTimeStr, WINDOW_WIDTH - 210, MAP_HEIGHT + 18, white);
        draw_text(renderer, fontSmall, gps.localDateStr, WINDOW_WIDTH - 140, MAP_HEIGHT + 56, muted);

        SDL_RenderPresent(renderer);
    }

    /* Release map textures, serial port, TrueType fonts, and SDL2 subsystems */
    map_cleanup();
    gps_cleanup();
    if(fontLarge != NULL) TTF_CloseFont(fontLarge);
    if(fontSmall != NULL) TTF_CloseFont(fontSmall);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    TTF_Quit();
    IMG_Quit();
    SDL_Quit();
    return 0;
}




