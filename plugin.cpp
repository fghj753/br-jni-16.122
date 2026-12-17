// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist

#include "plugin.h"
#include "text_encoding.h"
#include "xorstr.h"
#include "engine_profile.h"
#include "game/crash_guard.h"

uintptr_t CGameAPI::m_address = 0;

int callback(struct dl_phdr_info *info, size_t size, void *data) {
    for (size_t j = 0; j < info->dlpi_phnum; ++j) {
        const char *name = info->dlpi_name;
        if (strstr(name, xorstr("libblackrussia-client.so"))) {
            CGameAPI::m_address = info->dlpi_addr;
            return 1;  
        }
    }
    return 0;  
}

uintptr_t CGameAPI::GetBase(const char* offsetName)
{
	if(!CGameAPI::m_address) {
		dl_iterate_phdr(callback, nullptr);
	}
	if(CGameAPI::m_address) {
		if (CGameAPI::m_address >= 0x1000) { 
			if(offsetName == NULL) {
				return CGameAPI::m_address;
			} else {
				uintptr_t offset = COffset::Get(offsetName);
				if (offset == 0) {
					CrashGuard::FullLog("MISSING OFFSET: %s", offsetName);
					return 0;
				}
				uintptr_t result = CGameAPI::m_address + offset;
				if (result >= 0x1000) {
					return result;
				} else {
					return 0;
				}
			}
		} else {
			return 0;
		}
	}
	return 0;
}

namespace
{
struct EngineRange { uintptr_t address; size_t length; bool executable; bool valid = false; };

bool ContainsEngineRange(const dl_phdr_info* info, const EngineRange& range)
{
    for (size_t i = 0; i < info->dlpi_phnum; ++i) {
        const auto& ph = info->dlpi_phdr[i];
        if (ph.p_type != PT_LOAD || !(ph.p_flags & PF_R) ||
            (range.executable && !(ph.p_flags & PF_X))) continue;
        const uintptr_t start = info->dlpi_addr + ph.p_vaddr;
        if (range.address >= start && range.address - start <= ph.p_memsz &&
            range.length <= ph.p_memsz - (range.address - start)) {
            return true;
        }
    }
    return false;
}

int CheckEngineRange(dl_phdr_info* info, size_t, void* data)
{
    if (info->dlpi_addr != CGameAPI::m_address) return 0;
    auto& range = *static_cast<EngineRange*>(data);
    range.valid = ContainsEngineRange(info, range);
    return 1;
}

int CheckEngineBuild(dl_phdr_info* info, size_t, void* data)
{
    if (info->dlpi_addr != CGameAPI::m_address) return 0;
    for (size_t i = 0; i < info->dlpi_phnum; ++i) {
        const auto& ph = info->dlpi_phdr[i];
        const uintptr_t address = info->dlpi_addr + ph.p_vaddr;
        const EngineRange noteRange {address, ph.p_memsz, false};
        if (ph.p_type == PT_NOTE && ContainsEngineRange(info, noteRange) &&
            (EngineProfile::MatchesNote(reinterpret_cast<const unsigned char*>(address),
                                      ph.p_memsz, EngineProfile::BuildId, sizeof(EngineProfile::BuildId)) ||
             EngineProfile::MatchesNote(reinterpret_cast<const unsigned char*>(address),
                                      ph.p_memsz, EngineProfile::BuildId2, sizeof(EngineProfile::BuildId2)))) {
            *static_cast<bool*>(data) = true;
            break;
        }
    }
    return 1;
}
}

bool CGameAPI::IsEngineRange(uintptr_t address, size_t length, bool executable)
{
    if (!m_address || !address || !length) return false;
    EngineRange range {address, length, executable};
    dl_iterate_phdr(CheckEngineRange, &range);
    return range.valid;
}

bool CGameAPI::ValidateEngineBuild()
{
    if (!GetBase()) return false;
    bool valid = false;
    dl_iterate_phdr(CheckEngineBuild, &valid);
    return valid;
}

void cp1251_to_utf8(char* out, const char* in, unsigned int len)
{
    if (!out || !in) return;
    const size_t bytes = len ? len : std::strlen(in);
    const std::string converted = TextEncoding::ToUtf8(in, bytes);
    std::memcpy(out, converted.data(), converted.size());
    out[converted.size()] = '\0';
}

// АВТОРЫ ИСХОДНИКОВ @qceru t.me/werixtonstudio | @wkadv @studio_bist
// АТОРЫ ЛИВА @qceru t.me/werixtonstudio | @wkadv @studio_bist
// by kmonarch and bist