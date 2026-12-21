#include "FrameTable.h"
#include <stdexcept>

FrameTable::FrameTable(int num_frames) : frames(num_frames) {}

int FrameTable::find_free_frame() {
    for (size_t i = 0; i < frames.size(); ++i) {
        if (frames[i].is_free) return static_cast<int>(i);
    }
    return -1;
}

void FrameTable::update_frame(int frame_number, int pid, uint64_t vpn) {
    if (frame_number < 0 || frame_number >= static_cast<int>(frames.size())) {
        throw std::out_of_range("FrameTable::update_frame: invalid frame_number");
    }
    frames[frame_number].is_free = false;
    frames[frame_number].process_id = pid;
    frames[frame_number].virtual_page_number = vpn;
}

void FrameTable::mark_frame_free(int frame_number) {
    if (frame_number < 0 || frame_number >= static_cast<int>(frames.size())) {
        throw std::out_of_range("FrameTable::mark_frame_free: invalid frame_number");
    }
    frames[frame_number].is_free = true;
    frames[frame_number].process_id = -1;
    frames[frame_number].virtual_page_number = 0;
}
