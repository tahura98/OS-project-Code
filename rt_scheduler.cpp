/*
 * E. Real-Time Task Scheduler and Schedulability Analyzer
 *
 * Supports:
 *   RM  - Rate Monotonic scheduling, static priority by shortest period
 *   EDF - Earliest Deadline First scheduling, dynamic priority by deadline
 *   BOTH - Run both algorithms for comparison
 *
 * Compile:
 *   g++ -Wall -Wextra -std=c++17 rt_scheduler.cpp -o rt_scheduler
 *
 * Run:
 *   ./rt_scheduler BOTH tasks.txt
 */

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

struct Task {
    int id{};
    int execution_time{};
    int period{};
    int relative_deadline{};
    int remaining_time{0};
    int absolute_deadline{0};
    int release_time{0};
    int jobs_released{0};
    int jobs_completed{0};
    bool deadline_missed{false};
};

struct GanttEntry {
    int start{};
    int end{};
    string label;
};

static int gcd_int(int a, int b) {
    while (b != 0) {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}

static int lcm_int(int a, int b) {
    return (a / gcd_int(a, b)) * b;
}

static vector<Task> built_in_tasks() {
    return {
        {1, 2, 5, 5},
        {2, 4, 10, 10},
        {3, 1, 20, 20}
    };
}

static vector<Task> read_tasks(const string &filename) {
    ifstream in(filename);
    if (!in) {
        cerr << "Could not open " << filename << ". Using built-in sample tasks.\n";
        return built_in_tasks();
    }

    vector<Task> tasks;
    string line;
    while (getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        istringstream iss(line);
        Task t;
        if (iss >> t.id >> t.execution_time >> t.period) {
            if (!(iss >> t.relative_deadline)) {
                t.relative_deadline = t.period;
            }
            if (t.execution_time > 0 && t.period > 0 && t.relative_deadline > 0) {
                tasks.push_back(t);
            }
        }
    }

    if (tasks.empty()) {
        cerr << "Input file contained no valid tasks. Using built-in sample tasks.\n";
        return built_in_tasks();
    }

    return tasks;
}

static double utilization(const vector<Task> &tasks) {
    double u = 0.0;
    for (const auto &t : tasks) {
        u += static_cast<double>(t.execution_time) / static_cast<double>(t.period);
    }
    return u;
}

static double rm_bound(int n) {
    return static_cast<double>(n) * (pow(2.0, 1.0 / static_cast<double>(n)) - 1.0);
}

static int hyperperiod(const vector<Task> &tasks) {
    int hp = tasks[0].period;
    for (size_t i = 1; i < tasks.size(); i++) {
        hp = lcm_int(hp, tasks[i].period);
    }
    return hp;
}

static void add_gantt(vector<GanttEntry> &gantt, int time, const string &label) {
    if (!gantt.empty() && gantt.back().label == label && gantt.back().end == time) {
        gantt.back().end = time + 1;
    } else {
        gantt.push_back({time, time + 1, label});
    }
}

static int select_rm(const vector<Task> &tasks) {
    int best = -1;
    for (size_t i = 0; i < tasks.size(); i++) {
        const Task &t = tasks[i];
        if (t.remaining_time <= 0) continue;
        if (best == -1 ||
            t.period < tasks[best].period ||
            (t.period == tasks[best].period && t.id < tasks[best].id)) {
            best = static_cast<int>(i);
        }
    }
    return best;
}

static int select_edf(const vector<Task> &tasks) {
    int best = -1;
    for (size_t i = 0; i < tasks.size(); i++) {
        const Task &t = tasks[i];
        if (t.remaining_time <= 0) continue;
        if (best == -1 ||
            t.absolute_deadline < tasks[best].absolute_deadline ||
            (t.absolute_deadline == tasks[best].absolute_deadline && t.id < tasks[best].id)) {
            best = static_cast<int>(i);
        }
    }
    return best;
}

static void release_jobs(vector<Task> &tasks, int current_time) {
    for (auto &t : tasks) {
        if (current_time % t.period == 0) {
            if (t.remaining_time > 0) {
                t.deadline_missed = true;
                cout << "Deadline miss: Task " << t.id
                     << " had unfinished work when a new job released at time "
                     << current_time << "\n";
            }
            t.remaining_time = t.execution_time;
            t.release_time = current_time;
            t.absolute_deadline = current_time + t.relative_deadline;
            t.jobs_released++;
        }
    }
}

static void check_deadlines(vector<Task> &tasks, int current_time) {
    for (auto &t : tasks) {
        if (t.remaining_time > 0 && current_time >= t.absolute_deadline) {
            if (!t.deadline_missed) {
                cout << "Deadline miss: Task " << t.id
                     << " missed deadline at time " << current_time << "\n";
            }
            t.deadline_missed = true;
        }
    }
}

static void print_gantt(const vector<GanttEntry> &gantt) {
    cout << "Gantt Chart:\n";
    for (const auto &entry : gantt) {
        cout << "[" << entry.start << "-" << entry.end << ": " << entry.label << "] ";
    }
    cout << "\n";
}

static void print_task_summary(const vector<Task> &tasks) {
    cout << "\nTask Summary:\n";
    cout << left
         << setw(8) << "Task"
         << setw(8) << "C"
         << setw(8) << "T"
         << setw(8) << "D"
         << setw(12) << "Released"
         << setw(12) << "Completed"
         << setw(12) << "Missed?" << "\n";
    cout << string(68, '-') << "\n";

    for (const auto &t : tasks) {
        cout << left
             << setw(8) << t.id
             << setw(8) << t.execution_time
             << setw(8) << t.period
             << setw(8) << t.relative_deadline
             << setw(12) << t.jobs_released
             << setw(12) << t.jobs_completed
             << setw(12) << (t.deadline_missed ? "YES" : "NO") << "\n";
    }
}

static bool simulate(vector<Task> original_tasks, const string &mode) {
    vector<Task> tasks = original_tasks;
    int hp = hyperperiod(tasks);

    /* Avoid accidentally producing a huge output if a custom task set has a very large LCM. */
    const int max_sim_time = 1000;
    if (hp > max_sim_time) {
        cout << "Hyperperiod is " << hp << ", so this demo limits simulation to "
             << max_sim_time << " time units.\n";
        hp = max_sim_time;
    }

    vector<GanttEntry> gantt;

    cout << "\n========================================\n";
    cout << mode << " Simulation\n";
    cout << "Simulation length: " << hp << " time units\n";
    cout << "========================================\n";

    for (int current_time = 0; current_time < hp; current_time++) {
        check_deadlines(tasks, current_time);
        release_jobs(tasks, current_time);

        int selected = -1;
        if (mode == "RM") {
            selected = select_rm(tasks);
        } else {
            selected = select_edf(tasks);
        }

        if (selected == -1) {
            add_gantt(gantt, current_time, "IDLE");
        } else {
            Task &t = tasks[static_cast<size_t>(selected)];
            add_gantt(gantt, current_time, "T" + to_string(t.id));
            t.remaining_time--;
            if (t.remaining_time == 0) {
                t.jobs_completed++;
            }
        }
    }

    check_deadlines(tasks, hp);

    print_gantt(gantt);
    print_task_summary(tasks);

    bool ok = true;
    for (const auto &t : tasks) {
        if (t.deadline_missed) ok = false;
    }

    cout << "Result: " << (ok ? "No deadline miss in simulation" : "Deadline miss detected") << "\n";
    return ok;
}

static void print_schedulability_analysis(const vector<Task> &tasks) {
    double u = utilization(tasks);
    double rb = rm_bound(static_cast<int>(tasks.size()));

    cout << fixed << setprecision(3);
    cout << "Real-Time Schedulability Analysis\n";
    cout << "Tasks: " << tasks.size() << "\n";
    cout << "Total utilization U = " << u << "\n";
    cout << "RM utilization bound = " << rb << "\n";

    if (u <= rb) {
        cout << "RM test: guaranteed schedulable by utilization bound.\n";
    } else {
        cout << "RM test: inconclusive by utilization bound; simulation result is needed.\n";
    }

    if (u <= 1.0) {
        cout << "EDF test: schedulable by utilization bound when deadlines equal periods.\n";
    } else {
        cout << "EDF test: not schedulable because utilization is greater than 1.\n";
    }
}

int main(int argc, char *argv[]) {
    string mode = "BOTH";
    string filename;

    if (argc >= 2) {
        mode = argv[1];
    }
    if (argc >= 3) {
        filename = argv[2];
    }

    transform(mode.begin(), mode.end(), mode.begin(), ::toupper);
    if (mode != "RM" && mode != "EDF" && mode != "BOTH") {
        cerr << "Usage: " << argv[0] << " [RM|EDF|BOTH] [task_file]\n";
        return 1;
    }

    vector<Task> tasks = filename.empty() ? built_in_tasks() : read_tasks(filename);

    print_schedulability_analysis(tasks);

    if (mode == "RM" || mode == "BOTH") {
        simulate(tasks, "RM");
    }

    if (mode == "EDF" || mode == "BOTH") {
        simulate(tasks, "EDF");
    }

    return 0;
}
