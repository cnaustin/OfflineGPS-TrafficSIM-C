# OfflineGPS-TrafficSIM-C

[![Release](https://img.shields.io/badge/release-v1.0.0-blue)](https://github.com/cnaustin/OfflineGPS-TrafficSIM-C/releases/tag/v1.0.0) [![Language](https://img.shields.io/badge/C-C17%20%2B%20SDL2-00599C)](https://cnaustin.github.io/OfflineGPS-TrafficSIM-C/) [![Platform](https://img.shields.io/badge/platform-Windows-0078D6)](https://github.com/cnaustin/OfflineGPS-TrafficSIM-C#build--run-windows)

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

## Features

* **100% Offline Map Rendering:** Reads `256x256` PNG/JPEG tiles directly from an SQLite `data/map.mbtiles` database using an in-memory SDL2 texture cache.
* **Dual Telemetry Modes:**
  * **Built-In Route Simulator:** Runs a smooth 10 Hz circular route centered on Phoenix, AZ (`33.448400 N, 112.074000 W`) when no serial port is specified.
  * **Live NMEA 0183 USB GPS Receiver:** Parses `$GPRMC`/`$GNRMC` and `$GPGGA`/`$GNGGA` sentences at `9600` baud over a Windows `COM` port (`--port COM3`).
* **GPX 1.1 Course Overlay:** Loads `<trkpt>` and `<rtept>` waypoints from `data/route.gpx` and draws an orange course polyline beneath your blue live breadcrumb trail.
* **Desktop Navigation UI (`720x720`):** Top `720x580` moving-map viewport with clickable `+`/`-` zoom buttons (`Z4-Z18`) and a bottom `140px` high-contrast HUD displaying coordinates, fix status, satellite count, speed (MPH), zoom level, and local date/time.

## Project Structure

```text
OfflineGPS-TrafficSIM-C/
+-- data/
|   +-- map.mbtiles     # Offline SQLite map tile database (gitignored)
|   \-- route.gpx       # Default GPX course overlay
+-- docs/               # Static Doxygen HTML API documentation (GitHub Pages)
+-- images/             # Application screenshots
+-- inc/
|   +-- gps.h           # NMEA 0183 parser & route simulator declarations
|   +-- gpx.h           # GPX 1.1 XML route loader declarations
|   \-- map_tiles.h     # SQLite .mbtiles texture cache & renderer declarations
+-- src/
|   +-- gps.c           # Windows COM port I/O, NMEA sentence parsing, and simulator math
|   +-- gpx.c           # Lightweight GPX trackpoint/routepoint parser
|   +-- main.c          # 720x720 SDL2 main loop, input handling, and HUD rendering
|   \-- map_tiles.c     # Web Mercator projection, TMS Y-flip, and tile blitting
+-- tools/
|   \-- fetch_tiles.c   # Standalone offline map tile downloader (Z2-Z15)
+-- .gitignore          # Excludes compiled binaries, object files, and .mbtiles cache
+-- Doxyfile            # Doxygen HTML documentation configuration
+-- LICENSE             # MIT License
+-- Makefile            # MSYS2 / GCC build configuration
\-- README.md           # Project overview, build instructions, and usage guide
```

## Build & Run (Windows)

### Option 1: Download & Run Prebuilt Windows ZIP (Recommended)

No compiler or MSYS2 installation is required - the release bundle includes two standalone Windows executables alongside the required SDL2/SQLite3 runtime DLLs, `data/map.mbtiles`, and `data/route.gpx`:

* **`gps_tracker.exe` (Main GPS Tracker & Simulator App):** Launches the `720x720` offline map viewer, route simulator, and telemetry HUD. Double-click to run in simulator mode, or run `.\gps_tracker.exe --port COM3` in PowerShell for a live USB GPS dongle.
* **`fetch_tiles.exe` (Offline Map Tile Downloader & Database Builder):** Console utility that connects to Esri ArcGIS Online World Street Map over the internet, creates or updates the SQLite `data/map.mbtiles` database, and populates a 4-tier zoom pyramid (`Z2-Z5` Global, `Z6-Z7` Continental US, `Z8-Z10` Arizona, and `Z11-Z15` Metro Phoenix) while automatically skipping any already-cached tiles. Run it only if you need to rebuild `data/map.mbtiles` from scratch or resume an interrupted download.

1. Download **`OfflineGPS-TrafficSIM-C-v1.0.0-win64.zip`** from the [v1.0.0 GitHub Release](https://github.com/cnaustin/OfflineGPS-TrafficSIM-C/releases/tag/v1.0.0).
2. Right-click the downloaded `.zip` file, choose **Extract All...**, and open the extracted folder.
3. Double-click **`gps_tracker.exe`** to launch the tracker immediately.

> **Why does Windows show a "Windows protected your PC" (SmartScreen) warning?**  
> Because `gps_tracker.exe` and `fetch_tiles.exe` are newly compiled open-source executables without a paid commercial Authenticode code-signing certificate, Windows Defender SmartScreen displays an *"Unknown publisher"* prompt on first launch. To run them, click **More info** and then click **Run anyway** (or right-click the `.exe` -> **Properties** -> check **Unblock** -> **OK** before launching).

### Option 2: Build from Source (MSYS2 UCRT64)

1. **Install dependencies in MSYS2 UCRT64:**
   ```bash
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-SDL2 mingw-w64-ucrt-x86_64-SDL2_image mingw-w64-ucrt-x86_64-SDL2_ttf mingw-w64-ucrt-x86_64-sqlite3
   ```

2. **Compile and launch in PowerShell:**
   ```powershell
   gcc -Wall -Wextra -std=c17 -O2 -Iinc src/main.c src/gps.c src/map_tiles.c src/gpx.c -o gps_tracker.exe -lmingw32 -lSDL2main -lSDL2 -lSDL2_image -lSDL2_ttf -lsqlite3 -lm
   gcc -Wall -Wextra -std=c17 -O2 -Iinc tools/fetch_tiles.c -o fetch_tiles.exe -lsqlite3 -lwininet -lm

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
