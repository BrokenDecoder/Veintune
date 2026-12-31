# YouTube cuts bloodlink; open catalogues don't

**The 403 is best explained as a server-side policy, not a bloodlink bug.** YouTube appears to give an unverified Android VR client a short allowance of about 1 MiB, then refuse the rest because the request carries no proof-of-origin token, a value that attests the request comes from a genuine YouTube app. Google has not confirmed this. The explanation rests on maintainers' statements and on published tests that match bloodlink's own result. Smaller chunks, resuming and fresh addresses are therefore not fixes, and **no compliant route was found that delivers full YouTube audio to bloodlink's own decoder**. The practical answer is to change the source. Audius, the Internet Archive and Wikimedia Commons all returned audio well past 1 MiB on 31 December 2026 with no key. If a song must come from YouTube, the permitted form is YouTube's own player in a visible window. The recommended order is Audius first, Internet Archive second, and an optional visible YouTube window for songs found nowhere else. The main cost is catalogue: the open sources mostly lack major-label music.

## The cutoff is a policy boundary at 1 MiB

The closest public match to bloodlink's failure is a test from 25 December 2026. On a residential connection, Android VR versions 1.64.34 and 1.65.10 returned direct audio addresses, **"but those URLs return 403 after roughly the first 1 MiB"** ([youtube-source #255](https://github.com/lavalink-devs/youtube-source/issues/255#issuecomment-8075593039)). The project's maintainer replied that the cause would be a missing token or sign-in ([reply](https://github.com/lavalink-devs/youtube-source/issues/255#issuecomment-8075819447)). A separate October test on the iOS client found the same edge: bytes 0–1,048,575 arrived in full and the next range returned an empty 403. Changing the range style or the headers did not help, and the author said the server-side reason was unknown ([YouTube.js PR #1286](https://github.com/LuanRT/YouTube.js/pull/1286)).

Bloodlink sees the same thing. `PORTING.md` records a 403 for requests much past 1,048,576 bytes, whatever the piece size and even with a fresh address. With 256 KiB pieces, four succeed and the fifth fails. At 128 kbit/s, 1 MiB is about 65 seconds of sound, which probably explains why NewPipe users describe the same fault as a stop after 59 seconds ([NewPipe #13824](https://github.com/TeamNewPipe/NewPipe/issues/13824#issuecomment-5827752600)).

The restriction arrived in stages, which also explains why older advice conflicts:

| Date (2026) | What was reported for Android VR |
|---|---|
| 15 July | A yt-dlp maintainer says the client "is rolling out a pot-like requirement" ([#17226](https://github.com/yt-dlp/yt-dlp/issues/17226#issuecomment-4977483273)) |
| 20 July | yt-dlp marks ordinary HTTPS and DASH formats as needing a token, citing selective enforcement since that month ([commit](https://github.com/yt-dlp/yt-dlp/commit/69ea200067c274667984c6495578a957ab7ca606)) |
| 17–18 August | All formats return 403 on version 1.65.10; yt-dlp drops the client from its defaults ([PR #17461](https://github.com/yt-dlp/yt-dlp/pull/17461)) |
| 25 December | Addresses work, then fail after about 1 MiB ([youtube-source #255](https://github.com/lavalink-devs/youtube-source/issues/255#issuecomment-8075593039)) |

yt-dlp's token guide still lists Android VR as exempt, but it was last edited on 12 July, before the code changed ([page history](https://github.com/yt-dlp/yt-dlp/wiki/PO-Token-Guide/_history)). Treat it as outdated for this client.

**Two explanations remain open, and they are compatible.** One is token enforcement. The other is that YouTube is retiring ordinary links in favour of SABR, its own streaming protocol; one user reports that newer Android VR versions return no ordinary links at all ([yt-dlp #17456](https://github.com/yt-dlp/yt-dlp/issues/17456#issuecomment-5324425339)). No published controlled test was found showing that a token alone lifts the limit on this client. August's total refusal and December's 1 MiB allowance also differ, so behaviour varies by time, version or session.

## Retries, sign-in and SABR are poor foundations

**Chunk tuning has no evidence behind it.** The published iOS test and bloodlink's own test both point to a limit on position or total bytes, not on request size. Changing network does not look promising either: failures were reported across several clean addresses ([yt-dlp #17456](https://github.com/yt-dlp/yt-dlp/issues/17456#issuecomment-5322809564)). Bloodlink's present behaviour is right: renew the address once in case it expired, then stop and say how much arrived.

Other projects are moving to SABR or sign-in, and neither suits bloodlink. youtube-source shipped SABR in a pre-release on 28 December ([2.0.0-rc.1](https://github.com/lavalink-devs/youtube-source/releases/tag/2.0.0-rc.1)), but no measured confirmation was found that Android VR then plays a full track without a token. Its documentation warns that signing in could get the account terminated ([README](https://github.com/lavalink-devs/youtube-source/blob/main/README.md)). NewPipe said on 30 December that its latest release does not fix playback ([v0.29.4](https://github.com/TeamNewPipe/NewPipe/releases/tag/v0.29.4)).

The deeper problem is permission. YouTube's terms bar downloading unless expressly authorised, circumventing features that limit use, and most automated access ([Terms](https://www.youtube.com/static?template=terms)). Its API policies also bar separating the audio from the video, playing from a hidden or background player, and caching content without written approval ([Developer Policies](https://developers.google.com/youtube/terms/developer-policies)). SABR would change the transport, not those rules. **The same terms appear to cover the first MiB that bloodlink fetches today**, so the existing YouTube path is itself outside the official route even though it bypasses nothing.

## Three keyless catalogues serve whole songs now

Audius, the Internet Archive and Wikimedia Commons were each checked with live requests on 31 December 2026, using one audio file per service for the range test. That shows they worked that day, not that they always will. The other rows rest mainly on documentation.

| Source | Key | Whole song into bloodlink's decoder | Main catch |
|---|---|---|---|
| **Audius** | No | Yes, MP3 | Independent artists |
| **Internet Archive** | No | Yes, MP3, FLAC or Ogg by item | Rights and metadata vary |
| **Wikimedia Commons** | No | Yes, several formats | Mostly classical, public-domain and short clips |
| Jamendo | Yes | Yes, MP3, FLAC or Ogg | Non-commercial; no offline or caching apps |
| Radio Browser | No | Live stations only | You cannot choose the song or seek |
| YouTube embed | No, for a known video | No, YouTube's player makes the sound | Window must stay visible |
| Spotify Connect | Yes, plus Premium | No, Spotify's app makes the sound | Owner plus five added users |

**Audius is the best first source.** Search returns the title, duration and whether a track can be streamed ([example](https://api.audius.co/v1/tracks/search?query=ambient&limit=1)). The stream address follows two redirects to an MP3. In the test it honoured a range starting at byte 2,000,000 and delivered **all 20,345,607 bytes of a 509-second track** ([example](https://api.audius.co/v1/tracks/mWB22/stream)). Its Open Music License grants music players a worldwide, royalty-free right to stream and reproduce tracks, though artists may choose other terms ([licence](https://openaudiofoundation.org/open-music-license.pdf)). Skip results where `is_streamable` is false or `is_stream_gated` is true. The separate API terms could not be read, so check them before release.

**The Internet Archive adds depth.** One query for netlabel MP3s matched 67,401 items ([search](https://archive.org/advancedsearch.php?q=mediatype:audio+AND+collection:netlabels&fl[]=identifier&rows=1&output=json)). Files are listed per item ([example](https://archive.org/metadata/ird059/files)), and downloads returned data past 2,000,000 bytes ([example](https://archive.org/download/ird059/tcp_d1_01_the_swedish_rhapsody_irdial.mp3)). Clients must send a descriptive User-Agent, limit concurrency and honour `Retry-After` ([bot rules](https://archive.org/developers/bots.html)). Many people upload there, so show the licence when present and do not assume one when it is missing.

Wikimedia Commons is a useful third source for classical music, with 200 requests a minute for clients that identify themselves properly ([limits](https://www.mediawiki.org/wiki/Wikimedia_APIs/Rate_limits)). Check the codec before choosing a file: bloodlink's README lists Ogg with Opus, but not Ogg with Vorbis. Two services should be left out. A ccMixter file returned 403 twice ([file](https://ccmixter.org/content/JeffSpeed68/JeffSpeed68_-_2alk.mp3)), reportedly because the site expects its own Referer ([third-party note](https://www.firecrawl.dev/alexandria/ccmixter-org)), and faking one would bypass an access control. Free Music Archive's old API address returns 404 ([check](https://freemusicarchive.org/api)).

**For YouTube-only songs, a visible WebView2 window is the compliant fallback.** The player must be at least 200×200 pixels, and the app must identify itself with a true Referer, which desktop web views omit by default ([requirements](https://developers.google.com/youtube/terms/required-minimum-functionality)). Play, pause, seek and load-by-ID are all scriptable, although owners can disable embedding for a video ([IFrame API](https://developers.google.com/youtube/iframe_api_reference)). Bloodlink's volume, limiter and decoder would not apply, and hiding or minimising the window during playback would break the rules. No such window was built or tested, and it is unclear which app identity an unpackaged `.exe` should use.

Spotify Connect can act as a remote control for someone who already pays for Premium ([playback API](https://developer.spotify.com/documentation/web-api/reference/start-a-users-playback)). A new app allows its owner and up to five added users ([access tiers](https://developer.spotify.com/documentation/web-api/concepts/access-tiers)), so a public program would need each user to register their own.

## Download the whole file, then trust only byte counts

For sources that permit it, the simplest robust design is **one sequential download to a temporary file, with playback reading only from disk**. None of the players examined (Media3, mpv, VLC, lavaplayer) defaults to small ranges; they stream and resume at the current offset. A four-minute song is about 3.7 MiB at 128 kbit/s, or about 9 MiB at the roughly 320 kbit/s of the Audius test file.

Bloodlink's Windows decoder opens a finished file by path, so the first version should download the MP3 completely and then play it. Playing while downloading needs a reader that waits at the end of the received bytes, and is better as a second step. At that point, reasonable thresholds are to start with 1–2 seconds buffered, resume after a stall with 2–5 seconds, and keep 30–50 seconds ahead. Media3 uses 1, 2 and 50 seconds ([source](https://github.com/androidx/media/blob/release/libraries/exoplayer/src/main/java/androidx/media3/exoplayer/DefaultLoadControl.java)). Jamendo's ban on caching apps makes the temporary-file design doubtful there.

**Resume safely by checking that the file is still the same.** Save the total length, the bytes written and the strong ETag, which is the server's exact version mark. Then ask for `Range: bytes=N-` with `If-Range` set to that ETag, so that a changed file comes back whole ([RFC 9110 §13.1.5](https://www.rfc-editor.org/rfc/rfc9110.html#section-13.1.5)). Send `Accept-Encoding: identity` so that offsets match the stored bytes. The song is complete only when the bytes written equal the known total, never merely because the connection closed.

| Server's answer | What bloodlink should do |
|---|---|
| 206 starting at N, same total and ETag | Append |
| 206 with a different start, total or ETag | Discard it and restart once |
| 200 | Never append; overwrite from byte 0 |
| 416 | Finished if the total equals N; otherwise restart once |
| Dropped connection, timeout, short body | Resume from N, first at once, then with growing waits |
| 408, 500, 502, 503, 504 | Wait and retry, honouring `Retry-After` |
| 429 | Pause all requests to that host for at least `Retry-After` |
| 401, 403 | Renew a time-limited address once by the normal route, then stop |
| 404, 410 | Stop |

A 403 means the server understood and refused ([RFC 9110 §15.5.4](https://www.rfc-editor.org/rfc/rfc9110.html#section-15.5.4)), so looping on it is pointless. For passing faults, start at 250–500 ms, double each time, cap at 5–8 seconds and add randomness. Google's reliability guidance recommends randomised exponential backoff and no retries of permanent errors ([SRE Book](https://sre.google/sre-book/addressing-cascading-failures/)). Allow about five attempts without progress, and reset the count only after real progress, such as 64 KiB. These numbers are design judgements that need local testing.

Bloodlink already has much of this: doubling waits, a check on each piece's length and one address renewal. Its current fetcher puts the range in the address and expects status 200, which is specific to YouTube. **The new sources need a separate reader** that uses the `Range` header, expects 206 and follows redirects. For Audius, a failed resume should start again from the `/stream` address, because the final signed address probably expires.

Seeking within a finished file needs nothing new. If bloodlink later seeks during a download, it should record which byte ranges have arrived, since file length alone does not show that. Opus jumps should decode at least 80 ms before the target ([RFC 7845 §4.6](https://www.rfc-editor.org/rfc/rfc7845.html#section-4.6)), which bloodlink already does.

## Conclusion

The useful shift is to treat YouTube as one optional display and not as bloodlink's audio supply. Several mature projects with far more YouTube expertise were still changing protocols or shipping releases without a fix in the last week of December, so a small Blood port that chases the same target inherits permanent maintenance. An Audius reader is ordinary, documented HTTP, and the same reader then serves the Archive and Commons.

The decision that remains is about the music, not the code. If independent and openly licensed songs are enough, build the Audius reader next. If the player must cover mainstream songs such as the README's own Arijit Singh example, expect to need the visible YouTube window or a Spotify Premium remote, and accept that another program makes the sound. Searching Audius for twenty songs you actually play would settle that before any code is written.
