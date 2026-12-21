#ifndef PAGETABLE_H
#define PAGETABLE_H

#include <cstdint>
#include <unordered_map>

struct PageTableEntry {
    bool valid = false;
    int frame_number = -1;
};

class PageTable {
public:
    bool lookup(uint64_t vpn, PageTableEntry& entry);
    void map(uint64_t vpn, int pfn);
    void unmap(uint64_t vpn);
    const std::unordered_map<uint64_t, PageTableEntry>& get_entries() const;

private:
    std::unordered_map<uint64_t, PageTableEntry> entries;
};

#endif 
