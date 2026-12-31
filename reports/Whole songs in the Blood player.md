# Whole songs in the Blood player

Researched 31 December 2026. It follows on from "YouTube audio cutoff options".

## Short answer

The Blood player can already play whole songs: any file on this PC. What is missing is the part of Bloodfy that
adds files. For songs that exist only on YouTube, YouTube's own visible player is the one route found that YouTube
permits, and there YouTube makes the sound, not Blood.

**Recommended:** add your own music folder to Bloodfy, then port the MP3 and FLAC decoders so that Blood does all
of the decoding. Add the YouTube box only if you still need it.

## What is new about YouTube

- **It is not only us.** Kodi's YouTube add-on hit the same wall in August: later parts of the sound were refused
  with 403 on the same `ANDROID_VR` client ([issue 1481](https://github.com/anxdpanic/plugin.video.youtube/issues/1481)).
- **Some programs do get through today.** One project reports that downloads fail with yt-dlp's July release and
  work with the one of 12 December ([tubekeep 56](https://github.com/iheidari/tubekeep/pull/56)). yt-dlp no longer
  uses `ANDROID_VR` by default; it presents itself as other YouTube apps, chosen because they are not asked for
  proof at the moment ([source](https://github.com/yt-dlp/yt-dlp/blob/master/yt_dlp/extractor/youtube/_video.py)).
  This corrects the earlier impression that nobody gets whole songs. It was read, not tested here.
- **It does not last.** yt-dlp changed its YouTube clients in the releases of 23 November, 6 December and
  12 December ([releases](https://github.com/yt-dlp/yt-dlp/releases)).
- **youtube-source** added YouTube's newer streaming protocol in a pre-release on 28 December
  ([2.0.0-rc.1](https://github.com/lavalink-devs/youtube-source/releases/tag/2.0.0-rc.1)).

bloodlink does not follow the app-switching route. Its purpose is to avoid the check that tells YouTube's own apps
from other programs. The present `ANDROID_VR` client already presents itself as such an app; this would go further,
now that YouTube has closed that door.

## The ways to whole songs

| Way | Whole songs | Who makes the sound | Needs | Main catch |
|---|---|---|---|---|
| **Files on this PC** | Yes | Blood player | Nothing | You need the files |
| **Your own music server** (Navidrome and others) | Yes | Blood player | A server you run | Setting it up |
| **YouTube's visible player** | Yes, where the owner allows it | YouTube | WebView2, installed here | A box must stay visible |
| **Spotify** | Yes | Spotify | Premium | Few users per app |
| **Apple Music** | Yes | Apple's web player | Subscription and a paid developer account | Protected sound |

- **Music server.** The [OpenSubsonic stream call](https://opensubsonic.netlify.app/docs/endpoints/stream) sends
  ordinary files over HTTP, which Blood can already fetch.
- **YouTube's player** must be at least 200 by 200 points, and automatic play may start only while more than half of
  it is visible. The program must identify itself
  ([rules](https://developers.google.com/youtube/terms/required-minimum-functionality)).
- **Spotify and Apple** protect their sound, so it cannot pass through a player of our own. The Spotify limit comes
  from [one developer's notes](https://github.com/Bramvdw94/hitster-web-app/issues/3), the Apple one from
  [another's](https://github.com/taewanu/sounds-abroad/issues/485). TIDAL and Deezer: nothing reliable was found.

## What Blood has, and what is missing

| Part | Now |
|---|---|
| Play, pause, skip anywhere, volume | Done in Blood |
| Opus decoding | Written in Blood; the PC player still uses Windows' decoder |
| Playing a file by its path | Done (`Place.File` in `bloodlink.engine`) |
| Choosing a folder and listing its songs in Bloodfy | Missing |
| Titles, artists and covers read from files | Missing |
| MP3, FLAC and AAC decoding | Done by Windows |

## Plan

1. **Your music folder in Bloodfy.** Choose a folder, read titles and covers, search and play it.
2. **MP3 and FLAC in Blood,** ported from [minimp3](https://github.com/lieff/minimp3) and
   [dr_flac](https://github.com/mackron/dr_libs), whose licences allow it, and compared with Windows' decoder. The PC
   player then also switches to Blood's own Opus decoder.
3. **Optional: YouTube's visible player** for songs you have no file of.
