// linux_counters.h
//
// Linux counterpart of M1-Cycles/m1cycles.h: the same interface
// (performance_counters, performance_counters_holder, setup_performance_counters(),
// get_counters()) on top of perf_event_open(2), so main.cpp's -t mode runs unchanged.
//
// Counted per thread, user space only (exclude_kernel / exclude_hv), so it works
// with kernel.perf_event_paranoid <= 2 and no root. One event group, read with a
// single read() per sample:
//   cycles (leader), branches, branch misses, instructions
//
// Credits: the performance_counters / performance_counters_holder shape follows
// Daniel Lemire's m1cycles.h (lemire/Code-used-on-Daniel-Lemire-s-blog, as extended in
// mattyv/M1-Cycles). The perf_event_open group set-up follows LinuxEvents from
// Daniel Lemire's linux-perf-events.h (itself from Wojciech Mula's toys,
// https://github.com/WojciechMula/toys/blob/master/000helpers/linux-perf-events.h).
//
// GNU GENERAL PUBLIC LICENSE, Version 3 (as the rest of this repository).
//
// Notes:
//  * get_counters() returns absolute counts since setup; callers subtract two samples.
//    The read() wrapper adds a few tens of user-mode instructions to each sample
//    pair (a constant bias; Apple's kpc read has a similar cost). Kernel time inside
//    the syscall is not counted.
//  * Pin the process (e.g. taskset -c N) to one core: on hybrid Intel CPUs the
//    generic hardware events bind to the core type the thread starts on.
#pragma once
#ifdef __linux__

#include <asm/unistd.h>
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sched.h>
#include <string>
#include <vector>

struct performance_counters {
  double cycles;
  double branches;
  double missed_branches;
  double instructions;
  performance_counters()
      : cycles(0), branches(0), missed_branches(0), instructions(0) {}
  performance_counters(uint64_t c, uint64_t b, uint64_t m, uint64_t i)
      : cycles(c), branches(b), missed_branches(m), instructions(i) {}
  performance_counters(double c, double b, double m, double i)
      : cycles(c), branches(b), missed_branches(m), instructions(i) {}
  performance_counters(double init)
      : cycles(init), branches(init), missed_branches(init), instructions(init) {}

  inline performance_counters &operator-=(const performance_counters &other) {
    cycles -= other.cycles;
    branches -= other.branches;
    missed_branches -= other.missed_branches;
    instructions -= other.instructions;
    return *this;
  }
  inline performance_counters &min(const performance_counters &other) {
    cycles = other.cycles < cycles ? other.cycles : cycles;
    branches = other.branches < branches ? other.branches : branches;
    missed_branches = other.missed_branches < missed_branches ? other.missed_branches : missed_branches;
    instructions = other.instructions < instructions ? other.instructions : instructions;
    return *this;
  }
  inline performance_counters &max(const performance_counters &other) {
    cycles = other.cycles > cycles ? other.cycles : cycles;
    branches = other.branches > branches ? other.branches : branches;
    missed_branches = other.missed_branches > missed_branches ? other.missed_branches : missed_branches;
    instructions = other.instructions > instructions ? other.instructions : instructions;
    return *this;
  }
  inline performance_counters &operator+=(const performance_counters &other) {
    cycles += other.cycles;
    branches += other.branches;
    missed_branches += other.missed_branches;
    instructions += other.instructions;
    return *this;
  }
  inline performance_counters &operator/=(double numerator) {
    cycles /= numerator;
    branches /= numerator;
    missed_branches /= numerator;
    instructions /= numerator;
    return *this;
  }
};

inline performance_counters operator-(const performance_counters &a, const performance_counters &b) {
  return performance_counters(a.cycles - b.cycles, a.branches - b.branches,
                              a.missed_branches - b.missed_branches,
                              a.instructions - b.instructions);
}

