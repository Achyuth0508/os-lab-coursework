#include "../common/utils.h"
#include "../common/ppm.h"
#include "../common/sharpen.h"
#include <iostream>

const int LOOP_COUNT = 1000;

int main() {
    std::string src_path = "images/input.ppm";
    std::string dst_path = "output_part1.ppm";

    PPMImage src_frame;
    if (!readPPM(src_path, src_frame)) {
        return 1;
    }
    std::cout << "Part 1: Loaded " << src_path << std::endl;

    PPMImage mid_frame(src_frame.width, src_frame.height);
    DetailImage edge_frame(src_frame.width, src_frame.height);
    PPMImage final_frame(src_frame.width, src_frame.height);

    {
        Timer exec_timer("Part1_Exec_1000_Iterations");
        for (int cycle = 0; cycle < LOOP_COUNT; ++cycle) {
            S1_smoothen(src_frame, mid_frame);
            S2_find_details(src_frame, mid_frame, edge_frame);
            S3_sharpen(src_frame, edge_frame, final_frame);
        }
    }

    if (!writePPM(dst_path, final_frame)) {
        return 1;
    }
    std::cout << "Part 1: Saved " << dst_path << std::endl;

    return 0;
}
