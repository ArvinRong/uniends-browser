#include <stdint.h>

__attribute__((import_module("env"), import_name("checksum")))
extern uint64_t target_checksum(uint64_t, uint32_t);

__attribute__((noinline, export_name("relay")))
uint64_t relay(uint64_t seed, uint32_t rounds)
{
    __attribute__((musttail)) return target_checksum(seed, rounds);
}

__attribute__((export_name("relay_byte")))
uint32_t relay_byte(uint32_t offset)
{
    return *(volatile const uint8_t*)(uintptr_t)offset;
}

// Force a non-tail Wasm caller to use its own instance immediately after return.
__attribute__((export_name("read_after_relay")))
uint32_t read_after_relay(uint32_t offset)
{
    uint64_t value = relay(1, 0);
    return relay_byte(offset) + (uint32_t)value;
}
