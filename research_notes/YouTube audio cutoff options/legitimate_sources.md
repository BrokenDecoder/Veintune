# Legitimate full-song sources for a native Windows CLI player

State: 31 December 2026. "Live test" means an unauthenticated HTTP request made that day from one connection; it shows what the server did then, not a guarantee. Most documentation was read through a page-summarising tool, so check exact wording before quoting it. Not legal advice.

Ranking (author's judgement; evidence below):

| Rank | Option | Key needed | Full songs into own decoder | Main catch |
|---|---|---|---|---|
| 1 | Audius | No (free key raises limits/identity) | Yes, MP3, Range works | Independent artists, not the major-label catalogue |
| 2 | Internet Archive | No | Yes, MP3/Ogg/FLAC by item, Range works | Rights vary by item; messy metadata |
| 3 | Wikimedia Commons | No | Yes, Ogg/Opus/WAV etc., Range works | Mostly classical/PD/short clips; search was briefly busy |
| 4 | Radio Browser (live radio) | No | Live streams, not chosen songs | Endless stream, no Range or seek |
| 5 | Jamendo | Yes, client_id | Yes, MP3/Ogg/FLAC | Non-commercial; client_id must be kept private |
| 6 | YouTube IFrame in visible WebView2 | No for playing a known ID | No, YouTube's player makes the sound | Must be visible; no audio-only |
| 7 | Spotify Connect remote | OAuth client ID + Premium | No, Spotify app makes the sound | Personal tier: 5 added users |
| - | Openverse | No | Finds files on other hosts | 10 anonymous searches/day seen |
| - | ccMixter | No for search | No: files returned 403 | Do not fake Referer |
| - | Free Music Archive | - | No public API found | /api returns 404 |

## What do YouTube's terms and API policies allow, and can a native player use the embed through WebView2?

### Takeaway
The official route is the embedded player, visible on screen, and YouTube documents how a WebView2 app should identify itself. Audio-only, hidden/background playback, downloading and caching are not allowed, so no compliant route feeds YouTube audio to the player's own decoder.

### Cited Findings
- The Terms allow showing videos through the embeddable player; they bar downloading unless expressly authorised, circumventing features that prevent copying or limit use, and automated access apart from narrow exceptions. Effective date shown: 5 January 2022 — [YouTube Terms](https://www.youtube.com/static?template=terms)
- API clients must not separate, isolate or modify the audio or video components (III.I.7), nor promote them separately (III.I.8) — [Developer Policies](https://developers.google.com/youtube/terms/developer-policies)
- No playback from a player the user is not viewing, i.e. hidden/background player (III.I.9) — [Developer Policies](https://developers.google.com/youtube/terms/developer-policies)
- No downloading, caching or storing audiovisual content without prior written approval, and no offline playback (III.E.1) — [Developer Policies](https://developers.google.com/youtube/terms/developer-policies)
- No modifying or blocking the player (III.I.6) or its ads (III.I.5) — [Developer Policies](https://developers.google.com/youtube/terms/developer-policies)
- Player viewport at least 200x200 px; 480x270 recommended for 16:9. Autoplay only once the player is visible with more than half on screen; only one autoplaying player per screen — [Required Minimum Functionality](https://developers.google.com/youtube/terms/required-minimum-functionality)
- Desktop WebViews send an empty Referer by default, so the app must set one, an HTTPS URL whose domain is the app ID. The page names `CoreWebView2HttpRequestHeaders.SetHeader`. Non-store Windows apps use the `Name` attribute from the package identity — [Required Minimum Functionality](https://developers.google.com/youtube/terms/required-minimum-functionality)
- Error 153 = missing Referer/client identification; 101 and 150 = owner disallows embedding — [IFrame API](https://developers.google.com/youtube/iframe_api_reference)
- Controls: `loadVideoById(id, startSeconds)`, `cueVideoById`, `playVideo`, `pauseVideo`, `seekTo(seconds, allowSeekAhead)`, `loadPlaylist`. `listType=search` no longer works — [IFrame API](https://developers.google.com/youtube/iframe_api_reference)
- Data API `search.list` has its own bucket of 100 calls/day; `videos.list` costs 1 unit from a default 10,000/day pool — [Quota costs](https://developers.google.com/youtube/v3/determine_quota_cost)

### Inferences
- WebView2 is workable: a small visible window hosting the embed, driven from the command line. The sound comes from WebView2, not the player's decoder, so the player's own volume/equaliser/stream code does not apply.
- Minimising or hiding that window during playback conflicts with III.I.9.
- Setting the app's own true Referer is the documented identification step, not a bypass.
- An unpackaged exe has no package identity `Name`; which ID it should use is unclear.

### Gaps
- No WebView2 embed was built or tested. No last-updated date was visible on the policy pages.
- The quota page does not say whether a key is needed for search.

## Which services officially offer full-length streams or downloads by API?

### Takeaway
Audius, Internet Archive and Wikimedia Commons all served search results and byte ranges past 1 MiB with no key. Jamendo is good but needs a client_id; ccMixter and Free Music Archive are not usable from a native client today.

### Cited Findings

#### Audius
- Search: `GET https://api.audius.co/v1/tracks/search?query=TEXT&limit=N`. JSON `data[]` has `id`, `title`, `duration` (seconds), `is_streamable`, `is_stream_gated`, `is_downloadable`, `permalink`. Worked with no key — [live test](https://api.audius.co/v1/tracks/search?query=ambient&limit=1)
- Audio: `GET https://api.audius.co/v1/tracks/{id}/stream`. Test returned 302, then 307, then `audio/mpeg`. Range 2000000-2000999 gave 206 with `Content-Range: bytes 2000000-2000999/20345607`; a plain GET delivered all 20,345,607 bytes (a 509 s track) — [live test](https://api.audius.co/v1/tracks/mWB22/stream)
- Free plan: 10 requests/second, 500,000/month. The API key is described as safe in client-side code; the bearer token must not be shipped — [Audius docs](https://docs.audius.org/llms-full.txt)
- A 2025 blog post claiming no rate limits conflicts with the current docs; prefer the docs — [Audius blog](https://blog.audius.co/posts/audius-terms-of-service-update)
- Open Music License (2 July 2025) grants "Music Players" a worldwide, royalty-free right to reproduce, distribute and stream tracks. Commercial users must keep attribution (artist, copyright notice, OML notice, link). Artists may set an alternative licence — [Open Music License](https://openaudiofoundation.org/open-music-license.pdf)

#### Internet Archive
- Search: `GET https://archive.org/advancedsearch.php?q=QUERY&fl[]=identifier&fl[]=title&fl[]=licenseurl&rows=N&page=N&output=json`. `mediatype:audio AND collection:netlabels AND format:(VBR MP3)` matched 67,401 items, no key — [live test](https://archive.org/advancedsearch.php?q=mediatype:audio+AND+collection:netlabels&fl[]=identifier&rows=1&output=json)
- File list: `GET https://archive.org/metadata/{identifier}/files`. Each file has `name`, `format`, `size`, `length`, `title`, `creator`, `source` — [live test](https://archive.org/metadata/ird059/files)
- Audio: `GET https://archive.org/download/{identifier}/{url-encoded name}`. Test gave 302 to a data node, then 206 `audio/mpeg` for bytes past 2,000,000 — [live test](https://archive.org/download/ird059/tcp_d1_01_the_swedish_rhapsody_irdial.mp3)
- Automated clients must send a descriptive User-Agent with name and version, honour 429 and `Retry-After`, limit concurrency and cache. No numeric limits published — [Archive bots page](https://archive.org/developers/bots.html)

#### Wikimedia Commons (added: fits the no-key and Opus preferences)
- Search: `GET https://commons.wikimedia.org/w/api.php?action=query&generator=search&gsrsearch=filetype:audio TEXT&gsrnamespace=6&gsrlimit=N&prop=imageinfo&iiprop=url|size|mime|extmetadata&format=json`. Returns `url`, `size`, `duration`, `mime`, licence — [live test](https://commons.wikimedia.org/w/api.php)
- Results included a 7,242,148-byte Ogg of a full Beethoven movement (436 s). A Range request past 1,500,000 on another file (WAV) gave 206 — [live test](https://commons.wikimedia.org/wiki/File:Ludwig_van_Beethoven_-_Symphonie_5_c-moll_-_1._Allegro_con_brio.ogg)
- The first search returned `cirrussearch-too-busy-error`; a later retry worked — [live test](https://commons.wikimedia.org/w/api.php)
- 200 requests/minute with a compliant User-Agent, 10 if unidentified; 3 or fewer concurrent; honour `Retry-After`. The User-Agent should carry contact details such as a URL — [Wikimedia rate limits](https://www.mediawiki.org/wiki/Wikimedia_APIs/Rate_limits)

#### Radio Browser (internet radio directory)
- Find servers by DNS lookup of `all.api.radio-browser.info` plus reverse lookup; `/json/servers` is the fallback. Send `appname/version` as User-Agent — [Radio Browser docs](https://de1.api.radio-browser.info/)
- Search: `/json/stations/search?name=TEXT&hidebroken=true&limit=N`, with filters `codec`, `bitrateMin`, `tag`, `countrycode`, `order`. Use `url_resolved`, `codec`, `bitrate`, `hls`. Call `/json/url/{stationuuid}` when a station is played, to count the click — [Radio Browser docs](https://de1.api.radio-browser.info/)
- Free for free and non-free software; station data is public domain — [Radio Browser](https://api.radio-browser.info/)
- 81,544 stations, 926 marked broken — [live stats](https://de1.api.radio-browser.info/json/stats)

#### Jamendo
- `GET https://api.jamendo.com/v3.0/tracks/?client_id=ID&format=json&search=TEXT&audioformat=ogg&limit=N` (max 200). Formats: `mp31` (96 kbps, default), `mp32` (VBR), `ogg`, `flac`. Response: `audio` (stream), `audiodownload`, `audiodownload_allowed` (respect it) — [Jamendo tracks](https://developer.jamendo.com/v3.0/tracks)
- Without a client_id the API returns code 5, invalid client — [live test](https://api.jamendo.com/v3.0/tracks/?format=json&limit=1)
- Free for non-commercial use only; no offline/caching apps; credit artist and Jamendo and link back; credentials must stay private — [Jamendo API terms](https://devportal.jamendo.com/api_terms_of_use)
- 35,000 requests/month appears only in secondary sources; the terms give no number — [GitHub issue](https://github.com/creativecommons/cccatalog/issues/345)
- A Jamendo file URL returned by Openverse served Range 1500000-1500999 of 1,753,083 with 206 — [live test](https://prod-1.storage.jamendo.com/?trackid=923463&format=mp32)

#### Openverse
- `GET https://api.openverse.org/v1/audio/?q=TEXT&source=jamendo&page_size=N` returns `url`, `duration` (ms), `license`, ready-made `attribution`. Works with no key — [live test](https://api.openverse.org/v1/audio/?q=piano&source=jamendo&page_size=1)
- Anonymous response headers: 100/min burst, 1,000/day sustained, and **10/day for search** — [live test headers](https://api.openverse.org/v1/audio/?q=piano&source=jamendo&page_size=1)
- Audio sources: Wikimedia (4,044,727), Jamendo (644,711), Freesound (591,899) — [live stats](https://api.openverse.org/v1/audio/stats/)
- Freesound results can point to preview files (a `/previews/` URL was returned) — [live test](https://api.openverse.org/v1/audio/?q=piano&page_size=1)

#### ccMixter
- Search works without a key: `http://ccmixter.org/api/query?f=json&tags=TAG&limit=N`, returning licence, file list and `download_url` — [live test](http://ccmixter.org/api/query?f=json&tags=chill&limit=1); [Query API](https://ccmixter.org/query-api)
- The `download_url` returned 403 twice, including with a descriptive User-Agent — [live test](https://ccmixter.org/content/JeffSpeed68/JeffSpeed68_-_2alk.mp3)
- A third party attributes this to hotlink protection that requires a ccmixter.org Referer — [Firecrawl page](https://www.firecrawl.dev/alexandria/ccmixter-org)

#### Free Music Archive
- `https://freemusicarchive.org/api` returned 404 — [live test](https://freemusicarchive.org/api)
- The FAQ mentions no public API; listening needs no account; most tracks are Creative Commons — [FMA FAQ](https://freemusicarchive.org/faq)

### Inferences
- One HTTP reader covers Audius, Archive and Commons: follow redirects, use `Range: bytes=N-`, resume from the last received byte. For Audius, on failure re-request the `/stream` URL, because the final URL is signed and probably expires.
- Start with Audius for song search; add Archive for depth. Skip Audius tracks where `is_stream_gated` is true or `is_streamable` is false.
- Archive items are uploaded by many parties: show `licenseurl` when present, and do not assume an item is freely licensed when it is missing.
- An open-source binary cannot keep a Jamendo client_id secret; let each user supply their own.
- Radio needs a reader with no known length; stations with `hls=1` need a playlist parser, so filter to `hls=0` first.
- Faking a Referer for ccMixter would bypass an access control, so it is excluded.

### Gaps
- Internet Archive's terms page would not load as text, so its terms are unverified.
- Audius API Terms (separate from the music licence) returned 404 and were not read.
- Range was tested on one file per service. Ogg Opus on Commons, Jamendo's own `audio` URLs and any radio stream were not tested.
- Whether Openverse applies the 10/day search limit to every anonymous client is not documented on the page read; it comes from response headers.

## What do the Spotify Web Playback SDK and Connect allow, and which account do they need?

### Takeaway
Both need Spotify Premium and neither gives audio data to the app. For a CLI, the practical form is a Connect remote that controls the user's running Spotify app.

### Cited Findings
- The Web Playback SDK is a JavaScript library creating a Connect device in Chrome, Firefox, Safari or Edge. It needs Premium (mobile-only plans excluded), and commercial use needs written approval — [Web Playback SDK](https://developer.spotify.com/documentation/web-playback-sdk)
- Remote control: `PUT https://api.spotify.com/v1/me/player/play?device_id=ID` with body `uris` or `context_uri`, `offset`, `position_ms`; scope `user-modify-playback-state`; success is 204; Premium only — [Start playback](https://developer.spotify.com/documentation/web-api/reference/start-a-users-playback)
- New apps start on the Personal tier: the owner needs Premium and may add up to five other users. Business access needs a registered, verified business — [Access tiers](https://developer.spotify.com/documentation/web-api/concepts/access-tiers)
- Quotas are shared across a developer's apps; exact limits are unpublished; 429 carries `Retry-After` — [Quotas](https://developer.spotify.com/documentation/web-api/concepts/quota-modes)
- Policy (page says effective 7 January 2027): music streaming only for Premium subscribers, streaming apps generally non-commercial, no mixing or overlapping with other audio — [Developer Policy](https://developer.spotify.com/policy)
- Embedded Chromium shells are reported to fail on DRM licensing, and Spotify staff reportedly said the SDK is not designed for Electron (read from search summary only) — [Spotify community](https://community.spotify.com/t5/Spotify-for-Developers/Issue-using-Widevine-DRM-development-license-in-an-Electron-app/m-p/6068831/highlight/true)

### Inferences
- Because of the five-user cap, a public project cannot ship one shared client ID; each user would register their own app and have Premium.
- Prefer Connect remote over the SDK for a native CLI: no web view and no DRM question.

### Gaps
- No source confirmed or ruled out the SDK in WebView2.
- The policy in force before 7 January 2027 was not compared.
