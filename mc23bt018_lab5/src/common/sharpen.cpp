#include "sharpen.h"
#include <algorithm>

// S1: Apply a simple 3x3 box blur (smoothen)
void S1_smoothen(const PPMImage& input, PPMImage& output) {
    if (output.width != input.width || output.height != input.height) {
        output = PPMImage(input.width, input.height, input.max_val);
    }

    for (int r = 0; r < input.height; ++r) {
        for (int c = 0; c < input.width; ++c) {
            int sum_r = 0, sum_g = 0, sum_b = 0;
            int count = 0;

            // Iterate 3x3 neighborhood
            for (int dr = -1; dr <= 1; ++dr) {
                for (int dc = -1; dc <= 1; ++dc) {
                    int nr = r + dr;
                    int nc = c + dc;

                    // Clamp edges
                    if (nr >= 0 && nr < input.height && nc >= 0 && nc < input.width) {
                        const Pixel& p = input.at(nr, nc);
                        sum_r += p.r;
                        sum_g += p.g;
                        sum_b += p.b;
                        count++;
                    }
                }
            }
            
            output.at(r, c) = {
                static_cast<unsigned char>(sum_r / count),
                static_cast<unsigned char>(sum_g / count),
                static_cast<unsigned char>(sum_b / count)
            };
        }
    }
}

// S2: Find details by subtracting smoothed from original
void S2_find_details(const PPMImage& original, const PPMImage& smoothed, DetailImage& details) {
    for (int r = 0; r < original.height; ++r) {
        for (int c = 0; c < original.width; ++c) {
            const Pixel& o = original.at(r, c);
            const Pixel& s = smoothed.at(r, c);
            
            details.at(r, c) = {
                static_cast<int>(o.r) - static_cast<int>(s.r),
                static_cast<int>(o.g) - static_cast<int>(s.g),
                static_cast<int>(o.b) - static_cast<int>(s.b)
            };
        }
    }
}

// S3: Sharpen by adding details back to original
void S3_sharpen(const PPMImage& original, const DetailImage& details, PPMImage& output) {
    if (output.width != original.width || output.height != original.height) {
        output = PPMImage(original.width, original.height, original.max_val);
    }

    for (int r = 0; r < original.height; ++r) {
        for (int c = 0; c < original.width; ++c) {
            const Pixel& o = original.at(r, c);
            const DetailPixel& d = details.at(r, c);
            
            output.at(r, c) = {
                clamp(static_cast<int>(o.r) + d.r),
                clamp(static_cast<int>(o.g) + d.g),
                clamp(static_cast<int>(o.b) + d.b)
            };
        }
    }
}