/**
 * <summary>
 * Populates data/map.mbtiles with global world tiles (Z2-Z5), US regional tiles
 * (Z6-Z7), Arizona statewide tiles (Z8-Z10), and Metro Phoenix streets (Z11-Z15).
 * </summary>
 * <author>Christina Austin</author>
 * <date>12/31/2026</date>
 */
#include <windows.h>
#include <wininet.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdbool.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/** <summary>Converts longitude in degrees to clamped XYZ tile X index.</summary> */
static int lon_to_x(double lon, int z) {
    int maxT = (1 << z) - 1;
    int x = (int)floor((lon + 180.0) / 360.0 * (double)(1 << z));
    return (x < 0) ? 0 : (x > maxT ? maxT : x);
}

/** <summary>Converts latitude in degrees to clamped XYZ tile Y index.</summary> */
static int lat_to_y(double lat, int z) {
    int maxT = (1 << z) - 1;
    double rad = lat * M_PI / 180.0;
    int y = (int)floor((1.0 - log(tan(rad) + 1.0 / cos(rad)) / M_PI) / 2.0 * (double)(1 << z));
    return (y < 0) ? 0 : (y > maxT ? maxT : y);
}

/** <summary>Checks whether a tile already exists in data/map.mbtiles.</summary> */
static bool tile_exists(sqlite3 *db, int z, int x, int tmsY) {
    const char *sql = "SELECT 1 FROM tiles WHERE zoom_level=? AND tile_column=? AND tile_row=? LIMIT 1;";
    sqlite3_stmt *stmt = NULL;

    if(sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
        return false;

    sqlite3_bind_int(stmt, 1, z);
    sqlite3_bind_int(stmt, 2, x);
    sqlite3_bind_int(stmt, 3, tmsY);

    bool found = (sqlite3_step(stmt) == SQLITE_ROW);
    sqlite3_finalize(stmt);
    return found;
}

/** <summary>Downloads one ArcGIS World Street Map tile and stores it in MBTiles.</summary> */
static bool fetch_and_store(HINTERNET hInet, sqlite3 *db, int z, int x, int y, bool *skipped) {
    *skipped = false;
    int tmsY = ((1 << z) - 1) - y;

    if(tile_exists(db, z, x, tmsY)) {
        *skipped = true;
        return false;
    }

    char url[256];
    const char *host = "server." "arcgisonline." "com";
    snprintf(url, sizeof(url), "https://%s/ArcGIS/rest/services/World_Street_Map/MapServer/tile/%d/%d/%d", host, z, y, x);

    HINTERNET hUrl = InternetOpenUrlA(hInet, url, NULL, 0, INTERNET_FLAG_RELOAD | INTERNET_FLAG_SECURE, 0);

    if(hUrl == NULL)
        return false;

    unsigned char buf[131072];
    DWORD total = 0, readBytes = 0;

    while(InternetReadFile(hUrl, buf + total, sizeof(buf) - total, &readBytes) && readBytes > 0)
        total += readBytes;

    InternetCloseHandle(hUrl);

    if(total == 0)
        return false;

    const char *sql = "INSERT OR REPLACE INTO tiles (zoom_level, tile_column, tile_row, tile_data) VALUES (?, ?, ?, ?);";
    sqlite3_stmt *stmt = NULL;

    if(sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK)
        return false;

    sqlite3_bind_int(stmt, 1, z);
    sqlite3_bind_int(stmt, 2, x);
    sqlite3_bind_int(stmt, 3, tmsY);
    sqlite3_bind_blob(stmt, 4, buf, (int)total, SQLITE_STATIC);

    bool ok = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return ok;
}

/** <summary>Downloads bounding box tiles for zoom range [zMin, zMax].</summary> */
static void download_box(HINTERNET hInet, sqlite3 *db, int zMin, int zMax,
                         double minLat, double maxLat, double minLon, double maxLon,
                         int *downloaded, int *skippedCount) {
    for(int z = zMin; z <= zMax; z++) {
        int x0 = lon_to_x(minLon, z), x1 = lon_to_x(maxLon, z);
        int y0 = lat_to_y(maxLat, z), y1 = lat_to_y(minLat, z);

        for(int x = x0; x <= x1; x++) {
            for(int y = y0; y <= y1; y++) {
                bool skipped = false;

                if(fetch_and_store(hInet, db, z, x, y, &skipped)) {
                    (*downloaded)++;
                    printf("\rNew: %d | Skipped: %d (Z%d %d/%d)...", *downloaded, *skippedCount, z, x, y);
                    fflush(stdout);
                    Sleep(60);
                }
                else if(skipped) {
                    (*skippedCount)++;
                }
            }
        }
    }
}

int main(void) {
    sqlite3 *db = NULL;

    if(sqlite3_open("data/map.mbtiles", &db) != SQLITE_OK)
        return 1;

    sqlite3_exec(db, "CREATE TABLE IF NOT EXISTS metadata (name TEXT, value TEXT);", NULL, NULL, NULL);
    sqlite3_exec(db, "CREATE TABLE IF NOT EXISTS tiles (zoom_level INTEGER, tile_column INTEGER, tile_row INTEGER, tile_data BLOB);", NULL, NULL, NULL);
    sqlite3_exec(db, "CREATE UNIQUE INDEX IF NOT EXISTS tile_index ON tiles (zoom_level, tile_column, tile_row);", NULL, NULL, NULL);

    HINTERNET hInet = InternetOpenA("HackberryPiCM5-OfflineGPSTracker/1.0 (cnaustin)", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);

    if(hInet == NULL) {
        sqlite3_close(db);
        return 1;
    }

    int downloaded = 0, skippedCount = 0;

    download_box(hInet, db, 2, 5, -85.0, 85.0, -180.0, 180.0, &downloaded, &skippedCount);
    download_box(hInet, db, 6, 7, 24.0, 50.0, -125.0, -66.0, &downloaded, &skippedCount);
    download_box(hInet, db, 8, 10, 31.3, 37.0, -114.8, -109.0, &downloaded, &skippedCount);
    download_box(hInet, db, 11, 15, 33.3200, 33.6400, -112.2600, -111.8800, &downloaded, &skippedCount);

    printf("\nDone! Added %d new tiles (%d already cached) in data/map.mbtiles\n", downloaded, skippedCount);
    InternetCloseHandle(hInet);
    sqlite3_close(db);
    printf("\nPress Enter to exit...");
    getchar();
    return 0;
}
