#ifndef FRAMETABLE_H
#define FRAMETABLE_H

#include <cstdint>
#include <vector>

struct Frame {
    bool is_free = true;
    int process_id = -1;
    uint64_t virtual_page_number = 0;
};

class FrameTable {
public:
    explicit FrameTable(int num_frames);
    int find_free_frame(); 
    void update_frame(int frame_number, int pid, uint64_t vpn);
    void mark_frame_free(int frame_number);

    std::vector<Frame> frames;
};

#endif 
