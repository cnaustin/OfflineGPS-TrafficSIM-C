/**
 * <summary>
 * Public interface for the zero-dependency GPX 1.1 track and route parser
 * used to load planned courses onto the Hackberry Pi CM5 Offline GPS Tracker.
 * </summary>
 * <author>Christina Austin</author>
 * <date>12/31/2026</date>
 */
#ifndef GPX_H
#define GPX_H

#include "map_tiles.h"

/**
 * <summary>
 * Reads a GPX 1.1 file and extracts all <trkpt> and <rtept> coordinates
 * into a caller-supplied array of GeoPoint structures.
 * </summary>
 * <param name="filePath">Relative or absolute path to the .gpx file on disk.</param>
 * <param name="outPts">Destination array receiving parsed latitude/longitude pairs.</param>
 * <param name="maxPts">Maximum number of waypoints outPts can hold.</param>
 * <returns>Number of waypoints loaded (>= 0), or -1 if the file could not be opened.</returns>
 */
int gpx_load_file(const char *filePath, GeoPoint *outPts, int maxPts);

#endif
