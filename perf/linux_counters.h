// linux_counters.h
//
// Hardware counters for the -t timing mode of main.cpp (performance_counters,
// performance_counters_holder, setup_performance_counters(), get_counters()). The
// interface originally followed Apple's M1-Cycles helper; the code here is written
// independently. performance_counters_holder is the repository author's own code from
// his M1-Cycles fork, kept in the same shape.
//
// Counted per thread, user space only (exclude_kernel / exclude_hv), so it works with
// kernel.perf_event_paranoid <= 2 and no root. One pinned event group:
//   cycles (leader), branches, branch misses, instructions
//
// Reading: one read() of the group per sample (default). It is exact: the counters count
// user space only, so the syscall itself adds a constant, zero-spread bias.
// Opt-in: FRT_COUNTERS=rdpmc reads through each event's perf mmap page (the documented
// seqlock loop) with lower overhead, but rdpmc is not serializing, so it under-counts
// short calls by tens of cycles and instructions with per-sample jitter. Do not use it
// to time short operations. Falls back to read() if rdpmc is unavailable.
// Both give absolute counts since setup; callers subtract two samples.
//
// Overhead: an empty get_counters() pair is not free, and the cost is NOT subtracted.
// setup_performance_counters() measures it and prints min and median instructions and
// cycles to stderr (with read() it is constant; on an i7-13700 P-core about 103 cycles
// and 42-64 instructions, plus the measured code's own cost). With rdpmc the empty pair
// looks cheaper (about 55 cycles) but that is the under-counting, not accuracy.
//
// The process must stay on one core type: on hybrid Intel CPUs the events belong to
// one PMU (cpu_core or cpu_atom). Setup refuses to run unless every CPU the process may
// run on belongs to that PMU (pin with taskset), and an atexit check fails the run if
// the group was ever not scheduled (time_running behind time_enabled).
//
// GNU GENERAL PUBLIC LICENSE, Version 3 (as the rest of this repository).
#pragma once
#ifdef __linux__

#include <asm/unistd.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// Counts for one measured interval (or one absolute sample), as doubles.
struct performance_counters {
  double cycles = 0;
  double branches = 0;
  double missed_branches = 0;
  double instructions = 0;

  performance_counters() = default;
  explicit performance_counters(double all)
      : cycles(all), branches(all), missed_branches(all), instructions(all) {}
  performance_counters(double cyc, double br, double miss, double ins)
      : cycles(cyc), branches(br), missed_branches(miss), instructions(ins) {}

  performance_counters &operator+=(const performance_counters &o) {
    cycles += o.cycles; branches += o.branches;
    missed_branches += o.missed_branches; instructions += o.instructions;
    return *this;
  }
  performance_counters &operator/=(double d) {
    cycles /= d; branches /= d; missed_branches /= d; instructions /= d;
    return *this;
  }
  friend performance_counters operator-(performance_counters a, const performance_counters &b) {
    a.cycles -= b.cycles; a.branches -= b.branches;
    a.missed_branches -= b.missed_branches; a.instructions -= b.instructions;
    return a;
  }
};

// Collects samples per counter and reports min / max / average / percentiles
// (each counter sorted independently).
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
  uint64_t nr, time_enabled, time_running, value[kNumEvents];
};

struct State {
  int fd[kNumEvents] = {-1, -1, -1, -1};
  perf_event_mmap_page *page[kNumEvents] = {nullptr, nullptr, nullptr, nullptr};
  bool use_rdpmc = false;
  bool ready = false;
  uint64_t pmu_type = 0;
  const char *pmu_name = "cpu";
};
inline State &state() { static State s; return s; }

[[noreturn]] inline void die(const char *what, int err) {
  fprintf(stderr, "linux_counters: %s failed: %s\n", what, err ? strerror(err) : "unexpected result");
  if (err == EACCES || err == EPERM || err == ENOENT || err == ENODEV || err == EOPNOTSUPP)
    fprintf(stderr,
            "  Hardware counters need perf_event_open access. Check /proc/sys/kernel/perf_event_paranoid:\n"
            "  user-space-only counting needs a value <= 2 (sudo sysctl kernel.perf_event_paranoid=2),\n"
            "  and a VM must expose a virtual PMU.\n");
  exit(EXIT_FAILURE);
}
[[noreturn]] inline void die_msg(const char *msg) {
  fprintf(stderr, "linux_counters: %s\n", msg);
  exit(EXIT_FAILURE);
}

// Parses a sysfs cpu list such as "0-7,16,18-19".
inline std::vector<int> parse_cpu_list(const std::string &text) {
  std::vector<int> cpus;
  const char *p = text.c_str();
  while (*p) {
    char *end;
    long lo = strtol(p, &end, 10);
    if (end == p) break;
    long hi = lo;
    if (*end == '-') { p = end + 1; hi = strtol(p, &end, 10); }
    for (long c = lo; c <= hi; ++c) cpus.push_back(static_cast<int>(c));
    p = (*end == ',') ? end + 1 : end;
    if (*end != ',') break;
  }
  return cpus;
}

