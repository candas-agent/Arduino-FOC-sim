// Several scenarios in one run of the program: <scenario.cfg> <output dir> [<scenario.cfg> <output dir> ...]
// They have the same settings (tsim apart), so they are the same run until the first command that differs, or until the
// end of the shortest. This common part is simulated once; there the process is copied (fork) and each copy goes on with
// its own scenarios. Results: those of one run per scenario, bit for bit (selftest/run_selftests.py, step 3). The runs come one
// after the other, never two at a time. A run that stops before the copy only leaves the files of the first scenario:
// suite/run_suite.py plays the others alone. Included by hal.cpp only.
#pragma once
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif

struct Command { double t; std::string line; };
struct Scenario { std::vector<Command> cmds; double tsim; std::string dir; };
static std::vector<Scenario> g_group;      // [0]: the scenario of this process, then those that are still the same run
static volatile sig_atomic_t g_child = 0;  // the copy that runs while this process waits

// the first command that is not the same in all the scenarios of the group
static size_t firstDifference() {
  for (size_t n = 0;; n++) {
    if (n >= g_group[0].cmds.size()) return n;
    const Command& a = g_group[0].cmds[n];
    for (auto& s : g_group) if (n >= s.cmds.size() || s.cmds[n].t != a.t || s.cmds[n].line != a.line) return n;
  }
}

// time after setup() until which all the scenarios of the group are the same run
static double sharedUntil() {
  const size_t n = firstDifference();
  double t = INFINITY;
  for (auto& s : g_group) t = std::min({t, s.tsim, n < s.cmds.size() ? s.cmds[n].t : INFINITY});
  return t;
}

// the copy writes in the directory of its own scenario, after what the common part wrote
static void takeFile(FILE*& f, const char* name, const std::string& from, const std::string& to) {
  if (!f) return;
  fclose(f);
  f = fopen((to + name).c_str(), "w");
  FILE* old = fopen((from + name).c_str(), "r");
  if (!f || !old) { fprintf(stderr, "cannot copy %s to %s\n", name, to.c_str()); _exit(2); }
  char buf[65536];
  for (size_t n; (n = fread(buf, 1, sizeof buf, old)) > 0;) fwrite(buf, 1, n, f);
  fclose(old);
}

// One copy of the process per scenario, or per group of scenarios that go on together; this process keeps the first.
static void separate() {
  const size_t n = firstDifference();
  auto together = [n](const Scenario& a, const Scenario& b) {
    const bool x = n < a.cmds.size(), y = n < b.cmds.size();
    if (!x && !y) return a.tsim == b.tsim && a.dir == b.dir;  // only the end differs (the same scenario twice: apart)
    return x && y && a.cmds[n].t == b.cmds[n].t && a.cmds[n].line == b.cmds[n].line;
  };
  std::vector<std::vector<Scenario>> parts;
  for (auto& s : g_group) {
    auto p = std::find_if(parts.begin(), parts.end(), [&](auto& q) { return together(q[0], s); });
    if (p == parts.end()) parts.push_back({s}); else p->push_back(s);
  }
  fflush(nullptr);
  for (size_t k = 1; k < parts.size(); k++) {
    const auto t0 = std::chrono::steady_clock::now();
    sigset_t term, before;  // SIGTERM waits until g_child is known
    sigemptyset(&term);
    sigaddset(&term, SIGTERM);
    sigprocmask(SIG_BLOCK, &term, &before);
    const pid_t pid = fork();
    if (pid == 0) {
      g_child = 0;
      sigprocmask(SIG_SETMASK, &before, nullptr);
#ifdef __linux__
      prctl(PR_SET_PDEATHSIG, SIGKILL);  // never alone
#endif
      const std::string from = g_out_dir + "/", to = parts[k][0].dir + "/";
      takeFile(g_trace, "trace.csv", from, to);
      takeFile(g_serial, "serial.log", from, to);
      takeFile(g_timed, "serial_timed.log", from, to);
      takeFile(g_fine, "fine.csv", from, to);
      takeFile(g_power, "power.csv", from, to);
      g_out_dir = parts[k][0].dir;
      g_group = parts[k];
      startTicks();  // a copy does not have the timers of its parent
      return;
    }
    g_child = pid;
    sigprocmask(SIG_SETMASK, &before, nullptr);
    if (pid < 0) { fprintf(stderr, "cannot copy the process\n"); continue; }  // no result: played alone by the suite
    int status;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    g_child = 0;
    g_wall0 += std::chrono::steady_clock::now() - t0;  // time of the other runs
  }
  g_group = parts[0];
}

// to call at the start of each loop(), t: time since the end of setup()
static double g_shared_until = -1;
static void separateIfNeeded(double now, double t_setup) {
  while (g_group.size() > 1) {
    if (g_shared_until < 0) g_shared_until = sharedUntil();
    if (t_setup + g_shared_until > now) return;
    separate();
    g_shared_until = -1;
  }
}
