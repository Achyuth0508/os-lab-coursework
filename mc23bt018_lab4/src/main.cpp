#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <queue>
#include <list>
#include <unordered_map>
#include <iomanip>
#include <algorithm>
#include <cstdint>
#include <random>
#include <sstream>
#include <cctype>
#include <stdexcept>

#include "PageTable.h"
#include "FrameTable.h"

struct Trace {
    int pid;
    uint64_t address;
};

bool is_power_of_two(uint64_t x) {
    return x > 0 && (x & (x - 1)) == 0;
}

struct PageKey {
    int pid;
    uint64_t vpn;
    bool operator==(PageKey const& o) const noexcept {
        return pid == o.pid && vpn == o.vpn;
    }
};
struct PageKeyHash {
    std::size_t operator()(PageKey const& k) const noexcept {
        uint64_t a = static_cast<uint64_t>(k.pid);
        uint64_t b = k.vpn;
        uint64_t x = a + 0x9e3779b97f4a7c15ULL + (b << 6) + (b >> 2);
        return std::hash<uint64_t>()(x ^ (b + (a << 7)));
    }
};

enum class ReplacementPolicy { FIFO, LRU, RANDOM, OPTIMAL, INVALID };
enum class AllocationPolicy { GLOBAL, LOCAL, INVALID };

static std::string to_lower_copy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c){ return std::tolower(c); });
    return s;
}
static ReplacementPolicy parse_replacement_policy(const std::string& s) {
    auto t = to_lower_copy(s);
    if (t == "fifo") return ReplacementPolicy::FIFO;
    if (t == "lru") return ReplacementPolicy::LRU;
    if (t == "random") return ReplacementPolicy::RANDOM;
    if (t == "optimal" || t == "opt") return ReplacementPolicy::OPTIMAL;
    return ReplacementPolicy::INVALID;
}
static AllocationPolicy parse_allocation_policy(const std::string& s) {
    auto t = to_lower_copy(s);
    if (t == "global") return AllocationPolicy::GLOBAL;
    if (t == "local") return AllocationPolicy::LOCAL;
    return AllocationPolicy::INVALID;
}

static void remove_from_queue(std::queue<int>& q, int value) {
    std::queue<int> tmp;
    while (!q.empty()) {
        int v = q.front(); q.pop();
        if (v != value) tmp.push(v);
    }
    q.swap(tmp);
}

