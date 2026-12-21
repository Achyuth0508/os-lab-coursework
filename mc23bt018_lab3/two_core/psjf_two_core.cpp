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
        int seg_idx = 0;
        int remaining = 0;
        int last_start = 0;
        int ran = 0;
        int wait = 0;
        int finish = 0;
        int total_cpu = 0;
        int first_start = -1;
        string name;
        int io_completion_time = -1;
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
                if (line.empty()) continue;
                stringstream ss(line);
                vector < int > tokens;
                int x;
                while (ss >> x) tokens.push_back(x);
                if (tokens.empty()) continue;
                int arrival = tokens[0];
                Job j;
                j.jid = id++;
                j.name = "P" + to_string(j.jid);
                j.arrival = arrival;
                j.seg_idx = 0;
                j.remaining = 0;
                j.last_start = -1;
                j.ran = 0;
                j.wait = 0;
                j.finish = 0;
                j.total_cpu = 0;
                j.first_start = -1;
                j.io_completion_time = -1;

                size_t idx = 1;
                while (idx < tokens.size() && tokens[idx] != -1) {
                        int cpu = tokens[idx++];
                        int io = 0;
                        if (idx < tokens.size() && tokens[idx] != -1) {
                                io = tokens[idx++];
                        }
                        j.segs.push_back({
                                cpu,
                                io
                        });
                        j.total_cpu += cpu;
                }

                if (j.segs.empty()) {
                        continue;
                }
                out.push_back(move(j));
        }
        fin.close();
        return out;
}

struct ShortestCmp {
        bool operator()(Job * a, Job * b) const {
                if (a -> remaining != b -> remaining) return a -> remaining > b -> remaining;
                if (a -> arrival != b -> arrival) return a -> arrival > b -> arrival;
                return a -> jid > b -> jid;
        }
};

void run_psjf_two_core(vector < Job > & jobs,
        vector < LogEntry > & log0,
        vector < LogEntry > & log1,
        double & avg_turn,
        int & max_turn,
        int & sim_time) {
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
                                J.remaining = J.segs[J.seg_idx].cpu;
                                pq.push( & J);
                        }
                }

                for (size_t i = 0; i < iolist.size();) {
                        Job * job = iolist[i];
                        if (t >= job -> io_completion_time) {
                                job -> remaining = job -> segs[job -> seg_idx].cpu;
                                pq.push(job);
                                iolist.erase(iolist.begin() + i);
                        } else {
                                ++i;
                        }
                }

                if (run0 && !pq.empty()) {
                        Job * candidate = pq.top();
                        if (candidate -> remaining < run0 -> remaining) {
                                LogEntry le {
                                        run0 -> jid, run0 -> last_start, t, 0, run0 -> seg_idx + 1
                                };
                                log0.push_back(le);
                                pq.push(run0);
                                run0 = nullptr;
                        }
                }
                if (run1 && !pq.empty()) {
                        Job * candidate = pq.top();
                        if (candidate -> remaining < run1 -> remaining) {
                                LogEntry le {
                                        run1 -> jid, run1 -> last_start, t, 1, run1 -> seg_idx + 1
                                };
                                log1.push_back(le);
                                pq.push(run1);
                                run1 = nullptr;
                        }
                }

                if (!run0 && !pq.empty()) {
                        run0 = pq.top();
                        pq.pop();
                        run0 -> last_start = t;
                        if (run0 -> first_start == -1) run0 -> first_start = t;
                }
                if (!run1 && !pq.empty()) {
                        run1 = pq.top();
                        pq.pop();
                        run1 -> last_start = t;
                        if (run1 -> first_start == -1) run1 -> first_start = t;
                }

                if (run0) {
                        run0 -> remaining--;
                        if (run0 -> remaining == 0) {
                                LogEntry le {
                                        run0 -> jid, run0 -> last_start, t + 1, 0, run0 -> seg_idx + 1
                                };
                                log0.push_back(le);
                                run0 -> seg_idx++;
                                if (run0 -> seg_idx < (int) run0 -> segs.size()) {
                                        run0 -> io_completion_time = t + 1 + run0 -> segs[run0 -> seg_idx - 1].io;
                                        iolist.push_back(run0);
                                } else {
                                        run0 -> finish = t + 1;
                                        completed++;
                                }
                                run0 = nullptr;
                        }
                }

                if (run1) {
                        run1 -> remaining--;
                        if (run1 -> remaining == 0) {
                                LogEntry le {
                                        run1 -> jid, run1 -> last_start, t + 1, 1, run1 -> seg_idx + 1
                                };
                                log1.push_back(le);
                                run1 -> seg_idx++;
                                if (run1 -> seg_idx < (int) run1 -> segs.size()) {
                                        run1 -> io_completion_time = t + 1 + run1 -> segs[run1 -> seg_idx - 1].io;
                                        iolist.push_back(run1);
                                } else {
                                        run1 -> finish = t + 1;
                                        completed++;
                                }
                                run1 = nullptr;
                        }
                }

                t++;
        }

        sim_time = t;
        double total_turn = 0.0;
        max_turn = 0;
        for (const auto & J: jobs) {
                int tat = J.finish - J.arrival;
                total_turn += tat;
                if (tat > max_turn) max_turn = tat;
        }
        avg_turn = jobs.empty() ? 0.0 : total_turn / jobs.size();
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
        if (jobs.empty()) {
                cerr << "No jobs parsed from workload file." << endl;
                return 1;
        }

        vector < LogEntry > schedule0, schedule1;
        double avg_turn = 0.0;
        int max_turn = 0;
        int sim_time = 0;

        run_psjf_two_core(jobs, schedule0, schedule1, avg_turn, max_turn, sim_time);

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
        }

        return 0;
}