inline bool read_file(const std::string &path, std::string &out) {
  FILE *f = fopen(path.c_str(), "r");
  if (!f) return false;
  char buf[512];
  size_t n = fread(buf, 1, sizeof(buf) - 1, f);
  fclose(f);
  out.assign(buf, n);
  return true;
}

// Hybrid CPUs (Intel P/E cores): a generic hardware event only counts on the core type it was
// opened for. Finds the PMU (cpu_core / cpu_atom) of the CPU we are on, requires that every CPU
// in our affinity mask belongs to it, and returns its type id (to go in the upper 32 bits of
// config). Returns 0 on a non-hybrid machine.
inline uint64_t hybrid_pmu_type_checked(const char *&pmu_name) {
  const int cpu = sched_getcpu();
  cpu_set_t allowed;
  CPU_ZERO(&allowed);
  const bool have_mask = sched_getaffinity(0, sizeof(allowed), &allowed) == 0;
  for (const char *pmu : {"cpu_core", "cpu_atom"}) {
    const std::string dir = std::string("/sys/bus/event_source/devices/") + pmu + "/";
    std::string cpus_txt, type_txt;
    if (!read_file(dir + "cpus", cpus_txt) || !read_file(dir + "type", type_txt)) continue;
    const std::vector<int> cpus = parse_cpu_list(cpus_txt);
    if (std::find(cpus.begin(), cpus.end(), cpu) == cpus.end()) continue;
    if (have_mask) {
      for (int c = 0; c < CPU_SETSIZE; ++c) {
        if (CPU_ISSET(c, &allowed) && std::find(cpus.begin(), cpus.end(), c) == cpus.end()) {
          std::string core_list, atom_list;
          read_file("/sys/bus/event_source/devices/cpu_core/cpus", core_list);
          read_file("/sys/bus/event_source/devices/cpu_atom/cpus", atom_list);
          for (std::string *l : {&core_list, &atom_list}) l->erase(l->find_last_not_of(" \n") + 1);
          const std::vector<int> core_cpus = parse_cpu_list(core_list);
          fprintf(stderr,
                  "linux_counters: this is a hybrid CPU and the process may run on both core types (CPU %d is not a %s core).\n"
                  "  The counters only work on one core type. cpu_core (P) CPUs: %s; cpu_atom (E) CPUs: %s.\n"
                  "  Pin the process to one P-core, e.g. taskset -c %d ./FlashRadixTree ...\n",
                  c, pmu, core_list.c_str(), atom_list.c_str(), core_cpus.empty() ? cpus.front() : core_cpus.front());
          exit(EXIT_FAILURE);
        }
      }
    }
    pmu_name = pmu;
    return strtoull(type_txt.c_str(), nullptr, 10);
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
  attr.read_format = PERF_FORMAT_GROUP | PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;
  return static_cast<int>(syscall(__NR_perf_event_open, &attr, 0 /*this thread*/, -1 /*any cpu*/, group_fd, 0UL));
}

// One read() of the whole group; exits on error or a short read.
inline GroupRead group_read() {
  GroupRead r;
  ssize_t n = read(state().fd[0], &r, sizeof(r));
  if (n < 0) die("read", errno);
  if (n == 0) die_msg("counters not scheduled (pinned group in error state)");
  if (n != static_cast<ssize_t>(sizeof(r)) || r.nr != kNumEvents) die("read (short read)", 0);
  return r;
}

inline void check_scheduled(const GroupRead &r) {
  // Pinned events are always scheduled while the thread runs, so running tracks enabled.
  if (r.time_running + r.time_enabled / 1000 + 1000 < r.time_enabled)
    die_msg("the counter group was not scheduled on the PMU for part of the run "
            "(time_running < time_enabled); the counts are invalid. Was the process moved to another core type?");
}

inline void atexit_check() {
  if (!state().ready) return;
  GroupRead r;
  ssize_t n = read(state().fd[0], &r, sizeof(r));
  if (n != static_cast<ssize_t>(sizeof(r)) || r.nr != kNumEvents) {
    fprintf(stderr, n == 0 ? "linux_counters: counters not scheduled (pinned group in error state)\n"
                           : "linux_counters: final counter read failed\n");
    fflush(nullptr);
    _Exit(EXIT_FAILURE);
  }
  if (r.time_running + r.time_enabled / 1000 + 1000 < r.time_enabled) {
    fprintf(stderr, "linux_counters: the counter group was not scheduled for part of the run "
                    "(time_running < time_enabled); results are invalid\n");
    fflush(nullptr);
    _Exit(EXIT_FAILURE);
  }
}

#if defined(__x86_64__)
inline uint64_t rdpmc_raw(uint32_t counter) {
  uint32_t lo, hi;
  asm volatile("rdpmc" : "=a"(lo), "=d"(hi) : "c"(counter));
  return (static_cast<uint64_t>(hi) << 32) | lo;
}
// The seqlock loop documented in perf_event_open(2) / perf_event.h. false: not readable now.
inline bool rdpmc_event(const perf_event_mmap_page *pc, uint64_t &out) {
  uint32_t seq, idx, width;
  int64_t offset;
  uint64_t pmc;
  do {
    seq = pc->lock;
    asm volatile("" ::: "memory");
    idx = pc->index;
    offset = pc->offset;
    if (!pc->cap_user_rdpmc || idx == 0) return false;
    width = pc->pmc_width;
    pmc = rdpmc_raw(idx - 1);
    asm volatile("" ::: "memory");
  } while (pc->lock != seq);
  int64_t v = static_cast<int64_t>(pmc << (64 - width)) >> (64 - width);  // sign-extend
  out = static_cast<uint64_t>(offset + v);
  return true;
}
#else
inline bool rdpmc_event(const perf_event_mmap_page *, uint64_t &) { return false; }
#endif

inline performance_counters sample() {
  State &s = state();
  uint64_t v[kNumEvents];
  if (s.use_rdpmc) {
    bool ok = true;
    for (int i = 0; i < kNumEvents && ok; ++i) ok = rdpmc_event(s.page[i], v[i]);
    if (ok) return performance_counters(double(v[0]), double(v[1]), double(v[2]), double(v[3]));
  }
  GroupRead r = group_read();
  check_scheduled(r);
  return performance_counters(double(r.value[0]), double(r.value[1]), double(r.value[2]), double(r.value[3]));
}

}  // namespace linux_counters_detail