int main(int argc, char* argv[]) {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    uint64_t pageSize = 0;
    int numFrames = 0;
    std::string replacementPolicyStr;
    std::string allocationPolicyStr;
    std::string traceFile;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-p" && i + 1 < argc) pageSize = std::stoull(argv[++i]);
        else if (arg == "-n" && i + 1 < argc) numFrames = std::stoi(argv[++i]);
        else if (arg == "-r" && i + 1 < argc) replacementPolicyStr = argv[++i];
        else if (arg == "-a" && i + 1 < argc) allocationPolicyStr = argv[++i];
        else traceFile = arg;
    }

    if (pageSize == 0 || numFrames == 0 || replacementPolicyStr.empty() || allocationPolicyStr.empty() || traceFile.empty()) {
        std::cerr << "Usage: ./simulator -p <pageSize> -n <numFrames> -r <replacement> -a <allocation> <traceFile>\n";
        return 1;
    }

    if (numFrames < 1) {
        std::cerr << "Error: number of frames must be >= 1.\n";
        return 1;
    }

    ReplacementPolicy replPolicy = parse_replacement_policy(replacementPolicyStr);
    AllocationPolicy allocPolicy = parse_allocation_policy(allocationPolicyStr);
    if (replPolicy == ReplacementPolicy::INVALID) {
        std::cerr << "Unknown replacement policy: " << replacementPolicyStr << '\n';
        return 1;
    }
    if (allocPolicy == AllocationPolicy::INVALID) {
        std::cerr << "Unknown allocation policy: " << allocationPolicyStr << '\n';
        return 1;
    }

    std::ifstream ifs(traceFile);
    if (!ifs) {
        std::cerr << "Error: cannot open trace file " << traceFile << '\n';
        return 1;
    }
    std::vector<Trace> traces;
    std::string line;
    long long line_no = 0;
    int max_pid = -1;
    while (std::getline(ifs, line)) {
        ++line_no;
        if (line.empty()) continue;
        auto comma = line.find(',');
        if (comma == std::string::npos) {
            std::cerr << "Warning: malformed line " << line_no << " (no comma). Skipping.\n";
            continue;
        }
        std::string pid_str = line.substr(0, comma);
        std::string addr_str = line.substr(comma + 1);
        auto trim = [](std::string &s) {
            while (!s.empty() && std::isspace((unsigned char)s.front())) s.erase(s.begin());
            while (!s.empty() && std::isspace((unsigned char)s.back())) s.pop_back();
        };
        trim(pid_str);
        trim(addr_str);
        try {
            int pid = std::stoi(pid_str);
            uint64_t address = 0;
            if (!addr_str.empty() && addr_str.size() > 2 && addr_str[0] == '0' && (addr_str[1] == 'x' || addr_str[1] == 'X'))
                address = std::stoull(addr_str, nullptr, 16);
            else {
                bool hex_like = false;
                for (char c : addr_str) if (std::isalpha((unsigned char)c)) { hex_like = true; break; }
                address = std::stoull(addr_str, nullptr, hex_like ? 16 : 10);
            }
            traces.push_back({pid, address});
            if (pid > max_pid) max_pid = pid;
        } catch (const std::exception &e) {
            std::cerr << "Warning: parse error at line " << line_no << ": " << e.what() << ". Skipping.\n";
            continue;
        }
    }
    ifs.close();

    if (traces.empty()) {
        std::cerr << "No valid traces found.\n";
        return 1;
    }

    int num_procs = std::max(1, max_pid + 1);

    // Local allocation gives every process an equal share of numFrames / num_procs frames.
    // With fewer frames than processes some process would get no frame at all; the simulation
    // used to run until that process faulted and then abort with "no valid victim frame".
    if (allocPolicy == AllocationPolicy::LOCAL && numFrames < num_procs) {
        std::cerr << "Error: local allocation needs at least one frame per process ("
                  << num_procs << " processes, " << numFrames << " frames).\n";
        return 1;
    }

    std::unordered_map<PageKey, std::queue<long long>, PageKeyHash> future_accesses;
    if (replPolicy == ReplacementPolicy::OPTIMAL) {
        for (long long i = 0; i < static_cast<long long>(traces.size()); ++i) {
            uint64_t vpn = traces[i].address / pageSize;
            PageKey k{traces[i].pid, vpn};
            future_accesses[k].push(i);
        }
    }

    FrameTable frameTable(numFrames);
    std::vector<PageTable> pageTables(num_procs);
    long long totalAccesses = 0;
    long long totalPageFaults = 0;
    std::vector<long long> perProcessFaults(num_procs, 0);

    std::queue<int> fifo_queue_global;
    std::list<int> lru_list_global;
    std::unordered_map<int, std::list<int>::iterator> lru_map_global;

    std::vector<int> process_frame_count(num_procs, 0);
    int frames_per_process = std::max(1, numFrames / num_procs);
    std::vector<std::queue<int>> fifo_queues_local(num_procs);
    std::vector<std::list<int>> lru_lists_local(num_procs);
    std::vector<std::unordered_map<int, std::list<int>::iterator>> lru_maps_local(num_procs);

    std::random_device rd;
    std::mt19937_64 rng(rd());

    auto remove_frame_from_all_structures = [&](int frame_idx, int owner_pid) {
        remove_from_queue(fifo_queue_global, frame_idx);
        if (owner_pid >= 0 && owner_pid < num_procs) remove_from_queue(fifo_queues_local[owner_pid], frame_idx);

        auto git = lru_map_global.find(frame_idx);
        if (git != lru_map_global.end()) {
            lru_list_global.erase(git->second);
            lru_map_global.erase(git);
        }
        if (owner_pid >= 0 && owner_pid < num_procs) {
            auto lit = lru_maps_local[owner_pid].find(frame_idx);
            if (lit != lru_maps_local[owner_pid].end()) {
                lru_lists_local[owner_pid].erase(lit->second);
                lru_maps_local[owner_pid].erase(lit);
            }
        }
    };

    for (long long current_time = 0; current_time < static_cast<long long>(traces.size()); ++current_time) {
        const Trace &t = traces[current_time];
        ++totalAccesses;
        int pid = t.pid;
        if (pid < 0 || pid >= num_procs) {
            std::cerr << "Warning: pid " << pid << " out of range at access " << current_time << ". Skipping.\n";
            continue;
        }
        uint64_t vpn = t.address / pageSize;

        if (replPolicy == ReplacementPolicy::OPTIMAL) {
            PageKey k{pid, vpn};
            auto itf = future_accesses.find(k);
            if (itf != future_accesses.end()) {
                while (!itf->second.empty() && itf->second.front() < current_time) itf->second.pop();
                if (!itf->second.empty() && itf->second.front() == current_time) itf->second.pop();
            }
        }

        PageTableEntry pte;
        if (pageTables[pid].lookup(vpn, pte)) {
            if (replPolicy == ReplacementPolicy::LRU) {
                int fnum = pte.frame_number;
                if (allocPolicy == AllocationPolicy::GLOBAL) {
                    auto it = lru_map_global.find(fnum);
                    if (it != lru_map_global.end()) lru_list_global.erase(it->second);
                    lru_list_global.push_front(fnum);
                    lru_map_global[fnum] = lru_list_global.begin();
                } else {
                    auto it = lru_maps_local[pid].find(fnum);
                    if (it != lru_maps_local[pid].end()) lru_lists_local[pid].erase(it->second);
                    lru_lists_local[pid].push_front(fnum);
                    lru_maps_local[pid][fnum] = lru_lists_local[pid].begin();
                }
            }
            continue;
        }

        ++totalPageFaults;
        ++perProcessFaults[pid];

        int frame_to_use = -1;
        bool needs_eviction = true;

        if (allocPolicy == AllocationPolicy::GLOBAL) {
            int ff = frameTable.find_free_frame();
            if (ff != -1) { frame_to_use = ff; needs_eviction = false; }
        } else {
            if (process_frame_count[pid] < frames_per_process) {
                int ff = frameTable.find_free_frame();
                if (ff != -1) {
                    frame_to_use = ff;
                    ++process_frame_count[pid];
                    needs_eviction = false;
                }
            }
        }

        if (needs_eviction) {
            int victim_frame = -1;
            int victim_owner = -1;

            if (allocPolicy == AllocationPolicy::GLOBAL) {
                if (replPolicy == ReplacementPolicy::FIFO) {
                    if (!fifo_queue_global.empty()) {
                        victim_frame = fifo_queue_global.front();
                        fifo_queue_global.pop();
                    } else {
                        for (int i = 0; i < numFrames; ++i)
                            if (!frameTable.frames[i].is_free) { victim_frame = i; break; }
                    }
                } else if (replPolicy == ReplacementPolicy::LRU) {
                    if (!lru_list_global.empty()) victim_frame = lru_list_global.back();
                    else {
                        for (int i = 0; i < numFrames; ++i)
                            if (!frameTable.frames[i].is_free) { victim_frame = i; break; }
                    }
                } else if (replPolicy == ReplacementPolicy::RANDOM) {
                    std::vector<int> allocated;
                    for (int i = 0; i < numFrames; ++i) if (!frameTable.frames[i].is_free) allocated.push_back(i);
                    if (!allocated.empty()) {
                        std::uniform_int_distribution<std::size_t> dist(0, allocated.size() - 1);
                        victim_frame = allocated[dist(rng)];
                    } else victim_frame = 0;
                } else if (replPolicy == ReplacementPolicy::OPTIMAL) {
                    long long best_next = -1;
                    victim_frame = -1;
                    for (int i = 0; i < numFrames; ++i) {
                        if (frameTable.frames[i].is_free) { victim_frame = i; break; }
                        PageKey k{frameTable.frames[i].process_id, frameTable.frames[i].virtual_page_number};
                        auto itf = future_accesses.find(k);
                        if (itf == future_accesses.end() || itf->second.empty()) {
                            victim_frame = i;
                            break;
                        } else {
                            long long nextpos = static_cast<long long>(itf->second.front());
                            if (nextpos > best_next) {
                                best_next = nextpos;
                                victim_frame = i;
                            }
                        }
                    }
                }
            } else { 
                if (replPolicy == ReplacementPolicy::FIFO) {
                    if (!fifo_queues_local[pid].empty()) {
                        victim_frame = fifo_queues_local[pid].front();
                        fifo_queues_local[pid].pop();
                    } else {
                        for (auto const &pr : pageTables[pid].get_entries())
                            if (pr.second.valid) { victim_frame = pr.second.frame_number; break; }
                    }
                } else if (replPolicy == ReplacementPolicy::LRU) {
                    if (!lru_lists_local[pid].empty()) victim_frame = lru_lists_local[pid].back();
                    else {
                        for (auto const &pr : pageTables[pid].get_entries())
                            if (pr.second.valid) { victim_frame = pr.second.frame_number; break; }
                    }
                } else if (replPolicy == ReplacementPolicy::RANDOM) {
                    std::vector<int> pf;
                    for (auto const &pr : pageTables[pid].get_entries())
                        if (pr.second.valid) pf.push_back(pr.second.frame_number);
                    if (!pf.empty()) {
                        std::uniform_int_distribution<std::size_t> dist(0, pf.size()-1);
                        victim_frame = pf[dist(rng)];
                    } else victim_frame = -1;
                } else if (replPolicy == ReplacementPolicy::OPTIMAL) {
                    long long best_next = -1;
                    victim_frame = -1;
                    for (auto const &pr : pageTables[pid].get_entries()) {
                        uint64_t key_vpn = pr.first;
                        auto const &val = pr.second;
                        if (!val.valid) continue;
                        PageKey k{pid, key_vpn};
                        auto itf = future_accesses.find(k);
                        if (itf == future_accesses.end() || itf->second.empty()) { victim_frame = val.frame_number; break; }
                        long long nextpos = static_cast<long long>(itf->second.front());
                        if (nextpos > best_next) {
                            best_next = nextpos;
                            victim_frame = val.frame_number;
                        }
                    }
                    if (victim_frame == -1) {
                        for (auto const &pr : pageTables[pid].get_entries())
                            if (pr.second.valid) { victim_frame = pr.second.frame_number; break; }
                    }
                }
            }

            if (victim_frame < 0 || victim_frame >= numFrames) {
                std::cerr << "Simulator error: no valid victim frame found. Aborting.\n";
                return 1;
            }

            victim_owner = frameTable.frames[victim_frame].process_id;
            remove_frame_from_all_structures(victim_frame, victim_owner);

            if (!frameTable.frames[victim_frame].is_free) {
                
                    if (victim_owner >= 0 && victim_owner < num_procs) 
                    {
                    pageTables[victim_owner].unmap(frameTable.frames[victim_frame].virtual_page_number);
                    }
            }
            frame_to_use = victim_frame;
        }

        if (frame_to_use < 0 || frame_to_use >= numFrames) {
            std::cerr << "Simulator error: invalid frame chosen (" << frame_to_use << "). Aborting.\n";
            return 1;
        }
        pageTables[pid].map(vpn, frame_to_use);
        try {
            frameTable.update_frame(frame_to_use, pid, vpn);
        } catch (const std::exception &e) {
            std::cerr << "FrameTable update failed: " << e.what() << '\n';
            return 1;
        }

        if (replPolicy == ReplacementPolicy::FIFO) {
            if (allocPolicy == AllocationPolicy::GLOBAL) fifo_queue_global.push(frame_to_use);
            else fifo_queues_local[pid].push(frame_to_use);
        } else if (replPolicy == ReplacementPolicy::LRU) {
            if (allocPolicy == AllocationPolicy::GLOBAL) {
                lru_list_global.push_front(frame_to_use);
                lru_map_global[frame_to_use] = lru_list_global.begin();
            } else {
                lru_lists_local[pid].push_front(frame_to_use);
                lru_maps_local[pid][frame_to_use] = lru_lists_local[pid].begin();
            }
        }
    } 

    std::cout << "--- Simulation Results ---\n";
    std::cout << "Total Memory Accesses: " << totalAccesses << '\n';
    std::cout << "Total Page Faults:    " << totalPageFaults << '\n';
    if (totalAccesses > 0) {
        double rate = static_cast<double>(totalPageFaults) / static_cast<double>(totalAccesses) * 100.0;
        std::cout << "Page Fault Rate:      " << std::fixed << std::setprecision(2) << rate << "%\n";
    }
    std::cout << "\n--- Faults Per Process ---\n";
    for (int i = 0; i < num_procs; ++i) {
        std::cout << "Process " << i << ": " << perProcessFaults[i] << '\n';
    }

    return 0;
}
