<p align="center"><img src="veintune/icon/veintune.png" width="96" alt="Veintune icon"></p>

<h1 align="center">Veintune</h1>

<p align="center">A music player and open-source music tools, written in <a href="https://github.com/anomalyco/blood">Blood</a>.</p>

<p align="center"><img src="screenshots/1-home.png" width="820" alt="Home: popular playlists and songs"></p>

| Queue | Stats | Library |
|---|---|---|
| ![Queue and what is playing](screenshots/2-queue.png) | ![Listening stats and most played songs](screenshots/3-stats.png) | ![Liked songs](screenshots/4-library.png) |

## Veintune, the app

- **Home:** songs picked at random from your country's YouTube Music Top 100, and playlists for ten places.
- **Search:** YouTube, Audius, the Internet Archive, Wikimedia Commons, internet radio and your own files.
- **Listen:** queue, shuffle, repeat, volume, likes, stats, and a seek bar that shows how much has arrived.
- **Your music:** choose a folder and it shows titles, artists and covers, and plays every song whole.

Radio does not start playing yet, and Commons is not reliable. Likes, the queue and stats are lost on closing.

## Quick start

You need Windows x64 or Linux x64, Blood 0.0.27 and Clang 16 or newer.

```sh
blood build veintune.main -o veintune/build/veintune.exe
python veintune/icon/stamp.py veintune/build/veintune.exe    # adds the icon
veintune/build/veintune.exe
```

On Linux the same build gives a single executable, and a release ships it as a tar.gz:

```sh
blood build veintune.main -o veintune/build/veintune
veintune/build/veintune
```

It needs `libasound2`, `libfreetype6`, `libharfbuzz0b`, `libfontconfig1`, `libwayland-client0`,
`libxkbcommon0`, `libxcb1`, `libxcb-randr0` and `libdbus-1-3`. Build it with
`clang libasound2-dev libfreetype-dev libharfbuzz-dev libfontconfig-dev libwayland-dev
libxkbcommon-dev libxcb1-dev libxcb-randr0-dev libdbus-1-dev` installed.

## What's inside

| Folder | What it is |
|---|---|
| `veintune/` | The desktop app |
| `bloodlink/`, `bloodlink-cli/` | The player engine and its console version |
| `veinlink/` | A [Lavalink](https://github.com/lavalink-devs/Lavalink) v4 server for Discord bots |
| `dotdl/`, `dotdl-cli/` | A port of [spotDL](https://github.com/spotDL/spotify-downloader): saves songs with tags |
| `bture/` | YouTube search, playlists and sound, ported from [youtube-source](https://github.com/lavalink-devs/youtube-source) |
| `voice/` | Discord voice with end-to-end encryption (DAVE) |
| `music/` | Audius, Internet Archive, Commons, radio and Subsonic servers |
| `opus/`, `sound/`, `speaker/` | Opus codec, audio filters and sound output |
| `play/` | The smallest voice bot |

## Console player

```sh
blood build bloodlink_cli.main -o build/bloodlink.exe

bloodlink play arijit singh song
bloodlink play audius:ambient rain
bloodlink play archive:moonlight sonata
bloodlink play song.flac
bloodlink search arijit singh
```

Space pauses, left and right jump 10 seconds, up and down set the volume, `q` quits.

## Discord server and downloader

```sh
blood build veinlink.main -o build/veinlink.exe
blood build dotdl_cli.main -o build/dotdl.exe
blood build play.main -o build/play.exe
```

**Veinlink** speaks the Lavalink v4 protocol. Copy `application.yml.example` to `application.yml`, set a
password and run `veinlink`. It needs `curl` 8.3+ for Spotify.

**dotdl** needs `yt-dlp`, `ffmpeg`, `curl` 8.3+, and `SPOTIFY_CLIENT_ID` and `SPOTIFY_CLIENT_SECRET`.

```sh
dotdl download https://open.spotify.com/track/...
```

## Status

- Windows is the platform that has been tried with sound and a window. Blood itself is pre-alpha.
- Linux builds and its tests pass in the workflow, and a release carries the Linux x64 binary. It has not been run on a Linux desktop with sound: it would play only Opus, without real covers or a folder dialog.
- macOS builds and its tests pass in the workflow, but it has not been run.
- Discord voice is tested against a stand-in, not a real call, and the encryption is not audited.
- YouTube may refuse part of a song at any time.

[PORTING.md](PORTING.md) lists how the ports differ from the originals.

[The build workflow](.github/workflows/build.yml) builds and tests on Windows, Linux and macOS.

## Tests

```sh
blood test
python veinlink/tests/e2e.py build/veinlink.exe
node veinlink/tests/voice_e2e.mjs build/veinlink.exe
node play/tests/e2e.mjs build/play.exe
```

## License

[MIT](LICENSE). `sound/` is [Apache-2.0](sound/LICENSE) and `opus/` is [BSD](opus/LICENSE).
