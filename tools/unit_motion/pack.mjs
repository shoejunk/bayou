// Lossless PNG repack. Preserve every filtered scanline from unitmotion.
// Run with Node 22+ on the output directory, never on the artist's keys.
import { readFile, writeFile, readdir, mkdir } from 'node:fs/promises';
import { join, resolve } from 'node:path';
import { crc32, deflate, inflateSync } from 'node:zlib';
import { promisify } from 'node:util';
import assert from 'node:assert/strict';

const compress = promisify(deflate);
const [, , input, out] = process.argv;
if (!input || !out || resolve(input) === resolve(out))
    throw Error('Usage: node tools/unit_motion/pack.mjs <render> <packed>');

function chunk(type, bytes) {
    const result = Buffer.alloc(12 + bytes.length);
    result.writeUInt32BE(bytes.length, 0);
    result.write(type, 4);
    bytes.copy(result, 8);
    result.writeUInt32BE(crc32(result.subarray(4, -4)), result.length - 4);
    return result;
}

const meta = (key, value) => chunk('tEXt', Buffer.from('bayou.' + key + '\0' + value));
let frames = 0, before = 0, after = 0;
async function pack(name) {
    const data = await readFile(join(input, name));
    assert.equal(data.subarray(0, 8).toString('hex'), '89504e470d0a1a0a', name);
    const width = data.readUInt32BE(16), height = data.readUInt32BE(20);
    const count = width / height;
    assert.ok(Number.isInteger(count) && count > 1 && width <= 8192 && height >= 256, name);
    assert.equal(data.subarray(24, 29).toString('hex'), '0806000000', name); // RGBA8
    const pieces = [];
    for (let start = 8; start < data.length;) {
        const end = start + data.readUInt32BE(start) + 12;
        const type = data.toString('ascii', start + 4, start + 8);
        assert.equal(crc32(data.subarray(start + 4, end - 4)), data.readUInt32BE(end - 4), name);
        if (type === 'IDAT') pieces.push(data.subarray(start + 8, end - 4));
        else assert.ok(['IHDR', 'IEND'].includes(type), name + ' unexpected chunk ' + type);
        start = end;
    }
    const pixels = inflateSync(Buffer.concat(pieces));
    assert.equal(pixels.length, height * (width * 4 + 1), name);
    const compressed = await compress(pixels, { level: 9 });
    assert.ok(pixels.equals(inflateSync(compressed)), name);
    const png = Buffer.concat([
        data.subarray(0, 33), meta('animation_size', 'bayou-animation-size-v4'),
        meta('animation_logical_frame_size', 256), meta('animation_frames', count),
        chunk('IDAT', compressed), chunk('IEND', Buffer.alloc(0))
    ]);
    await writeFile(join(out, name), png);
    frames += count;
    before += data.length;
    after += png.length;
}

await mkdir(out, { recursive: true });
const files = (await readdir(input)).filter(name => name.endsWith('.png'));
assert.ok(files.length);
let next = 0;
await Promise.all(Array.from({ length: 6 }, async () => {
    while (next < files.length) await pack(files[next++]);
}));
const mib = n => (n / 1048576).toFixed(1);
console.log(files.length + ' sheets, ' + frames + ' frames, ' + mib(before) + ' -> ' + mib(after) + ' MiB');
