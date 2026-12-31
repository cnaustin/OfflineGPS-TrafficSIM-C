/**
 * <summary>
 * Cross-platform Win32/POSIX serial NMEA 0183 parser ($GPRMC/$GNRMC, $GPGGA/$GNGGA)
 * and circular route simulator for the Hackberry Pi CM5 Offline GPS Tracker.
 * </summary>
 * <author>Christina Austin</author>
 * <date>12/30/2026</date>
 */
#include "gps.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
static HANDLE serialHandle = INVALID_HANDLE_VALUE; /* Win32 COM port handle */
#else
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
static int serialFd = -1;                          /* POSIX tty file descriptor */
#endif

static bool isSimMode = true;                      /* True when running simulator */
static unsigned int simTimerMs = 0;                /* Elapsed ms since last sim step */
static double simAngleRad = 0.0;                   /* Current simulator loop angle */
static char nmeaLine[128];                         /* Line buffer for incoming NMEA */
static size_t nmeaIdx = 0;                         /* Write index inside nmeaLine */

/**
 * <summary>Formats host OS local time and MM/DD/YYYY date into GpsState.</summary>
 * <param name="state">Pointer to active GpsState struct.</param>
 */
static void update_local_time(GpsState *state) {
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);

    if(lt != NULL) {
        strftime(state->localTimeStr, sizeof(state->localTimeStr), "%I:%M:%S %p", lt);
        strftime(state->localDateStr, sizeof(state->localDateStr), "%m/%d/%Y", lt);
    }
}

/**
 * <summary>Converts NMEA DDMM.MMMM coordinate and N/S/E/W hemisphere to signed decimal degrees.</summary>
 * <param name="raw">NMEA coordinate value (e.g., 3326.9040).</param>
 * <param name="hemi">Hemisphere character ('N', 'S', 'E', or 'W').</param>
 * <returns>Signed decimal degrees.</returns>
 */
static double nmea_to_decimal(double raw, char hemi) {
    int deg = (int)(raw / 100.0);                   /* Extract whole degrees */
    double min = raw - (deg * 100.0);               /* Extract fractional minutes */
    double dec = deg + (min / 60.0);

    if(hemi == 'S' || hemi == 'W')
        dec = -dec;

    return dec;
}

/**
 * <summary>Splits a comma-delimited NMEA sentence in place without skipping empty fields.</summary>
 * <param name="line">Mutable NMEA string buffer.</param>
 * <param name="fields">Output array of field pointers.</param>
 * <param name="maxFields">Capacity of fields array.</param>
 * <returns>Number of fields parsed.</returns>
 */
static int split_nmea_fields(char *line, char *fields[], int maxFields) {
    int count = 0;
    char *star = strchr(line, '*');                 /* Strip trailing *CS checksum */

    if(star != NULL)
        *star = '\0';

    fields[count++] = line;

    for(char *c = line; *c != '\0' && count < maxFields; c++) {
        if(*c == ',') {
            *c = '\0';
            fields[count++] = c + 1;
        }
    }
    return count;
}

/**
 * <summary>Parses a complete NMEA 0183 line ($GPRMC/$GNRMC or $GPGGA/$GNGGA).</summary>
 * <param name="line">Null-terminated NMEA sentence.</param>
 * <param name="state">Pointer to GpsState to update.</param>
 */
static void parse_nmea_sentence(char *line, GpsState *state) {
    char *f[20];
    int n = split_nmea_fields(line, f, 20);

    /* Recommended Minimum sentence: position, speed (knots), and course over ground */
    if(n >= 9 && (strcmp(f[0], "$GPRMC") == 0 || strcmp(f[0], "$GNRMC") == 0)) {
        if(f[2][0] == 'A') {                        /* 'A' = Active fix, 'V' = Void */
            state->hasFix = true;
            state->latitude = nmea_to_decimal(atof(f[3]), f[4][0]);
            state->longitude = nmea_to_decimal(atof(f[5]), f[6][0]);
            state->speedMph = atof(f[7]) * 1.15078; /* Convert knots to MPH */

            if(f[8][0] != '\0')
                state->headingDeg = atof(f[8]);
        }
        else {
            state->hasFix = false;
        }
    }
    /* Global Positioning System Fix Data: fix quality and active satellite count */
    else if(n >= 8 && (strcmp(f[0], "$GPGGA") == 0 || strcmp(f[0], "$GNGGA") == 0)) {
        int fixQual = atoi(f[6]);                   /* 0 = Invalid, 1 = GPS, 2 = DGPS */
        state->hasFix = (fixQual > 0);
        state->satellites = atoi(f[7]);

        if(state->hasFix && f[2][0] != '\0' && f[4][0] != '\0') {
            state->latitude = nmea_to_decimal(atof(f[2]), f[3][0]);
            state->longitude = nmea_to_decimal(atof(f[4]), f[5][0]);
        }
    }
}

