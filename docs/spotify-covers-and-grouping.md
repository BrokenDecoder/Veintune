# Spotify covers and grouping for the player

Researched 31 December 2026, from Spotify's own pages (links at the end). Nothing here is built yet.

## In short

1. **Covers are easy.** Every track Spotify describes already names its album's cover in three sizes. No extra
   request is needed per song.
2. **Grouping is easy too.** Each track carries its album, disc, number and artists. Playlists come from their own
   requests.
3. **The rules are the hard part.** Spotify forbids products that mix its content with streams or other content
   from another service. Spotify covers on songs that play from YouTube go against that.
4. **Recommendation:** build one cover-and-group part with two separate sources: *Spotify* (Spotify's data, played by
   Spotify) and *your own files* (covers inside the files, or from the free Cover Art Archive). Never mix them in one list.

## Getting a cover

| Way | Needs | Gives |
|---|---|---|
| `album.images` in any full track or album | A Spotify app's keys | Album cover, usually 640, 300 and 64 pixels wide |
| `images` in a playlist | The same; a login for private ones | Up to three; **the address expires in less than a day** |
| `open.spotify.com/oembed?url=...` | Nothing | One 300 pixel picture and the title, one song at a time |

I fetched one cover in all three sizes: 640 px was 41 KB, 300 px 15 KB, 64 px 2 KB, all JPEG. The oEmbed address
answered without keys.

- Choose by the `width` in the answer: the smallest picture at least as wide as the space on screen, in real pixels.
  Lists need 64, tiles 300, the playing view 640. Widths can be missing, and the list can be empty: show a plain
  placeholder.
- Don't build picture addresses yourself. Their pattern is not documented.
- One album's songs share a cover, so fetch each address once. Load only what is on screen, a few at a time.
- Keep pictures in a small temporary cache. The terms allow only temporary caching of covers and names, and
  no lasting copies or databases.

## Grouping

I take this to mean organising songs. Useful fields, all in Spotify's answers:

| Group | Key | Order inside |
|---|---|---|
| Album | `album.id` (not the name: many albums share names) | `disc_number`, then `track_number` |
| Artist | the album's artists, so guests don't split an album | `release_date`; albums, singles and compilations apart by `album_type` |
| Playlist | playlist id | as the playlist has it, not sorted |
| Liked songs | the user's saved tracks | `added_at`, newest first |
| Same recording on several albums | `external_ids.isrc` | show once, keep the others behind it |

Watch for: compilations (use the album's artists), songs without an album id (local files in playlists), the same song twice in a
playlist (key by position), and release dates that hold only a year.

**Groups the user makes** are best saved as real Spotify playlists: the terms don't allow a lasting library of Spotify's data on
the PC, and the playlist then shows up on the user's phone too.

### Requests

| For | Request | Most per request |
|---|---|---|
| Search | `GET /search` | 10 of each type |
| Several tracks | `GET /tracks?ids=` | 100 |
| Several albums | `GET /albums?ids=` | 20 |
| An album's songs | `GET /albums/{id}/tracks` | 50 |
| My playlists | `GET /me/playlists` | 50 |
| A playlist's songs | `GET /playlists/{id}/items` | 100 |
| Liked songs | `GET /me/tracks` | 50 |

Spotify removed the "several" requests in February 2026 and brought them back in December. For the quota, each
item in them counts as one, so they save time, not quota. An album's own track list has no covers: take the cover from the album.

Error 429 has two meanings. With `"reason": "QUOTA_EXCEEDED"`, stop until `Retry-After` has passed. Without it, wait
`Retry-After` seconds and try a few times more.

## Rules that shape the player

- **No mixing with other services**, as above. The bloodlink player's YouTube part must stay apart from Spotify's data.
- **No playback of Spotify content without its cover, names and Spotify's logo or icon.**
- **Covers stay whole:** no cropping, blur, animation, text, buttons or logo on top. Corners rounded by 4 pixels, or 8 on large
  screens. Taking a background colour from the cover is allowed.
- **Names stay as given.** They may be shortened if the user can still see them whole.
- **Every cover and name links back** to that song, album or playlist on Spotify.
- **Like** is a + that saves to Spotify, not to the player.
- Rows of Spotify content hold at most 20 items, end with a link to Spotify, and hold nothing from similar services.
- No overlapping or mixing of songs, so **no crossfade**.
- **Personal apps:** you need Premium, only you and five people you add can use it, and it must be
  non-commercial. More needs a registered business and Spotify's approval. In an open-source player, each user would bring their own keys.

Spotify's current policy text says it takes effect on 7 January 2027. Whether showing Spotify covers for your *own* files is
allowed is not spelled out, so I would avoid it. This is my reading of the rules, not legal advice.

## Covers without Spotify

- **Inside the file.** MP3, M4A, FLAC and Ogg files often carry one; else `cover.jpg` or `folder.jpg` beside it. Free, offline,
  and yours to store.
- **[Cover Art Archive](https://musicbrainz.org/doc/Cover_Art_Archive/API).** No keys; front covers at 250, 500 and 1200 pixels. It needs a
  MusicBrainz id, whose lookup is limited to about one request a second. The pictures still belong to their owners.

## How I would build it

1. **`covers`**: takes the list of pictures and a size, picks one, fetches it once, keeps a small cache in memory. The sources
   are Spotify and files.
2. **`library`**: turns songs into groups by the keys above. Pure functions, so easy to test without an account.
   `spotdl/src/spotify.blood` already reads the album id, artists, disc, number, date, ISRC and largest cover; it needs all
   sizes and the album artists' ids.
3. **Your own files first**, since that needs no keys and no permission, then Spotify with login.
4. **Spotify playback** through one of Spotify's own players, not YouTube.

**Not tested:** any request that needs keys. No Spotify account was used; only the pictures and oEmbed were really fetched.

## Sources

- [Get Track](https://developer.spotify.com/personal/documentation/web-api/reference/get-track),
  [Get Album](https://developer.spotify.com/personal/documentation/web-api/reference/get-an-album),
  [Get Playlist](https://developer.spotify.com/personal/documentation/web-api/reference/get-playlist),
  [Search](https://developer.spotify.com/personal/documentation/web-api/reference/search),
  [oEmbed](https://developer.spotify.com/documentation/embeds/reference/oembed)
- [Changes of February](https://developer.spotify.com/personal/documentation/web-api/references/changes/february-2026) and
  [December 2026](https://developer.spotify.com/personal/documentation/web-api/references/changes/december-2026)
- [Personal and Business apps](https://developer.spotify.com/personal/documentation/web-api/concepts/access-tiers),
  [quotas and limits](https://developer.spotify.com/personal/documentation/web-api/concepts/rate-limits-personal)
- [Design rules](https://developer.spotify.com/personal/documentation/design),
  [Developer policy](https://developer.spotify.com/policy), [Developer terms](https://developer.spotify.com/terms)
- [MusicBrainz limits](https://musicbrainz.org/doc/MusicBrainz_API/Rate_Limiting)
