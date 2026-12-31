# bloodlink

Open-source music tools rewritten in [Blood](https://github.com/anomalyco/blood):

- **`spotdl/`**: a port of [spotDL](https://github.com/spotDL/spotify-downloader). It finds Spotify songs on
  YouTube and saves them with tags.
- **`lavalink/`**: a port of the [Lavalink](https://github.com/lavalink-devs/Lavalink) v4 server. It finds
  tracks and plays them in Discord voice channels.
- **`youtube/`**: a port of the part of [youtube-source](https://github.com/lavalink-devs/youtube-source) that
  searches YouTube, reads videos and playlists, and fetches sound, without yt-dlp or JavaScript.
- **`bloodlink/`**: a small player that finds a song and plays it on a Windows PC's speakers.

> **YouTube cuts songs off.** Since at least December 2026 it sends this program only the first MiB of a
> song, about a minute, and refuses the rest. The cut is reported, not worked around. Files play whole, and so
> do songs from Audius and the Internet Archive.

and the parts they share with other Blood programs:

- **`voice/`**: a library that plays Opus audio in Discord voice channels, with Discord's end-to-end
  encryption (DAVE) written in Blood. It uses neither `libdave` nor `libopus`.
- **`speaker/`**: plays Opus and other sound files on Windows, with the decoders that Windows brings.
- **`music/`**: finds and fetches songs on Audius and freely licensed recordings in the Internet Archive.
- **`sound/`**: volume, equalizer and eight more of Lavalink's filters. Lavalink uses it.
- **`opus/`**: an Opus decoder and encoder, a port of parts of [libopus](https://opus-codec.org)
- **`play/`**: the smallest program that uses it; plays one track in one channel.

**Status:** tested against a stand-in for Discord's voice server, **not yet in a real call**, and the
encryption has not been audited.

[PORTING.md](PORTING.md) lists what matches the originals, what differs and what is missing.
Blood is pre-alpha, and only Windows x64 has been tried.

## Build

You need Blood 0.0.27 and Clang 16 or newer on `PATH`. In this folder:

```sh
blood test
blood build bloodlink_cli.main -o build/bloodlink.exe
blood build bloodfy.main -o "bloodfy front/build/bloodfy.exe"
blood build lavalink.main -o build/lavalink.exe
blood build play.main -o build/play.exe
blood build spotdl_cli.main -o build/spotdl.exe
```

## On your own speakers

```sh
bloodlink play arijit singh song
bloodlink play audius:ambient rain              # whole songs from independent artists
bloodlink play archive:moonlight sonata         # recordings with a free licence
bloodlink play song.flac         # or Ogg/WebM with Opus, MP3, AAC (.m4a), ALAC, WAV
bloodlink search arijit singh
```

Space pauses, left and right jump 10 seconds, up and down set the volume, q quits.
`BLOODLINK_YTDLP` names a yt-dlp to use in place of the built-in YouTube part.

A damaged piece of a song is skipped, a sound device that disappears or freezes is opened again where the
song was, and a download that breaks off is tried again for about half a minute.

## The player inside another program

`bloodlink.engine` is the player without a face, for a front end such as Bloodfy. It runs on a thread of its
own, takes orders and sends news; it opens no window and prints nothing.

```blood
let orders = std.sync.Channel.unbounded<bloodlink.engine.Order>()
let news = std.sync.Channel.unbounded<bloodlink.engine.News>()
fork { bloodlink.engine.run(orders, news, [this_program, "youtube"], std.sys.temp_dir()) }
orders.send(.Find { ask: 1, place: .Audius, words: "ambient rain", count: 20 })   // news: .Found { ask, songs }
orders.send(.Play { serial: 1, song, start_ms: 0 })                               // then .Pause, .Seek, .Volume, .Stop
while news.try_recv() is .Ok(n) { .. }                                            // .State, .Finished, .Failed, ...
```

Places are `.YouTube`, `.Audius`, `.Archive` and `.File`. What plays next is up to the front end. The program's
`main` has to hand the arguments after the word `youtube` to `bloodlink.youtube_tool`, because YouTube's sound is
fetched by a second copy of it. `bloodlink-cli/src/headless.blood` is a complete small program.

YouTube refuses everything after about the first minute of a song, also when a later part is asked for first.
A `.Seek` beyond what a source sent therefore leaves the song playing and is answered with `.Short`, which says
how far it can go. One to a part that is still on its way is carried out when it arrives.

## Bloodfy

`bloodfy front/` is the window on top of that player. It searches YouTube, Audius and the Internet Archive, plays,
pauses, skips and sets the volume. A lighter stretch of the seek bar is what has arrived of the song. It shows the songs' real covers, drawn ones until those are here. Its twelve
opening songs are looked up on YouTube when they are first played. Likes and the queue are gone when it closes.

**Your own music.** Library, *Your files*, *Choose a folder*: Bloodfy reads the songs in that folder and the folders in
it, up to 10,000, and plays them whole. It shows titles, artists, lengths and covers from the files, or `cover.jpg`,
`folder.jpg` and the like beside them. *This computer* in the search finds them. The folder's path is kept in
`.bloodfy/music-folder.txt` in your user folder; your music files are only read.

## spotDL

Needs `yt-dlp`, `ffmpeg` and `curl` 8.3+ on `PATH`, and a Spotify app's credentials in
`SPOTIFY_CLIENT_ID` and `SPOTIFY_CLIENT_SECRET`.

```sh
spotdl download https://open.spotify.com/track/...
spotdl --help
```

## Lavalink

Needs `curl` 8.3+ for Spotify, and nothing else. `ytDlp` in the file switches from the built-in YouTube
part to yt-dlp. Copy
`application.yml.example` to `application.yml`, set a password, and run `lavalink` there, or pass the
file's path. `SERVER_PORT`, `SERVER_ADDRESS` and `LAVALINK_SERVER_PASSWORD` override the file.

| Identifier | Finds |
|---|---|
| `ytsearch:words`, a YouTube address or video id | YouTube |
| `spsearch:words`, `https://open.spotify.com/...` | Spotify's catalog, with the credentials set as for spotDL |
| a file path, with `sources.local: true` | an Ogg or WebM file with Opus in it |

Spotify only describes songs. To play one, the server looks for the same recording on YouTube: first by
its ISRC and length, then by spotDL's scoring of names, artists and length.

With the volume at 100 and no filter on, YouTube's Opus packets go into Discord's packets as they are.
Otherwise the sound is decoded, changed and encoded again at about 128 kbit/s. Every Lavalink filter but
`timescale` (speed and pitch) is heard; `timescale` is accepted and shown but does nothing.

## The voice library

```blood
let jobs = std.sync.Channel.unbounded<voice.call.Job>()
let news = std.sync.Channel.unbounded<voice.call.Message>()
let orders = voice.call.hire(jobs, 1)              // one call, number 1
fork { voice.call.work(jobs, news, false) }        // its thread
orders.send(.Join { place })                       // what Discord told the bot
orders.send(.Play { track })                       // then .Pause, .Seek, .Tone (volume, filters), .Stop, .Leave
```

`play/src/main.blood` is a complete program. `voice.youtube` builds the yt-dlp commands.

## Before you publish something with Spotify

Spotify's [developer policy](https://developer.spotify.com/policy) forbids, among other things, combining
its content with streams from another service and playing one source to several listeners. A bot that takes
songs from Spotify's API and plays them from YouTube goes against it. Decide for yourself whether to turn
that part on: without `SPOTIFY_CLIENT_ID` it is off.

## Checks

```sh
python bloodlink/tests/e2e.py build/bloodlink.exe      # plays tones in each format; you hear them
python lavalink/tests/e2e.py build/lavalink.exe        # the protocol, over real sockets
node lavalink/tests/voice_e2e.mjs build/lavalink.exe   # playback to a stand-in for Discord
node play/tests/e2e.mjs build/play.exe                 # the voice library by itself
sh tools/sound/run.sh                                  # the filters next to Java
sh tools/opus/run.sh                                   # the Opus codec next to the one in Edge
sh tools/parity/run.sh                                 # spotDL next to upstream's own Python
```

The last one needs upstream's source in `upstream/spotify-downloader`. `tools/mls/run.sh DIR` checks the
encryption's group protocol against the MLS working group's test files, which you download yourself.

## License

MIT, see [LICENSE](LICENSE), but for `sound/`, which is ported from lavaplayer and lavadsp and stays under
their [Apache License 2.0](sound/LICENSE), and `opus/`, which is ported from libopus and stays under its
[BSD license](opus/LICENSE). Not affiliated with the Lavalink, youtube-source or spotDL projects, Spotify, YouTube or Discord.
Download only what you have the right to.
