/*
 * D. Time-Sliced Multilevel Queue Scheduler Simulator
 *
 * Queue allocation per global 10-unit cycle:
 *   Q1 System       priority 0-10   Round Robin, 5 units, quantum 2
 *   Q2 Interactive  priority 11-20  Shortest Job First, 3 units
 *   Q3 Batch        priority 21-30  First-Come First-Served, 2 units
 *
 * Compile:
 *   g++ -Wall -Wextra -std=c++17 mlq_sim.cpp -o mlq_sim
 *
 * Run:
 *   ./mlq_sim processes.txt
 */

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

struct Process {
    int pid{};
    int arrival_time{};
    int burst_time{};
    int remaining_time{};
    int priority{};
    int queue_id{};
    int first_start_time{-1};
    int completion_time{-1};
};

struct GanttEntry {
    int start{};
    int end{};
    string label;
};

static int queue_id_from_priority(int priority) {
    if (priority >= 0 && priority <= 10) return 1;
    if (priority >= 11 && priority <= 20) return 2;
    return 3;
}

static string queue_name(int queue_id) {
    if (queue_id == 1) return "Q1/RR";
    if (queue_id == 2) return "Q2/SJF";
    return "Q3/FCFS";
}

static vector<Process> built_in_processes() {
    return {
        {1, 0, 7, 7, 5, 1},
        {2, 1, 4, 4, 8, 1},
        {3, 2, 9, 9, 14, 2},
        {4, 3, 5, 5, 18, 2},
        {5, 4, 8, 8, 25, 3},
        {6, 5, 3, 3, 28, 3},
        {7, 6, 6, 6, 2, 1}
    };
}

static vector<Process> read_processes(const string &filename) {
    ifstream in(filename);
    if (!in) {
        cerr << "Could not open " << filename << ". Using built-in sample data.\n";
        return built_in_processes();
    }

    vector<Process> processes;
    string line;
    while (getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        istringstream iss(line);
        Process p;
        if (iss >> p.pid >> p.arrival_time >> p.burst_time >> p.priority) {
            p.remaining_time = p.burst_time;
            p.queue_id = queue_id_from_priority(p.priority);
            processes.push_back(p);
        }
    }

    if (processes.empty()) {
        cerr << "Input file contained no valid processes. Using built-in sample data.\n";
        return built_in_processes();
    }

    return processes;
}

static int count_finished(const vector<Process> &processes) {
    int count = 0;
    for (const auto &p : processes) {
        if (p.remaining_time == 0) count++;
    }
    return count;
}

static void add_gantt(vector<GanttEntry> &gantt, int time, const string &label) {
    if (!gantt.empty() && gantt.back().label == label && gantt.back().end == time) {
        gantt.back().end = time + 1;
    } else {
        gantt.push_back({time, time + 1, label});
    }
}

static int select_q1_rr(vector<Process> &processes, int current_time, size_t &rr_cursor) {
    const size_t n = processes.size();
    if (n == 0) return -1;

    for (size_t checked = 0; checked < n; checked++) {
        size_t idx = (rr_cursor + checked) % n;
        const Process &p = processes[idx];
        if (p.queue_id == 1 && p.arrival_time <= current_time && p.remaining_time > 0) {
            rr_cursor = (idx + 1) % n;
            return static_cast<int>(idx);
        }
    }

    return -1;
}

static int select_q2_sjf(const vector<Process> &processes, int current_time) {
    int best = -1;
    for (size_t i = 0; i < processes.size(); i++) {
        const Process &p = processes[i];
        if (p.queue_id != 2 || p.arrival_time > current_time || p.remaining_time <= 0) continue;
        if (best == -1 ||
            p.remaining_time < processes[best].remaining_time ||
            (p.remaining_time == processes[best].remaining_time && p.arrival_time < processes[best].arrival_time) ||
            (p.remaining_time == processes[best].remaining_time && p.arrival_time == processes[best].arrival_time && p.pid < processes[best].pid)) {
            best = static_cast<int>(i);
        }
    }
    return best;
}

static int select_q3_fcfs(const vector<Process> &processes, int current_time) {
    int best = -1;
    for (size_t i = 0; i < processes.size(); i++) {
        const Process &p = processes[i];
        if (p.queue_id != 3 || p.arrival_time > current_time || p.remaining_time <= 0) continue;
        if (best == -1 ||
            p.arrival_time < processes[best].arrival_time ||
            (p.arrival_time == processes[best].arrival_time && p.pid < processes[best].pid)) {
            best = static_cast<int>(i);
        }
    }
    return best;
}

