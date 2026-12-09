import { randomBytes, scrypt, scryptSync, timingSafeEqual } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { createServer, request as openRequest } from 'node:http';
import { isIPv4 } from 'node:net';
import { pathToFileURL } from 'node:url';
import { promisify } from 'node:util';

const deriveKey = promisify(scrypt);
const sketch = new URL('../outputs/TRAX_HTTP_Starter/', import.meta.url);
const sessionLifetime = 8 * 60 * 60 * 1000;
const maxFormBytes = 4096;

function asset(file, name) {
  const source = readFileSync(new URL(file, sketch), 'utf8');
  const format = new RegExp(`const char ${name}\\[\\] PROGMEM = R"([A-Z]+)\\(([\\s\\S]*?)\\)\\1";`);
  const match = source.match(format);
  if (!match) throw new Error(`Missing controller asset ${name}`);
  return match[2];
}

const dashboard = asset('Dashboard.h', 'PAGE')
  .replace('<html lang="en">', '<html lang="en" data-trax-gateway>')
  .replace('</header>', '<form method="post" action="/logout"><button type="submit">Sign out</button></form></header>');
const camera = asset('CameraPage.h', 'CAMERA_JS');
const trainingPanel = `<section aria-labelledby="recordingHeading" style="margin:0 0 12px">
<h3 id="recordingHeading">Floor recording</h3>
<form id="trainingForm" class="camera-actions">
<label for="trainingLabel">Room or waypoint</label>
<input id="trainingLabel" required maxlength="160" value="405 | tile 0 | fire hydrant"
 style="font:inherit;min-height:44px;max-width:100%;width:16em">
<button id="trainingRecord">Start recording</button>
<button id="trainingPause" type="button" disabled>Pause</button>
<button id="trainingExport" type="button" disabled>Export recording</button>
</form><output id="trainingStatus" role="status">Show the camera to start recording.</output>
</section>`;
const getRoutes = new Set(['/api/status', '/calibrate', '/api/cal/diagnostics', '/floor-markers',
  '/floor-markers.js', '/floor-worker.js', '/aruco.js']);
const postRoutes = new Set(['/api/arm', '/api/drive', '/api/stop', '/api/disarm',
  ...['start', 'car-drive', 'leg', 'test', 'hold', 'save', 'finish'].map(name => `/api/cal/${name}`)]);

function loginPage(error = '') {
  return `<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>TRAX sign in</title>
<style>
:root{color-scheme:dark}*{box-sizing:border-box}body{background:#101923;color:#edf4f8;
  margin:0;font:16px/1.5 system-ui;display:grid;place-items:center;min-height:100svh;padding:20px}
main{background:#182633;border:1px solid #344758;border-radius:14px;width:min(100%,380px);padding:28px}
h1{font-size:1.6rem;margin:0 0 20px}form{display:grid;gap:12px}
input,button{font:inherit;min-height:44px;border-radius:9px;padding:8px 12px}
input{background:#101923;border:1px solid #688494;color:#edf4f8}
button{border:0;background:#99ddfc;color:#101923;font-weight:700;cursor:pointer}
:focus-visible{outline:2px solid #99ddfc;outline-offset:3px}p{color:#ffaaa2;margin:0 0 14px}
</style></head><body><main><h1>TRAX sign in</h1>${error ? `<p role="alert">${error}</p>` : ''}
<form method="post" action="/login"><label for="password">Password</label>
<input id="password" name="password" type="password" autocomplete="current-password" required>
<button type="submit">Sign in</button></form></main></body></html>`;
}

async function readForm(request) {
  if (!request.headers['content-type']?.startsWith('application/x-www-form-urlencoded')) {
    throw new Error('Expected form data');
  }
  const chunks = [];
  let size = 0;
  for await (const chunk of request) {
    size += chunk.length;
    if (size > maxFormBytes) throw new Error('Form is too large');
    chunks.push(chunk);
  }
  return Buffer.concat(chunks);
}

function proxyHttp(client, response, path, target, upstreamOrigin, headers, body) {
  const fields = { origin: upstreamOrigin };
  if (body) {
    fields['content-type'] = 'application/x-www-form-urlencoded';
    fields['content-length'] = body.length;
  }
  const upstream = openRequest({ ...target, method: client.method, path, headers: fields }, reply => {
    response.writeHead(reply.statusCode, { ...headers, 'content-type': reply.headers['content-type'] || 'application/octet-stream' });
    reply.on('error', () => response.destroy());
    reply.pipe(response);
  });
  response.on('close', () => upstream.destroy());
  upstream.setTimeout(path === '/stream' ? 7000 : 3000, () => upstream.destroy(new Error('TRAX timed out')));
  upstream.on('error', () => {
    if (response.destroyed) return;
    if (response.headersSent) response.destroy();
    else {
      response.writeHead(502, { ...headers, 'content-type': 'application/json' });
      response.end('{"error":"TRAX is unreachable"}');
    }
  });
  upstream.end(body);
}

