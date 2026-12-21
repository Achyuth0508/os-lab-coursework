#include "ppm.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <string>

// Helper to read the next non-comment token as a string
// This is robust against whitespace and comments
std::string readToken(std::ifstream& file) {
    std::string token;
    
    // std::ws manipulator skips all leading whitespace (spaces, tabs, newlines, \r)
    file >> std::ws; 
    
    // Check for a comment
    while (file.peek() == '#') {
        // If comment, ignore the rest of the line
        file.ignore(4096, '\n');
        // Skip subsequent whitespace
        file >> std::ws;
    }
    
    // Read the actual token
    file >> token;
    return token;
}

bool readPPM(const std::string& filename, PPMImage& image) {
    std::ifstream file(filename, std::ios::binary); // Open in binary mode
    if (!file.is_open()) {
        std::cerr << "Error: Could not open file " << filename << std::endl;
        return false;
    }

    // 1. Read Magic Number
    std::string magic_number;
    file >> magic_number;
    
    // 2. Read Width, Height, Max Value (all are ASCII)
    try {
        image.width = std::stoi(readToken(file));
        image.height = std::stoi(readToken(file));
        image.max_val = std::stoi(readToken(file));
    } catch (const std::exception& e) {
        std::cerr << "Error: Failed to parse PPM header." << e.what() << std::endl;
        return false;
    }

    if (image.width <= 0 || image.height <= 0) {
        std::cerr << "Error: Invalid image dimensions (" << image.width << "x" << image.height << ")" << std::endl;
        return false;
    }
    
    image.data.resize(image.width * image.height);

    // 3. Read Pixel Data
    if (magic_number == "P3") {
        // P3 (ASCII)
        for (int i = 0; i < image.width * image.height; ++i) {
            std::string r_str = readToken(file);
            std::string g_str = readToken(file);
            std::string b_str = readToken(file);

            try {
                image.data[i].r = static_cast<unsigned char>(std::stoi(r_str));
                image.data[i].g = static_cast<unsigned char>(std::stoi(g_str));
                image.data[i].b = static_cast<unsigned char>(std::stoi(b_str));
            } catch (...) {
                std::cerr << "Error: Failed to read P3 pixel data at index " << i << std::endl;
                return false;
            }
        }
    } else if (magic_number == "P6") {
        // P6 (Binary)
        // Consume the single whitespace character (usually \n) after the max_val
        file.ignore(1); 
        
        // Read the entire block of binary data at once
        size_t data_size = image.data.size() * sizeof(Pixel);
        file.read(reinterpret_cast<char*>(image.data.data()), data_size);
        
        if (!file) {
            std::cerr << "Error: Failed to read P6 pixel data. File may be truncated." << std::endl;
            return false;
        }

    } else {
        std::cerr << "Error: Not a P3 or P6 PPM file. Got '" << magic_number << "'" << std::endl;
        return false;
    }

    file.close();
    return true;
}

bool writePPM(const std::string& filename, const PPMImage& image) {
    // Always write as P6 (Binary) for efficiency
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open file " << filename << std::endl;
        return false;
    }

    // 1. Write Header (P6, width, height, max_val)
    file << "P6\n";
    file << "# Created by Lab 5 Solution\n";
    file << image.width << " " << image.height << "\n";
    file << image.max_val << "\n"; // The single \n is the delimiter

    // 2. Write Binary Data
    file.write(reinterpret_cast<const char*>(image.data.data()), 
               image.data.size() * sizeof(Pixel));

    if (!file) {
        std::cerr << "Error: Failed to write P6 data to file." << std::endl;
        return false;
    }
               
    file.close();
    return true;
}