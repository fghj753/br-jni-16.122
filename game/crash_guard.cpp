#include "crash_guard.h"
#include "softrecover.h"
#include "client_config.h"

#include <ucontext.h>
#include <time.h>

#include <android/log.h>
#include <atomic>
#include <csignal>
#include <cstring>
#include <cstdlib>
#include <setjmp.h>
#include <pthread.h>
#include <unistd.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdarg.h>
#include <sys/stat.h>

static void WriteFullLogFile(const char* text, size_t len);

namespace
{
constexpr int kMaxFaults = 3;
constexpr size_t kAltStack = 32 * 1024;
const int kSigs[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGTRAP };

__thread sigjmp_buf* t_jmp = nullptr;
__thread void* t_altStack = nullptr;
__thread int t_depth = 0;

struct sigaction g_old[NSIG];
bool g_hasOld[NSIG];
std::atomic<bool> g_installed{false};
std::atomic<int> g_faults[CrashGuard::FEAT_COUNT];
std::atomic<uint32_t> g_total{0};
volatile sig_atomic_t g_tickCounter = 0;
pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;

void Handler(int sig, siginfo_t* si, void* ctx);
void EnsureAltStack()
{
    // Свой alt-stack на поток, где идёт защищённое выполнение, чтобы ловить и переполнение стека.
    if (t_altStack) return;
    void* mem = malloc(kAltStack);
    if (!mem) return;
    stack_t ss; memset(&ss, 0, sizeof(ss));
    ss.ss_sp = mem; ss.ss_size = kAltStack;
    stack_t prev;
    if (sigaltstack(nullptr, &prev) == 0 && !(prev.ss_flags & SS_DISABLE) && prev.ss_size >= 16 * 1024) {
        free(mem);            // у потока уже есть нормальный alt-stack
        t_altStack = reinterpret_cast<void*>(1);
        return;
    }
    if (sigaltstack(&ss, nullptr) == 0) t_altStack = mem; else free(mem);
}

void InstallOne(int sig)
{
    struct sigaction cur;
    if (sigaction(sig, nullptr, &cur) == 0 && (cur.sa_flags & SA_SIGINFO) && cur.sa_sigaction == Handler) return;
    struct sigaction sa; memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = Handler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER;
    sigemptyset(&sa.sa_mask);
    struct sigaction old;
    if (sigaction(sig, &sa, &old) == 0) {
        if (!(old.sa_flags & SA_SIGINFO && old.sa_sigaction == Handler)) {
            g_old[sig] = old; g_hasOld[sig] = true;
        }
    }
}


// ---- "Мягкое" игнорирование крашей вне защищённых участков (порт из 16.65, game/crashlog.cpp) ----
// Сбойная инструкция пропускается (загруженные регистры обнуляются, writeback базового регистра применяется),
// либо, если сбой по переходу на битый адрес, происходит возврат к вызывающему с результатом 0.
constexpr int kMaxSoftRecoveries = 20000;   // за окно kSoftWindowSec; больше - считаем это зависанием и отдаём сигнал системе
constexpr long kSoftWindowSec = 10;
constexpr int kStormRepeat = 48;            // один и тот же PC подряд - выходим из функции целиком
std::atomic<int> g_softCount{0};
std::atomic<long> g_softWindowStart{0};
std::atomic<uint32_t> g_softTotal{0};
std::atomic<uintptr_t> g_stormPc{0};
std::atomic<int> g_stormRep{0};

inline bool SoftBudgetOk()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC_COARSE, &ts);
    long start = g_softWindowStart.load(std::memory_order_relaxed);
    if (ts.tv_sec - start > kSoftWindowSec) {
        g_softWindowStart.store(ts.tv_sec, std::memory_order_relaxed);
        g_softCount.store(0, std::memory_order_relaxed);
    }
    return g_softCount.fetch_add(1, std::memory_order_relaxed) < kMaxSoftRecoveries;
}

