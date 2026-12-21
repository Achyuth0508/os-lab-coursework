#include <iostream>

#include <fstream>

#include <sstream>

#include <vector>

#include <queue>

#include <string>

#include <iomanip>

#include <algorithm>

using namespace std;

struct Segment {
        int cpu_len;
        int io_len;
};

struct Process {
        int id;
        int arrival_time;
        vector < Segment > segments;
        int current_segment;
        int time_left;
        int last_scheduled_time;
        int finish_time;
        int io_completion_time;
};

struct Record {
        int process_id;
        int start_time;
        int end_time;
        int cpu_id;
        int instance;
};

void dump_schedule(ostream & os,
        const vector < Record > & records, int cpu_id) {
        if (records.empty()) {
                os << "No processes scheduled on CPU" << cpu_id << "." << endl;
                return;
        }
        os << "CPU" << cpu_id << endl;
        for (const auto & r: records) {
                os << "P" << r.process_id << "," << r.instance << "\t" << r.start_time << "\t" << r.end_time << endl;
        }
}

vector < Process > load_workload(const string & path) {
        vector < Process > processes;
        ifstream fin(path);
        if (!fin.is_open()) {
                cerr << "Error: Could not open workload file " << path << endl;
                exit(1);
        }
        string line;
        int id_counter = 1;
        while (getline(fin, line)) {
                stringstream ss(line);
                int arrival;
                if (!(ss >> arrival)) continue;

                Process p;
                p.id = id_counter++;
                p.arrival_time = arrival;
                p.current_segment = 0;
                p.time_left = 0;
                p.last_scheduled_time = -1;
                p.finish_time = 0;
                p.io_completion_time = -1;

                int cpu_burst, io_burst;
                while (ss >> cpu_burst) {
                        if (ss >> io_burst) {
                                p.segments.push_back({
                                        cpu_burst,
                                        io_burst
                                });
                        } else {
                                p.segments.push_back({
                                        cpu_burst,
                                        0
                                });
                        }
                }
                processes.push_back(p);
        }
        fin.close();
        return processes;
}

void simulate_two_core_fifo(vector < Process > & processes, vector < Record > & out0, vector < Record > & out1) {
        queue < Process * > ready_queue;
        vector < Process * > io_wait_queue;
        Process * cpu0_process = nullptr;
        Process * cpu1_process = nullptr;
        int current_time = 0;
        int completed_count = 0;
        int total_processes = (int) processes.size();

        while (completed_count < total_processes || !ready_queue.empty() || !io_wait_queue.empty() || cpu0_process || cpu1_process) {

                for (auto & p: processes) {
                        if (p.arrival_time == current_time) {
                                ready_queue.push( & p);
                        }
                }

                for (size_t i = 0; i < io_wait_queue.size();) {
                        Process * p = io_wait_queue[i];
                        if (current_time >= p -> io_completion_time) {
                                ready_queue.push(p);
                                io_wait_queue.erase(io_wait_queue.begin() + i);
                        } else {
                                ++i;
                        }
                }

                if (!cpu0_process && !ready_queue.empty()) {
                        cpu0_process = ready_queue.front();
                        ready_queue.pop();
                        cpu0_process -> last_scheduled_time = current_time;
                        cpu0_process -> time_left = cpu0_process -> segments[cpu0_process -> current_segment].cpu_len;
                }
                if (!cpu1_process && !ready_queue.empty()) {
                        cpu1_process = ready_queue.front();
                        ready_queue.pop();
                        cpu1_process -> last_scheduled_time = current_time;
                        cpu1_process -> time_left = cpu1_process -> segments[cpu1_process -> current_segment].cpu_len;
                }

                if (cpu0_process) {
                        cpu0_process -> time_left--;
                        if (cpu0_process -> time_left == 0) {
                                Record rec;
                                rec.process_id = cpu0_process -> id;
                                rec.start_time = cpu0_process -> last_scheduled_time;
                                rec.end_time = cpu0_process -> last_scheduled_time + cpu0_process -> segments[cpu0_process -> current_segment].cpu_len;
                                rec.cpu_id = 0;
                                rec.instance = cpu0_process -> current_segment + 1;
                                out0.push_back(rec);

                                cpu0_process -> current_segment++;
                                if (cpu0_process -> current_segment < (int) cpu0_process -> segments.size()) {
                                        cpu0_process -> io_completion_time = rec.end_time + cpu0_process -> segments[cpu0_process -> current_segment - 1].io_len;
                                        io_wait_queue.push_back(cpu0_process);
                                } else {
                                        cpu0_process -> finish_time = rec.end_time;
                                        completed_count++;
                                }
                                cpu0_process = nullptr;
                        }
                }

                if (cpu1_process) {
                        cpu1_process -> time_left--;
                        if (cpu1_process -> time_left == 0) {
                                Record rec;
                                rec.process_id = cpu1_process -> id;
                                rec.start_time = cpu1_process -> last_scheduled_time;
                                rec.end_time = cpu1_process -> last_scheduled_time + cpu1_process -> segments[cpu1_process -> current_segment].cpu_len;
                                rec.cpu_id = 1;
                                rec.instance = cpu1_process -> current_segment + 1;
                                out1.push_back(rec);

                                cpu1_process -> current_segment++;
                                if (cpu1_process -> current_segment < (int) cpu1_process -> segments.size()) {
                                        cpu1_process -> io_completion_time = rec.end_time + cpu1_process -> segments[cpu1_process -> current_segment - 1].io_len;
                                        io_wait_queue.push_back(cpu1_process);
                                } else {
                                        cpu1_process -> finish_time = rec.end_time;
                                        completed_count++;
                                }
                                cpu1_process = nullptr;
                        }
                }

                current_time++;
        }
}

int main(int argc, char * argv[]) {
        if (argc < 3) {
                cerr << "Usage: " << argv[0] << " <algorithm> <workload_file> [output_file]" << endl;
                return 1;
        }
        string algo = argv[1];
        string infile = argv[2];
        string outfile = (argc > 3) ? argv[3] : "";

        vector < Process > processes = load_workload(infile);
        vector < Record > sched0, sched1;

        simulate_two_core_fifo(processes, sched0, sched1);

        double total_turnaround_time = 0;
        int max_turnaround_time = 0;
        int simulator_runtime = 0;
        for (const auto & p: processes) {
                int turnaround_time = p.finish_time - p.arrival_time;
                total_turnaround_time += turnaround_time;
                max_turnaround_time = max(max_turnaround_time, turnaround_time);
                simulator_runtime = max(simulator_runtime, p.finish_time);
        }

        double avg_turnaround_time = processes.empty() ? 0.0 : total_turnaround_time / processes.size();

        cout << "Algorithm: " << algo << endl;
        cout << "Average Turnaround Time: " << fixed << setprecision(2) << avg_turnaround_time << endl;
        cout << "Max Turnaround Time: " << max_turnaround_time << endl;
        cout << "Simulator Runtime: " << simulator_runtime << endl;

        if (!outfile.empty()) {
                ofstream fout(outfile);
                if (!fout.is_open()) {
                        cerr << "Error: Could not open output file " << outfile << endl;
                        return 1;
                }
                dump_schedule(fout, sched0, 0);
                fout << endl;
                dump_schedule(fout, sched1, 1);
                fout.close();
        } else {
                dump_schedule(cout, sched0, 0);
                cout << endl;
                dump_schedule(cout, sched1, 1);
        }
        return 0;
}