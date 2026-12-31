/**
 * <summary>GPS state struct and serial/simulator interface.</summary>
 * <author>Christina Austin</author>
 * <date>12/30/2026</date>
 */
#ifndef GPS_H
#define GPS_H
#include <stdbool.h>

typedef struct {
    double latitude;          /* Decimal degrees (+N / -S) */
    double longitude;         /* Decimal degrees (+E / -W) */
    double speedMph;          /* Ground speed in MPH */
    double headingDeg;        /* Heading in degrees (0 = North) */
    int satellites;           /* Active satellite count */
    bool hasFix;              /* True when fix is locked */
    char localTimeStr[32];    /* Local time (HH:MM:SS AM/PM) */
    char localDateStr[16];    /* Local date (MM/DD/YYYY) */
} GpsState;

/** <summary>Initializes COM/tty serial port or simulator mode.</summary> */
bool gps_init(const char *portName, int baudRate, bool simulate);

/** <summary>Updates simulated coordinates and local system time.</summary> */
void gps_update(GpsState *state, unsigned int deltaMs);

/** <summary>Closes open serial port handles.</summary> */
void gps_cleanup(void);
#endif
