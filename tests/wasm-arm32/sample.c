#include <stdint.h>

__attribute__((import_module("env"), import_name("host_step")))
extern int32_t host_step(int32_t);

__attribute__((export_name("call_host")))
int32_t call_host(int32_t value)
{
    return host_step(value) + 1;
}

__attribute__((export_name("load_byte")))
uint32_t load_byte(uint32_t offset)
{
    // In linear memory, the Wasm runtime checks this access against its bounds.
    return *(volatile const uint8_t*)(uintptr_t)offset;
}

__attribute__((export_name("grow_pages")))
uint32_t grow_pages(uint32_t delta)
{
    return __builtin_wasm_memory_grow(0, delta);
}

__attribute__((export_name("checksum")))
uint64_t checksum(uint64_t value, uint32_t rounds)
{
    for (uint32_t index = 0; index < rounds; ++index) {
        value = (value << 9) | (value >> 55);
        value = (value + UINT64_C(0x101)) ^ UINT64_C(0x2345);
    }
    return value;
}
