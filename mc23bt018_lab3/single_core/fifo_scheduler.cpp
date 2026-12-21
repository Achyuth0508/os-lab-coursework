#include <iostream>

#include <vector>

#include <queue>

#include <fstream>

#include <sstream>

#include <iomanip>

#include <algorithm>

#include <limits>

#include <set>

using namespace std;

struct Burst {
        int cpu_time;
        int io_time;
};

struct Process {
        int id;
        int arrival_time;
        vector <Burst> bursts;
        int current_burst;
        int remaining_time;
        int last_scheduled_time;
        int total_run_time;
        int total_wait_time;
        int end_time;
        int total_burst_time;
        int start_time;
        string name;
        int io_remaining;
};

struct ScheduleEvent {
        int process_id;
        int start_time;
        int end_time;
        int cpu_id;
        int instance;
};

void print_schedule(ostream & os,
        const vector < ScheduleEvent > & schedule, int cpu_id) {
        if (schedule.empty()) {
                os << "No processes scheduled on CPU" << cpu_id << "." << endl;
                return;
        }
        os << "CPU" << cpu_id << endl;
        for (const auto & e: schedule) {
                os << "P" << e.process_id << "," << (e.instance + 1) << "\t" <<
                        e.start_time << "\t" << e.end_time << endl;
        }
}

vector < Process > read_workload(const string & filename) {
        vector < Process > processes;
        ifstream file(filename);
        if (!file.is_open()) {
                exit(1);
        }

        string line;
        int process_id = 1;
        bool in_pre_block = false;

        while (getline(file, line)) {

                line.erase(0, line.find_first_not_of(" \t\r\n"));
                line.erase(line.find_last_not_of(" \t\r\n") + 1);

                if (line == "<pre>") {
                        in_pre_block = true;
                        continue;
                }
                if (line == "</pre></body></html>" || line == "</pre>" || line == "</pre></body>" || line == "</pre></html>") {
                        in_pre_block = false;
                        continue;
                }
                if (!in_pre_block) continue;
                if (line.empty()) continue;

                stringstream ss(line);
                int arrival_time;

                if (!(ss >> arrival_time)) {
                        continue;
                }

                if (arrival_time < 0) {
                        continue;
                }
                // NOTE: processes that share an arrival time are all kept (process2.dat has two
                // arrivals at t=40). They used to be silently dropped here, unlike in the other
                // seven schedulers.

                Process p {};
                p.id = process_id++;
                p.name = "P" + to_string(p.id);
                p.arrival_time = arrival_time;
                p.start_time = -1;
                p.current_burst = 0;
                p.remaining_time = 0;
                p.last_scheduled_time = 0;
                p.total_run_time = 0;
                p.total_wait_time = 0;
                p.end_time = 0;
                p.total_burst_time = 0;
                p.io_remaining = 0;

                vector < int > values;
                int val;
                while (ss >> val && val != -1) {
                        if (val < 0) {
                                val = 0;
                        }
                        values.push_back(val);
                }

                bool all_zero = true;
                for (size_t i = 0; i < values.size(); i += 2) {
                        Burst b;
                        b.cpu_time = values[i];
                        if (b.cpu_time > 0) all_zero = false;

                        if (i + 1 < values.size()) {
                                b.io_time = values[i + 1];
                        } else {
                                b.io_time = 0;
                        }
                        p.bursts.push_back(b);
                        p.total_burst_time += b.cpu_time;
                }

                if (!p.bursts.empty() && !all_zero) {
                        processes.push_back(p);
                } else {
                        process_id--;
                }
        }

        file.close();

        // stable: processes with equal arrival times keep their file order (FCFS tie-break)
        stable_sort(processes.begin(), processes.end(),
                [](const Process & a,
                        const Process & b) {
                        return a.arrival_time < b.arrival_time;
                });

        return processes;
}

