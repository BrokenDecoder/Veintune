# Robust chunked HTTP audio download, buffering and resume

Scope: general engineering for servers that permit the download. Player figures were read from source on moving branches (Media3 `release`; FFmpeg, mpv and VLC `master`; lavaplayer `main`) on 2026-12-31, so defaults can differ in shipped versions. FFmpeg `oggdec.c` was read from `release/8.0`.

## Range, Content-Range, If-Range, ETag and 206/200/416 under RFC 9110

### Takeaway
Resume with `Range: bytes=<next>-` plus `If-Range: <strong ETag>`. Append only on a 206 whose Content-Range starts exactly at the write offset. A 200 means "whole file from byte 0", and a 416 may simply mean the file is already complete.

### Cited Findings
- A server MAY ignore Range, so a client must be ready for a 200 with the full body — [RFC 9110 14.2](https://www.rfc-editor.org/rfc/rfc9110.html#section-14.2)
- A server may send only part of the requested range and expect the client to ask again for the rest — [RFC 9110 14.2](https://www.rfc-editor.org/rfc/rfc9110.html#section-14.2)
- If-Range means: if unchanged, send the range; otherwise send the entire representation. It saves the second request that If-Match needs after a 412 — [RFC 9110 13.1.5](https://www.rfc-editor.org/rfc/rfc9110.html#section-13.1.5)
- A client MUST NOT send If-Range without Range, MUST NOT use a weak (`W/`) ETag in it, and may use a date only when it has no ETag and the date is a strong validator. Matching is exact — [RFC 9110 13.1.5](https://www.rfc-editor.org/rfc/rfc9110.html#section-13.1.5)
- Partial responses can only be safely combined if they all share the same strong validator — [RFC 9110 15.3.7.3](https://www.rfc-editor.org/rfc/rfc9110.html#section-15.3.7.3)
- A Content-Range is invalid if last < first, or complete-length <= last. An invalid one MUST NOT be recombined with stored data. Complete length can be `*` (unknown) — [RFC 9110 14.4](https://www.rfc-editor.org/rfc/rfc9110.html#section-14.4)
- A single-part 206 MUST carry Content-Range, and a server MUST NOT answer a single-range request with multipart — [RFC 9110 15.3.7](https://www.rfc-editor.org/rfc/rfc9110.html#section-15.3.7)
- A 416 SHOULD carry `Content-Range: bytes */<length>`. It can also mean too many small or overlapping ranges. Clients cannot depend on getting 416, as many servers send 200 instead — [RFC 9110 15.5.17](https://www.rfc-editor.org/rfc/rfc9110.html#section-15.5.17)
- With Content-Length, a body shorter than that value is incomplete. Chunked coding is incomplete without the final zero chunk. With neither, connection close counts as complete unless the connection signals an error, such as an incomplete TLS close — [RFC 9112 8](https://www.rfc-editor.org/rfc/rfc9112.html#section-8)
- Media3 on 200 to a non-zero request skips forward to the wanted offset. On 416 it treats position == document length as a clean end of file, otherwise as a non-retriable out-of-range error. It asks for `identity` encoding unless gzip is enabled — [DefaultHttpDataSource](https://github.com/androidx/media/blob/release/libraries/datasource/src/main/java/androidx/media3/datasource/DefaultHttpDataSource.java); [error policy](https://github.com/androidx/media/blob/release/libraries/exoplayer/src/main/java/androidx/media3/exoplayer/upstream/DefaultLoadErrorHandlingPolicy.java)
- VLC rejects a 206 that lacks Content-Range or whose start differs from the requested offset. It guards resumes with If-Match, or If-Unmodified-Since when there is no ETag — [VLC file.c](https://github.com/videolan/vlc/blob/master/modules/access/http/file.c)

### Inferences
- VLC strips the `W/` mark and sends the tag in If-Match. Do not copy this: a weak tag does not prove byte equality.
- State to save per partial file: resource identity, strong ETag (or strong Last-Modified), total length, contiguous bytes written.
- Response table for a resume at offset N > 0:
  - 206, start == N, total unchanged, validator unchanged: append.
  - 206 with a wrong start, or changed total or validator: discard the response, restart from 0 once, then fail.
  - 200: never append. Validator matches the saved one: skip N bytes, or overwrite from 0. Otherwise the content changed: replace the file.
  - 416 with total == N: done. Any other 416: discard the partial and restart once.
- If the server offers no strong validator, RFC 9110 gives no safe-combine guarantee. A best-effort fallback is to compare total length and re-request a small overlap (for example 4-16 KiB) and compare bytes. The overlap size is a judgement, not sourced.
- Track end from the known total, never from "the socket closed". Closing early at offset < total is an error to resume, not end of track.
- Send `Accept-Encoding: identity` so offsets refer to the stored bytes.

### Gaps
- No survey found of how often real servers give strong ETags on media.

## Chunk sizes, connection reuse, read-ahead and buffer thresholds in mature players

### Takeaway
None of the players examined defaults to small ranges: they use one open-ended request and resume at the current offset. Read-ahead is large (Media3 50 s; mpv up to 150 MiB), while start and rebuffer thresholds are small (1-2 s).

### Cited Findings

| Player | Read-ahead | Start / after stall | Timeout | Other |
|---|---|---|---|---|
| Media3 | min 50 s, max 50 s; audio target 200 x 64 KiB (12.5 MiB) | 1 s / 2 s | connect 8 s, read 8 s | re-checks whether to load every 1 MiB; cache fragments 5 MiB |
| mpv | 150 MiB forward, 50 MiB back; time cap effectively unlimited | no initial wait / 1 s | 60 s | 128 KiB stream buffer |
| VLC | prefetch filter 16 MiB | network caching 1000 ms | not checked | prefetch forward-seek threshold 16 KiB |
| lavaplayer | 5 s decoded frame buffer | not checked | not checked | skips forward up to 512 KiB rather than reconnecting |

- Media3 sources: [DefaultLoadControl](https://github.com/androidx/media/blob/release/libraries/exoplayer/src/main/java/androidx/media3/exoplayer/DefaultLoadControl.java); [C.java, 64 KiB segment](https://github.com/androidx/media/blob/release/libraries/common/src/main/java/androidx/media3/common/C.java); [DefaultHttpDataSource](https://github.com/androidx/media/blob/release/libraries/datasource/src/main/java/androidx/media3/datasource/DefaultHttpDataSource.java); [ProgressiveMediaSource](https://github.com/androidx/media/blob/release/libraries/exoplayer/src/main/java/androidx/media3/exoplayer/source/ProgressiveMediaSource.java); [CacheDataSink](https://github.com/androidx/media/blob/release/libraries/datasource/src/main/java/androidx/media3/datasource/cache/CacheDataSink.java)
- mpv sources: [demux.c](https://github.com/mpv-player/mpv/blob/master/demux/demux.c); [options manual](https://github.com/mpv-player/mpv/blob/master/DOCS/man/options.rst)
- VLC sources: [prefetch.c](https://github.com/videolan/vlc/blob/master/modules/stream_filter/prefetch.c); [libvlc-module.c](https://github.com/videolan/vlc/blob/master/src/libvlc-module.c)
- lavaplayer sources: [DefaultAudioPlayerManager](https://github.com/lavalink-devs/lavaplayer/blob/main/main/src/main/java/com/sedmelluq/discord/lavaplayer/player/DefaultAudioPlayerManager.java); [PersistentHttpStream](https://github.com/lavalink-devs/lavaplayer/blob/main/main/src/main/java/com/sedmelluq/discord/lavaplayer/tools/io/PersistentHttpStream.java)
- lavaplayer sends an open-ended `bytes=N-` only when N > 0 — [PersistentHttpStream](https://github.com/lavalink-devs/lavaplayer/blob/main/main/src/main/java/com/sedmelluq/discord/lavaplayer/tools/io/PersistentHttpStream.java)
- FFmpeg defaults `request_size` to 0 (open-ended). Bounded requests are opt-in; in auto mode they switch on keep-alive, while open-ended requests send `Connection: close`. For small seeks it can drain the rest of a bounded response to reuse the connection — [FFmpeg http.c](https://github.com/FFmpeg/FFmpeg/blob/master/libavformat/http.c)
- mpv offers hysteresis: once full, do not refill until the buffer falls to a set level — [mpv manual](https://github.com/mpv-player/mpv/blob/master/DOCS/man/options.rst)
- HTTP/1.1 connections persist by default, but the client MUST read the whole body before reusing one — [RFC 9112 9.3](https://www.rfc-editor.org/rfc/rfc9112.html#section-9.3)

### Inferences
- Bytes to time: at 128 kbit/s, 1 MiB is about 65 s and a 4-minute track is about 3.7 MiB. At 256 kbit/s, 1 MiB is about 33 s.
- For whole tracks this small, the simplest strong design is: download the entire permitted file to disk in the background, play from the contiguous prefix, and let playback never touch the network.
- If bounded ranges are used, 1 MiB is a sensible size on one reused connection, fetched in sequence. Keep fetching after each chunk until `offset == total`; stopping after the first chunk would give a cutoff at exactly the chunk size. A server's own limit is not something chunking should be used to work around.
- Suggested thresholds: start at 1-2 s buffered; resume after a stall at 2-5 s; keep at least 30-50 s ahead; start the next track's download when the current one is complete. These extend the player defaults and need local testing.
- Separate threads or tasks for network, decode and audio output, joined by bounded buffers, so a retry sleep cannot block output.

### Gaps
- No controlled comparison of chunk sizes for audio was found.
- VLC and lavaplayer timeouts were not checked.

## Retry and backoff

### Takeaway
Retry dropped connections, timeouts, 408, 429 and transient 5xx, with capped jittered backoff, Retry-After and a deadline tied to buffered audio. Do not loop on 403: the server understood the request and refused it.

### Cited Findings
- GET is idempotent, so it may be repeated automatically after a communication failure — [RFC 9110 9.2.2](https://www.rfc-editor.org/rfc/rfc9110.html#section-9.2.2)
- 403: the server understood but refuses. With credentials, the client SHOULD NOT automatically repeat with the same ones, but MAY repeat with new ones. The reason may be unrelated to credentials — [RFC 9110 15.5.4](https://www.rfc-editor.org/rfc/rfc9110.html#section-15.5.4)
- Retry-After is either seconds or an HTTP-date — [RFC 9110 10.2.3](https://www.rfc-editor.org/rfc/rfc9110.html#section-10.2.3). A 429 MAY include it — [RFC 6585 4](https://www.rfc-editor.org/rfc/rfc6585.html#section-4)
- Google Cloud Storage lists 408, 429 and 5xx as retryable — [GCS retry strategy](https://docs.cloud.google.com/storage/docs/retry-strategy)
- Google SRE: always use randomized exponential backoff, consider a process-wide retry budget (example: 60 per minute), and do not retry permanent errors — [SRE Book ch. 22](https://sre.google/sre-book/addressing-cascading-failures/)
- AWS simulation with 100 contending clients: jitter cut calls by more than half. Un-jittered backoff was the clear loser; full jitter used less work than decorrelated jitter but slightly more time — [AWS Architecture Blog](https://aws.amazon.com/blogs/architecture/exponential-backoff-and-jitter/)
- Media3 delays (n-1) x 1 s capped at 5 s, minimum 3 retries (6 for progressive live). It never retries parser errors, file-not-found or out-of-range. It classes 403, 404, 410, 416, 500 and 503 as reasons to fall back to another source when one exists — [DefaultLoadErrorHandlingPolicy](https://github.com/androidx/media/blob/release/libraries/exoplayer/src/main/java/androidx/media3/exoplayer/upstream/DefaultLoadErrorHandlingPolicy.java)
- Media3 resumes from where the load left off when length or duration is known; for unknown length and duration it restarts — [ProgressiveMediaPeriod](https://github.com/androidx/media/blob/release/libraries/exoplayer/src/main/java/androidx/media3/exoplayer/source/ProgressiveMediaPeriod.java)
- FFmpeg has `reconnect` off by default. Delay follows d = 1 + 2d (0, 1, 3, 7, 15 s...), with a 120 s single-delay limit and 256 s total. It honours Retry-After by default and retries HTTP status errors on open only if the caller lists them — [FFmpeg http.c](https://github.com/FFmpeg/FFmpeg/blob/master/libavformat/http.c)
- mpv enables FFmpeg `reconnect` with a 7 s maximum delay — [stream_lavf.c](https://github.com/mpv-player/mpv/blob/master/stream/stream_lavf.c)
- lavaplayer allows one reconnect per failed read and one extra attempt on a 5xx — [PersistentHttpStream](https://github.com/lavalink-devs/lavaplayer/blob/main/main/src/main/java/com/sedmelluq/discord/lavaplayer/tools/io/PersistentHttpStream.java)

### Inferences
- Media3's default policy does not list 403 as non-retriable: with no fallback it still gets the few standard retries. "Never loop on 403" rests on RFC 9110 and the SRE guidance, not on universal player behaviour.
- Suggested policy:

| Result | Action |
|---|---|
| Reset, timeout, short body | Resume at the saved offset; first retry at once, then back off |
| 408, 500, 502, 503, 504 | Back off, honour Retry-After |
| 429 | Wait at least Retry-After; pause all requests to that host |
| 401, 403 | Stop. If the link is known to be time-limited, renew it once by the normal authorised route; a second 403 is final |
| 404, 410 | Stop |
| 416 | Check for completion; otherwise restart once |
| TLS certificate, parse error | Stop |

- Suggested numbers: base 250-500 ms, doubling, full jitter, cap 5-8 s; connect timeout 8 s; stall timeout 8-10 s without bytes; about 5 consecutive attempts without progress. Reset the counter only after real progress, such as 64 KiB, so a server that drops every connection cannot cause an endless loop.
- Add jitter on top of Retry-After, never below it. If the wait exceeds the buffered audio, tell the user instead of appearing frozen.
- Retry in one layer only; stacked retries multiply requests.

### Gaps
- No source sets an ideal retry deadline for music playback; the numbers above are design judgements.

## Seeking inside partly downloaded Ogg, WebM and MP3

### Takeaway
Ogg seeks by bisection on page positions, WebM by its Cues index, and MP3 by a table or bitrate estimate followed by frame resync. Keep a map of downloaded byte ranges; serve from it if possible, otherwise issue one new range request.

### Cited Findings
- **Ogg:** there is no index, and Xiph says not to build a full one because it requires reading the entire stream; use bisection — [Xiph Seeking](https://wiki.xiph.org/Seeking)
- Ogg pages are usually 4-8 kB, at most 65,307 bytes, with a capture pattern and CRC to confirm sync — [RFC 3533](https://www.rfc-editor.org/rfc/rfc3533.html)
- Weighted bisection averages one or two steps even in very large files. Ogg Opus decoders SHOULD start at least 80 ms (3,840 samples) before the target and discard that output — [RFC 7845 4.6](https://www.rfc-editor.org/rfc/rfc7845.html#section-4.6)
- Finding Ogg Opus duration often means seeking to the end for the last timestamp — [RFC 7845](https://www.rfc-editor.org/rfc/rfc7845.html)
- FFmpeg uses generic binary search for Ogg — [oggdec.c](https://github.com/FFmpeg/FFmpeg/blob/release/8.0/libavformat/oggdec.c)
- **WebM/Matroska:** Cues map time to position. They are RECOMMENDED, not mandatory, and SHOULD be before the first Cluster or referenced by a SeekHead — [RFC 9559 6.4](https://www.rfc-editor.org/rfc/rfc9559.html#section-6.4)
- Media3 by default jumps to the Cues when their position is known, even after the first cluster — [MatroskaExtractor](https://github.com/androidx/media/blob/release/libraries/extractor/src/main/java/androidx/media3/extractor/mkv/MatroskaExtractor.java)
- SeekPreRoll is the duration that MUST be decoded before output is valid — [RFC 9559 5.1.4.1.26](https://www.rfc-editor.org/rfc/rfc9559.html#section-5.1.4.1.26). For Opus it is 80,000,000 ns (80 ms) — [Xiph MatroskaOpus](https://wiki.xiph.org/MatroskaOpus)
- **MP3:** FFmpeg warns that the Xing table is not a precise lookup and is worse for bigger files. After a jump it resyncs by checking for 3 consecutive valid frames — [mp3dec.c](https://github.com/FFmpeg/FFmpeg/blob/master/libavformat/mp3dec.c)
- Media3 can build a time-to-byte index as it reads, for VBR files without a table, though that may scan much of the file. Constant-bitrate seeking is a separate option — [Mp3Extractor](https://github.com/androidx/media/blob/release/libraries/extractor/src/main/java/androidx/media3/extractor/mp3/Mp3Extractor.java)
- **All formats:** mpv serves seeks inside its cached range without a low-level seek — [mpv manual](https://github.com/mpv-player/mpv/blob/master/DOCS/man/options.rst). lavaplayer reads through forward gaps up to 512 KiB instead of reconnecting — [PersistentHttpStream](https://github.com/lavalink-devs/lavaplayer/blob/main/main/src/main/java/com/sedmelluq/discord/lavaplayer/tools/io/PersistentHttpStream.java)

### Inferences
- Seek steps: map time to a byte (format rule), look it up in the downloaded ranges, play if present, read through if the gap is small, otherwise cancel and request from there. Afterwards, fill the skipped gap so the file ends complete.
- Limit Ogg bisection to downloaded data first, as each remote probe costs a round trip.
- On WebM, fetch the head, then the Cues by range if they are at the tail. Without Cues, seek only within parsed clusters or estimate and resync.
- On MP3, build a frame index while downloading: exact inside the downloaded part, table or bitrate estimate beyond it. Decode and discard a few frames before the target, since Layer III frames can depend on earlier data.
- A sparse file needs a range map. File length alone does not show which bytes are valid.

### Gaps
- The MP3 frame-dependency point (bit reservoir) comes from general knowledge; no source was fetched for it.
- No measured seek latencies over HTTP were found.
