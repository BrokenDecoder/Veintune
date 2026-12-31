// Plays through the built play to a stand-in for Discord: `node e2e.mjs PATH-TO-play`.
import assert from 'node:assert/strict'
import { spawn } from 'node:child_process'
import fs from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import { start, oggFile, SILENCE } from './fake_discord.mjs'

const exe = path.resolve(process.argv[2])
const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'voice-e2e-'))
const COUNT = 150
const song = oggFile(COUNT)
const file = path.join(dir, 'song.ogg')
fs.writeFileSync(file, song.bytes)

function play(server, source) {
  const place = path.join(dir, `place-${server.endpoint.split(':')[1]}.json`)
  fs.writeFileSync(place, JSON.stringify({ guild_id: '5', channel_id: '900', user_id: '77', session_id: 'sess', token: 'test-token', endpoint: server.endpoint }))
  return new Promise(done => {
    const child = spawn(exe, ['--local', place, ...source])
    let err = ''
    child.stderr.on('data', d => { err += d })
    const timer = setTimeout(() => child.kill(), 20_000)
    child.on('close', code => { clearTimeout(timer); done({ code, err }) })
  })
}

const ops = s => s.log.map(m => m.op)

async function plain() {
  const s = await start()
  const r = await play(s, [file])
  assert.equal(r.code, 0, r.err)
  assert.deepEqual(s.bad, [])
  assert.deepEqual(s.log[0], { op: 0, d: { server_id: '5', session_id: 'sess', token: 'test-token', user_id: '77', max_dave_protocol_version: 1 } })
  const select = s.log.filter(m => m.op === 1)
  assert.equal(select.length, 1)
  assert.equal(select[0].d.data.address, '203.0.113.9')
  assert.equal(select[0].d.data.mode, 'aead_aes256_gcm_rtpsize')
  assert.deepEqual(s.log.find(m => m.op === 5).d, { speaking: 1, delay: 0, ssrc: 0x01020304 })
  assert.deepEqual(s.log.find(m => m.op === 15).d, { any: 0 })
  assert.ok(ops(s).filter(o => o === 3).length >= 8, 'heartbeats')
  assert.equal(s.log.filter(m => m.op === 3).at(-1).d.seq_ack, s.seq)
  // Every packet arrives as it was in the file, then the silence.
  assert.deepEqual(s.packets.map(p => p.opus), [...song.packets, ...Array(5).fill(SILENCE)])
  s.packets.forEach((p, i) => {
    if (i === 0) return
    assert.equal(p.seq, (s.packets[i - 1].seq + 1) & 0xffff)
    assert.equal(p.ts, (s.packets[i - 1].ts + 960) >>> 0)
  })
  assert.equal(new Set(s.packets.map(p => p.nonce)).size, s.packets.length)
  const late = s.packets.map((p, i) => p.at - s.packets[0].at - i * 20)
  const spread = Math.max(...late) - Math.min(...late)
  assert.ok(spread < 100, `timing spread ${spread} ms`)
  assert.ok(s.left, 'left politely')
  s.close()
  return `${COUNT} packets unchanged, timing within ${spread.toFixed(1)} ms`
}

async function program() {
  const s = await start()
  const script = path.join(dir, 'slow.mjs')
  fs.writeFileSync(script, `import fs from 'node:fs'
const b = fs.readFileSync(${JSON.stringify(file)})
for (let i = 0; i < b.length; i += 9000) { process.stdout.write(b.subarray(i, i + 9000)); await new Promise(r => setTimeout(r, 20)) }`)
  const r = await play(s, ['--', process.execPath, script])
  assert.equal(r.code, 0, r.err)
  assert.deepEqual(s.packets.filter(p => p.opus !== SILENCE).map(p => p.opus), song.packets)
  const broken = await play(s, ['--', process.execPath, '-e', 'console.error("no such video"); process.exit(3)'])
  assert.equal(broken.code, 1)
  assert.match(broken.err, /failed: no such video/)
  s.close()
  return 'a slow program plays whole; a failing one says why'
}

async function resumed() {
  const s = await start({ onReady: x => setTimeout(() => x.drop(), 1000) })
  const r = await play(s, [file])
  assert.equal(r.code, 0, r.err)
  assert.equal(s.connections, 2)
  const m = s.log.find(x => x.op === 7)
  assert.equal(m.d.session_id, 'sess')
  assert.ok(m.d.seq_ack >= 2)
  assert.equal(ops(s).filter(o => o === 1).length, 1)
  assert.deepEqual(s.packets.filter(p => p.opus !== SILENCE).map(p => p.opus), song.packets)
  assert.deepEqual(s.bad, [])
  s.close()
  return 'a dropped connection resumes without losing a packet'
}

async function kicked() {
  const s = await start({ onReady: x => setTimeout(() => x.end(4014, 'Disconnected.'), 500) })
  const r = await play(s, [file])
  assert.equal(r.code, 1)
  assert.match(r.err, /closed: 4014 Disconnected\./)
  assert.equal(s.connections, 1)
  s.close()
  return 'a kick ends the call'
}

async function encrypted() {
  const point = Buffer.concat([Buffer.from([0x40, 65, 4]), Buffer.from('6b17d1f2e12c4247f8bce6e563a440f277037d812deb33a0f4a13945d898c2964fe342e2fe1a7f9b8ee7eb4a7c0f9e162bce33576b315ececbb6406837bf51f5', 'hex')])
  let before = -1
  const s = await start({ dave: 1, onReady: x => setTimeout(() => {
    before = x.packets.length
    x.sayBinary(25, Buffer.concat([point, Buffer.from([0, 1, 1, 1])]))
  }, 400) })
  const r = await play(s, [file])
  assert.equal(r.code, 0, r.err)
  assert.deepEqual(s.bad, [])
  assert.equal(before, 0, 'nothing is sent before there is a key')
  assert.equal(s.binaries[0][0], 26)
  const sound = s.packets.filter(p => p.opus !== SILENCE)
  assert.equal(sound.length, COUNT + 5) // the closing silence is encrypted too
  sound.slice(0, COUNT).forEach((p, i) => { assert.ok(p.opus.endsWith('fafa')); assert.notEqual(p.opus.slice(0, 66), song.packets[i].slice(0, 66)) })
  s.close()
  return 'end-to-end encrypted calls never send plain sound'
}

const runs = { plain, program, resumed, kicked, encrypted }
const results = await Promise.allSettled(Object.values(runs).map(f => f()))
results.forEach((r, i) => console.log(r.status === 'fulfilled' ? `ok   ${Object.keys(runs)[i]}: ${r.value}` : `FAIL ${Object.keys(runs)[i]}: ${r.reason.stack}`))
fs.rmSync(dir, { recursive: true })
process.exit(results.every(r => r.status === 'fulfilled') ? 0 : 1)
