# Cause of the 403 after about 1 MiB on YouTube audio (state at 31 December 2026)

Scope: diagnosis only. Instructions for producing tokens or getting around the checks were not collected. Labels: **Measured** = someone published a test; **Maintainer** = stated by a project member; **User** = unverified user report. Google itself has published nothing that was found.

## What do yt-dlp, youtube-source, NewPipe and similar projects report?

### Takeaway
All describe the same pattern: the stream address is valid, the first ~1 MiB or ~60 seconds arrives, then googlevideo answers 403. yt-dlp and NewPipe maintainers attribute it to YouTube requiring a proof-of-origin (PO) token on media (GVS) requests; youtube-source's maintainer says the same, or a missing sign-in.

### Cited Findings
- **Exact match, Android VR.** Measured, 2026-12-25, residential IP: Android VR client versions 1.64.34 and 1.65.10 return direct audio URLs (a SABR URL is also present), "but those URLs return 403 after roughly the first 1 MiB" — [youtube-source #255, hb1dys](https://github.com/lavalink-devs/youtube-source/issues/255#issuecomment-8075593039)
- Maintainer, 2026-12-25: "That would be due to a lack of PoToken/Oauth" — [youtube-source #255, devoxin](https://github.com/lavalink-devs/youtube-source/issues/255#issuecomment-8075819447)
- **Same boundary, iOS client.** Measured, 2026-10-07: bytes 0-1048575 returned in full; 1048576-2097151 returned an empty 403. The VISIONOS client served both ranges at that time. The author says the server-side reason is unknown — [YouTube.js PR #1286](https://github.com/LuanRT/YouTube.js/pull/1286)
- **NewPipe, ~60 seconds.** Users report failure "after 59s" (2026-09-25) — [NewPipe #13824](https://github.com/TeamNewPipe/NewPipe/issues/13824#issuecomment-5827752600). On 2026-10-05 maintainer AudricV retitled the issue "HTTP 403 after some time ... (poToken enforcement on VISIONOS client)"; still open — [NewPipe #13824](https://github.com/TeamNewPipe/NewPipe/issues/13824)
- NewPipe 0.29.4 (2026-12-30) says it is "NOT going to fix the playback issues with YouTube"; a fix is being worked on — [NewPipe v0.29.4](https://github.com/TeamNewPipe/NewPipe/releases/tag/v0.29.4)
- **GVS PO tokens.** yt-dlp's guide defines GVS as Google Video Server requests and says that, for affected clients, format URLs may return 403 without a token, or the account/IP may be blocked — [yt-dlp PO Token Guide](https://github.com/yt-dlp/yt-dlp/wiki/PO-Token-Guide)
- **Source conflict:** that guide still lists `android_vr` as not needing a GVS token. It was last edited 2026-07-12 ([history](https://github.com/yt-dlp/yt-dlp/wiki/PO-Token-Guide/_history)), before the 2026-07-20 code change marking it as required ([commit 69ea200](https://github.com/yt-dlp/yt-dlp/commit/69ea200067c274667984c6495578a957ab7ca606)). Treat the table as outdated for this client.
- **SABR-only formats.** SABR is YouTube's own streaming protocol. Since February 2025 the `web` client has been losing ordinary per-format links, leaving only SABR — [yt-dlp #12482](https://github.com/yt-dlp/yt-dlp/issues/12482)
- youtube-source merged SABR support on 2026-12-28 and shipped it in pre-release 2.0.0-rc.1 the same day, with Android VR sign-in support and "Restore ANDROID_VR playback" — [2.0.0-rc.1](https://github.com/lavalink-devs/youtube-source/releases/tag/2.0.0-rc.1)

### Inferences
- "About 60 seconds" and "about 1 MiB" are probably the same allowance: 1 MiB is about 65 seconds at 128 kbit/s. No maintainer was found stating this.

### Gaps
- No official Google/YouTube statement was found. No maintainer document gives 1 MiB as a designed limit; the figure comes from the two tests above.

## Is the Android VR client affected, since when, and is it enforcement or a client bug?

### Takeaway
Yes. Reports of trouble start in May 2026, maintainers saw selective enforcement in July, and all formats were reported as refused from 17 August. The evidence favours server-side enforcement over a request bug, but this is maintainers' reading of behaviour, not confirmed by Google.

### Cited Findings
Timeline:
- 2026-05-11: first of the linked reports of truncated downloads — [yt-dlp #16696](https://github.com/yt-dlp/yt-dlp/issues/16696). 2026-05-27, maintainer: "ongoing issue with YT's `android_vr` client formats" — [yt-dlp #16796](https://github.com/yt-dlp/yt-dlp/issues/16796#issuecomment-4556272552). These show stalled reads, not explicitly 403, so the link is suggestive.
- 2026-07-15, maintainer: "android_vr is rolling out a pot-like requirement" — [yt-dlp #17226, coletdjnz](https://github.com/yt-dlp/yt-dlp/issues/17226#issuecomment-4977483273)
- 2026-07-20: yt-dlp marks the client's ordinary HTTPS and DASH formats as needing a token, noting "Since 2026.07, intermittent/selective POT enforcement has been observed for non-HLS formats" — [commit 69ea200](https://github.com/yt-dlp/yt-dlp/commit/69ea200067c274667984c6495578a957ab7ca606)
- 2026-08-18, maintainer: "Since 2026.08.17, ALL formats (including live HLS and itag 18) are 403'd with `android_vr` client version 1.65.10"; the client was removed from yt-dlp's defaults — [PR #17461](https://github.com/yt-dlp/yt-dlp/pull/17461)
- 2026-08-18, user: progressed from "being able to download the first few MB" to failing consistently, across multiple clean IPs — [yt-dlp #17456](https://github.com/yt-dlp/yt-dlp/issues/17456#issuecomment-5322809564)
- 2026-11-13: old client version 1.60.19 fails the bot check outright; 1.65.10 passes and gets URLs — [youtube-source #255](https://github.com/lavalink-devs/youtube-source/issues/255). The version bump was tried and reverted on 2026-12-25 with the note "Requires SABR feature to be merged" — [youtube-source commits](https://github.com/lavalink-devs/youtube-source/commits/main)
- 2026-12-31: yt-dlp master still carries the token requirement for `android_vr` — [_base.py](https://github.com/yt-dlp/yt-dlp/blob/master/yt_dlp/extractor/youtube/_base.py) — and leaves it out of the defaults (`tv_samsung`, `visionos`) — [_video.py](https://github.com/yt-dlp/yt-dlp/blob/master/yt_dlp/extractor/youtube/_video.py)

Client bug or not:
- Measured on iOS: changing query ranges to HTTP Range headers, or changing User-Agent/headers, did not repair the URL — [YouTube.js PR #1286](https://github.com/LuanRT/YouTube.js/pull/1286)
- A youtube-source fix sets `rn=0`, but it addresses HTTP **400** errors on livestream URLs, not this 403 — [2.0.0-rc.1](https://github.com/lavalink-devs/youtube-source/releases/tag/2.0.0-rc.1)
- **Alternative explanation (user, 2026-08-18):** YouTube retired ordinary adaptive links for Android VR; newer versions (e.g. 1.83.11) return none, while SABR works without a token — [yt-dlp #17456, Nansess](https://github.com/yt-dlp/yt-dlp/issues/17456#issuecomment-5324425339). yt-dlp's code comment partly agrees: versions above 1.65 "may return SABR streams only" — [commit 69ea200](https://github.com/yt-dlp/yt-dlp/commit/69ea200067c274667984c6495578a957ab7ca606)

Affected clients:
| Client | State in sources | Date |
|---|---|---|
| Android VR | Token required on ordinary formats; all formats reported 403 | Jul-Aug 2026; ~1 MiB cutoff measured 25 Dec |
| iOS | 1 MiB cutoff measured | 7 Oct 2026 |
| visionOS | NewPipe says enforced; YouTube.js test and yt-dlp defaults treat it as usable. Conflicting, perhaps selective | Sep-Dec 2026 |
| web | SABR-only formats | since Feb 2025 |

(Sources: as cited above.)

### Inferences
- Likely (not proven): the server grants a short unverified allowance, then refuses. A clean boundary at exactly 1,048,576 bytes, unaffected by headers or range style, fits a policy better than malformed requests or throttling. Throttling normally slows delivery rather than returning 403.
- "Token enforcement" and "retirement of ordinary links in favour of SABR" are compatible; the sources do not settle which dominates.
- August's "all formats 403" and December's "first 1 MiB works" differ, so behaviour seems to vary by time, version or session.

### Gaps
- No published controlled test was found showing an Android VR URL passing 1 MiB solely because a token was added. The token explanation rests on maintainer judgement.
- No test of `rn`/`rbuf` against this specific 403 was found.

## Would smaller chunks, resuming, or a fresh address be expected to help?

### Takeaway
No, for all three. The program's own result already argues against them, and published evidence agrees.

### Cited Findings
- Smaller chunks: the only published range test found (iOS) failed at the 1 MiB offset whichever range style was used — [YouTube.js PR #1286](https://github.com/LuanRT/YouTube.js/pull/1286). It did not vary chunk size.
- Resuming: yt-dlp's ten automatic retries on an affected download all stopped at the same byte count (2026-05-24; stalled read, not a stated 403) — [yt-dlp #16796](https://github.com/yt-dlp/yt-dlp/issues/16796)
- Different network address: failures were reported across multiple clean IPs — [yt-dlp #17456](https://github.com/yt-dlp/yt-dlp/issues/17456#issuecomment-5322809564) — and from a residential IP — [youtube-source #255](https://github.com/lavalink-devs/youtube-source/issues/255#issuecomment-8075593039)
- Separate fault, do not confuse: sometimes one anonymous visitor id is refused and tracks fail within the first 3 seconds; a new id then works. The maintainer has not established why — [youtube-source #261](https://github.com/lavalink-devs/youtube-source/issues/261)
- Counter-evidence (user): some NewPipe users say restarting the app helps for a while — [NewPipe #13824](https://github.com/TeamNewPipe/NewPipe/issues/13824#issuecomment-5853510985). This is the visionOS client, and enforcement may be selective.

### Inferences
- The diagnosed program asks for 256 KiB ranges, so four succeed and the fifth crosses 1 MiB. Failure there, with fresh stream addresses too, points to a limit on position or total bytes rather than request size or an expired link.
- What maintainers have moved to is SABR, other clients, or account sign-in, not chunk tuning. youtube-source documents sign-in for Android VR but warns it could get the account terminated, and says its poToken setting applies only to WEB and WEBEMBEDDED — [youtube-source README](https://github.com/lavalink-devs/youtube-source/blob/main/README.md)

### Gaps
- No published test isolates chunk size on Android VR; the program's own 256 KiB result is the best evidence.
- Whether SABR on Android VR plays a full track without a token at the end of December 2026 is asserted (user, August) and implied by youtube-source's pre-release, but no measured confirmation was found.
