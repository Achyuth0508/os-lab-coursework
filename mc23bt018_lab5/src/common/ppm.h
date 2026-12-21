#ifndef PPM_H
#define PPM_H

#include "utils.h"
#include <string>

// Functions to read and write PPM files
bool readPPM(const std::string& filename, PPMImage& image);
bool writePPM(const std::string& filename, const PPMImage& image);

#endif // PPM_H