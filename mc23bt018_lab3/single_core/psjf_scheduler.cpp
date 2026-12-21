#include <iostream>

#include <fstream>

#include <string>

#include <vector>

#include <queue>

#include <sstream>

#include <iomanip>

#include <algorithm>

#include <functional>

using namespace std;

struct BurstInfo {
        int cpu_len;
        int io_len;
};

struct Job {
        int pid;
        int entry_time;
        vector < BurstInfo > phases;
        int phase_index;
        int time_left;
        int last_tick;
        int finish_time;
        int total_cpu;
        int first_tick;
        int io_left;
        int io_done_time; // absolute time at which the current I/O phase completes
};

struct Timeline {
        int pid;
        int start;
        int stop;
        int core;
        int instance_id;
};

void show_timeline(ostream & out,
        const vector < Timeline > & logs) {
        if (logs.empty()) {
                out << "No processes scheduled." << endl;
                return;
        }
        int cpu_count = 0;
        for (auto & e: logs) {
                cpu_count = max(cpu_count, e.core + 1);
        }
        for (int i = 0; i < cpu_count; i++) {
                out << "CPU" << i << endl;
                for (auto & e: logs) {
                        if (e.core == i) {
                                out << "P" << e.pid << "," << e.instance_id << "\t" <<
                                        e.start << "\t" << e.stop << endl;
                        }
                }
        }
}

vector < Job > parse_file(const string & path) {
        vector < Job > jobs;
        ifstream in (path);
        if (!in.is_open()) {
                cerr << "Error: Could not open workload file " << path << endl;
                exit(1);
        }
        string line;
        int id_counter = 1;
        while (getline(in, line)) {
                stringstream ss(line);
                int arrival;
                if (!(ss >> arrival)) continue;
                Job j;
                j.pid = id_counter++;
                j.entry_time = arrival;
                j.phase_index = 0;
                j.finish_time = 0;
                j.total_cpu = 0;
                j.first_tick = -1;
                j.io_left = 0;
                j.io_done_time = -1;

                int cpu, io;
                while (ss >> cpu && cpu != -1) {
                        if (!(ss >> io)) io = 0;
                        if (cpu > 0) {
                                j.total_cpu += cpu;
                                j.phases.push_back({
                                        cpu,
                                        io
                                });
                        }
                }
                jobs.push_back(j);
        }
        in.close();
        return jobs;
}

void handle_io(vector < Job * > & io_wait, priority_queue < Job * , vector < Job * > , function < bool(Job * , Job * ) >> & ready, vector < Timeline > & record, int current_time, function < bool(Job * , Job * ) > cmp) {
        for (size_t i = 0; i < io_wait.size(); i++) {
                Job * job = io_wait[i];

                job -> io_left--;

                // A CPU burst that finishes at time F (= t + 1 in psjf_algo) starts I/O at F, so the
                // job is ready again at F + io_len. The old countdown made it ready one tick early.
                if (current_time >= job -> io_done_time) {

                        record.push_back({
                                job -> pid,
                                current_time - job -> phases[job -> phase_index - 1].io_len + 1,
                                current_time + job -> phases[job -> phase_index - 1].io_len,
                                -1,
                                job -> phase_index
                        });

                        io_wait.erase(io_wait.begin() + i);
                        i--;

                        if (job -> phase_index < (int) job -> phases.size() && job -> phases[job -> phase_index].cpu_len > 0) {
                                job -> time_left = job -> phases[job -> phase_index].cpu_len;
                                ready.push(job);
                        }
                }
        }
}

void psjf_algo(vector < Job > & jobs, vector < Timeline > & record) {
        auto cmp = [](Job * a, Job * b) {
                if (a -> time_left != b -> time_left) return a -> time_left > b -> time_left;
                if (a -> entry_time != b -> entry_time) return a -> entry_time > b -> entry_time; // tie: earlier arrival first (FCFS)
                return a -> pid > b -> pid;
        };
        priority_queue < Job * , vector < Job * > ,
                function < bool(Job * , Job * ) >> ready(cmp);
        vector < Job * > io_wait;
        Job * active = nullptr;
        int t = 0;
        int done = 0;
        while (done < (int) jobs.size()) {
                for (auto & j: jobs) {
                        if (j.entry_time == t && j.phase_index < (int) j.phases.size() && j.phases[j.phase_index].cpu_len > 0) {
                                j.time_left = j.phases[j.phase_index].cpu_len;
                                ready.push( & j);
                        }
                }

                handle_io(io_wait, ready, record, t, cmp);

                if (active && !ready.empty() && ready.top() -> time_left < active -> time_left) {
                        record.push_back({
                                active -> pid,
                                active -> last_tick,
                                t,
                                0,
                                active -> phase_index + 1
                        });
                        ready.push(active);
                        active = nullptr;
                }

                if (!active && !ready.empty()) {
                        active = ready.top();
                        ready.pop();
                        active -> last_tick = t;
                        if (active -> first_tick == -1) active -> first_tick = t;
                }

                if (active) {
                        active -> time_left--;
                        if (active -> time_left == 0) {
                                record.push_back({
                                        active -> pid,
                                        active -> last_tick,
                                        t + 1,
                                        0,
                                        active -> phase_index + 1
                                });
                                active -> phase_index++;
                                if (active -> phase_index < (int) active -> phases.size()) {
                                        int io_len = active -> phases[active -> phase_index - 1].io_len;
                                        if (io_len > 0) {
                                                active -> io_left = io_len;
                                                active -> io_done_time = t + 1 + io_len;
                                                io_wait.push_back(active);
                                        } else {
                                                // zero-length I/O: ready again at once (the job used
                                                // to be lost and the simulation never terminated)
                                                active -> time_left = active -> phases[active -> phase_index].cpu_len;
                                                ready.push(active);
                                        }
                                } else {
                                        active -> finish_time = t + 1;
                                        done++;
                                }
                                active = nullptr;
                        }
                }
                t++;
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

        vector < Job > jobs = parse_file(infile);
        vector < Timeline > logs;

        psjf_algo(jobs, logs);

        double sum_turnaround = 0;
        int max_turnaround = 0;
        int runtime = 0;
        for (auto & j: jobs) {
                int tat = j.finish_time - j.entry_time;
                sum_turnaround += tat;
                max_turnaround = max(max_turnaround, tat);
                runtime = max(runtime, j.finish_time);
        }
        double avg_turnaround = jobs.empty() ? 0.0 : sum_turnaround / jobs.size();
        cout << "Algorithm: " << alg << endl;
        cout << "Average Turnaround Time: " << fixed << setprecision(2) << avg_turnaround << endl;
        cout << "Max Turnaround Time: " << max_turnaround << endl;
        cout << "Simulator Runtime: " << runtime << endl;

        if (!outfile.empty()) {
                ofstream out(outfile);
                if (!out.is_open()) {
                        cerr << "Error: Could not open output file " << outfile << endl;
                        return 1;
                }
                show_timeline(out, logs);
                out.close();
        } else {
                show_timeline(cout, logs);
        }

        return 0;
}
