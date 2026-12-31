# OfflineGPS-TrafficSIM-C

[![Release](https://img.shields.io/badge/release-v1.0.0-blue)](https://github.com/cnaustin/OfflineGPS-TrafficSIM-C/releases/tag/v1.0.0) [![Language](https://img.shields.io/badge/C-C17%20%2B%20SDL2-00599C)](https://cnaustin.github.io/OfflineGPS-TrafficSIM-C/) ![Platform](https://img.shields.io/badge/platform-Windows-0078D6)

A lightweight **Windows C17 + SDL2** offline GPS tracker, NMEA 0183 serial receiver, and route simulator. Renders offline SQLite `.mbtiles` street maps, GPX 1.1 route overlays, a live 2,048-point breadcrumb trail, and a real-time telemetry HUD in a `720x720` desktop window with zero internet dependency.

## Screenshots

### image 1

![image 1](images/image_1.png)

### image 2

![image 2](images/image_2.png)

### image 3

![image 3](images/image_3.png)

### image 4

![image 4](images/image_4.png)

### image 5

![image 5](images/image_5.png)

## Features

* **100% Offline Map Rendering:** Reads `256x256` PNG/JPEG tiles directly from an SQLite `data/map.mbtiles` database using an in-memory SDL2 texture cache.
* **Dual Telemetry Modes:**
  * **Built-In Route Simulator:** Runs a smooth 10 Hz circular route centered on Phoenix, AZ (`33.448400 N, 112.074000 W`) when no serial port is specified.
  * **Live NMEA 0183 USB GPS Receiver:** Parses `$GPRMC`/`$GNRMC` and `$GPGGA`/`$GNGGA` sentences at `9600` baud over a Windows `COM` port (`--port COM3`).
* **GPX 1.1 Course Overlay:** Loads `<trkpt>` and `<rtept>` waypoints from `data/route.gpx` and draws an orange course polyline beneath your blue live breadcrumb trail.
* **Desktop Navigation UI (`720x720`):** Top `720x580` moving-map viewport with clickable `+`/`-` zoom buttons (`Z4-Z18`) and a bottom `140px` high-contrast HUD displaying coordinates, fix status, satellite count, speed (MPH), zoom level, and local date/time.

## Project Structure

```text
Offline GPS TrackerSim in C/
+-- inc/
|   +-- gps.h           # NMEA 0183 parser & route simulator declarations
|   +-- gpx.h           # GPX 1.1 XML route loader declarations
|   \-- map_tiles.h     # SQLite .mbtiles texture cache & renderer declarations
+-- src/
|   +-- main.c          # 720x720 SDL2 main loop, input handling, and HUD rendering
|   +-- gps.c           # Windows COM port I/O, NMEA sentence parsing, and simulator math
|   +-- gpx.c           # Lightweight GPX trackpoint/routepoint parser
|   \-- map_tiles.c     # Web Mercator projection, TMS Y-flip, and tile blitting
+-- tools/              # Offline map tile fetcher and helper utilities
+-- data/
|   +-- map.mbtiles     # Offline SQLite map tile database (gitignored)
|   \-- route.gpx       # Default GPX course overlay
+-- images/             # Application screenshots
\-- Makefile            # MSYS2 / GCC build configuration
```

## Build & Run (Windows - MSYS2 UCRT64)

1. **Install dependencies in MSYS2 UCRT64:**
   ```bash
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-SDL2 mingw-w64-ucrt-x86_64-SDL2_image mingw-w64-ucrt-x86_64-SDL2_ttf mingw-w64-ucrt-x86_64-sqlite3
   ```

2. **Compile and launch in PowerShell:**
   ```powershell
   gcc -Wall -Wextra -std=c17 -O2 -Iinc src/main.c src/gps.c src/map_tiles.c src/gpx.c -o gps_tracker.exe -lmingw32 -lSDL2main -lSDL2 -lSDL2_image -lSDL2_ttf -lsqlite3 -lm

   # Run built-in simulator mode
   .\gps_tracker.exe

   # Run with a live USB GPS dongle and custom GPX overlay
   .\gps_tracker.exe --port COM3 --gpx data/route.gpx
   ```

## Controls

| Input | Action |
| :--- | :--- |
| **`+` / `=`** or **Top-Right `+` Button** | Zoom in (up to `Z18`) |
| **`-`** or **Top-Right `-` Button** | Zoom out (down to `Z4`) |
| **`G`** | Toggle orange GPX route overlay on/off |
| **`C`** | Clear blue live breadcrumb trail |
| **`Esc`** or **Window Close (`X`)** | Exit application cleanly |

## Documentation & Related Projects

* **Live C API Reference (Doxygen HTML):** [https://cnaustin.github.io/OfflineGPS-TrafficSIM-C/](https://cnaustin.github.io/OfflineGPS-TrafficSIM-C/)
* **Python + Pygame Edition:** [OfflineGPS-TrafficSIM-Python](https://github.com/cnaustin/OfflineGPS-TrafficSIM-Python)

## Author

* **Christina Austin** (`cnaustin`) ? 12/31/2026
