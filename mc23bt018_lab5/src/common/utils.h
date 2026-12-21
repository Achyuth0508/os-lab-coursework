#ifndef UTILS_H
#define UTILS_H

#include <iostream>
#include <string>
#include <vector>
#include <chrono>

// A simple struct to hold pixel data
struct Pixel {
    unsigned char r, g, b;
};

// A class to hold the entire image
class PPMImage {
public:
    int width, height, max_val;
    std::vector<Pixel> data;

    PPMImage() : width(0), height(0), max_val(255) {}

    PPMImage(int w, int h, int max = 255)
        : width(w), height(h), max_val(max) {
        data.resize(w * h);
    }

    Pixel& at(int r, int c) {
        return data[r * width + c];
    }

    const Pixel& at(int r, int c) const {
        return data[r * width + c];
    }
};

// Timer class for measurements
class Timer {
public:
    Timer(std::string name) : name_(name), start_time_(std::chrono::high_resolution_clock::now()) {}

    ~Timer() {
        auto end_time = std::chrono::high_resolution_clock::now();
        
        // --- THIS IS THE CHANGED LINE ---
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time_);
        
        // --- AND THIS IS THE CHANGED LABEL ---
        std::cout << "Timer [" << name_ << "]: " << duration.count() << " milliseconds" << std::endl;
    }

private:
    std::string name_;
    std::chrono::time_point<std::chrono::high_resolution_clock> start_time_;
};

#endif // UTILS_H