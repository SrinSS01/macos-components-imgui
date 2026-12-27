// Build-time translation only. Keep all math and profiles in material.frag.
import { mkdtemp, readFile, rename, rm, writeFile } from 'node:fs/promises';
import { dirname, join } from 'node:path';
import { WASI } from 'node:wasi';

const [, , compiler, source, output] = process.argv;
if (process.argv.length !== 5)
    throw new Error('Usage: node material.mjs naga.wasm material.frag material.wgsl');

const module = await WebAssembly.compile(await readFile(compiler));
const work = await mkdtemp(join(dirname(output), 'material-'));

async function naga(...args) {
    const wasi = new WASI({
        version: 'preview1',
        args: ['naga', ...args],
        preopens: { '.': work },
        returnOnExit: true
    });
    const instance = await WebAssembly.instantiate(module, {
        wasi_snapshot_preview1: wasi.wasiImport
    });
    if (wasi.start(instance) !== 0)
        throw new Error('Shader translation or validation failed');
}

try {
    // The eight vec4 fields have the same offsets in std140 and the Vulkan
    // push block. WebGPU binds the image and filtering sampler separately.
    const glsl = await readFile(source, 'utf8');
    const push = 'layout(push_constant) uniform Material';
    const texture = 'layout(binding=0) uniform sampler2D backdrop;';
    if (!glsl.includes(push) || !glsl.includes(texture))
        throw new Error('Material binding declarations changed. Check the WebGPU layout.');
    const adapted = glsl.replace(push, 'layout(std140,binding=0) uniform Material')
        .replace(texture, `layout(binding=1) uniform texture2D backdropImage;
layout(binding=2) uniform sampler backdropSampler;
#define backdrop sampler2D(backdropImage,backdropSampler)
`);
    await writeFile(join(work, 'material.frag'), adapted);
    await naga('--input-kind', 'glsl', '--shader-stage', 'frag', 'material.frag', 'material.wgsl');
    // Parse the emitted WGSL separately to catch backend serialization errors.
    await naga('material.wgsl');
    await rename(join(work, 'material.wgsl'), output);
} finally {
    await rm(work, { recursive: true, force: true });
}
