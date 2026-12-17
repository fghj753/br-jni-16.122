// Подмена зашифрованных строк базового URL API в libblackrussia-client.so (16.116).
// Строки хранятся как ciphertext в .rodata: plain = cipher XOR key (ключ 8 байт, период 8, с начала блоба).
// Мы проверяем, что оригинал расшифровывается ровно в ожидаемый URL, и только потом пишем новый ciphertext.
#include "api_patch.h"
#include "client_config.h"
#include "plugin.h"
#include "game/crash_guard.h"

#include <android/log.h>
#include <sys/mman.h>
#include <unistd.h>
#include <cstring>
#include <cstdarg>
#include <cstdint>
#include <string>
#include <vector>

namespace
{
struct Blob {
    uintptr_t   off64;       // VA в arm64 билде
    uintptr_t   off32;       // VA == file offset в arm32 билде (Thumb)
    size_t      len;         // длина с NUL
    uint8_t     key[8];
    const char* expected;
    bool        isMain;
};

const Blob kBlobs[] = {
    { 0x511214, 0x4163F0, 39, {0xE3,0x51,0x87,0x39,0xE1,0xB9,0x8D,0x91}, "https://api.blackrussia.online/client/", true  },
    { 0x51126C, 0x416450, 37, {0x1D,0xDB,0xD9,0xB5,0xC9,0xAB,0x8B,0x93}, "https://api.black-russia.com/client/",  false },
    { 0x511291, 0x416478, 37, {0x09,0x71,0x25,0xE9,0x3B,0x5F,0x1B,0x33}, "https://api.black-russia.com/client/",  false },
};

// Для вычисления "куда писать" без ограничения по длине в самих константах
static_assert(sizeof(ClientConfig::ApiBaseUrl) - 1 <= 38, "ApiBaseUrl: максимум 38 символов (36, если ApiBackupUrl пустой)");
static_assert(sizeof(ClientConfig::ApiBackupUrl) - 1 <= 36, "ApiBackupUrl: максимум 36 символов");

void Log(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void Log(const char* fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    char b[512]; vsnprintf(b, sizeof(b), fmt, ap); va_end(ap);
    CrashGuard::FullLog("ApiPatch: %s", b);
}

bool Decrypts(const uint8_t* p, const Blob& b)
{
    const size_t n = strlen(b.expected);
    for (size_t i = 0; i < n; ++i)
        if ((uint8_t)(p[i] ^ b.key[i & 7]) != (uint8_t)b.expected[i]) return false;
    return (uint8_t)(p[n] ^ b.key[n & 7]) == 0;
}

// Резерв: если смещение не совпало (другая сборка), ищем ожидаемый ciphertext в читаемых сегментах.
struct ScanCtx { const Blob* b; uint8_t* found; std::vector<uint8_t> pat; };
int ScanCb(dl_phdr_info* info, size_t, void* d)
{
    auto* c = static_cast<ScanCtx*>(d);
    if (info->dlpi_addr != CGameAPI::m_address) return 0;
    for (size_t i = 0; i < info->dlpi_phnum; ++i) {
        const auto& ph = info->dlpi_phdr[i];
        if (ph.p_type != PT_LOAD || !(ph.p_flags & PF_R) || (ph.p_flags & PF_X)) continue;
        const uint8_t* s = reinterpret_cast<const uint8_t*>(info->dlpi_addr + ph.p_vaddr);
        const size_t n = ph.p_filesz;
        if (n < c->pat.size()) continue;
        for (size_t k = 0; k + c->pat.size() <= n; ++k) {
            if (s[k] == c->pat[0] && memcmp(s + k, c->pat.data(), c->pat.size()) == 0) {
                c->found = const_cast<uint8_t*>(s + k);
                return 1;
            }
        }
    }
    return 1;
}

uint8_t* Locate(const Blob& b)
{
    const uintptr_t base = CGameAPI::m_address;
#if defined(__aarch64__)
    const uintptr_t off = b.off64;
#else
    const uintptr_t off = b.off32;
#endif
    uint8_t* p = reinterpret_cast<uint8_t*>(base + off);
    if (CGameAPI::IsEngineRange(reinterpret_cast<uintptr_t>(p), b.len, false) && Decrypts(p, b)) return p;

    ScanCtx c; c.b = &b; c.found = nullptr;
    const size_t n = strlen(b.expected);
    for (size_t i = 0; i <= n; ++i) c.pat.push_back((uint8_t)((i < n ? (uint8_t)b.expected[i] : 0) ^ b.key[i & 7]));
    dl_iterate_phdr(ScanCb, &c);
    // сканер может вернуть первый из двух одинаковых-по-тексту блобов; ключи у них разные, так что совпадение однозначно.
    return c.found;
}

bool WriteBlob(uint8_t* p, const Blob& b, const char* url)
{
    const size_t n = strlen(url);
    if (n + 1 > b.len) return false;
    uint8_t buf[64];
    for (size_t i = 0; i < b.len; ++i)
        buf[i] = (uint8_t)((i < n ? (uint8_t)url[i] : 0) ^ b.key[i & 7]);

    const long ps = sysconf(_SC_PAGESIZE);
    const uintptr_t a = reinterpret_cast<uintptr_t>(p);
    const uintptr_t start = a & ~(uintptr_t)(ps - 1);
    const size_t span = ((a + b.len + ps - 1) & ~(uintptr_t)(ps - 1)) - start;
    if (mprotect(reinterpret_cast<void*>(start), span, PROT_READ | PROT_WRITE) != 0) return false;
    memcpy(p, buf, b.len);
    mprotect(reinterpret_cast<void*>(start), span, PROT_READ);
    return memcmp(p, buf, b.len) == 0;
}
} // namespace

namespace ApiPatch
{
int Apply()
{
    if (!CGameAPI::GetBase()) return 0;
    if (ClientConfig::ApiBaseUrl[0] == '\0') return 0;   // отключено
    int ok = 0;
    for (const Blob& b : kBlobs) {
        const char* url = b.isMain ? ClientConfig::ApiBaseUrl
                        : (ClientConfig::ApiBackupUrl[0] ? ClientConfig::ApiBackupUrl : ClientConfig::ApiBaseUrl);
        if (strlen(url) + 1 > b.len) { Log("ApiPatch: url too long (%zu > %zu)", strlen(url), b.len - 1); continue; }
        uint8_t* p = Locate(b);
        if (!p) { Log("ApiPatch: blob not found/verified"); continue; }
        if (WriteBlob(p, b, url)) ++ok; else Log("ApiPatch: write failed");
    }
    Log("ApiPatch: patched %d/3", ok);
    return ok;
}
}