// Opens the counter group on the calling thread and starts counting. Exits with a message on failure.
inline void setup_performance_counters() {
  using namespace linux_counters_detail;
  State &s = state();
  if (s.ready) return;
  static const uint64_t configs[kNumEvents] = {
      PERF_COUNT_HW_CPU_CYCLES, PERF_COUNT_HW_BRANCH_INSTRUCTIONS,
      PERF_COUNT_HW_BRANCH_MISSES, PERF_COUNT_HW_INSTRUCTIONS};  // order = GroupRead::value
  s.pmu_type = hybrid_pmu_type_checked(s.pmu_name);
  for (int i = 0; i < kNumEvents; ++i) {
    s.fd[i] = open_event(configs[i] | (s.pmu_type << 32), i == 0 ? -1 : s.fd[0]);
    if (s.fd[i] == -1) die("perf_event_open", errno);
  }
  const char *method = getenv("FRT_COUNTERS");
  const bool want_rdpmc = method && strcmp(method, "rdpmc") == 0;
  if (want_rdpmc) {
    const size_t len = static_cast<size_t>(sysconf(_SC_PAGESIZE));
    bool all = true;
    for (int i = 0; i < kNumEvents; ++i) {
      void *m = mmap(nullptr, len, PROT_READ, MAP_SHARED, s.fd[i], 0);
      if (m == MAP_FAILED) { all = false; break; }
      s.page[i] = static_cast<perf_event_mmap_page *>(m);
    }
    s.use_rdpmc = all;
  }
  if (ioctl(s.fd[0], PERF_EVENT_IOC_RESET, PERF_IOC_FLAG_GROUP) == -1) die("ioctl(PERF_EVENT_IOC_RESET)", errno);
  if (ioctl(s.fd[0], PERF_EVENT_IOC_ENABLE, PERF_IOC_FLAG_GROUP) == -1) die("ioctl(PERF_EVENT_IOC_ENABLE)", errno);
  s.ready = true;

  // The group must be scheduled on the PMU and counting.
  GroupRead r = group_read();
  if (r.time_running == 0 || r.value[0] == 0)
    die_msg("counter group is not counting (PMU busy or unavailable, e.g. NMI watchdog, VM, or the process is on the wrong core type)");
  if (s.use_rdpmc) {  // rdpmc must work for every event, else fall back to read()
    uint64_t v;
    for (int i = 0; i < kNumEvents; ++i)
      if (!rdpmc_event(s.page[i], v)) { s.use_rdpmc = false; break; }
  }
  atexit(atexit_check);

  // Measure what an empty get_counters() pair costs (not subtracted anywhere).
  const int kPairs = 2001;
  std::vector<double> ins(kPairs), cyc(kPairs);
  for (int i = 0; i < kPairs; ++i) {
    performance_counters a = sample();
    performance_counters b = sample();
    ins[i] = b.instructions - a.instructions;
    cyc[i] = b.cycles - a.cycles;
  }
  std::sort(ins.begin(), ins.end());
  std::sort(cyc.begin(), cyc.end());
  fprintf(stderr,
          "linux_counters: method=%s pmu=%s; empty get_counters() pair (included in every sample, not subtracted): "
          "instructions min %.0f median %.0f, cycles min %.0f median %.0f\n",
          s.use_rdpmc ? "rdpmc" : "read()", s.pmu_name, ins.front(), ins[kPairs / 2],
          cyc.front(), cyc[kPairs / 2]);
}

// Absolute user-space counts since setup_performance_counters(); subtract two samples.
inline performance_counters get_counters() {
  using namespace linux_counters_detail;
  return sample();
}

#else
#error "linux_counters.h is Linux only"
#endif
