/**
 * <summary>
 * Implements streaming GPX XML attribute extraction for <trkpt> and <rtept>
 * waypoints without external XML libraries so it compiles identically on
 * Windows (MinGW-w64) and ARM64 Linux (Hackberry Pi CM5).
 * </summary>
 * <author>Christina Austin</author>
 * <date>12/31/2026</date>
 */
#include "gpx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * <summary>
 * Extracts a floating-point XML attribute value (e.g., lat="33.4484") from a tag line.
 * Supports both double-quoted and single-quoted XML attributes.
 * </summary>
 * <param name="tagStart">Pointer to the beginning of the XML tag in the line buffer.</param>
 * <param name="attrPrefix">Attribute name with equals and opening double quote (e.g., "lat=\"").</param>
 * <param name="outVal">Pointer receiving the parsed double value.</param>
 * <returns>True if the attribute was found and converted; false otherwise.</returns>
 */
static bool parse_xml_attr(const char *tagStart, const char *attrPrefix, double *outVal) {
    const char *p = strstr(tagStart, attrPrefix);   /* Search for double-quoted attribute */

    if(p == NULL) {
        /* Build single-quoted fallback prefix (e.g., lat=') if double quotes are absent */
        char altPrefix[16];
        snprintf(altPrefix, sizeof(altPrefix), "%.*s'", (int)(strlen(attrPrefix) - 1), attrPrefix);
        p = strstr(tagStart, altPrefix);
    }

    if(p == NULL)
        return false;                              /* Attribute not present on this tag */

    p += strlen(attrPrefix);                       /* Advance past opening quote to digits */
    *outVal = strtod(p, NULL);                     /* Parse signed decimal degrees */
    return true;
}

/**
 * <summary>
 * Opens a GPX file, scans each line for <trkpt> or <rtept> elements, and
 * populates outPts with parsed latitude and longitude coordinates.
 * </summary>
 * <param name="filePath">Path to the input .gpx file.</param>
 * <param name="outPts">Caller-allocated array of GeoPoint structs.</param>
 * <param name="maxPts">Maximum capacity of outPts.</param>
 * <returns>Total count of waypoints loaded, or -1 if arguments are invalid or file fails to open.</returns>
 */
int gpx_load_file(const char *filePath, GeoPoint *outPts, int maxPts) {
    if(filePath == NULL || outPts == NULL || maxPts <= 0)
        return -1;                                 /* Guard against null pointers or zero buffer */

    FILE *fp = fopen(filePath, "r");               /* Open GPX XML file for sequential reading */

    if(fp == NULL)
        return -1;                                 /* Return -1 when GPX file does not exist */

    char line[1024];                               /* Line buffer for reading GPX XML tags */
    int count = 0;                                 /* Number of valid waypoints parsed so far */

    /* Read file line-by-line until EOF or outPts capacity is reached */
    while(fgets(line, sizeof(line), fp) != NULL && count < maxPts) {
        const char *tag = strstr(line, "<trkpt");  /* Check for GPS trackpoint element */

        if(tag == NULL)
            tag = strstr(line, "<rtept");          /* Fallback check for planned route point */

        if(tag != NULL) {
            double lat = 0.0;
            double lon = 0.0;

            /* Store coordinate pair only when both lat and lon attributes parse cleanly */
            if(parse_xml_attr(tag, "lat=\"", &lat) && parse_xml_attr(tag, "lon=\"", &lon)) {
                outPts[count].lat = lat;
                outPts[count].lon = lon;
                count++;
            }
        }
    }

    fclose(fp);                                    /* Close GPX file handle */
    return count;
}
