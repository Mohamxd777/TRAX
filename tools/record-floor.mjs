import { appendFile, mkdir, rename, writeFile } from 'node:fs/promises';
import { resolve, join } from 'node:path';
import { createInterface } from 'node:readline';
import { setTimeout as delay } from 'node:timers/promises';

const [host, intervalArgument = '750'] = process.argv.slice(2);
const interval = Number(intervalArgument);
if (!host || !Number.isInteger(interval) || interval < 250) {
  console.error('Usage: node tools/record-floor.mjs TRAX-IP [interval-ms, minimum 250]');
  process.exit(1);
}

const camera = new URL(`http://${host}:81/frame.jpg`);
const run = new Date().toISOString().replaceAll(/[:.]/g, '-');
const directory = resolve('work', 'floor-recordings', run);
await mkdir(directory, { recursive: true });
const manifest = join(directory, 'frames.jsonl');
await writeFile(manifest, '');

let label = '';
let recording = false;
let finished = false;
let frame = 0;
let previousError;
let segment = 0;
const input = createInterface({ input: process.stdin, output: process.stdout });
console.log(`Saving to ${directory}`);
console.log('Enter a label to start or change the label. Start at Room 405 with: 405 | tile 0 | fire hydrant | outbound');
console.log('Use travel for hallway frames. Enter /pause to pause and /quit to finish.');
input.on('line', line => {
  const command = line.trim();
  if (!command) return;
  if (command === '/quit') {
    input.close();
    return;
  }
  segment++;
  recording = command !== '/pause';
  if (recording) label = command;
  console.log(recording ? `Recording: ${label}` : 'Paused');
});
input.on('close', () => {
  finished = true;
  process.stdin.destroy();
});
process.once('SIGINT', () => input.close());

while (!finished) {
  if (recording) {
    const currentSegment = segment;
    const capturedAt = new Date().toISOString();
    let jpeg;
    try {
      const response = await fetch(camera, { cache: 'no-store', signal: AbortSignal.timeout(2500) });
      if (!response.ok) throw new Error(`camera HTTP ${response.status}`);
      jpeg = Buffer.from(await response.arrayBuffer());
      if (jpeg.length < 4 || jpeg.readUInt16BE() !== 0xffd8 ||
          jpeg.readUInt16BE(jpeg.length - 2) !== 0xffd9) {
        throw new Error('camera returned an incomplete JPEG');
      }
      previousError = undefined;
    } catch (error) {
      if (error.message !== previousError) console.error(`Capture skipped: ${error.message}`);
      previousError = error.message;
    }
    if (jpeg && !finished && currentSegment === segment) {
      frame++;
      const file = `frame-${String(frame).padStart(6, '0')}.jpg`;
      const row = { frame, file, capturedAt, label };
      const pendingFile = join(directory, `${file}.tmp`);
      await writeFile(pendingFile, jpeg);
      await rename(pendingFile, join(directory, file));
      await appendFile(manifest, `${JSON.stringify(row)}\n`);
      if (frame === 1 || frame % 10 === 0) console.log(`Saved ${frame} frames`);
    }
  }
  if (!finished) await delay(interval);
}
console.log(`Saved ${frame} frames in ${directory}`);
