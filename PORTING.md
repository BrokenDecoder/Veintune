# Port record

| | Lavalink | spotDL |
|---|---|---|
| Source | https://github.com/lavalink-devs/Lavalink | https://github.com/spotDL/spotify-downloader |
| Commit | `cb2b3b4ad3a302f2c0f511d5ec04788657e2d133` | `58ced9af69dce17d33ff280bafbcc917a9dba0aa` (v4.6.0) |
| License | MIT | MIT |
| Port | `veinlink/` | `dotdl/`, `dotdl-cli/` |

Compiler: Blood 0.0.27 (pre-alpha), Windows x64. No other platform was tried.
`voice/`, `play/`, `speaker/`, `music/` and `bloodlink/` are new code, not ports.

## YouTube

`bture/` is ported from https://github.com/lavalink-devs/youtube-source, commit
`8fb197eb16f4eca260dd51e3e7c4daad7d777b46` (MIT). Its Java was read and rewritten, never run next to the port.

**Works against the real YouTube** (31 December 2026): search, videos, playlists, mixes, reasons for
refusals, the choice of the best Opus sound, and fetching the first MiB of it.

**Does not work: the rest of a song.** YouTube answers 403 to every request that reaches much past the first
1,048,576 bytes, whatever the size of the pieces, and with a fresh address too. That is about a minute.
The port plays that much and then says that the song was cut off; Lavalink sends a `TrackExceptionEvent`
and ends the track with `loadFailed`. It does not try to get around the limit.

**Different.** Only the Android VR client is ported. Sound comes in pieces of 256 KiB, not 11 MB. Each lookup
starts a new session with YouTube. Only addresses on `googlevideo.com` are fetched. An address with both a
video and a playlist loads the playlist, without marking the video as selected.

**Left out.** All other clients, YouTube Music, signature ciphers and the player script, SABR, OAuth, proof of
origin tokens, live streams, and lists that need a login.

**Lavaplayer** (https://github.com/lavalink-devs/lavaplayer, commit `8ad60e0d466a6a718e01f69da1997db4af5cea0d`,
Apache-2.0) is ported in small part only: its volume and equalizer, see below. Left out are its other sources
(SoundCloud, Bandcamp, Vimeo, Twitch and more), its MP3, AAC, FLAC, MP4 and other decoders, and
resampling. Its Opus library is replaced by `opus/`, see below.

## Sound filters

