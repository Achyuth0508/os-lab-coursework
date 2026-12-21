#include <iostream>

#include <fstream>

#include <sstream>

#include <vector>

#include <queue>

#include <string>

#include <iomanip>

#include <algorithm>

using namespace std;

struct CpuIo {
        int cpu;
        int io;
};

struct Proc {
        int pid;
        int arrive;
        vector < CpuIo > phases;
        int phase_idx;
        int time_left;
        int last_started;
        int run_sum;
        int wait_sum;
        int finish_time;
        int total_cpu;
        int first_start;
        string tag;
        int io_left;
};

struct Event {
        int pid;
        int start_t;
        int end_t;
        int cpu_id;
        int occ;
};

void show_timeline(ostream & out,
        const vector < Event > & events) {
        if (events.empty()) {
                out << "No processes scheduled." << endl;
                return;
        }
        int cores = 0;
        for (const auto & e: events) cores = max(cores, e.cpu_id + 1);
        for (int c = 0; c < cores; ++c) {
                out << "CPU" << c << endl;
                for (const auto & e: events) {
                        if (e.cpu_id == c) {
                                out << "P" << e.pid << "," << e.occ << "\t" << e.start_t << "\t" << (e.end_t - 1) << endl;
                        }
                }
        }
}

vector < Proc > load_workload(const string & path) {
        vector < Proc > res;
        ifstream fin(path);
        if (!fin.is_open()) {
                cerr << "Error: Could not open workload file " << path << endl;
                exit(1);
        }
        string line;
        int idgen = 1;
        while (getline(fin, line)) {
                stringstream ss(line);
                int at;
                if (!(ss >> at)) continue;
                vector < int > nums;
                int x;
                while (ss >> x && x != -1) nums.push_back(x);
                Proc p;
                p.pid = idgen++;
                p.tag = "P" + to_string(p.pid);
                p.arrive = at;
                p.phase_idx = 0;
                p.time_left = 0;
                p.last_started = 0;
                p.run_sum = 0;
                p.wait_sum = 0;
                p.finish_time = 0;
                p.total_cpu = 0;
                p.first_start = -1;
                p.io_left = 0;
                for (size_t i = 0; i + 0 < nums.size(); i += 2) {
                        int cpu_dur = nums[i];
                        int io_dur = 0;
                        if (i + 1 < nums.size()) io_dur = nums[i + 1];
                        p.total_cpu += cpu_dur;
                        p.phases.push_back({
                                cpu_dur,
                                io_dur
                        });
                }
                res.push_back(move(p));
        }
        fin.close();
        return res;
}

struct PhaseCompare {
        bool operator()(Proc * a, Proc * b) const {
                int va = a -> phases[a -> phase_idx].cpu;
                int vb = b -> phases[b -> phase_idx].cpu;
                if (va != vb) return va > vb;
                if (a -> arrive != b -> arrive) return a -> arrive > b -> arrive; // tie: earlier arrival first (FCFS)
                return a -> pid > b -> pid;
        }
};

void simulate_npsjf(vector < Proc > & procs, vector < Event > & trace) {
        priority_queue < Proc * , vector < Proc * > , PhaseCompare > ready;
        vector < Proc * > io_list;
        Proc * running = nullptr;
        int time = 0;
        int finished = 0;
        int n = (int) procs.size();

        while (finished < n) {
                for (auto & p: procs) {
                        if (p.arrive == time && !p.phases.empty() && p.phases[0].cpu > 0) ready.push( & p);
                }

                for (size_t i = 0; i < io_list.size(); ++i) {
                        io_list[i] -> io_left--;
                        if (io_list[i] -> io_left <= 0) {
                                ready.push(io_list[i]);
                                io_list.erase(io_list.begin() + i);
                                --i;
                        }
                }

                if (running != nullptr) {
                        running -> time_left--;
                        if (running -> time_left == 0) {
                                Event ev;
                                ev.pid = running -> pid;
                                ev.occ = running -> phase_idx + 1;
                                ev.start_t = running -> last_started;
                                ev.end_t = time;
                                ev.cpu_id = 0;
                                trace.push_back(ev);

                                running -> run_sum += running -> phases[running -> phase_idx].cpu;
                                running -> phase_idx++;

                                if (running -> phase_idx < (int) running -> phases.size()) {
                                        running -> io_left = running -> phases[running -> phase_idx - 1].io;
                                        io_list.push_back(running);
                                } else {
                                        running -> finish_time = time;
                                        finished++;
                                }
                                running = nullptr;
                        }
                }

                if (running == nullptr && !ready.empty()) {
                        running = ready.top();
                        ready.pop();
                        running -> last_started = time;
                        running -> time_left = running -> phases[running -> phase_idx].cpu;
                        if (running -> first_start == -1) running -> first_start = time;
                }

                time++;
        }
}

int main(int argc, char * argv[]) {
        if (argc < 3) {
                cerr << "Usage: " << argv[0] << " <algorithm> <workload_file> [output_file]" << endl;
                return 1;
        }
        string alg = argv[1];
        string infile = argv[2];
        string outfile = (argc > 3) ? argv[3] : "";

        vector < Proc > procs = load_workload(infile);
        vector < Event > schedule;
        simulate_npsjf(procs, schedule);

        double total_turn = 0.0;
        int max_turn = 0;
        int sim_runtime = 0;
        // end_t is exclusive (the tick at which the last burst finished), i.e. the same
        // "time the last process finished" reported by the other schedulers; it was off by one.
        if (!schedule.empty()) sim_runtime = schedule.back().end_t;
        for (const auto & p: procs) {
                int tturn = p.finish_time - p.arrive;
                total_turn += tturn;
                if (tturn > max_turn) max_turn = tturn;
        }
        double avg_turn = (procs.empty() ? 0.0 : total_turn / procs.size());

        cout << "Algorithm: " << alg << endl;
        cout << "Average Turnaround Time: " << fixed << setprecision(2) << avg_turn << endl;
        cout << "Max Turnaround Time: " << max_turn << endl;
        cout << "Simulator Runtime: " << sim_runtime << endl;

        if (!outfile.empty()) {
                ofstream fout(outfile);
                if (!fout.is_open()) {
                        cerr << "Error: Could not open output file " << outfile << endl;
                        return 1;
                }
                show_timeline(fout, schedule);
                fout.close();
        } else {
                show_timeline(cout, schedule);
        }

        return 0;
}