// A stand-in for Discord's voice server: gateway version 8 over WebSocket, and encrypted RTP over UDP.
// Uses only Node's own modules, so the encryption is checked against another implementation.
import crypto from 'node:crypto'
import dgram from 'node:dgram'
import http from 'node:http'

export const SILENCE = 'f8fffe'
const GUID = '258EAFA5-E914-47DA-95CA-C5AB0DC85B11'

function frame(op, body) {
  const head = body.length < 126 ? Buffer.from([0x80 | op, body.length]) : Buffer.from([0x80 | op, 126, body.length >> 8, body.length & 255])
  return Buffer.concat([head, body])
}

/** Splits what a client sent into messages; answers with the bytes left over. */
function unframe(rx, onMessage) {
  while (rx.length >= 6) {
    let len = rx[1] & 127, at = 2
    if (len === 126) { len = rx.readUInt16BE(2); at = 4 }
    if (rx.length < at + 4 + len) break
    const mask = rx.subarray(at, at + 4)
    const body = Buffer.from(rx.subarray(at + 4, at + 4 + len)).map((b, i) => b ^ mask[i & 3])
    onMessage(rx[0] & 15, Buffer.from(body))
    rx = rx.subarray(at + 4 + len)
  }
  return rx
}

/** Starts a server. `opts.dave` is the encryption version to announce, `opts.onReady` runs once sound can flow. */
export async function start(opts = {}) {
  const key = crypto.randomBytes(32)
  const ssrc = 0x01020304
  const log = [], packets = [], binaries = [], bad = []
  let seq = 0, socket = null, connections = 0
  const udp = dgram.createSocket('udp4')
  udp.on('message', (m, from) => {
    if (m.length === 74 && m.readUInt16BE(0) === 1) {
      if (m.readUInt16BE(2) !== 70 || m.readUInt32BE(4) !== ssrc) bad.push('wrong discovery request')
      const out = Buffer.alloc(74)
      out.writeUInt16BE(2, 0); out.writeUInt16BE(70, 2); out.writeUInt32BE(ssrc, 4)
      out.write('203.0.113.9', 8); out.writeUInt16BE(from.port, 72)
      udp.send(out, from.port, from.address)
      return
    }
    if (m.length === 8) return
    try { packets.push(open(m)) } catch (e) { bad.push(`packet: ${e.message}`) }
  })
  function open(m) {
    if (m[0] !== 0x80 || m[1] !== 0x78 || m.readUInt32BE(8) !== ssrc) throw new Error('wrong RTP header')
    const nonce = m.subarray(m.length - 4), iv = Buffer.concat([nonce, Buffer.alloc(8)])
    const d = crypto.createDecipheriv('aes-256-gcm', key, iv)
    d.setAAD(m.subarray(0, 12)); d.setAuthTag(m.subarray(m.length - 20, m.length - 4))
    const opus = Buffer.concat([d.update(m.subarray(12, m.length - 20)), d.final()])
    return { seq: m.readUInt16BE(2), ts: m.readUInt32BE(4), nonce: nonce.toString('hex'), opus: opus.toString('hex'), at: performance.now() }
  }
  await new Promise(r => udp.bind(0, '127.0.0.1', r))
  const say = (op, d, numbered = true) => socket.write(frame(1, Buffer.from(JSON.stringify(numbered ? { op, d, seq: ++seq } : { op, d }))))
  const sayBinary = (op, body) => { seq++; socket.write(frame(2, Buffer.concat([Buffer.from([seq >> 8, seq & 255, op]), body]))) }
  function onJson(m) {
    log.push(m)
    if (m.op === 0) {
      say(2, { ssrc, ip: '127.0.0.1', port: udp.address().port, modes: ['aead_xchacha20_poly1305_rtpsize', 'aead_aes256_gcm_rtpsize'] })
    } else if (m.op === 1) {
      say(4, { mode: m.d.data.mode, secret_key: [...key], dave_protocol_version: opts.dave ?? 0 })
      opts.onReady?.(server)
    } else if (m.op === 3) {
      say(6, { t: m.d.t }, false)
    } else if (m.op === 7) {
      say(9, null)
    }
  }
  const web = http.createServer()
  web.on('upgrade', (req, s) => {
    connections++
    if (req.url !== '/?v=8') bad.push(`wrong address ${req.url}`)
    const accept = crypto.createHash('sha1').update(req.headers['sec-websocket-key'] + GUID).digest('base64')
    s.write(`HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ${accept}\r\n\r\n`)
    socket = s
    s.on('error', () => {})
    let rx = Buffer.alloc(0)
    s.on('data', d => {
      rx = unframe(Buffer.concat([rx, d]), (op, body) => {
        if (op === 1) onJson(JSON.parse(body.toString()))
        else if (op === 2) binaries.push(body)
        else if (op === 8) { s.end(frame(8, body)); server.left = true }
      })
    })
    say(8, { heartbeat_interval: 300.5, v: 8 }, false)
  })
  await new Promise(r => web.listen(0, '127.0.0.1', r))
  const server = {
    endpoint: `127.0.0.1:${web.address().port}`, log, packets, binaries, bad, left: false, say, sayBinary,
    get connections() { return connections }, get seq() { return seq },
    drop() { socket.destroy() },
    end(code, reason) { socket.write(frame(8, Buffer.concat([Buffer.from([code >> 8, code & 255]), Buffer.from(reason)]))) },
    close() { udp.close(); web.close(); web.closeAllConnections(); socket?.destroy() },
  }
  return server
}

/** An Ogg Opus file with `count` packets of 20 ms, each different; also answers with the packets. */
export function oggFile(count) {
  const packets = Array.from({ length: count }, (_, i) => Buffer.concat([Buffer.from([0xfc]), crypto.createHash('sha256').update(`${i}`).digest(), Buffer.alloc(250, i)]))
  const page = body => {
    const head = Buffer.alloc(27); head.write('OggS')
    const sizes = []
    let left = body.length
    while (left >= 255) { sizes.push(255); left -= 255 }
    sizes.push(left); head[26] = sizes.length
    return Buffer.concat([head, Buffer.from(sizes), body])
  }
  return { bytes: Buffer.concat([Buffer.from('OpusHead'), Buffer.from('OpusTags'), ...packets].map(page)), packets: packets.map(p => p.toString('hex')) }
}