`sound/` holds the player volume and equalizer of lavaplayer, and the filters that Lavalink takes from lavadsp
(https://github.com/lavalink-devs/lavadsp, commit `8a1cc76c2597df48d24c43358e62936efd6cc68a`, Apache-2.0):
volume, karaoke, tremolo, vibrato, distortion, rotation, channel mix and low pass.

**Matched.** `tools/sound/run.sh` gives Java and the port the same made-up sound, with one group of settings for
each filter: all 60,480 samples are identical to the last bit. The equalizer and the player volume run
lavaplayer's own classes there. The other filters run lavadsp's formulas written out again in
`tools/sound/Reference.java`, not lavadsp itself, so a mistake in reading them would show on neither side.

**Different.** Above about 400 percent, lavaplayer's volume runs over 32 bits and turns loud samples into noise;
here they stop at the loudest value. A depth of 0 switches tremolo and vibrato off, where lavadsp fails.

**In a call.** `voice/src/tone.blood` decodes each packet, runs the filters and then the player volume, and encodes
packets of 20 ms. With volume 100 and no filter on it does nothing, and packets go out as they came.

**Left out.** Timescale (speed and pitch). lavadsp does it with SoundTouch, a C++ library under LGPL-2.1.

## Opus

`opus/` is ported from libopus 1.5.2 (https://github.com/xiph/opus, BSD-3-Clause).

**Matched.** `tools/opus/run.sh` compares it with the Opus library inside Microsoft Edge: 15 streams that Edge made
(speech, music and both at once, mono and stereo, frames of 2.5 to 60 ms) decode to the same 16-bit samples, give
or take 2. Edge also decodes the packets made here to the same sound as this decoder does. Damaged and random
packets are refused or decoded without a crash.

**Different.** The first 20 ms after a stream changes between speech and music coding are blended more simply than in
libopus. The encoder codes everything as music, in 20 ms stereo frames, at a rate that varies freely: loud, busy
sound asked for at 128 kbit/s took 149.

**Left out.** In the encoder: speech coding, the pitch prefilter, tone analysis and the slower searches. In the
decoder: rebuilding lost speech (it goes silent), and forward error correction.

**Not tested.** The official Opus test vectors, speech at 12 kHz bandwidth, stereo coded as speech only, and
listening tests.

**Speed.** 60 s of music took 0.4 s to decode and 0.5 s to encode on one Windows PC, so a changed call needs
roughly 1.5% of a core before filters.

## Audius and the Internet Archive

`music/` was tried with the real services (31 December 2026) from the `bloodlink` program only; Lavalink does not have it.
Songs are fetched whole before they play, as MP3, up to 256 MiB, and the file is deleted afterwards unless the program is killed.
Audius songs for members only are passed over. Of the Archive, only entries whose uploader names a licence are
searched; nobody checks that claim. The first MP3 of an entry plays, not the whole album. Neither service's
terms of use could be read, so read them before publishing something with this.

## dotdl (from spotDL)

**Matched.** `tools/parity/run.sh` runs upstream's own `matching.py`, `formatter.py`, `song.py` and
`result.py` and the port on the same 3000 random cases (fixed seed): 0 score mismatches (1250 cases
have a score) and 0 file name mismatches. Limits of that run: python-slugify, rapidfuzz, pykakasi and
yt_dlp are small stand-ins written for it (`tools/parity/stubs`), names are Latin only, and choosing
between several results and restricted file names are not part of it. Unit tests also use values from
upstream's `test_formatter.py`, `test_matching.py` and `test_m3u.py`.

**Different.**
- Songs are found through yt-dlp's YouTube search only.
- Spotify is reached through `curl` 8.3 or newer, with your own client id and secret. Upstream's
  built-in credentials are not copied.
- Songs download one after another. ffmpeg always converts, and writes the tags; artists are joined with `/`.
- Accent folding uses its own table, so some letters may differ from Unidecode. Scripts other than
  Latin, Greek and Cyrillic are kept, not romanized.
- A result without a view count counts as 0 views; it is not looked up again.
- Paths print with `/`. Missing text is empty where upstream writes `None`.
- Playlists use Spotify's `/items` endpoint, which replaced `/tracks` in 2026. Which
  playlists it shows depends on who owns them and whether they are public.

**Left out.** YouTube Music, Piped, SoundCloud, Bandcamp and ISRC search; lyrics and LRC files; cover art;
web UI; `sync`; `meta`; SponsorBlock; config file; user login, liked songs and artist queries;
`album:`/`playlist:`/`artist:` searches; `spotify.link`; `--overwrite metadata`.

**Not tested.** Real yt-dlp, real ffmpeg and a real Spotify account. The download path ran against a
stand-in program; the Spotify login reached the real service only with made-up credentials, which it refused.
A Spotify token that runs out in a long run is replaced once per lookup; tested with a stand-in only.

## Veinlink (from Lavalink)

**Matched, by reading upstream and testing against its fixtures.** The encoded track format (upstream's
sample decodes to upstream's JSON), all ten filters and their defaults, player updates and their
error texts, the error body, `ready`/`stats`/`playerUpdate`/`event` messages, session resuming with
queued events, handshake and password status codes. `veinlink/tests/e2e.py` checks the built server over
real sockets from Python. **The original Java server was never run next to it**, so this is not a
differential comparison.

**Different.**
- **`timescale` is accepted and reported but not heard**, so `/v4/info` does not list it. The other filters and the
  volume are heard. Filter settings that cannot work, such as a vibrato above 14 Hz, are refused with 400.
- A player update with `voice` answers at once. A connection that fails is reported later, as a
  `WebSocketClosedEvent`, where upstream answers 500.
- Only sources that have Opus sound play. AAC-only videos and most live streams fail with a
  `TrackExceptionEvent`. `ytmsearch:` searches YouTube, not YouTube Music.
- At most 200 calls run at once; each uses one thread.
- Memory stats are this process's memory, not a JVM heap; CPU load is always 0; `frameStats` is null.
- `/version` is `4.3.0-blood`; `plugins` is empty.
- Request bodies need a `Content-Length` (chunked ones get 501) and are limited to 2 MiB.
- Error texts for malformed JSON are shorter than Spring's, and `?trace=true` is ignored.
- Numbers in quotes are refused.

**Compared with Lavaplayer's source.** Versions 1 to 3 of the track format, volume limits of 0 to 1000 and
ignoring seeks in streams match. **From memory, still not compared:** late end markers, and `stopped` as the
reason when a player is deleted.

**Left out.** The timescale filter; SoundCloud, Bandcamp, Twitch, Vimeo, Mixer and HTTP sources; JVM plugins; route planner (answers as when disabled); Prometheus; Sentry; HTTP/2; request logging settings.

## Speaker and player

Real sound came out of one Windows 11 PC, from files and from YouTube.

**Formats.** Ogg and WebM with Opus are read here; everything else goes through Windows' Media Foundation and
is brought to 48 kHz stereo. Tested with tones in WAV, FLAC, ALAC, MP3 and AAC. The length
Windows gives can be a sample short after the change of rate.

**Recovery.**
- A damaged Opus packet becomes silence; 50 in a row end the song with an error. A damaged Ogg page is passed
  over, also when its length is wrong. Tested with a damaged file. Damaged WebM structure still ends the song.
- A sound device that fails, or that takes nothing for 3 seconds, is opened again every half second, and the
  song goes on from what was last heard. Tested with a simulated device only; no real one was unplugged, and
  sleep and wake were not tried.
- A YouTube request that fails for a passing reason (connection, server error) is tried again up to 6 times, with pauses that
  start at half a second and double. Refusals such as 403 are not retried this way.
- When a slow source runs dry, the player shows `loading` and goes on once 2 seconds have arrived, or the rest
  of the song. Tested with a stand-in tool that stalls.

**Sound.** Jumps in Opus files decode 80 ms ahead, so that they start clean. The start and end that the file
marks as padding are cut. Opus loudness notes (`R128_TRACK_GAIN`, header gain) are followed, and a limiter keeps
peaks under 0.98. ReplayGain tags in other formats are not read, and songs without notes are not measured.

**Engine.** `bloodlink.engine` plays for other programs. Tested with real threads on a simulated device, and for real
from YouTube, Audius, the Internet Archive and a file, for a few seconds each and at volume 0. Audius and Archive
songs are fetched whole before they start. Leaving while one is fetched was not timed.

**Not tested.** The keys by hand, hours of play, and other PCs. There is no queue, so no gapless play.

## Voice

Written from Discord's voice gateway documentation (version 8), the DAVE 1.1 protocol text, RFC 9420 (MLS),
RFC 9180 (HPKE), RFC 6979 and RFC 5869. Discord's `libdave` was read to settle unclear points; none of it is
used or copied.

**Checked against outside values.** P-256 signing nonces (RFC 6979), HPKE (RFC 9180 A.3.1), XChaCha20-Poly1305
(the draft's vectors), and MLS against the working group's vectors for cipher suite 2. `tools/mls/run.sh` runs
the larger ones: 14 trees, 328 update paths, 17 welcomes and 15 commits all match. The other 4 welcomes and 11
commits in those files need parts of MLS that DAVE does not use, and are refused. RTP packets in AES-256-GCM are
decrypted by Node's own crypto in the end-to-end checks. TLS and the websocket reached Discord's public main
gateway and read its greeting.

**Checked only against this code itself.** The DAVE frame format, and the commits and welcomes that `voice` makes:
simulated members, whose receiving side is the one checked above, join, leave and hear each other.

**Not tested.** A real Discord call; real yt-dlp; long calls; calls with many people. Receiving audio is not
implemented: the library asks Discord not to send any.

## Security notes

Blood's own crypto and TLS are unaudited, and so are the P-256, HPKE, MLS and DAVE code here. Treat the
encryption as experimental. Sound is never sent unencrypted in a call that asks for end-to-end encryption.

The REST server speaks plain HTTP, as upstream does: put it behind a TLS proxy or on a private network.
Whoever has the password can make it connect to any public host as a voice endpoint. `sources.local` lets them
play any Opus file the program can read. `insecureVoiceForTests` allows unencrypted voice connections to
private addresses; leave it off.

**Music folder.** `music.tags` reads ID3v2.2 to 2.4 and ID3v1, FLAC, MP4, Ogg (Opus, Vorbis) and WAV by itself, and
`music.folder` walks the folder. WMA, AAC and WebM go by their file names. An MP3 of changing bit rate without a Xing
or VBRI note gets a guessed length until it plays. Packed or encrypted ID3 frames are passed over, links to folders
are not followed, and the folder is not watched: *Refresh* reads it again. Windows still decodes the
sound of every format, and its own dialog (`veintune/c/folder.c`) asks for the folder.

**Veintune.** The window is joined to the engine. Covers come from the addresses that the sources give, on three
threads, and Windows (WIC, `veintune/c/cover.c`) decodes them: there is no JPEG or PNG decoder in Blood here.
At most 96 covers are kept, apart from those on show, and none on disk. `veintune.live_check` drives the window's
state against the real sources, without a window or sound.

**Skipping on YouTube.** Measured on 31 December 2026 with two videos: parts starting at 0 and 512 KiB are sent,
those at 1.25 and 2 MiB are refused with 403, also as the first request to a fresh address. Asking for the part
that is skipped to, as Luniq-Music does, therefore does not help.
Its request style was tried as well, with three videos and our client: an HTTP `Range` header (late, open-ended or
from the start) and a request for the whole file are all refused with 403, so the range stays in the address.
Its changelog's fix for the 1 MB block is the `ANDROID_VR` client, which is used here already. What remains is
not ported on purpose: disguising requests for YouTube's anti-bot check, and signing in with a user's cookies.