static void run_one_tick(vector<Process> &processes,
                         vector<GanttEntry> &gantt,
                         int &current_time,
                         int idx) {
    if (idx < 0) {
        add_gantt(gantt, current_time, "IDLE");
        current_time++;
        return;
    }

    Process &p = processes[static_cast<size_t>(idx)];
    if (p.first_start_time == -1) {
        p.first_start_time = current_time;
    }

    add_gantt(gantt, current_time, "P" + to_string(p.pid));
    p.remaining_time--;
    current_time++;

    if (p.remaining_time == 0) {
        p.completion_time = current_time;
    }
}

static void execute_q1(vector<Process> &processes,
                       vector<GanttEntry> &gantt,
                       int &current_time,
                       int window,
                       int quantum,
                       size_t &rr_cursor) {
    int used = 0;
    while (used < window && count_finished(processes) < static_cast<int>(processes.size())) {
        int idx = select_q1_rr(processes, current_time, rr_cursor);
        if (idx < 0) {
            run_one_tick(processes, gantt, current_time, -1);
            used++;
            continue;
        }

        int slice = min(quantum, window - used);
        for (int q = 0; q < slice; q++) {
            if (processes[static_cast<size_t>(idx)].remaining_time == 0) break;
            run_one_tick(processes, gantt, current_time, idx);
            used++;
            if (used >= window) break;
        }
    }
}

static void execute_q2(vector<Process> &processes,
                       vector<GanttEntry> &gantt,
                       int &current_time,
                       int window) {
    int used = 0;
    while (used < window && count_finished(processes) < static_cast<int>(processes.size())) {
        int idx = select_q2_sjf(processes, current_time);
        run_one_tick(processes, gantt, current_time, idx);
        used++;
    }
}

static void execute_q3(vector<Process> &processes,
                       vector<GanttEntry> &gantt,
                       int &current_time,
                       int window) {
    int used = 0;
    while (used < window && count_finished(processes) < static_cast<int>(processes.size())) {
        int idx = select_q3_fcfs(processes, current_time);
        run_one_tick(processes, gantt, current_time, idx);
        used++;
    }
}

static void print_gantt(const vector<GanttEntry> &gantt) {
    cout << "\nGantt Chart:\n";
    for (const auto &entry : gantt) {
        cout << "[" << entry.start << "-" << entry.end << ": " << entry.label << "] ";
    }
    cout << "\n";
}

static void print_metrics(const vector<Process> &processes) {
    double total_waiting = 0;
    double total_turnaround = 0;
    double total_response = 0;

    cout << "\nProcess Metrics:\n";
    cout << left
         << setw(6) << "PID"
         << setw(8) << "Queue"
         << setw(8) << "Arr"
         << setw(8) << "Burst"
         << setw(10) << "Finish"
         << setw(12) << "Turnaround"
         << setw(10) << "Waiting"
         << setw(10) << "Response" << "\n";
    cout << string(72, '-') << "\n";

    for (const auto &p : processes) {
        int turnaround = p.completion_time - p.arrival_time;
        int waiting = turnaround - p.burst_time;
        int response = p.first_start_time - p.arrival_time;

        total_waiting += waiting;
        total_turnaround += turnaround;
        total_response += response;

        cout << left
             << setw(6) << p.pid
             << setw(8) << queue_name(p.queue_id)
             << setw(8) << p.arrival_time
             << setw(8) << p.burst_time
             << setw(10) << p.completion_time
             << setw(12) << turnaround
             << setw(10) << waiting
             << setw(10) << response << "\n";
    }

    double n = static_cast<double>(processes.size());
    cout << string(72, '-') << "\n";
    cout << fixed << setprecision(2);
    cout << "Average waiting time    : " << total_waiting / n << "\n";
    cout << "Average turnaround time : " << total_turnaround / n << "\n";
    cout << "Average response time   : " << total_response / n << "\n";
}

int main(int argc, char *argv[]) {
    vector<Process> processes;
    if (argc >= 2) {
        processes = read_processes(argv[1]);
    } else {
        cout << "No input file provided. Using built-in sample data.\n";
        processes = built_in_processes();
    }

    cout << "Time-Sliced MLQ Scheduler\n";
    cout << "Global cycle: 10 units => Q1 5 units, Q2 3 units, Q3 2 units\n";
    cout << "Q1: RR quantum 2 | Q2: SJF | Q3: FCFS\n";

    int current_time = 0;
    const int q1_window = 5;
    const int q2_window = 3;
    const int q3_window = 2;
    const int rr_quantum = 2;
    size_t rr_cursor = 0;
    vector<GanttEntry> gantt;

    while (count_finished(processes) < static_cast<int>(processes.size())) {
        execute_q1(processes, gantt, current_time, q1_window, rr_quantum, rr_cursor);
        if (count_finished(processes) == static_cast<int>(processes.size())) break;
        execute_q2(processes, gantt, current_time, q2_window);
        if (count_finished(processes) == static_cast<int>(processes.size())) break;
        execute_q3(processes, gantt, current_time, q3_window);
    }

    print_gantt(gantt);
    print_metrics(processes);

    return 0;
}
