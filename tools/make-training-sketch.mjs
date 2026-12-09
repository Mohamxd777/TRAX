import { cpSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { resolve, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const source = process.argv[2];
if (!source) throw new Error('Pass the path to the working TRAX_HTTP_Starter sketch.');
const root = fileURLToPath(new URL('../', import.meta.url));
const input = resolve(source);
const destination = join(root, 'work', 'training-sketch', 'TRAX_HTTP_Starter');
mkdirSync(destination, { recursive: true });

const gateway = readFileSync(join(root, 'gateway', 'gateway.mjs'), 'utf8');
const panel = gateway.match(/const trainingPanel = `([\s\S]*?)`;/)?.[1];
if (!panel) throw new Error('Training controls were not found.');
const script = readFileSync(join(root, 'gateway', 'training.mjs'), 'utf8');

function insert(file, changes) {
  let content = readFileSync(join(input, file), 'utf8');
  for (const [find, replacement] of changes) {
    if (!content.includes(find)) throw new Error(`Missing insertion point in ${file}: ${find}`);
    content = content.replace(find, () => replacement);
  }
  writeFileSync(join(destination, file), content);
}

cpSync(input, destination, { recursive: true });
const dashboard = readFileSync(join(input, 'Dashboard.h'), 'utf8');
const placement = '<!-- floor recording -->';
insert('Dashboard.h', [
  dashboard.includes(placement)
    ? [placement, panel]
    : ['<div class="drive-view">', panel + '<div class="drive-view">'],
  ['</body>', '<script type="module">\n' + script + '\n</script></body>'],
]);
insert('CameraPage.h', [
  ['lastFrameAt=receivedAt;', 'lastFrameAt=receivedAt; window.traxTrainingFrame?.(jpeg);'],
]);
console.log(destination);