inline bool IsStorm(uintptr_t pc)
{
    pc &= ~static_cast<uintptr_t>(1);
    if (g_stormPc.load(std::memory_order_relaxed) == pc) {
        if (g_stormRep.fetch_add(1, std::memory_order_relaxed) + 1 >= kStormRepeat) {
            g_stormRep.store(0, std::memory_order_relaxed);
            return true;
        }
    } else {
        g_stormPc.store(pc, std::memory_order_relaxed);
        g_stormRep.store(0, std::memory_order_relaxed);
    }
    return false;
}

bool TryIgnoreCrash(int sig, siginfo_t* si, void* ctx)
{
    if (!ClientConfig::IgnoreCrashes || !ctx) return false;
    if (sig != SIGSEGV && sig != SIGBUS && sig != SIGILL && sig != SIGFPE) return false;
    if (!SoftBudgetOk()) return false;

    ucontext_t* uc = static_cast<ucontext_t*>(ctx);
    const uintptr_t faultAddr = si ? reinterpret_cast<uintptr_t>(si->si_addr) : 0;
#if defined(__aarch64__)
    const uintptr_t pc = uc->uc_mcontext.pc;
    const uintptr_t lr = uc->uc_mcontext.regs[30];
    if (sig == SIGILL || faultAddr == pc || IsStorm(pc)) {
        if (!lr || lr == pc) return false;
        uc->uc_mcontext.pc = lr;
        uc->uc_mcontext.regs[0] = 0;
    } else {
        const uint32_t insn = *reinterpret_cast<const uint32_t*>(pc);
        SoftRecover::A64Fixup(insn, reinterpret_cast<uint64_t*>(&uc->uc_mcontext.regs[0]),
                              *reinterpret_cast<uint64_t*>(&uc->uc_mcontext.sp));
        uc->uc_mcontext.pc = pc + 4;
    }
#elif defined(__arm__)
    const uintptr_t pc = uc->uc_mcontext.arm_pc;
    const uintptr_t lr = uc->uc_mcontext.arm_lr;
    const bool thumb = (uc->uc_mcontext.arm_cpsr & 0x20u) != 0;
    bool toCaller = (sig == SIGILL) || ((faultAddr & ~1u) == (pc & ~1u)) || IsStorm(pc);
    if (!toCaller) {
        uint32_t r[16] = {
            uc->uc_mcontext.arm_r0, uc->uc_mcontext.arm_r1, uc->uc_mcontext.arm_r2, uc->uc_mcontext.arm_r3,
            uc->uc_mcontext.arm_r4, uc->uc_mcontext.arm_r5, uc->uc_mcontext.arm_r6, uc->uc_mcontext.arm_r7,
            uc->uc_mcontext.arm_r8, uc->uc_mcontext.arm_r9, uc->uc_mcontext.arm_r10, uc->uc_mcontext.arm_fp,
            uc->uc_mcontext.arm_ip, uc->uc_mcontext.arm_sp, uc->uc_mcontext.arm_lr, 0
        };
        unsigned len = 4;
        bool ok;
        if (thumb) {
            const uint16_t* p = reinterpret_cast<const uint16_t*>(pc & ~1u);
            len = SoftRecover::ThumbLen(p[0]);
            ok = (len == 4) ? SoftRecover::Thumb32Fixup(p[0], p[1], r) : SoftRecover::Thumb16Fixup(p[0], r);
        } else {
            ok = SoftRecover::ArmFixup(*reinterpret_cast<const uint32_t*>(pc), r);
        }
        if (ok) {
            uc->uc_mcontext.arm_r0 = r[0];  uc->uc_mcontext.arm_r1 = r[1];  uc->uc_mcontext.arm_r2 = r[2];
            uc->uc_mcontext.arm_r3 = r[3];  uc->uc_mcontext.arm_r4 = r[4];  uc->uc_mcontext.arm_r5 = r[5];
            uc->uc_mcontext.arm_r6 = r[6];  uc->uc_mcontext.arm_r7 = r[7];  uc->uc_mcontext.arm_r8 = r[8];
            uc->uc_mcontext.arm_r9 = r[9];  uc->uc_mcontext.arm_r10 = r[10]; uc->uc_mcontext.arm_fp = r[11];
            uc->uc_mcontext.arm_ip = r[12]; uc->uc_mcontext.arm_sp = r[13];
            uc->uc_mcontext.arm_pc = (pc & ~1u) + len;
            if (thumb) uc->uc_mcontext.arm_cpsr &= ~((0x3Fu << 10) | (0x3u << 25));   // сброс IT-блока
        } else {
            toCaller = true;
        }
    }
    if (toCaller) {
        if (!lr || (lr & ~1u) == (pc & ~1u)) return false;
        if (lr & 1u) uc->uc_mcontext.arm_cpsr |= 0x20u; else uc->uc_mcontext.arm_cpsr &= ~0x20u;
        uc->uc_mcontext.arm_cpsr &= ~((0x3Fu << 10) | (0x3u << 25));
        uc->uc_mcontext.arm_pc = lr & ~1u;
        uc->uc_mcontext.arm_r0 = 0;
    }
#else
    (void)uc; (void)faultAddr;
    return false;
#endif
    g_softTotal.fetch_add(1, std::memory_order_relaxed);
    return true;
}

