// Plays through a built Lavalink node to a stand-in for Discord: `node voice_e2e.mjs PATH-TO-lavalink`.
import assert from 'node:assert/strict'
import { spawn } from 'node:child_process'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import { fileURLToPath } from 'node:url'
import { start, oggFile, SILENCE } from '../../play/tests/fake_discord.mjs'

const here = path.dirname(fileURLToPath(import.meta.url))
const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'lavalink-e2e-'))
const COUNT = 150
const song = oggFile(COUNT)
const file = path.join(dir, 'song.ogg')
fs.writeFileSync(file, song.bytes)
const conf = path.join(dir, 'application.yml')
fs.writeFileSync(conf, `server: {port: 0, address: 127.0.0.1}
lavalink:
  server:
    password: e2e-only
    playerUpdateInterval: 1
    insecureVoiceForTests: true
    ytDlp: ${JSON.stringify([process.execPath, path.join(here, 'fake_ytdlp.mjs'), file])}
`)
const wait = ms => new Promise(r => setTimeout(r, ms))
const child = spawn(path.resolve(process.argv[2]), [conf])
let log = ''
child.stderr.on('data', d => { log += d })
const discord = await start()

async function until(what, test, ms = 10_000) {
  const end = performance.now() + ms
  while (performance.now() < end) {
    const got = test()
    if (got) return got
    await wait(5)
  }
  throw new Error(`timed out waiting for ${what}`)
}