export function createGateway({ siteOrigin, password, robot, training = false }) {
  const origin = new URL(siteOrigin);
  const secure = origin.protocol === 'https:';
  if (training && secure) throw new Error('Training mode requires a loopback HTTP origin.');
  if (origin.origin !== siteOrigin || (!secure && !(origin.protocol === 'http:' && origin.hostname === '127.0.0.1'))) {
    throw new Error('Set TRAX_SITE_ORIGIN to the HTTPS origin, or the loopback origin for a local test.');
  }
  if (typeof password !== 'string' || password.length < 14) throw new Error('Set a site password of at least 14 characters.');
  const salt = randomBytes(16);
  const ownerKey = scryptSync(password, salt, 32);
  const cookieName = secure ? '__Host-trax-site' : 'trax-site';
  const cookieFlags = `Path=/; HttpOnly; SameSite=Strict${secure ? '; Secure' : ''}`;
  const sessions = new Map();
  let attempts = 0, attemptedSince = 0;
  const upstreamOrigin = `http://${robot.main.hostname}`;
  const headers = {
    'cache-control': 'no-store',
    // Sign-in and sign-out forms need the browser to retain their same-origin Origin header.
    'referrer-policy': 'same-origin', 'x-content-type-options': 'nosniff',
    'content-security-policy': `default-src 'self'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; connect-src 'self' ${origin.origin.replace(/^http/, 'ws')}; frame-ancestors 'none'; base-uri 'none'; form-action 'self'; object-src 'none'`,
  };

  function expire(id, session) {
    sessions.delete(id);
    clearTimeout(session.timer);
    for (const connection of session.connections) connection.destroy();
  }

  function identify(request) {
    const id = request.headers.cookie?.split(';').map(value => value.trim())
      .find(value => value.startsWith(`${cookieName}=`))?.slice(cookieName.length + 1);
    return id ? [id, sessions.get(id)] : [];
  }

  const server = createServer(async (request, response) => {
    function send(code, data = '', contentType = 'text/plain; charset=utf-8', extra = {}) {
      response.writeHead(code, { ...headers, 'content-type': contentType, ...extra });
      response.end(data);
    }
    if (request.headers.host !== origin.host || !request.url?.startsWith('/') || request.url.startsWith('//')) {
      return send(400, 'Invalid site address');
    }
    if (request.method === 'POST' && request.headers.origin !== siteOrigin) return send(403, 'Invalid request origin');
    const [id, session] = identify(request);
    try {
      const url = new URL(request.url, siteOrigin);
      if (url.origin !== siteOrigin) return send(400, 'Invalid site address');
      const path = url.pathname;
      if (path === '/login' && request.method === 'POST') {
        const now = Date.now();
        if (now - attemptedSince >= 60000) { attemptedSince = now; attempts = 0; }
        if (++attempts > 6) return send(429, loginPage('Too many attempts. Try again in a minute.'), 'text/html; charset=utf-8');
        const form = new URLSearchParams((await readForm(request)).toString('utf8'));
        const supplied = form.get('password') || '';
        if (!timingSafeEqual(await deriveKey(supplied, salt, 32), ownerKey)) {
          return send(401, loginPage('Incorrect password.'), 'text/html; charset=utf-8');
        }
        if (session) expire(id, session);
        const token = randomBytes(32).toString('base64url');
        const entry = { connections: new Set() };
        entry.timer = setTimeout(() => expire(token, entry), sessionLifetime).unref();
        if (sessions.size >= 16) expire(...sessions.entries().next().value);
        sessions.set(token, entry);
        return send(303, '', 'text/plain', { location: '/', 'set-cookie': `${cookieName}=${token}; ${cookieFlags}` });
      }
      if (path === '/login' && request.method === 'GET') return send(200, loginPage(), 'text/html; charset=utf-8');
      if (!session) {
        if (request.method === 'GET' && path === '/') return send(303, '', 'text/plain', { location: '/login' });
        return send(401, '{"error":"Sign in to TRAX"}', 'application/json');
      }
      if (path === '/logout' && request.method === 'POST') {
        expire(id, session);
        return send(303, '', 'text/plain', { location: '/login', 'set-cookie': `${cookieName}=; Max-Age=0; ${cookieFlags}` });
      }
      if (request.method === 'GET') {
        if (path === '/') {
          const page = training ? dashboard
            .replace('<div class="drive-view">', `${trainingPanel}<div class="drive-view">`)
            .replace('</body>', '<script type="module" src="/training.js"></script></body>') : dashboard;
          return send(200, page, 'text/html; charset=utf-8');
        }
        if (path === '/camera.js') {
          const script = training ? camera
            .replace('const control=remote?null:window.traxCameraLink;', 'const control=window.traxCameraLink;')
            .replace('lastFrameAt=receivedAt;', 'lastFrameAt=receivedAt; window.traxTrainingFrame?.(jpeg);') : camera;
          return send(200, script, 'text/javascript; charset=utf-8');
        }
        if (training && path === '/training.js') {
          return send(200, readFileSync(new URL('training.mjs', import.meta.url)), 'text/javascript; charset=utf-8');
        }
        if (path === '/frame.jpg' || path === '/stream') return proxyHttp(request, response, path, robot.camera, upstreamOrigin, headers);
        if (getRoutes.has(path)) return proxyHttp(request, response, path, robot.main, upstreamOrigin, headers);
      }
      if (request.method === 'POST' && postRoutes.has(path)) {
        const body = await readForm(request);
        if (sessions.get(id) !== session) return send(401, '{"error":"Sign in to TRAX"}', 'application/json');
        return proxyHttp(request, response, path, robot.main, upstreamOrigin, headers, body);
      }
      send(404, 'Not found');
    } catch {
      if (!response.destroyed && !response.headersSent) send(400, 'Invalid request');
    }
  });
  server.headersTimeout = 10000;
  server.requestTimeout = 15000;

  server.on('upgrade', (request, socket, head) => {
    const [id, session] = identify(request);
    const reject = status => socket.end(`HTTP/1.1 ${status}\r\nConnection: close\r\nContent-Length: 0\r\n\r\n`);
    socket.on('error', () => socket.destroy());
    if (!session) return reject('401 Unauthorized');
    if (request.headers.host !== origin.host || request.headers.origin !== siteOrigin ||
        request.url !== '/car-pose' || request.headers.upgrade?.toLowerCase() !== 'websocket' ||
        request.headers['sec-websocket-version'] !== '13' ||
        !/^[a-zA-Z0-9+/]{22}==$/.test(request.headers['sec-websocket-key'] || '')) return reject('403 Forbidden');

    const upstream = openRequest({ ...robot.car, path: '/car-pose', headers: {
      origin: upstreamOrigin, connection: 'Upgrade', upgrade: 'websocket',
      'sec-websocket-key': request.headers['sec-websocket-key'], 'sec-websocket-version': '13',
    } });
    socket.on('close', () => upstream.destroy());
    upstream.setTimeout(2500, () => upstream.destroy(new Error('Car connection timed out')));
    upstream.on('error', () => { if (!socket.destroyed) reject('502 Bad Gateway'); });
    upstream.on('response', reply => { reply.resume(); reject('502 Bad Gateway'); });
    upstream.on('upgrade', (reply, peer, prelude) => {
      if (socket.destroyed || sessions.get(id) !== session) {
        peer.destroy();
        if (!socket.destroyed) reject('401 Unauthorized');
        return;
      }
      session.connections.add(socket);
      peer.setTimeout(0);
      peer.on('error', () => socket.destroy());
      peer.on('close', () => socket.destroy());
      socket.on('close', () => { session.connections.delete(socket); peer.destroy(); });
      socket.write(`HTTP/1.1 101 Switching Protocols\r\nConnection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Accept: ${reply.headers['sec-websocket-accept']}\r\n\r\n`);
      if (head.length) peer.write(head);
      if (prelude.length) socket.write(prelude);
      socket.pipe(peer).pipe(socket);
    });
    upstream.end();
  });
  server.on('close', () => { for (const [id, session] of sessions) expire(id, session); });
  return server;
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const training = process.argv[2] === '--training';
  const hostname = (training ? process.argv[3] : process.env.TRAX_ROBOT_IP) || '';
  const local = /^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.)/;
  if (!isIPv4(hostname) || !local.test(hostname)) throw new Error('Set TRAX_ROBOT_IP to the robot’s private IPv4 address.');
  const port = Number(process.env.TRAX_GATEWAY_PORT || (training ? 3081 : 3080));
  const siteOrigin = training ? `http://127.0.0.1:${port}` : process.env.TRAX_SITE_ORIGIN;
  const password = training ? randomBytes(12).toString('base64url') : process.env.TRAX_GATEWAY_PASSWORD;
  const localAddress = training ? process.argv[4] : undefined;
  if (localAddress && !isIPv4(localAddress)) throw new Error('Use the laptop Wi-Fi IPv4 address as the second training argument.');
  const server = createGateway({ siteOrigin, password, training,
    robot: { main: { hostname, port: 80, localAddress }, camera: { hostname, port: 81, localAddress },
      car: { hostname, port: 82, localAddress } } });
  server.listen(port, '127.0.0.1', () => {
    console.log(`TRAX gateway listening on ${siteOrigin}`);
    if (training) console.log(`Local training password: ${password}`);
  });
}
