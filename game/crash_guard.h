#pragma once
#include <cstdint>
#include <sys/types.h> // off_t

// Защита от крашей: код плагина (и вызовы в игру из него) выполняется внутри RunGuarded.
// При SIGSEGV/SIGBUS/SIGILL/SIGFPE внутри защищённого участка управление возвращается
// в RunGuarded через siglongjmp, игра продолжает работать. Вне защищённого участка
// сигнал передаётся прежнему обработчику (игры / Crashlytics) без изменений.
namespace CrashGuard
{
    enum Feature : int { FEAT_HUD = 0, FEAT_NITRO, FEAT_RELOAD, FEAT_RPC, FEAT_SEND, FEAT_TICK, FEAT_COUNT };

    void Install();            // идемпотентно
    void Tick();               // вызывать часто (из ProcessNetwork): возвращает обработчики, если их перехватили
    bool RunGuarded(void (*fn)(void*), void* arg);

    // Предохранитель: после kMaxFaults падений фича отключается до перезапуска игры.
    bool FeatureEnabled(Feature f);
    void ReportFault(Feature f);
    // Выполнить с защитой и учётом предохранителя. false = фича выключена или произошёл сбой.
    bool RunFeature(Feature f, void (*fn)(void*), void* arg);

    uint32_t TotalFaults();

    // Лог плагина: logcat + файл в кеше игры (cache/br_plugin.log; краши - cache/br_crash.log)
    void BRLog(int prio, const char* tag, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
    void FullLog(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

    // Пишет сырой текст в файл в кеше игры (оба пути: /data/data/.../cache и Android/data/.../cache).
    // truncOver > 0 — если файл больше, обрезает с начала.
    void AppendToCache(const char* name, const char* text, size_t len, off_t truncOver = 0);
}
