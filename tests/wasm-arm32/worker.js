importScripts('sample.js');

async function run() {
    await runWasmArm32StreamingSample(fetch('sample.wasm'));
    postMessage({ line: 'WASM_STREAMING_PASS' });
    const response = await fetch('sample.wasm');
    runWasmArm32Sample(await response.arrayBuffer(), line => postMessage({ line }));
    postMessage({ done: true });
}

run().catch(error => postMessage({ error: String(error) }));
