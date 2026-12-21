#include <iostream>

#include <fstream>

#include <string>

#include <vector>

#include <queue>

#include <sstream>

#include <numeric>

#include <iomanip>

#include <algorithm>

using namespace std;

struct Burst {
        int cpu_time;
        int io_time;
};

struct Process {
        int id;
        int arrival_time;
        vector < Burst > bursts;
        int current_burst_idx;
        int remaining_time;
        int last_scheduled_time;
        int end_time;
        int io_completion_time;
        int first_start_time;
};

struct ScheduleEvent {
        int process_id;
        int start_time;
        int end_time;
        int cpu_id;
        int instance;
};

void print_schedule(ostream & os,
        const vector < ScheduleEvent > & schedule) {
        if (schedule.empty()) {
                os << "No processes scheduled." << endl;
                return;
        }

        int num_cpus = 0;
        for (const auto & event: schedule) {
                if (event.cpu_id + 1 > num_cpus) {
                        num_cpus = event.cpu_id + 1;
                }
        }

        for (int i = 0; i < num_cpus; ++i) {
                os << "CPU" << i << endl;
                for (const auto & event: schedule) {
                        if (event.cpu_id == i) {
                                os << "P" << event.process_id << "," << event.instance << "\t" << event.start_time << "\t" << event.end_time << endl;
                        }
                }
        }
}

vector < Process > read_workload(const string & filename) {
        vector < Process > processes;
        ifstream file(filename);
        if (!file.is_open()) {
                cerr << "Error: Could not open workload file " << filename << endl;
                exit(1);
        }
        string line;
        int process_id = 1;
        while (getline(file, line)) {
                stringstream ss(line);
                int arrival_time;
                if (!(ss >> arrival_time)) {
                        continue;
                }

                Process p;
                p.id = process_id;
                p.arrival_time = arrival_time;
                p.current_burst_idx = 0;
                p.remaining_time = 0;
                p.last_scheduled_time = -1;
                p.end_time = -1;
                p.io_completion_time = -1;
                p.first_start_time = -1;

                int cpu_dur, io_dur;
                while (ss >> cpu_dur) {
                        if (cpu_dur == -1) break;
                        if (ss >> io_dur) {
                                p.bursts.push_back({
                                        cpu_dur,
                                        io_dur
                                });
                        } else {
                                p.bursts.push_back({
                                        cpu_dur,
                                        0
                                });
                        }
                }
                if (!p.bursts.empty()) {
                        processes.push_back(p);
                }
                process_id++;
        }
        file.close();
        return processes;
}

void run_rr(vector < Process > & processes, vector < ScheduleEvent > & schedule, int time_quantum) {
        queue < Process * > ready_queue;
        vector < Process * > io_list;
        Process * current_process = nullptr;
        int current_time = 0;
        int completed_processes = 0;
        int time_slice_used = 0;

        while (completed_processes < processes.size() || !ready_queue.empty() || !io_list.empty() || current_process != nullptr) {

                for (auto & p: processes) {
                        if (p.arrival_time == current_time) {
                                p.remaining_time = p.bursts[p.current_burst_idx].cpu_time;
                                ready_queue.push( & p);
                        }
                }

                for (size_t i = 0; i < io_list.size();) {
                        Process * p = io_list[i];
                        if (current_time >= p -> io_completion_time) {
                                p -> remaining_time = p -> bursts[p -> current_burst_idx].cpu_time;
                                ready_queue.push(p);
                                io_list.erase(io_list.begin() + i);
                        } else {
                                i++;
                        }
                }

                if (current_process != nullptr) {
                        if (time_slice_used >= time_quantum || current_process -> remaining_time <= 0) {
                                ScheduleEvent event;
                                event.process_id = current_process -> id;
                                event.instance = current_process -> current_burst_idx + 1;
                                event.start_time = current_process -> last_scheduled_time;
                                event.end_time = current_time;
                                event.cpu_id = 0;
                                schedule.push_back(event);

                                if (current_process -> remaining_time <= 0) {

                                        current_process -> current_burst_idx++;
                                        if (current_process -> current_burst_idx < current_process -> bursts.size()) {

                                                current_process -> io_completion_time = current_time + current_process -> bursts[current_process -> current_burst_idx - 1].io_time;
                                                io_list.push_back(current_process);
                                        } else {
                                                current_process -> end_time = current_time;
                                                completed_processes++;
                                        }
                                } else {
                                        ready_queue.push(current_process);
                                }
                                current_process = nullptr;
                        }
                }

                if (current_process == nullptr && !ready_queue.empty()) {
                        current_process = ready_queue.front();
                        ready_queue.pop();
                        current_process -> last_scheduled_time = current_time;
                        if (current_process -> first_start_time == -1) {
                                current_process -> first_start_time = current_time;
                        }
                        time_slice_used = 0;
                }

                if (current_process != nullptr) {
                        current_process -> remaining_time--;
                        time_slice_used++;
                }

                current_time++;
        }
}

int main(int argc, char * argv[]) {
        if (argc < 4) {
                cerr << "Usage: " << argv[0] << " <algorithm> <workload_file> <time_quantum> [output_file]" << endl;
                return 1;
        }

        string algorithm = argv[1];
        string filename = argv[2];
        int time_quantum = 0;
        try {
                time_quantum = stoi(argv[3]);
        } catch (const exception &) {
                time_quantum = 0;
        }
        if (time_quantum <= 0) {
                cerr << "Error: time quantum must be a positive integer (got '" << argv[3] << "')" << endl;
                return 1;
        }
        string output_filename = (argc > 4) ? argv[4] : "";

        vector < Process > processes = read_workload(filename);
        vector < ScheduleEvent > schedule;

        run_rr(processes, schedule, time_quantum);

        double total_turnaround_time = 0;
        int max_turnaround_time = 0;
        int total_runtime = 0;
        if (!processes.empty()) {
                total_runtime = 0;
                for (const auto & p: processes) {
                        int turnaround_time = p.end_time - p.arrival_time;
                        total_turnaround_time += turnaround_time;
                        max_turnaround_time = max(max_turnaround_time, turnaround_time);
                        total_runtime = max(total_runtime, p.end_time);
                }
        }
        double avg_turnaround_time = processes.empty() ? 0.0 : total_turnaround_time / processes.size();

        cout << "Algorithm: " << algorithm << endl;
        cout << "Average Turnaround Time: " << fixed << setprecision(2) << avg_turnaround_time << endl;
        cout << "Max Turnaround Time: " << max_turnaround_time << endl;
        cout << "Simulator Runtime: " << total_runtime << endl;

        if (!output_filename.empty()) {
                ofstream output_file(output_filename);
                if (!output_file.is_open()) {
                        cerr << "Error: Could not open output file " << output_filename << endl;
                        return 1;
                }
                print_schedule(output_file, schedule);
                output_file.close();
        } else {
                print_schedule(cout, schedule);
        }
        return 0;
}