/**
 * <summary>Opens COM/tty serial port at 9600 8N1 or activates simulator mode.</summary>
 * <param name="portName">Serial port name (e.g., "COM3" or "/dev/ttyACM0").</param>
 * <param name="baudRate">Serial baud rate (9600 default).</param>
 * <param name="simulate">True to run simulator instead of hardware serial.</param>
 * <returns>True on success; false if serial port fails to open.</returns>
 */
bool gps_init(const char *portName, int baudRate, bool simulate) {
    (void)baudRate;
    isSimMode = simulate;

    if(isSimMode || portName == NULL) {
        isSimMode = true;
        return true;
    }

#ifdef _WIN32
    char fullPort[32];
    snprintf(fullPort, sizeof(fullPort), "\\\\.\\%s", portName);
    serialHandle = CreateFileA(fullPort, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);

    if(serialHandle == INVALID_HANDLE_VALUE)
        return false;

    DCB dcb = {0};
    dcb.DCBlength = sizeof(dcb);
    GetCommState(serialHandle, &dcb);
    dcb.BaudRate = CBR_9600;
    dcb.ByteSize = 8;
    dcb.StopBits = ONESTOPBIT;
    dcb.Parity = NOPARITY;
    SetCommState(serialHandle, &dcb);

    COMMTIMEOUTS timeouts = {0};
    timeouts.ReadIntervalTimeout = MAXDWORD;
    SetCommTimeouts(serialHandle, &timeouts);
    return true;
#else
    serialFd = open(portName, O_RDONLY | O_NOCTTY | O_NONBLOCK);

    if(serialFd < 0)
        return false;

    struct termios tty;
    memset(&tty, 0, sizeof(tty));
    tcgetattr(serialFd, &tty);
    cfsetispeed(&tty, B9600);
    tty.c_cflag |= (CLOCAL | CREAD | CS8);
    tcsetattr(serialFd, TCSANOW, &tty);
    return true;
#endif
}

/**
 * <summary>Polls incoming serial bytes into NMEA lines or advances the simulated route.</summary>
 * <param name="state">Pointer to active GpsState struct.</param>
 * <param name="deltaMs">Milliseconds elapsed since previous frame.</param>
 */
void gps_update(GpsState *state, unsigned int deltaMs) {
    update_local_time(state);

    if(isSimMode) {
        simTimerMs += deltaMs;

        if(simTimerMs >= 100) {
            simTimerMs = 0;
            simAngleRad += 0.015;

            double prevLat = state->latitude;
            double prevLon = state->longitude;

            state->latitude = 33.448400 + 0.0045 * sin(simAngleRad);
            state->longitude = -112.074000 + 0.0045 * cos(simAngleRad);
            state->speedMph = 14.2;
            state->satellites = 9;
            state->hasFix = true;

            double heading = atan2(state->longitude - prevLon, state->latitude - prevLat) * (180.0 / 3.14159265);
            state->headingDeg = (heading < 0.0) ? heading + 360.0 : heading;
        }
        return;
    }

    /* Non-blocking serial read of incoming NMEA ASCII characters */
    char rxBuf[256];
    int bytesRead = 0;

#ifdef _WIN32
    DWORD winRead = 0;
    if(serialHandle != INVALID_HANDLE_VALUE && ReadFile(serialHandle, rxBuf, sizeof(rxBuf), &winRead, NULL))
        bytesRead = (int)winRead;
#else
    if(serialFd >= 0) {
        ssize_t posRead = read(serialFd, rxBuf, sizeof(rxBuf));
        if(posRead > 0)
            bytesRead = (int)posRead;
    }
#endif

    for(int i = 0; i < bytesRead; i++) {
        char ch = rxBuf[i];

        if(ch == '$') {
            nmeaIdx = 0;                            /* Start of new NMEA sentence */
            nmeaLine[nmeaIdx++] = ch;
        }
        else if(ch == '\r' || ch == '\n') {
            if(nmeaIdx > 6) {
                nmeaLine[nmeaIdx] = '\0';
                parse_nmea_sentence(nmeaLine, state);
            }
            nmeaIdx = 0;
        }
        else if(nmeaIdx > 0 && nmeaIdx < sizeof(nmeaLine) - 1) {
            nmeaLine[nmeaIdx++] = ch;
        }
    }
}

/**
 * <summary>Closes any open Windows HANDLE or POSIX serial file descriptor.</summary>
 */
void gps_cleanup(void) {
#ifdef _WIN32
    if(serialHandle != INVALID_HANDLE_VALUE) {
        CloseHandle(serialHandle);
        serialHandle = INVALID_HANDLE_VALUE;
    }
#else
    if(serialFd >= 0) {
        close(serialFd);
        serialFd = -1;
    }
#endif
}
