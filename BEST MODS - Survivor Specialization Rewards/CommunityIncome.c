#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>

void *install_start_hook(void *target, const uint8_t *prologue, size_t size, void *handler)
{
    uint8_t *entry = target;
    if (size < 12 || size > 24 || memcmp(entry, prologue, size)) return NULL;
    uint8_t *gateway = VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!gateway) return NULL;
    memcpy(gateway, prologue, size);
    uint8_t back[] = {0xff, 0x25, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    uintptr_t resume = (uintptr_t)(entry + size);
    memcpy(back + 6, &resume, sizeof(resume));
    memcpy(gateway + size, back, sizeof(back));
    DWORD previous;
    if (!VirtualProtect(gateway, 64, PAGE_EXECUTE_READ, &previous)) {
        VirtualFree(gateway, 0, MEM_RELEASE);
        return NULL;
    }
    FlushInstructionCache(GetCurrentProcess(), gateway, 64);
    uint8_t jump[] = {0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xe0};
    memcpy(jump + 2, &handler, sizeof(handler));
    if (!VirtualProtect(entry, size, PAGE_EXECUTE_READWRITE, &previous)) {
        VirtualFree(gateway, 0, MEM_RELEASE);
        return NULL;
    }
    memcpy(entry, jump, sizeof(jump));
    memset(entry + sizeof(jump), 0x90, size - sizeof(jump));
    FlushInstructionCache(GetCurrentProcess(), entry, size);
    VirtualProtect(entry, size, previous, &previous);
    return gateway;
}
