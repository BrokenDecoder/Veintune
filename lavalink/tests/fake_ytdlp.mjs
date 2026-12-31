// Stands in for yt-dlp: `node fake_ytdlp.mjs SONG.ogg [yt-dlp arguments]`.
import fs from 'node:fs'

const [song, ...args] = process.argv.slice(2)
const target = args.at(-1)
const video = { id: target.includes('cutoffvideo') ? 'cutoffvideo' : 'dQw4w9WgXcQ', title: 'Song', channel: 'Band - Topic', duration: 3 }
if (target.includes('brokenvideo')) {
  console.error('ERROR: Video unavailable')
  process.exit(1)
}
if (target.includes('slow')) await new Promise(r => setTimeout(r, 1500))
if (args.includes('--dump-single-json')) console.log(JSON.stringify(target.startsWith('ytsearch') ? { title: target, entries: [video] } : video))
else process.stdout.write(fs.readFileSync(song), () => {
  if (!target.includes('cutoffvideo')) return
  console.error('ERROR: no more sound')
  process.exit(1)
})
