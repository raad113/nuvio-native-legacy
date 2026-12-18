# Stage 2b: dialogue placement and muting from subtitles (Nuvio Clean Legacy)

Approved by the owner on 18 December 2026 (option B: keep the sound as it is; no in-app Dolby
decoding). Copies Nuvio Clean on Reshaped (`raad113/nuviotv-clean`).

## Why

- Imported scenes (VideoSkip data) have no fingerprint. Stage 2a can only move them by a shared
  correction or by borrowing; on The Terminator the early scenes (4:28-7:42) sit 13 minutes from
  the nearest lined-up scene. The skip data names words spoken near each scene ("anchors", e.g.
  `{"t":238630,"text":"What the h*ll?"}`; 23 for The Terminator). Found in an English subtitle,
  they give the scene's time precisely.
- Word mutes today come only from the skip data. Nuvio Clean also mutes swear words found in the
  subtitles.

## Goals

1. **English subtitle in the background.** For each title (film or episode) the app gets one
   English subtitle, never shown:
   - first choice: an English subtitle from the player's own subtitle list (the add-on subtitles
     it already loads), the one whose name best matches the stream's release;
   - else OpenSubtitles' Stremio add-on, `https://opensubtitles-v3.strem.io/subtitles/<type>/<id>.json`
     (`<id>` = `tt…` or `tt…:<season>:<episode>`), first entry with `lang` eng/en/english;
     with the stream's file name/size when the player has them (the `legextras` extras), else
     the plain address.
   - Downloaded once per title on a worker thread (15 s limit, 3 MB max), gzip handled, text
     decoded as UTF-8 else Windows-1252; parsed with the app's own subtitle parser
     (`legenda_extrair`). Nothing is shown and the viewer's subtitle choice is untouched.
2. **Placing it on this copy.** The English subtitle's times are mapped to this copy:
   - when the English subtitle is the one shown: its times as shown (`legsync_posicao` + delay,
     like stage 2a's shown-subtitle fingerprint);
   - otherwise with `clean_transf_em(local, english, t)` (local = stage 2a's fingerprint of this
     copy). No local fingerprint = the English subtitle can't be placed: nothing from it is used.
3. **Dialogue placement (port of `CleanStreamAnchors.kt`).** `GET /api/skips` already returns
   `anchors` (`[{t, text}]`, `*` = masked letter). Matching anchors to English subtitle lines
   gives a transform from the skip data's time to the English subtitle's time (whole-film fit
   first, then 15/40-minute windows, same constants as Kotlin). An item without a fingerprint is
   then placed **by dialogue first**: skip-data time -> English subtitle time -> this copy.
   New placement order for items without a fingerprint: dialogue, shared correction, frame rate,
   learned shift (nothing lined up), borrowing. Dialogue-placed items lend like fingerprint and
   correction ones. Relato: "by dialogue".
4. **Word mutes from subtitles (port of `SubtitleProfanity.kt`).** English stems and the Arabic
   word list exactly as Kotlin (including the Arabic renderings of English swearing). Matching
   ignores formatting tags, Arabic diacritics and case; word boundaries understand Arabic letters
   (no regex engine: a small UTF-8 tokenizer, tested). One mute per swear word: its place in the
   line's text gives its time in the line, padded 400 ms each side, at least 700 ms, never outside
   the line; lines of 2 s or less are muted whole. Sources:
   - the subtitle being shown (any language), on this copy's timing as shown;
   - the background English subtitle, placed as in goal 2.
   These mutes are kept beside the skip data's word mutes (see "Separate list" below).
5. **Setting** "Silenciar palavrões das legendas" (Mute words from subtitles), whole TV, on by
   default, append-only, English and Arabic texts. Off = only the skip data's word mutes.
6. **Log lines** (`[nuvioclean]`): which English subtitle was used (source and line count, never
   its address), how many anchors matched, how many mutes came from each subtitle. Kept in sent
   logs (key lines).

## Settled after the review

- **Every film (the owner, 18/12/2026):** muting from subtitles runs on any title, also when the
  skip server has nothing for it (404) and on builds without a server address. Then this copy's
  timing is still read (stage 2a's `legref` read of a built-in track, paused while the video needs
  the connection, or the shown subtitle) whenever the English subtitle isn't the one shown. The
  `cleanstream_quer_local()` gate widens to "skip data needs it, or subtitle muting is on".
- **Separate list (builder's call):** subtitle mutes are kept in their own list, on this copy's
  times, checked beside `clean_mudo_ativo`, padded **250 ms** each side (Kotlin
  `SUBTITLE_MUTE_PAD_MS`), never scaled by `clean_escala`, and never pushing skip scenes out of the
  400-item list. The skip data keeps its own 1 s margin.
- **Whole-film fallback (builder's call, as Kotlin):** when the English subtitle can't be lined up
  around a word (`clean_transf_em` unclear), one shift for the whole film is used
  (port of `CleanStreamAligner.wholeFilmTransform`: a quarter of all lines must agree, at least 60).

## Non-goals
- Muting from subtitles built into the video file (later, if wanted).
- The viewer's own extra words (stage 3, per profile).
- Showing the English subtitle; changing the viewer's subtitle.

## Anti-goals
- No extra load on playback: downloads and matching on worker threads; the player thread only
  reads ready lists.
- No subtitle address or file name in logs or reports.
- A wrong placement is worse than none: anchors that don't agree clearly move nothing.

## Approaches considered
- **Copy Nuvio Clean (chosen):** proven on the owner's TVs.
- Speech recognition / audio sync: needs decoded audio; the owner keeps Dolby passthrough.

## Left to the builder
- Where the C code lives (suggested: `src/cleanancoras.c` for the anchors, `src/cleanpalavras.c`
  for the word finder, the background subtitle in `src/cleanstream.c` or a new
  `src/cleaningles.c`), and how the player's add-on subtitle list is read.
