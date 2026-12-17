# Stage 2a: lining scenes up with the viewer's copy (Nuvio Clean Legacy)

## Why

Stage 1 skips scenes at the times the skip server gives, with only a frame-rate
correction. Different copies of a film (Director's Cut, streaming, Blu-ray, PAL)
put the same scene at different times. On Troy the owner got the skip, at the
wrong time: the one confirmed scene was marked on the 3 h 16 min Director's Cut
(its fingerprint says so) and the other five scenes have no fingerprint at all.

Nuvio Clean on Reshaped solves this by comparing subtitle line times
(`PlayerRuntimeControllerCleanStreamAlign.kt`, `CleanStreamAligner.kt` in
`raad113/nuviotv-clean`). Stage 2a brings the same lining up to the legacy app.

## Goals

1. Scenes with a fingerprint (`refId`) are placed on this copy by matching the
   line times around each scene (port of `CleanStreamAligner.transformAt`, same
   constants: windows 90 s / 4 min / 8 min, at least 15 lines, 400 ms tolerance,
   200 ms bins, shifts up to 20 min, the five frame-rate scales, at least 50 %
   and 10 matches, lead of 1.5 over the runner-up; `frameRateTransform` as the
   fallback; the same copy = no change).
2. This copy's line times (the "local fingerprint") come from the subtitle track
   built into the video file, read in the background with the legacy app's own
   reader (`legref`: HTTP Range, its own thread, MKV and MP4 text tracks). This
   happens whether or not subtitles are on (the owner chose option B). If the file
   has no readable built-in text track, the subtitle being shown is used once
   AutoSync has synced it (its document's times as drawn, plus the viewer's
   subtitle delay). Neither = no local fingerprint; frame rate only.
3. **Borrowing (the owner's choices, 17 December 2026).** An item without a
   fingerprint that nothing else placed takes the shift of lined-up items (scenes
   or word mutes lined up **by fingerprint or by a shared correction**; frame-rate
   placements and borrowed ones never lend). **One** lined-up item is enough
   (Nuvio Clean needed 3).
   - Between two lined-up items (one before it, one after it), at any distance:
     the shift is interpolated by time.
   - Otherwise (only on one side): only when the nearest lined-up item is within
     **10 minutes** (by the item's start times on the marked copy); then its shift.
   - Farther than that with nothing on the other side: the item keeps stage 1's
     placement (server time plus frame rate).
   Troy (fingerprinted scene at 7:35; others at 8:28, 12:09, 12:31, 15:03, 15:38):
   all five borrow. Tests cover: both sides far apart (interpolated), one side at
   9:59 (borrows), one side at 10:01 (does not), frame-rate-only neighbours (no
   borrowing).
4. Shared timing corrections (`corrections` in the skip answer, each with an
   `offsetMs` and the `refId` of the copy it was made on) place scenes without a
   fingerprint as in Nuvio Clean's `corrected()`: the first correction whose copy
   lines up with this one (or is the same copy) wins. Order for a scene without a
   fingerprint: shared correction, then frame rate, then borrowing. (Dialogue
   anchors are stage 2b.)
5. The shift learned for this copy (median shift of the scenes without a
   fingerprint, when at least one scene was lined up) is saved on the TV per title
   and file (name and size, never the link), and used at the next playback
   until lining up finishes. Up to 300 entries, newest kept.
6. When lining up moves any scene by 1 s or more, a short note: "Skip times lined
   up with this version of the film" (English and Arabic in the language files).
7. Each lining-up writes a few log lines (this copy's source and line count, each
   scene's old and new time and how it was placed), the base for stage 5's sync
   report. No server address, link or key in them.

## Settled after the review (builder's calls, marked as such)

- **Word mutes** (`channel: "audio"`) are lined up exactly like scenes (fingerprint,
  correction, frame rate, borrowing), can lend their shift, and count in the
  learned-shift median and the 1 s note. (Call: Nuvio Clean treats them the same.)
- **Learned shift**: used only for items without a fingerprint, as a plain offset
  instead of the frame-rate factor, from the start of playback. When this
  playback's lining up places at least one item, its result replaces the learned
  shift (and is saved); when it places nothing (no readable track, network
  failure, fingerprint not fetched), the learned shift stays in force and is not
  overwritten. Items with a fingerprint never use it. (Call: a failed run must not
  wipe out a shift that was right last time.)

## Non-goals

- Dialogue anchors and the English subtitle fetched in the background (stage 2b).
- Muting from subtitles (stage 2b).
- A manual timing adjustment and sending timing fixes to the server (stage 5).
- Shared AI scenes and anything AI.
- LG and Samsung: `legref_disponivel()` is off on the Samsung `.tpk`/web builds;
  there the shown synced subtitle is the only source. Only Android is tested
  (Google TV Streamer).

## Anti-goals

- Reading the built-in subtitles must not make the film stutter: it pauses
  while the video's buffer ahead is under 8 s or during seeks, like `legsync`
  (`LS_FOLGA_MIN`), at most 8 Ranges a second and 12 MB.
- Never read the whole file, never send the link anywhere, never log it.
- A wrong lining-up is worse than none: when the match is not clear the scene
  stays where stage 1 put it (server time plus frame rate).
- Skips keep working while lining up runs; nothing waits for it.

## Approaches considered

- **A: only what the app already reads** (legsync's reference track, only when a
  subtitle is on). No extra data, but scenes line up only with subtitles on.
  Rejected by the owner.
- **B: always read the built-in track for Nuvio Clean** (chosen). Works with
  subtitles off, as on Reshaped; costs up to 12 MB a film.
- C: download an English subtitle and sync it ourselves. Needed for stage 2b
  anyway, but its timing is not this copy's without a built-in track to sync
  against, so it does not replace B.

## How it fits the legacy app (decided)

- New pure C module `src/cleanalinhar.c/.h` (no SDL, tested like `cleanregras`):
  the aligner port, frame rate, corrections, borrowing and the median. Test with
  `tests/cleanalinhar.sh`, including a Troy-like case (one fingerprinted scene,
  five without) and the Nuvio Clean test cases ported from
  `CleanStreamAlignerTest.kt`.
- `CleanItem` gains `ref_id[17]` (16 hex digits; empty = none), read in
  `clean_extrair`. Corrections are parsed from the same answer.
- `cleanstream.c` fetches each `refId` and correction copy from
  `GET /api/refs/<refId>` (16 hex digits only; cached in memory for the session;
  same token header and fetcher as the skip list), on its worker thread.
- A second `LegRef` owned by Nuvio Clean (`legref_criar(NULL, NULL)`), started
  5 s after playback starts (at once if a scene is in the first 10 minutes),
  only when some scene has a fingerprint or there are corrections. Paused and
  resumed from the player's frame like `legsync_passo` does.
- The placed times replace the item times the player uses (`cleanstream_itens`
  hands out placed times once ready); `clean_escala` is not applied on top of
  a placement (the placement already includes any frame-rate factor).

## Left to the builder

- Whether Nuvio Clean's `LegRef` reuses `legsync`'s finished reference
  document when one exists for the same media (saves data) or always reads its
  own.
- Thread layout inside `cleanstream.c` / a new `cleanalinhar` worker, as long
  as the player thread never blocks.
- File format of the learned-shift store.

## Next (the owner's order, 17 December 2026)

Right after stage 2a: the Nuvio Clean logo (app icon, banner, in-app logo choice as
default), Nuvio Clean's opening animation with the Shimmer sound, and the round PIN
wheel with the family-poster film strips. Then the shared AI blur (the server's
`aiScenes`, lined up with this copy, blurred from a small copy of the picture; no AI
on the TV). Then stage 2b.
