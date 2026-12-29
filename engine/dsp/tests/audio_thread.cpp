// HEM Unleashed sound engine. GPL-3.0-or-later.
// Proves the audio thread never allocates, locks, waits or touches a file (Linux).
// While process() runs, any memory request or lock is counted, and the kernel kills the program on
// any system call at all except the one that ends it.
#include <dlfcn.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <pthread.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

#include "hem/dsp/engine.h"

static thread_local bool watching = false;
static std::atomic<int> allocations{0}, locks{0};

void* operator new(std::size_t n) {
    if (watching) ++allocations;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return operator new(n); }
void operator delete(void* p) noexcept {
    if (watching) ++allocations;
    std::free(p);
}
void operator delete[](void* p) noexcept { operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { operator delete(p); }

extern "C" int pthread_mutex_lock(pthread_mutex_t* m) noexcept {
    using Fn = int (*)(pthread_mutex_t*);
    static Fn real = reinterpret_cast<Fn>(dlsym(RTLD_NEXT, "pthread_mutex_lock"));
    if (watching) ++locks;
    return real(m);
}

static void forbidSystemCalls() {
    sock_filter rules[] = {
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, offsetof(seccomp_data, nr)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, SYS_exit_group, 0, 1),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_KILL_PROCESS),
    };
    sock_fprog program{sizeof rules / sizeof *rules, rules};
    if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) || prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &program)) _exit(77);
}

// kind 0: the real check. 1 and 2: make sure the traps themselves work.
static int child(int kind, const hem::dsp::Settings& before, const hem::dsp::Settings& after, double rate) {
    if (const pid_t pid = fork(); pid > 0) {
        int status = 0;
        waitpid(pid, &status, 0);
        return WIFEXITED(status) ? WEXITSTATUS(status) : 100 + WTERMSIG(status);
    }
    hem::dsp::Engine e;
    e.prepare(rate);
    e.setSettings(before);
    std::vector<float> x(48000 * 2);
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = float(int(i * 7919 % 2001) - 1000) / 1000;
    pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&m), pthread_mutex_unlock(&m);
    e.process(x.data(), 24000);
    e.setSettings(after);  // so the switch itself is watched too
    forbidSystemCalls();
    watching = true;
    if (kind == 1) delete new int, pthread_mutex_lock(&m);
    if (kind == 2) (void)!write(1, "", 0);
    for (int at = 24000; at < 48000; at += 240) e.process(&x[std::size_t(at) * 2], 240);
    watching = false;
    _exit(allocations || locks ? 1 : 0);
}

int main() {
    using namespace hem::dsp;
    Settings a, b;
    b.mode = EqMode::Parametric;
    b.parametricCount = 64;
    for (int i = 0; i < 64; ++i) b.parametric[i] = {FilterType(i % 6), Side(i % 3), true, 30.0 + 200 * i, 5, 2};
    b.compOn = b.reverbOn = b.mono = b.volumeOn = true;
    b.volume = 0.5, b.bassDb = 10, b.preampDb = 20, b.balance = 0.5;
    if (const int r = child(1, a, b, 48000); r != 1) return std::printf("the allocation and lock trap is broken: %d\n", r), 1;
    if (const int r = child(2, a, b, 48000); r < 100) return std::printf("the system call trap is broken: %d\n", r), 1;
    Settings c = b;
    c.parametricOverlap = Overlap::Envelope;
    int bad = 0;
    const Settings* all[] = {&a, &b, &c};
    for (const auto* from : all)
        for (const auto* to : all)
            for (double rate : {48000.0, 192000.0})
                if (const int r = child(0, *from, *to, rate)) ++bad, std::printf("FAIL: %d at %.0f Hz\n", r, rate);
    std::printf("audio thread: no memory requests, no locks, no system calls: %s\n", bad ? "FAILED" : "proved, 18 runs");
    return bad != 0;
}
