#include <iostream>

#include <fstream>

#include <sstream>

#include <vector>

#include <queue>

#include <string>

#include <algorithm>

#include <iomanip>

using namespace std;

struct Seg {
        int cpu;
        int io;
};

struct Job {
        int jid;
        int arrival;
        vector < Seg > segs;
        int seg_idx;
        int remaining;
        int last_start;
        int ran;
        int wait;
        int finish;
        int total_cpu;
        int first_start;
        string name;
        int io_completion_time;
};

struct LogEntry {
        int jid;
        int s;
        int e;
        int cpu_id;
        int inst;
};

void emit_schedule(ostream & os,
        const vector < LogEntry > & log, int cid) {
        if (log.empty()) {
                os << "No processes scheduled on CPU" << cid << "." << endl;
                return;
        }
        os << "CPU" << cid << endl;
        for (const auto & le: log) {
                os << "P" << le.jid << "," << le.inst << "\t" << le.s << "\t" << le.e << endl;
        }
}

vector < Job > parse_workload(const string & file) {
        vector < Job > out;
        ifstream fin(file);
        if (!fin.is_open()) {
                cerr << "Error: Could not open workload file " << file << endl;
                exit(1);
        }
        string line;
        int id = 1;
        while (getline(fin, line)) {
                stringstream ss(line);
                int at;
                if (!(ss >> at)) continue;
                Job j;
                j.jid = id++;
                j.name = "P" + to_string(j.jid);
                j.arrival = at;
                j.seg_idx = 0;
                j.remaining = 0;
                j.last_start = -1;
                j.ran = 0;
                j.wait = 0;
                j.finish = 0;
                j.total_cpu = 0;
                j.first_start = -1;
                j.io_completion_time = -1;

                int cpu_burst, io_burst;
                while (ss >> cpu_burst) {
                        j.total_cpu += cpu_burst;
                        if (ss >> io_burst) {
                                j.segs.push_back({
                                        cpu_burst,
                                        io_burst
                                });
                        } else {
                                j.segs.push_back({
                                        cpu_burst,
                                        0
                                });
                        }
                }
                out.push_back(move(j));
        }
        fin.close();
        return out;
}

struct ShortestCmp {
        bool operator()(Job * a, Job * b) const {
                int va = a -> segs[a -> seg_idx].cpu, vb = b -> segs[b -> seg_idx].cpu;
                if (va != vb) return va > vb;
                if (a -> arrival != b -> arrival) return a -> arrival > b -> arrival; // tie: earlier arrival first (FCFS)
                return a -> jid > b -> jid;
        }
};

void run_npsjf_dual(vector < Job > & jobs, vector < LogEntry > & log0, vector < LogEntry > & log1) {
        priority_queue < Job * , vector < Job * > , ShortestCmp > pq;
        vector < Job * > iolist;
        Job * run0 = nullptr;
        Job * run1 = nullptr;
        int t = 0;
        int completed = 0;
        int n = (int) jobs.size();

        while (completed < n || !pq.empty() || !iolist.empty() || run0 || run1) {
                for (auto & J: jobs) {
                        if (J.arrival == t) {
                                pq.push( & J);
                        }
                }

                for (size_t i = 0; i < iolist.size();) {
                        Job * J = iolist[i];
                        if (t >= J -> io_completion_time) {
                                pq.push(J);
                                iolist.erase(iolist.begin() + i);
                        } else {
                                ++i;
                        }
                }

                if (run0) {
                        run0 -> remaining--;
                        if (run0 -> remaining == 0) {
                                LogEntry le;
                                le.jid = run0 -> jid;
                                le.s = run0 -> last_start;
                                le.e = t;
                                le.cpu_id = 0;
                                le.inst = run0 -> seg_idx + 1;
                                log0.push_back(le);

                                run0 -> ran += run0 -> segs[run0 -> seg_idx].cpu;
                                run0 -> seg_idx++;

                                if (run0 -> seg_idx < (int) run0 -> segs.size()) {
                                        run0 -> io_completion_time = t + run0 -> segs[run0 -> seg_idx - 1].io;
                                        iolist.push_back(run0);
                                } else {
                                        run0 -> finish = t;
                                        completed++;
                                }
                                run0 = nullptr;
                        }
                }

                if (run1) {
                        run1 -> remaining--;
                        if (run1 -> remaining == 0) {
                                LogEntry le;
                                le.jid = run1 -> jid;
                                le.s = run1 -> last_start;
                                le.e = t;
                                le.cpu_id = 1;
                                le.inst = run1 -> seg_idx + 1;
                                log1.push_back(le);

                                run1 -> ran += run1 -> segs[run1 -> seg_idx].cpu;
                                run1 -> seg_idx++;

                                if (run1 -> seg_idx < (int) run1 -> segs.size()) {
                                        run1 -> io_completion_time = t + run1 -> segs[run1 -> seg_idx - 1].io;
                                        iolist.push_back(run1);
                                } else {
                                        run1 -> finish = t;
                                        completed++;
                                }
                                run1 = nullptr;
                        }
                }

                if (!run0 && !pq.empty()) {
                        run0 = pq.top();
                        pq.pop();
                        run0 -> last_start = t;
                        run0 -> remaining = run0 -> segs[run0 -> seg_idx].cpu;
                        if (run0 -> first_start == -1) {
                                run0 -> first_start = t;
                        }
                }

                if (!run1 && !pq.empty()) {
                        run1 = pq.top();
                        pq.pop();
                        run1 -> last_start = t;
                        run1 -> remaining = run1 -> segs[run1 -> seg_idx].cpu;
                        if (run1 -> first_start == -1) {
                                run1 -> first_start = t;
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

        vector < Job > jobs = parse_workload(infile);
        vector < LogEntry > schedule0, schedule1;
        run_npsjf_dual(jobs, schedule0, schedule1);

        double total_turn = 0.0;
        int max_turn = 0;
        int sim_time = 0;
        for (const auto & J: jobs) {
                int tat = J.finish - J.arrival;
                total_turn += tat;
                if (tat > max_turn) max_turn = tat;
                if (J.finish > sim_time) sim_time = J.finish;
        }
        double avg_turn = jobs.empty() ? 0.0 : total_turn / jobs.size();

        cout << "Algorithm: " << alg << endl;
        cout << "Average Turnaround Time: " << fixed << setprecision(2) << avg_turn << endl;
        cout << "Max Turnaround Time: " << max_turn << endl;
        cout << "Simulator Runtime: " << sim_time << endl;

        if (!outfile.empty()) {
                ofstream fout(outfile);
                if (!fout.is_open()) {
                        cerr << "Error: Could not open output file " << outfile << endl;
                        return 1;
                }
                emit_schedule(fout, schedule0, 0);
                fout << endl;
                emit_schedule(fout, schedule1, 1);
                fout.close();
        } else {
                emit_schedule(cout, schedule0, 0);
                cout << endl;
                emit_schedule(cout, schedule1, 1);
        }
        return 0;
}