// ---- Краш-лог: каждое новое место сбоя (уникальный PC) пишется в файл br_crash.log и в logcat ----
// Файл: /sdcard/Android/data/<пакет>/cache/br_crash.log (запасной: /data/data/<пакет>/cache/br_crash.log) - кеш игры.
// В нём сигнал, адрес обращения, PC/LR как "библиотека+смещение" - по ним можно найти и исправить причину.
constexpr int kLogSeen = 96;
uintptr_t g_seenPc[kLogSeen];
std::atomic<int> g_seenCnt{0};
char g_logDir[2][192];     // [0] - /data/data/<пакет>/cache, [1] - /storage/emulated/0/Android/data/<пакет>/cache (как в 16.65)
bool g_logPathInit = false;

void InitLogPath()
{
    if (g_logPathInit) return;
    g_logPathInit = true;
    char pkg[128] = {0};
    int fd = open("/proc/self/cmdline", O_RDONLY | O_CLOEXEC);
    if (fd >= 0) { ssize_t n = read(fd, pkg, sizeof(pkg) - 1); (void)n; close(fd); }
    char* colon = strchr(pkg, ':');
    if (colon) *colon = 0;
    if (!strchr(pkg, '.')) return;
    snprintf(g_logDir[0], sizeof(g_logDir[0]), "/data/data/%s/cache", pkg);
    mkdir(g_logDir[0], 0771);
    snprintf(g_logDir[1], sizeof(g_logDir[1]), "/storage/emulated/0/Android/data/%s/cache", pkg);
    mkdir(g_logDir[1], 0777);
    if (access(g_logDir[1], W_OK) != 0) g_logDir[1][0] = 0;
}

// Дописать строку в файл во ВСЕХ доступных папках кеша игры (внутренний и внешний кеш)
void AppendToCache(const char* name, const char* text, size_t len, off_t truncOver)
{
    InitLogPath();
    for (int k = 0; k < 2; ++k) {
        if (!g_logDir[k][0]) continue;
        char path[256];
        snprintf(path, sizeof(path), "%s/%s", g_logDir[k], name);
        int flags = O_WRONLY | O_CREAT | O_APPEND;
        struct stat st;
        if (truncOver > 0 && stat(path, &st) == 0 && st.st_size > truncOver) flags |= O_TRUNC;
        int fd = open(path, flags, 0666);
        if (fd < 0) continue;
        ssize_t w = write(fd, text, len); (void)w;
        close(fd);
    }
}

