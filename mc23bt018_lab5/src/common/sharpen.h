#ifndef SHARPEN_H
#define SHARPEN_H

#include "utils.h"

// Struct to hold intermediate "detail" values (can be negative)
struct DetailPixel {
    int r, g, b;
};

class DetailImage {
public:
    int width, height;
    std::vector<DetailPixel> data;

    DetailImage() : width(0), height(0) {} // <-- THIS IS THE FIX

    DetailImage(int w, int h) : width(w), height(h) {
        data.resize(w * h);
    }

    DetailPixel& at(int r, int c) {
        return data[r * width + c];
    }
    
    const DetailPixel& at(int r, int c) const {
        return data[r * width + c];
    }
};

// The three sharpening functions from Lab 1
void S1_smoothen(const PPMImage& input, PPMImage& output);
void S2_find_details(const PPMImage& original, const PPMImage& smoothed, DetailImage& details);
void S3_sharpen(const PPMImage& original, const DetailImage& details, PPMImage& output);

// Helper to clamp values between 0 and 255
inline unsigned char clamp(int value) {
    if (value < 0) return 0;
    if (value > 255) return 255;
    return static_cast<unsigned char>(value);
}

#endif // SHARPEN_H