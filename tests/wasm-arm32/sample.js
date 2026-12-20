function runWasmArm32Sample(bytes, report) {
    function check(condition, label) {
        if (!condition)
            throw new Error(label);
    }

    function rejects(errorType, run, label) {
        try {
            run();
        } catch (error) {
            check(error instanceof errorType, label + ": " + error);
            return;
        }
        throw new Error(label + ": did not throw");
    }

    function checksumInJS(rounds) {
        let value = 1n;
        const mask = (1n << 64n) - 1n;
        for (let index = 0; index < rounds; ++index) {
            value = ((value << 9n) | (value >> 55n)) & mask;
            value = (value + 0x101n) ^ 0x2345n;
        }
        return value;
    }

    const compileStart = Date.now();
    const module = new WebAssembly.Module(bytes);
    const { exports: wasm } = new WebAssembly.Instance(module, {
        env: { host_step: value => value * 2 }
    });
    report("WASM_COMPILE_INSTANTIATE ms=" + (Date.now() - compileStart));
    check(wasm.call_host(20) === 41, "JS import and i32 return");

    const oldPages = wasm.memory.buffer.byteLength / 65536;
    check(wasm.memory.grow(1) === oldPages, "memory.grow returned the old size");
    check(wasm.grow_pages(0) === oldPages + 1, "module observes JS growth");
    check(wasm.grow_pages(1) === oldPages + 1, "module grows memory by one page");
    check(wasm.memory.buffer.byteLength === (oldPages + 2) * 65536, "JS observes module growth");
    report("WASM_MODULE_GROW_PASS");
    const memory = new Uint8Array(wasm.memory.buffer);
    memory[memory.length - 1] = 137;
    check(wasm.load_byte(memory.length - 1) === 137, "read at end of grown memory");
    rejects(WebAssembly.RuntimeError, () => wasm.load_byte(memory.length), "out-of-bounds read");
    rejects(WebAssembly.CompileError, () => new WebAssembly.Module(bytes.slice(0, 7)), "truncated module");
    check(wasm.checksum(1n, 0) === 1n, "i64 identity");

    const rounds = 131072;
    const expected = 0xbf5f3358f167e65en;
    // Call each backend once before taking steady-state measurements.
    check(BigInt.asUintN(64, wasm.checksum(1n, rounds)) === expected, "Wasm checksum");
    check(checksumInJS(rounds) === expected, "JS checksum");
    // Batch the faster path so timer resolution does not dominate its measurement.
    const wasmCalls = 64;
    for (let run = 0; run < 3; ++run) {
        const wasmStart = Date.now();
        for (let call = 0; call < wasmCalls; ++call)
            check(BigInt.asUintN(64, wasm.checksum(1n, rounds)) === expected, "timed Wasm checksum");
        const wasmMillis = (Date.now() - wasmStart) / wasmCalls;
        const jsStart = Date.now();
        check(checksumInJS(rounds) === expected, "timed JS checksum");
        report("WASM_BENCH run=" + run + " wasm_ms=" + wasmMillis + " js_ms=" + (Date.now() - jsStart));
    }
    report("WASM_SAMPLE_PASS");
}

globalThis.runWasmArm32Sample = runWasmArm32Sample;

function runWasmArm32TailSample(targetBytes, relayBytes, report) {
    const { exports: target } = new WebAssembly.Instance(new WebAssembly.Module(targetBytes), {
        env: { host_step: value => value * 2 }
    });
    const { exports: relay } = new WebAssembly.Instance(new WebAssembly.Module(relayBytes), {
        env: { checksum: target.checksum }
    });

    const targetMemory = new Uint8Array(target.memory.buffer);
    const relayMemory = new Uint8Array(relay.memory.buffer);
    const marker = 65535;
    targetMemory[marker] = 42;
    relayMemory[marker] = 173;

    if (BigInt.asUintN(64, relay.relay(1n, 131072)) !== 0xbf5f3358f167e65en)
        throw new Error("cross-instance tail call returned the wrong i64");
    if (relay.relay_byte(marker) !== 173 || target.load_byte(marker) !== 42)
        throw new Error("linear memory belongs to a different instance after a tail call");
    if (relay.read_after_relay(marker) !== 174)
        throw new Error("Wasm caller did not recover its instance before reading memory");

    report("WASM_TAIL_SAMPLE_PASS");
}

globalThis.runWasmArm32TailSample = runWasmArm32TailSample;

async function runWasmArm32StreamingSample(response) {
    const { instance } = await WebAssembly.instantiateStreaming(response, {
        env: { host_step: value => value * 2 }
    });
    if (instance.exports.call_host(20) !== 41)
        throw new Error("streamed Wasm import returned the wrong result");
}

globalThis.runWasmArm32StreamingSample = runWasmArm32StreamingSample;
