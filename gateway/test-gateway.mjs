import assert from 'node:assert/strict';
import { createHash, randomBytes } from 'node:crypto';
import { once } from 'node:events';
import { createServer, request } from 'node:http';
import { createGateway } from './gateway.mjs';

const calls = [];
const fakeRobot = createServer(async (req, res) => {
  const data = { path: req.url, method: req.method, origin: req.headers.origin, cookie: req.headers.cookie };
  if (req.method === 'POST') {
    const chunks = [];
    for await (const chunk of req) chunks.push(chunk);
    data.body = Buffer.concat(chunks).toString();
  }
  calls.push(data);
  if (req.url === '/frame.jpg') {
    res.writeHead(200, { 'content-type': 'image/jpeg' });
    res.end(Buffer.from([255, 216, 255, 217]));
  } else if (req.url === '/stream') {
    res.writeHead(200, { 'content-type': 'application/octet-stream' });
    res.write(Buffer.from([0, 0, 0, 4]));
    res.end(Buffer.from([255, 216, 255, 217]));
  } else {
    res.writeHead(200, { 'content-type': 'application/json' });
    res.end('{"armed":false}');
  }
});
fakeRobot.on('upgrade', (req, socket) => {
  calls.push({ path: req.url, origin: req.headers.origin, cookie: req.headers.cookie });
  const accept = createHash('sha1').update(req.headers['sec-websocket-key'] + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
  socket.write(`HTTP/1.1 101 Switching Protocols\r\nConnection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Accept: ${accept}\r\n\r\n`);
  socket.write(Buffer.from([0x81, 5, 114, 101, 97, 100, 121]));
  socket.on('end', () => socket.destroy());
});
fakeRobot.listen(0, '127.0.0.1');
await once(fakeRobot, 'listening');

const target = { hostname: '127.0.0.1', port: fakeRobot.address().port };
const password = 'mock-only-password';
const publicAddress = 'https://trax-test.example.com';
const trainingOrigin = 'http://127.0.0.1';
const options = { siteOrigin: publicAddress, password, robot: { main: target, camera: target, car: target } };
const gateway = createGateway(options);
const trainingGateway = createGateway({ ...options, siteOrigin: trainingOrigin, training: true });
gateway.listen(0, '127.0.0.1');
trainingGateway.listen(0, '127.0.0.1');
await Promise.all([gateway, trainingGateway].map(server => once(server, 'listening')));

function send(path, method = 'GET', headers = {}, form, server = gateway) {
  return new Promise((resolve, reject) => {
    const body = form ? new URLSearchParams(form).toString() : undefined;
    const req = request({ hostname: '127.0.0.1', port: server.address().port, path, method, headers: {
      host: 'trax-test.example.com', ...(body ? { 'content-type': 'application/x-www-form-urlencoded' } : {}), ...headers,
    } }, async res => {
      const chunks = [];
      try {
        for await (const chunk of res) chunks.push(chunk);
        resolve({ status: res.statusCode, headers: res.headers, body: Buffer.concat(chunks) });
      } catch (error) { reject(error); }
    });
    req.on('error', reject);
    req.end(body);
  });
}

function upgrade(headers = {}) {
  return new Promise((resolve, reject) => {
    const req = request({ hostname: '127.0.0.1', port: gateway.address().port, path: '/car-pose', headers: {
      host: 'trax-test.example.com', origin: publicAddress, upgrade: 'websocket', connection: 'Upgrade',
      'sec-websocket-version': '13', 'sec-websocket-key': randomBytes(16).toString('base64'), ...headers,
    } });
    req.on('upgrade', (res, socket, head) => resolve({ status: res.statusCode, socket, head }));
    req.on('response', res => { res.resume(); resolve({ status: res.statusCode }); });
    req.on('error', reject);
    req.end();
  });
}

try {
  assert.equal((await send('/')).headers.location, '/login');
  const loginPage = await send('/login');
  assert.match(loginPage.body.toString(), /type="password"/);
  assert.equal(loginPage.headers['referrer-policy'], 'same-origin');
  for (const path of ['/api/status', '/frame.jpg', '/stream', '/calibrate']) assert.equal((await send(path)).status, 401);
  assert.equal((await upgrade()).status, 401);
  assert.equal(calls.length, 0);
  assert.equal((await send('/login', 'POST', { origin: 'https://another.example' }, { password })).status, 403);
  assert.equal((await send('/login', 'POST', { origin: 'null' }, { password })).status, 403);
  assert.equal((await send('/login', 'POST', { origin: publicAddress }, { password: 'wrong' })).status, 401);
  const signedIn = await send('/login', 'POST', { origin: publicAddress }, { password });
  assert.equal(signedIn.status, 303);
  const setCookie = signedIn.headers['set-cookie'][0];
  assert.match(setCookie, /^__Host-trax-site=/);
  assert.match(setCookie, /HttpOnly; SameSite=Strict; Secure/);
  const cookie = setCookie.split(';')[0];
  const dashboard = (await send('/', 'GET', { cookie })).body.toString();
  assert.match(dashboard, /data-trax-gateway/);
  assert.doesNotMatch(dashboard, /id="trainingForm"/);
  const trainingHost = { host: new URL(trainingOrigin).host };
  const trainingLogin = await send('/login', 'POST', { ...trainingHost, origin: trainingOrigin }, { password }, trainingGateway);
  assert.equal(trainingLogin.status, 303);
  const trainingCookie = trainingLogin.headers['set-cookie'][0].split(';')[0];
  const trainingDashboard = (await send('/', 'GET', { ...trainingHost, cookie: trainingCookie }, undefined, trainingGateway)).body.toString();
  assert.match(trainingDashboard, /<summary>Camera tools<\/summary>(?:(?!<\/details>)[\s\S])*id="trainingForm"/);
  assert.match(trainingDashboard, /src="\/training\.js"/);
  assert.match((await send('/camera.js', 'GET', { cookie })).body.toString(), /data-trax-gateway/);
  assert.equal((await send('/api/stop', 'POST', { cookie, origin: 'https://another.example' }, { source: 'test' })).status, 403);
  const stop = await send('/api/stop', 'POST', { cookie, origin: publicAddress }, { source: 'test' });
  assert.equal(stop.status, 200);
  assert.deepEqual(calls.pop(), { path: '/api/stop', method: 'POST', origin: 'http://127.0.0.1', cookie: undefined, body: 'source=test' });
  assert.deepEqual((await send('/stream', 'GET', { cookie })).body, Buffer.from([0, 0, 0, 4, 255, 216, 255, 217]));
  const snapshot = await send('/frame.jpg', 'GET', { cookie });
  assert.equal(snapshot.headers['content-type'], 'image/jpeg');
  assert.deepEqual(snapshot.body, Buffer.from([255, 216, 255, 217]));
  assert.equal((await send('/api/anything-else', 'POST', { cookie, origin: publicAddress }, { test: 'no' })).status, 404);
  assert.equal((await upgrade({ cookie, origin: 'https://another.example' })).status, 403);
  const active = await upgrade({ cookie });
  assert.equal(active.status, 101);
  const frame = active.head.length ? active.head : (await once(active.socket, 'data'))[0];
  assert.equal(frame.subarray(2).toString(), 'ready');
  assert.deepEqual(calls.pop(), { path: '/car-pose', origin: 'http://127.0.0.1', cookie: undefined });
  const closed = once(active.socket, 'close');
  assert.equal((await send('/logout', 'POST', { cookie, origin: publicAddress })).status, 303);
  await closed;
  assert.equal((await send('/api/status', 'GET', { cookie })).status, 401);
  console.log('PASS: password, secure session, same-origin control, video, WebSocket and logout');
} finally {
  await Promise.all([gateway, trainingGateway, fakeRobot].map(server => new Promise(resolve => server.close(resolve))));
}
