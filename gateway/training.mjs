const encoder = new TextEncoder();

export function archiveRecording(frames) {
  const parts = [];
  function addFile(name, bytes) {
    const header = new Uint8Array(512);
    const field = (offset, text) => header.set(encoder.encode(text), offset);
    field(0, name);
    field(100, '0000644\0');
    field(108, '0000000\0');
    field(116, '0000000\0');
    field(124, bytes.length.toString(8).padStart(11, '0') + '\0');
    field(136, '00000000000\0');
    field(148, '        ');
    field(156, '0');
    field(257, 'ustar\0');
    field(263, '00');
    const checksum = header.reduce((sum, value) => sum + value, 0);
    field(148, checksum.toString(8).padStart(6, '0') + '\0 ');
    parts.push(header, bytes, new Uint8Array((512 - bytes.length % 512) % 512));
  }
  const index = [];
  for (const { jpeg, ...row } of frames) {
    addFile(row.file, jpeg);
    index.push(JSON.stringify(row));
  }
  addFile('frames.jsonl', encoder.encode(index.join('\n') + '\n'));
  parts.push(new Uint8Array(1024));
  return new Blob(parts, { type: 'application/x-tar' });
}

if (typeof document !== 'undefined') {
  const get = id => document.getElementById(id);
  const form = get('trainingForm');
  const labelInput = get('trainingLabel');
  const record = get('trainingRecord');
  const pause = get('trainingPause');
  const exportButton = get('trainingExport');
  const status = get('trainingStatus');
  const frames = [];
  const maxBytes = 64 * 1024 * 1024;
  let bytes = 0;
  let label = '';
  let active = false;
  let lastFrame = 0;
  let exportedCount = 0;

  function update(message) {
    record.textContent = active ? 'Apply label' : frames.length ? 'Resume recording' : 'Start recording';
    pause.disabled = !active;
    exportButton.disabled = !frames.length;
    status.textContent = `${message} · ${frames.length} frames`;
  }

  form.addEventListener('submit', event => {
    event.preventDefault();
    if (!labelInput.value.trim()) {
      update('Enter a room or waypoint');
      return;
    }
    if (get('cameraPanel').hidden) {
      update('Select Show camera before recording');
      return;
    }
    label = labelInput.value.trim();
    active = true;
    update(`Waiting for a frame · ${label}`);
  });
  pause.addEventListener('click', () => {
    active = false;
    update('Paused');
  });
  window.traxTrainingFrame = jpeg => {
    const now = performance.now();
    if (!active || (frames.length && now - lastFrame < 700)) return;
    if (bytes + jpeg.length > maxBytes) {
      active = false;
      update('Recording limit reached. Export and reload to start another recording');
      return;
    }
    lastFrame = now;
    bytes += jpeg.length;
    const frame = frames.length + 1;
    frames.push({
      frame, file: `frame-${String(frame).padStart(6, '0')}.jpg`,
      capturedAt: new Date().toISOString(), label, jpeg,
    });
    update(`Recording · ${label}`);
  };
  get('cameraToggle').addEventListener('click', () => {
    if (active && get('cameraPanel').hidden) {
      active = false;
      update('Paused · camera hidden');
    }
  });
  exportButton.addEventListener('click', () => {
    active = false;
    const url = URL.createObjectURL(archiveRecording(frames));
    const link = document.createElement('a');
    const stamp = new Date().toISOString().replaceAll(/[:.]/g, '-');
    link.href = url;
    link.download = `trax-floor-${stamp}.tar`;
    link.click();
    setTimeout(() => URL.revokeObjectURL(url), 30000);
    exportedCount = frames.length;
    update('Download started');
  });
  window.addEventListener('beforeunload', event => {
    if (frames.length === exportedCount) return;
    event.preventDefault();
    event.returnValue = '';
  });
}