void Describe(uintptr_t addr, char* out, size_t cap)
{
    Dl_info di;
    if (addr && dladdr(reinterpret_cast<void*>(addr), &di) && di.dli_fname) {
        const char* base = strrchr(di.dli_fname, '/');
        base = base ? base + 1 : di.dli_fname;
        snprintf(out, cap, "%s+0x%lx", base, (unsigned long)(addr - reinterpret_cast<uintptr_t>(di.dli_fbase)));
    } else {
        snprintf(out, cap, "0x%lx", (unsigned long)addr);
    }
}

void LogCrash(int sig, siginfo_t* si, void* ctx, const char* what)
{
    if (!ctx) return;
    ucontext_t* uc = static_cast<ucontext_t*>(ctx);
#if defined(__aarch64__)
    const uintptr_t pc = uc->uc_mcontext.pc;
    const uintptr_t lr = uc->uc_mcontext.regs[30];
#elif defined(__arm__)
    const uintptr_t pc = uc->uc_mcontext.arm_pc;
    const uintptr_t lr = uc->uc_mcontext.arm_lr;
#else
    const uintptr_t pc = 0, lr = 0;
#endif
    const int total = g_seenCnt.load(std::memory_order_relaxed);
    for (int i = 0; i < total && i < kLogSeen; ++i) if (g_seenPc[i] == pc) return;   // это место уже записано
    if (total >= kLogSeen) return;
    const int idx = g_seenCnt.fetch_add(1);
    if (idx >= kLogSeen) return;
    g_seenPc[idx] = pc;

    char pcs[128], lrs[128], line[512];
    Describe(pc, pcs, sizeof(pcs));
    Describe(lr, lrs, sizeof(lrs));
    snprintf(line, sizeof(line), "sig=%d code=%d addr=0x%lx pc=%s lr=%s [%s]\n", sig, si ? si->si_code : 0,
             (unsigned long)(si ? reinterpret_cast<uintptr_t>(si->si_addr) : 0), pcs, lrs, what);
    __android_log_print(ANDROID_LOG_ERROR, "BRPlugin", "CRASH: %s", line);
    AppendToCache("crashlog.txt", line, strlen(line), 0);
    WriteFullLogFile(line, strlen(line));
    {
        const char* cp = "/storage/emulated/0/Android/media/com.br.top/br_jni_crash.log";
        int fd2 = open(cp, O_WRONLY | O_CREAT | O_APPEND, 0666);
        if (fd2 >= 0) { (void)write(fd2, line, strlen(line)); close(fd2); }
    }
}

void Chain(int sig, siginfo_t* si, void* ctx)
{
    if (g_hasOld[sig]) {
        const struct sigaction& o = g_old[sig];
        if (o.sa_flags & SA_SIGINFO) { if (o.sa_sigaction) { o.sa_sigaction(sig, si, ctx); return; } }
        else if (o.sa_handler != SIG_DFL && o.sa_handler != SIG_IGN) { o.sa_handler(sig); return; }
    }
    // обработчика нет: вернуть SIG_DFL и перезапустить то же исключение (оно повторится и убьёт процесс как обычно)
    struct sigaction dfl; memset(&dfl, 0, sizeof(dfl));
    dfl.sa_handler = SIG_DFL; sigemptyset(&dfl.sa_mask);
    sigaction(sig, &dfl, nullptr);
}

void Handler(int sig, siginfo_t* si, void* ctx)
{
    if (t_jmp && t_depth < 2) {
        LogCrash(sig, si, ctx, "guarded");
        ++t_depth;
        sigjmp_buf* j = t_jmp;
        t_jmp = nullptr;
                siglongjmp(*j, sig);
    }
    LogCrash(sig, si, ctx, "unguarded");
    if (TryIgnoreCrash(sig, si, ctx)) return;   // краш вне защищённого участка: пропускаем инструкцию и продолжаем игру
    Chain(sig, si, ctx);
}
}


static void WriteFullLogFile(const char* text, size_t len)
{
    const char* paths[] = {
        "/storage/emulated/0/Android/media/com.br.top/br_jni_full.log",
        "/sdcard/Android/media/com.br.top/br_jni_full.log"
    };
    for (const char* path : paths) {
        int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0666);
        if (fd >= 0) { (void)write(fd, text, len); close(fd); return; }
    }
    AppendToCache("br_jni_full.log", text, len, 8 * 1024 * 1024);
}

