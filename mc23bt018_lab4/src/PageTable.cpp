#include "PageTable.h"

bool PageTable::lookup(uint64_t vpn, PageTableEntry& entry) {
    auto it = entries.find(vpn);
    if (it != entries.end() && it->second.valid) {
        entry = it->second;
        return true;
    }
    return false;
}

void PageTable::map(uint64_t vpn, int pfn) {
    PageTableEntry &e = entries[vpn]; 
    e.valid = true;
    e.frame_number = pfn;
}

void PageTable::unmap(uint64_t vpn) {
    auto it = entries.find(vpn);
    if (it != entries.end()) {
        it->second.valid = false;
    }
}

const std::unordered_map<uint64_t, PageTableEntry>& PageTable::get_entries() const {
    return entries;
}