void run_fifo(vector < Process > & procs, vector < ScheduleEvent > & log0, int & final_time) {
        queue < Process * > ready_queue;
        vector < Process * > io_queue;
        Process * running = nullptr;
        int current_time = 0;

        auto all_done = [ & ]() {
                for (auto & p: procs) {
                        if (p.current_burst < (int) p.bursts.size()) {
                                return false;
                        }
                }
                return ready_queue.empty() && io_queue.empty() && running == nullptr;
        };

        while (!all_done()) {

                for (auto & p: procs) {
                        if (p.arrival_time == current_time && p.current_burst == 0) {

                                if (p.bursts[0].cpu_time > 0)
                                        ready_queue.push( & p);
                        }
                }

                for (auto it = io_queue.begin(); it != io_queue.end();) {
                        ( * it) -> io_remaining--;
                        if (( * it) -> io_remaining <= 0) {
                                ready_queue.push( * it);
                                it = io_queue.erase(it);
                        } else {
                                ++it;
                        }
                }

                if (running) {
                        running -> remaining_time--;
                        running -> total_run_time++;

                        if (running -> remaining_time == 0) {
                                log0.push_back({
                                        running -> id,
                                        running -> last_scheduled_time,
                                        current_time - 1,
                                        0,
                                        running -> current_burst
                                });

                                int io_time = running -> bursts[running -> current_burst].io_time;
                                running -> current_burst++;

                                if (running -> current_burst >= (int) running -> bursts.size()) {
                                        // last CPU burst done: the process terminates (a trailing I/O
                                        // value must not send it back to the ready queue, where it
                                        // would index bursts[] out of range)
                                        running -> end_time = current_time;
                                } else if (io_time > 0) {
                                        running -> io_remaining = io_time;
                                        io_queue.push_back(running);
                                } else {
                                        // zero-length I/O: ready again immediately (previously the
                                        // process was lost and the simulation never terminated)
                                        ready_queue.push(running);
                                }

                                running = nullptr;
                        }
                }

                if (!running && !ready_queue.empty()) {
                        running = ready_queue.front();
                        ready_queue.pop();

                        running -> last_scheduled_time = current_time;
                        running -> remaining_time = running -> bursts[running -> current_burst].cpu_time;

                        if (running -> start_time == -1) {
                                running -> start_time = current_time;
                        }
                }

                current_time++;

                if (current_time > 1000000) {
                        cerr << "Error: Simulation timeout" << endl;
                        break;
                }
        }

        final_time = current_time - 1;
}

int main(int argc, char * argv[]) {
        if (argc < 3) {
                cerr << "Usage: " << argv[0] <<
                        " <algorithm> <workload_file> [output_file]" << endl;
                return 1;
        }

        string algorithm = argv[1];
        string infile = argv[2];
        string outfile = (argc > 3) ? argv[3] : "";

        vector < Process > procs = read_workload(infile);
        if (procs.empty()) {
                cerr << "Error: No valid processes in workload file" << endl;
                return 1;
        }

        vector < ScheduleEvent > log0;
        int simulator_runtime = 0;

        run_fifo(procs, log0, simulator_runtime);

        double total_tat = 0.0;
        int max_tat = 0;
        int process_count = 0;

        for (const auto & p: procs) {

                if (p.end_time > 0) {
                        int tat = p.end_time - p.arrival_time;
                        total_tat += tat;
                        max_tat = max(max_tat, tat);
                        process_count++;
                }
        }

        double avg_tat = (process_count > 0) ? total_tat / process_count : 0.0;

        cout << "Algorithm: " << algorithm << endl;
        cout << "Average Turnaround Time: " << fixed << setprecision(2) << avg_tat << endl;
        cout << "Max Turnaround Time: " << max_tat << endl;
        cout << "Simulator Runtime: " << simulator_runtime << endl;

        if (!outfile.empty()) {
                ofstream fout(outfile);
                if (!fout) {
                        cerr << "Error: Could not open output file " << outfile << endl;
                        return 1;
                }
                print_schedule(fout, log0, 0);
                fout.close();
        } else {
                print_schedule(cout, log0, 0);
        }

        return 0;
}