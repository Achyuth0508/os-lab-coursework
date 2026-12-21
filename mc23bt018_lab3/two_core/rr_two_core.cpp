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
        int cpu;
        int io;
};

struct Task {
        int id;
        int arrive;
        vector < Segment > segs;
        int seg_idx;
        int remaining;
        int last_start;
        int ran;
        int waited;
        int finished_at;
        int total_cpu;
        int first_start;
        string label;
        int io_completion_time;
};

struct Slot {
        int task_id;
        int start_t;
        int end_t;
        int core_id;
        int iter;
};

vector < Task > parse_workload(const string & fname) {
        ifstream fin(fname);
        if (!fin.is_open()) {
                cerr << "Error: Could not open workload file " << fname << endl;
                exit(1);
        }
        vector < Task > out;
        string line;
        int idgen = 1;
        while (getline(fin, line)) {
                stringstream ss(line);
                int at;
                if (!(ss >> at)) continue;
                Task t;
                t.id = idgen++;
                t.label = "P" + to_string(t.id);
                t.arrive = at;
                t.seg_idx = 0;
                t.remaining = 0;
                t.last_start = -1;
                t.ran = 0;
                t.waited = 0;
                t.finished_at = 0;
                t.total_cpu = 0;
                t.first_start = -1;
                t.io_completion_time = -1;

                int cpu_dur, io_dur;
                while (ss >> cpu_dur) {
                        t.total_cpu += cpu_dur;
                        if (ss >> io_dur) {
                                t.segs.push_back({
                                        cpu_dur,
                                        io_dur
                                });
                        } else {
                                t.segs.push_back({
                                        cpu_dur,
                                        0
                                });
                        }
                }
                out.push_back(move(t));
        }
        fin.close();
        return out;
}

void write_schedule(ostream & os,
        const vector < Slot > & sched, int core) {
        if (sched.empty()) {
                os << "No processes scheduled on CPU" << core << "." << endl;
                return;
        }
        os << "CPU" << core << endl;
        for (const auto & s: sched) {
                os << "P" << s.task_id << "," << s.iter << "\t" << s.start_t << "\t" << s.end_t << endl;
        }
}

void run_rr_dual_core(vector < Task > & tasks, vector < Slot > & out0, vector < Slot > & out1, int quantum) {
        queue < Task * > ready;
        vector < Task * > io_list;
        Task * core0 = nullptr;
        int used0 = 0;
        Task * core1 = nullptr;
        int used1 = 0;
        int time = 0;
        int completed = 0;
        int n = (int) tasks.size();

        while (completed < n || !ready.empty() || !io_list.empty() || core0 || core1) {
                for (auto & t: tasks) {
                        if (t.arrive == time) {
                                t.remaining = t.segs[t.seg_idx].cpu;
                                ready.push( & t);
                        }
                }

                for (size_t i = 0; i < io_list.size();) {
                        Task * t = io_list[i];
                        if (time >= t -> io_completion_time) {
                                t -> remaining = t -> segs[t -> seg_idx].cpu;
                                ready.push(t);
                                io_list.erase(io_list.begin() + i);
                        } else {
                                ++i;
                        }
                }

                auto process_core_preempt = [ & ](Task * & core, int & used, vector < Slot > & out, int core_id) {
                        if (core) {
                                bool is_complete = core -> remaining == 0;
                                bool is_quantum_expired = used >= quantum;

                                if (is_complete || is_quantum_expired) {
                                        out.push_back({
                                                core -> id,
                                                core -> last_start,
                                                time,
                                                core_id,
                                                core -> seg_idx + 1
                                        });

                                        if (is_complete) {
                                                core -> seg_idx++;
                                                if (core -> seg_idx < (int) core -> segs.size()) {
                                                        core -> io_completion_time = time + core -> segs[core -> seg_idx - 1].io;
                                                        io_list.push_back(core);
                                                } else {
                                                        core -> finished_at = time;
                                                        completed++;
                                                }
                                        } else {
                                                ready.push(core);
                                        }
                                        core = nullptr;
                                }
                        }
                };

                process_core_preempt(core0, used0, out0, 0);
                process_core_preempt(core1, used1, out1, 1);

                if (!core0 && !ready.empty()) {
                        core0 = ready.front();
                        ready.pop();
                        core0 -> last_start = time;
                        if (core0 -> first_start == -1) core0 -> first_start = time;
                        used0 = 0;
                }

                if (!core1 && !ready.empty()) {
                        core1 = ready.front();
                        ready.pop();
                        core1 -> last_start = time;
                        if (core1 -> first_start == -1) core1 -> first_start = time;
                        used1 = 0;
                }

                if (core0) {
                        core0 -> remaining--;
                        used0++;
                }
                if (core1) {
                        core1 -> remaining--;
                        used1++;
                }

                time++;
        }
}

int main(int argc, char * argv[]) {
        if (argc < 4) {
                cerr << "Usage: " << argv[0] << " <algorithm> <workload_file> <time_quantum> [output_file]" << endl;
                return 1;
        }

        string algo = argv[1];
        string infile = argv[2];
        int quantum = 0;
        try {
                quantum = stoi(argv[3]);
        } catch (const exception &) {
                quantum = 0;
        }
        if (quantum <= 0) {
                cerr << "Error: time quantum must be a positive integer (got '" << argv[3] << "')" << endl;
                return 1;
        }
        string outfile = (argc > 4) ? argv[4] : "";

        vector < Task > tasks = parse_workload(infile);
        if (tasks.empty()) {
                cerr << "No tasks parsed from workload file." << endl;
                return 1;
        }
        vector < Slot > schedule0, schedule1;

        run_rr_dual_core(tasks, schedule0, schedule1, quantum);

        double total_turn = 0;
        int max_turn = 0;
        int runtime = 0;
        for (const auto & t: tasks) {
                int tat = t.finished_at - t.arrive;
                total_turn += tat;
                max_turn = max(max_turn, tat);
                if (t.finished_at > runtime) runtime = t.finished_at;
        }
        double avg_turn = tasks.empty() ? 0.0 : total_turn / tasks.size();

        cout << "Algorithm: " << algo << endl;
        cout << "Average Turnaround Time: " << fixed << setprecision(2) << avg_turn << endl;
        cout << "Max Turnaround Time: " << max_turn << endl;
        cout << "Simulator Runtime: " << runtime << endl;

        if (!outfile.empty()) {
                ofstream fout(outfile);
                if (!fout.is_open()) {
                        cerr << "Error: Could not open output file " << outfile << endl;
                        return 1;
                }
                write_schedule(fout, schedule0, 0);
                fout << endl;
                write_schedule(fout, schedule1, 1);
                fout.close();
        } else {
                write_schedule(cout, schedule0, 0);
                cout << endl;
                write_schedule(cout, schedule1, 1);
        }
        return 0;
}