namespace CrashGuard
{
void AppendToCache(const char* name, const char* text, size_t len, off_t truncOver)
{
    ::AppendToCache(name, text, len, truncOver);
}

void BRLog(int prio, const char* tag, const char* fmt, ...)
{
    char buf[768];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    __android_log_print(prio, tag, "%s", buf);
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
    char out[820];
    int n = snprintf(out, sizeof(out), "[%ld] %s\n", (long)ts.tv_sec, buf);
    if (n > 0) {
        size_t len = (size_t)(n < (int)sizeof(out) ? n : sizeof(out) - 1);
        ::AppendToCache("br_plugin.log", out, len, 1024 * 1024);
        WriteFullLogFile(out, len);
    }
}

void FullLog(const char* fmt, ...)
{
    char buf[1024];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    __android_log_print(ANDROID_LOG_INFO, "BRPlugin", "%s", buf);
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
    char out[1100];
    int n = snprintf(out, sizeof(out), "[%ld.%03ld] [%d] %s\n", (long)ts.tv_sec, (long)(ts.tv_nsec / 1000000), (int)gettid(), buf);
    if (n > 0) WriteFullLogFile(out, (size_t)(n < (int)sizeof(out) ? n : sizeof(out) - 1));
}

void Install()
{
    pthread_mutex_lock(&g_mu);
    for (int s : kSigs) InstallOne(s);
    g_installed.store(true);
    pthread_mutex_unlock(&g_mu);
    BRLog(ANDROID_LOG_INFO, "BRPlugin", "=== плагин запущен, защита от крашей установлена (логи: кеш игры) ===");
}

void Tick()
{
    // раз в ~256 вызовов проверяем, что нас не вытеснили (игра/SDK могли поставить свой обработчик позже)
    if ((++g_tickCounter & 0xFF) != 0) return;
    if (!g_installed.load()) return;
    if (pthread_mutex_trylock(&g_mu) != 0) return;
    for (int s : kSigs) InstallOne(s);
    pthread_mutex_unlock(&g_mu);
}

bool RunGuarded(void (*fn)(void*), void* arg)
{
    if (!fn) return false;
    if (!g_installed.load()) Install();
    EnsureAltStack();

    sigjmp_buf jb;
    sigjmp_buf* prev = t_jmp;
    const int prevDepth = t_depth;
    t_depth = 0;
    // savemask=0: без системного вызова sigprocmask на каждый защищённый вызов (обработчик стоит с SA_NODEFER, маска не меняется)
    const int r = sigsetjmp(jb, 0);
    if (r == 0) {
        t_jmp = &jb;
        fn(arg);
        t_jmp = prev;
        t_depth = prevDepth;
        return true;
    }
    t_jmp = prev;
    t_depth = prevDepth;
    g_total.fetch_add(1);
    BRLog(ANDROID_LOG_ERROR, "BRPlugin", "CrashGuard: перехвачен сигнал %d, сбой подавлен", r);
    return false;
}

bool FeatureEnabled(Feature f)
{
    return f >= 0 && f < FEAT_COUNT && g_faults[f].load() < kMaxFaults;
}

void ReportFault(Feature f)
{
    if (f >= 0 && f < FEAT_COUNT) {
        const int n = g_faults[f].fetch_add(1) + 1;
        if (n == kMaxFaults)
            BRLog(ANDROID_LOG_ERROR, "BRPlugin", "CrashGuard: фича %d отключена после %d сбоев", (int)f, n);
    }
}

bool RunFeature(Feature f, void (*fn)(void*), void* arg)
{
    if (!FeatureEnabled(f)) return false;
    if (RunGuarded(fn, arg)) return true;
    ReportFault(f);
    return false;
}

uint32_t TotalFaults() { return g_total.load() + g_softTotal.load(); }
}