async function run() {
  const port = await until('the server', () => /:(\d+)\s*$/m.exec(log)?.[1])
  const headers = { Authorization: 'e2e-only' }
  const call = async (method, at, body) => {
    const r = await fetch(`http://127.0.0.1:${port}${at}`, { method, headers, body: body && JSON.stringify(body) })
    const text = await r.text()
    return { status: r.status, body: text && at !== '/version' ? JSON.parse(text) : text }
  }
  const messages = []
  const ws = new WebSocket(`ws://127.0.0.1:${port}/v4/websocket`, { headers: { ...headers, 'User-Id': '77' } })
  ws.onmessage = m => messages.push(JSON.parse(m.data))
  const event = (type, more = () => true) => until(type, () => messages.find(m => m.type === type && more(m)))
  const session = (await until('ready', () => messages.find(m => m.op === 'ready'))).sessionId
  const player = `/v4/sessions/${session}/players/5`

  assert.deepEqual((await call('GET', '/v4/info')).body.sourceManagers, ['youtube'])
  assert.equal((await call('GET', '/v4/loadtracks?identifier=ytsearch%3Asong')).body.loadType, 'search')
  const broken = (await call('GET', '/v4/loadtracks?identifier=https%3A%2F%2Fyoutu.be%2Fbrokenvideo')).body
  assert.equal(broken.loadType, 'error')
  assert.equal(broken.data.message, 'ERROR: Video unavailable')
  // A slow lookup must not hold up anyone else.
  const slow = call('GET', '/v4/loadtracks?identifier=ytsearch%3Aslow')
  const asked = performance.now()
  await call('GET', '/version')
  const quick = performance.now() - asked
  assert.ok(quick < 700, `another request took ${quick} ms`)
  assert.equal((await slow).body.loadType, 'search')

  const voice = { token: 'test-token', endpoint: discord.endpoint, sessionId: 'sess', channelId: '900' }
  const began = await call('PATCH', player, { track: { identifier: 'https://youtu.be/dQw4w9WgXcQ' }, voice })
  assert.equal(began.status, 200)
  assert.equal(began.body.track.info.author, 'Band - Topic')
  await event('TrackStartEvent')
  await until('sound', () => discord.packets.length > 30)
  assert.equal((await call('GET', player)).body.state.connected, true)

  assert.equal((await call('PATCH', player, { paused: true })).body.paused, true)
  await wait(400)
  const held = discord.packets.length
  assert.deepEqual(discord.packets.slice(-5).map(p => p.opus), Array(5).fill(SILENCE))
  await wait(300)
  assert.equal(discord.packets.length, held)
  const at = (await call('GET', player)).body.track.info.position
  assert.equal(at, (held - 5) * 20)

  await call('PATCH', player, { position: 200, paused: false })
  await event('TrackEndEvent')
  await until('the closing silence', () => discord.packets.slice(-5).every(p => p.opus === SILENCE))
  assert.equal(messages.find(m => m.type === 'TrackEndEvent').reason, 'finished')
  // After the pause it goes on from 200 ms, which is packet 10, to the end.
  assert.deepEqual(discord.packets.slice(held, -5).map(p => p.opus), song.packets.slice(10))
  assert.deepEqual(discord.packets.slice(0, held - 5).map(p => p.opus), song.packets.slice(0, held - 5))
  assert.ok(messages.some(m => m.op === 'playerUpdate' && m.state.connected && m.state.ping >= 0))

  const encoded = began.body.track.encoded
  messages.length = 0
  await call('PATCH', player, { track: { encoded }, endTime: 500 })
  const count = discord.packets.length
  await event('TrackEndEvent', m => m.reason === 'finished')
  await wait(200)
  assert.equal(discord.packets.length - count, 25 + 5, 'stops at its end time')

  // Volume and filters make new packets, 20 ms each, and the usual settings let the song's own through again.
  assert.deepEqual((await call('GET', '/v4/info')).body.filters,
    ['volume', 'equalizer', 'karaoke', 'tremolo', 'vibrato', 'distortion', 'rotation', 'channelMix', 'lowPass'])
  for (const [change, changed] of [[{ volume: 50 }, true], [{ volume: 100, filters: { tremolo: {} } }, true], [{ filters: {} }, false]]) {
    messages.length = 0
    const from = discord.packets.length
    await call('PATCH', player, { ...change, track: { encoded }, endTime: 1000 })
    await event('TrackEndEvent', m => m.reason === 'finished')
    await wait(200)
    const heard = discord.packets.slice(from, -5).map(p => p.opus)
    if (changed) {
      assert.ok(Math.abs(heard.length - 50) <= 1, `${heard.length} packets for a second`)
      assert.ok(heard.every(p => p.startsWith('fc') && !song.packets.includes(p)))
    } else assert.deepEqual(heard, song.packets.slice(0, 50))
  }
  assert.equal((await call('PATCH', player, { filters: { vibrato: { frequency: 99 } } })).status, 400)

  // A song that breaks off is heard up to there, and not called finished.
  messages.length = 0
  const before = discord.packets.length
  await call('PATCH', player, { track: { identifier: 'https://youtu.be/cutoffvideo' } })
  await event('TrackEndEvent', m => m.reason === 'loadFailed')
  assert.equal(messages.find(m => m.type === 'TrackExceptionEvent').exception.message, 'the sound was cut off: ERROR: no more sound')
  assert.ok(discord.packets.length - before >= COUNT)

  messages.length = 0
  await call('PATCH', player, { track: { encoded } })
  await wait(300)
  discord.end(4014, 'Disconnected.')
  const closed = await event('WebSocketClosedEvent')
  assert.deepEqual([closed.code, closed.reason, closed.byRemote], [4014, 'Disconnected.', true])
  assert.equal((await call('GET', player)).body.state.connected, false)

  const other = await start()
  await call('PATCH', player, { voice: { ...voice, endpoint: other.endpoint } })
  await until('sound elsewhere', () => other.packets.length > 5)
  assert.equal((await call('DELETE', player)).status, 204)
  await until('leaving', () => other.left)
  other.close()
  assert.deepEqual([...discord.bad, ...other.bad], [])
  ws.close()
}

let code = 0
try {
  await run()
  console.log('voice e2e ok')
} catch (e) {
  code = 1
  console.log(e.stack, '\n--- server log ---\n', log.slice(-3000))
}
child.kill()
discord.close()
await wait(200)
fs.rmSync(dir, { recursive: true, force: true })
process.exit(code)