// Collects samples per counter and reports min / max / average / percentiles
// (each counter sorted independently, as in the Apple version).
struct performance_counters_holder {
  std::vector<double> cycles;
  std::vector<double> branches;
  std::vector<double> missed_branches;
  std::vector<double> instructions;
  bool sorted = false;

  inline void push_back(const performance_counters &counters) {
    cycles.push_back(counters.cycles);
    branches.push_back(counters.branches);
    missed_branches.push_back(counters.missed_branches);
    instructions.push_back(counters.instructions);
    sorted = false;
  }

  inline performance_counters avg() {
    performance_counters result(0.0);
    for (size_t i = 0; i < cycles.size(); i++) {
      result.cycles += cycles[i];
      result.branches += branches[i];
      result.missed_branches += missed_branches[i];
      result.instructions += instructions[i];
    }
    result /= cycles.size();
    return result;
  }

  inline void sort() {
    std::sort(cycles.begin(), cycles.end());
    std::sort(branches.begin(), branches.end());
    std::sort(missed_branches.begin(), missed_branches.end());
    std::sort(instructions.begin(), instructions.end());
  }

  inline performance_counters percentile(double percentile) {
    if (!sorted) { sort(); sorted = true; }
    performance_counters result(0.0);
    size_t index = cycles.size() * percentile;
    result.cycles = cycles[index];
    result.branches = branches[index];
    result.missed_branches = missed_branches[index];
    result.instructions = instructions[index];
    return result;
  }

  inline performance_counters min() {
    if (!sorted) { sort(); sorted = true; }
    performance_counters result(0.0);
    result.cycles = cycles.front();
    result.branches = branches.front();
    result.missed_branches = missed_branches.front();
    result.instructions = instructions.front();
    return result;
  }

  inline performance_counters max() {
    if (!sorted) { sort(); sorted = true; }
    performance_counters result(0.0);
    result.cycles = cycles.back();
    result.branches = branches.back();
    result.missed_branches = missed_branches.back();
    result.instructions = instructions.back();
    return result;
  }

  void clear() {
    cycles.clear();
    branches.clear();
    missed_branches.clear();
    instructions.clear();
    sorted = false;
  }
};

namespace linux_counters_detail {

constexpr int kNumEvents = 4;
// read() layout with PERF_FORMAT_GROUP | TOTAL_TIME_ENABLED | TOTAL_TIME_RUNNING:
//   u64 nr; u64 time_enabled; u64 time_running; u64 value[nr];
struct GroupRead {
  uint64_t nr, time_enabled, time_running;
  uint64_t value[kNumEvents];
};

inline int &leader_fd() { static int fd = -1; return fd; }

// Hybrid CPUs (Intel P/E cores): a generic hardware event only counts on the core type it was
// opened for, and the kernel picks cpu_core (P) by default. So on a hybrid machine, name the
// PMU of the core we are running on in the upper 32 bits of config (PERF_PMU_TYPE_SHIFT).
// Returns 0 when the machine is not hybrid. The process must stay on that core (taskset).
inline uint64_t hybrid_pmu_type_for_this_cpu() {
  const int cpu = sched_getcpu();
  for (const char *pmu : {"cpu_core", "cpu_atom"}) {
    std::string dir = std::string("/sys/bus/event_source/devices/") + pmu + "/";
    FILE *f = fopen((dir + "cpus").c_str(), "r");
    if (!f) continue;
    char buf[256] = {0};
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    bool in_list = false;
    for (char *p = buf; *p;) {  // list like "0-7,16,18-19"
      char *end;
      long lo = strtol(p, &end, 10);
      if (end == p) break;
      long hi = lo;
      if (*end == '-') { p = end + 1; hi = strtol(p, &end, 10); }
      if (cpu >= lo && cpu <= hi) in_list = true;
      p = (*end == ',') ? end + 1 : end;
      if (p == end && *end != ',') break;
    }
    if (!in_list) continue;
    f = fopen((dir + "type").c_str(), "r");
    if (!f) continue;
    unsigned long type = 0;
    int ok = fscanf(f, "%lu", &type);
    fclose(f);
    if (ok == 1) return type;
  }
  return 0;
}

inline int open_event(uint64_t config, int group_fd) {
  perf_event_attr attr;
  memset(&attr, 0, sizeof(attr));
  attr.type = PERF_TYPE_HARDWARE;
  attr.size = sizeof(attr);
  attr.config = config;
  attr.disabled = (group_fd == -1) ? 1 : 0;  // children follow the leader
  attr.pinned = (group_fd == -1) ? 1 : 0;    // never multiplexed out
  attr.exclude_kernel = 1;                   // user space only: works at paranoid=2
  attr.exclude_hv = 1;
  attr.read_format = PERF_FORMAT_GROUP | PERF_FORMAT_TOTAL_TIME_ENABLED |
                     PERF_FORMAT_TOTAL_TIME_RUNNING;
  return static_cast<int>(syscall(__NR_perf_event_open, &attr, 0 /*this thread*/, -1 /*any cpu*/, group_fd, 0UL));
}

[[noreturn]] inline void fail(const char *what) {
  int e = errno;
  fprintf(stderr,
          "linux_counters: %s failed: %s\n"
          "  Hardware counters need perf_event_open access. Check /proc/sys/kernel/perf_event_paranoid:\n"
          "  user-space-only counting needs a value <= 2 (sudo sysctl kernel.perf_event_paranoid=2),\n"
          "  and a VM must expose a virtual PMU.\n",
          what, strerror(e));
  exit(EXIT_FAILURE);
}

}  // namespace linux_counters_detail

// Opens the counter group on the calling thread and starts counting. Exits with a message on failure.
inline void setup_performance_counters() {
  using namespace linux_counters_detail;
  if (leader_fd() != -1) return;
  static const uint64_t configs[kNumEvents] = {
      PERF_COUNT_HW_CPU_CYCLES, PERF_COUNT_HW_BRANCH_INSTRUCTIONS,
      PERF_COUNT_HW_BRANCH_MISSES, PERF_COUNT_HW_INSTRUCTIONS};  // order = GroupRead::value
  const uint64_t pmu_type = hybrid_pmu_type_for_this_cpu();
  int leader = -1;
  for (int i = 0; i < kNumEvents; ++i) {
    int fd = open_event(configs[i] | (pmu_type << 32), leader);
    if (fd == -1) fail("perf_event_open");
    if (leader == -1) leader = fd;
  }
  if (ioctl(leader, PERF_EVENT_IOC_RESET, PERF_IOC_FLAG_GROUP) == -1) fail("ioctl(PERF_EVENT_IOC_RESET)");
  if (ioctl(leader, PERF_EVENT_IOC_ENABLE, PERF_IOC_FLAG_GROUP) == -1) fail("ioctl(PERF_EVENT_IOC_ENABLE)");
  leader_fd() = leader;

  // Sanity check: the group must be scheduled on the PMU and counting.
  GroupRead r;
  if (read(leader, &r, sizeof(r)) != static_cast<ssize_t>(sizeof(r)) || r.nr != kNumEvents) fail("read");
  if (r.time_running == 0 || r.value[0] == 0) {
    fprintf(stderr, "linux_counters: counter group is not counting (PMU busy or unavailable, e.g. NMI watchdog or VM)\n");
    exit(EXIT_FAILURE);
  }
}

// Absolute user-space counts since setup_performance_counters(); subtract two samples.
inline performance_counters get_counters() {
  using namespace linux_counters_detail;
  GroupRead r;
  if (read(leader_fd(), &r, sizeof(r)) != static_cast<ssize_t>(sizeof(r))) {
    static bool warned = false;
    if (!warned) { fprintf(stderr, "linux_counters: read failed (call setup_performance_counters first?)\n"); warned = true; }
    return performance_counters(0.0);
  }
  return performance_counters(r.value[0], r.value[1], r.value[2], r.value[3]);
}

#else
#error "linux_counters.h is Linux only"
#endif
