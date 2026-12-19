# AI on the TV: reading ahead (design)

Written 19 Dec 2026 (Pacific). Owner's choice: option C ("look ahead in the film"), kept light on the TV.

## Why

The screen AI (3.0.50+) sees a scene only after it is on screen: up to 1 s waiting for the next check,
0.6-1.7 s per check, then 2-3 pictures before a scene counts. A kiss can show for 3-4 s before the
cover. The owner wants the cover on time.

## What

While a film plays, the AI reads pictures of the film **from the player's disk cache**, ahead of the
screen, scores them as today, and so knows each scene before it is shown. The cover (cover C, the
existing C side) is put up exactly at the scene's start (with the existing 1 s margin) and taken down
at its end. The status line says "AI: reading ahead · N s ahead".

## Goals / non-goals / anti-goals

- Goal: covers on time on ordinary copies (1080p, 4K SDR/HDR10 that software decoders can read).
- Non-goal: 4K Dolby Vision or anything a software decoder can't keep up with: those use the screen
  method as today. No TV (hardware) decoder path in this version.
- Anti-goals (the owner's rules): **no second connection** (nothing downloaded twice, no extra load on
  add-ons/debrid); the film must not stutter or lose sound sync; no picture leaves the TV.

## How (decided)

- **Cache only.** The reader opens the film through a `CacheDataSource` on the player's own
  `SimpleCache` (same session key) with **no upstream**: it can only read what the film's player already
  downloaded; a miss waits and retries, never fetches.
- **Cache on with the AI.** With "Find scenes with AI on this TV" on, the seek cache is on for each
  film at at least 512 MB (the viewer's own setting is not changed; a larger setting wins).
- **Key frames only.** One picture every 2 s of film, the next key frame (`SeekParameters.NEXT_SYNC`),
  decoded by a **software decoder only** into an `ImageReader` (YUV), turned into a 224 px high bitmap.
- **Ahead, then idle.** Never past the player's buffered position minus 5 s, at most 60 s ahead of the
  screen; when far enough ahead it sleeps. A seek restarts reading at the new position.
- **Same AI.** The same scoring (TinyCLIP head v4 + NudeNet body check), the same scene rules, on the
  same single low-priority thread, ONNX Runtime 2 threads. Blur spans from read-ahead pictures use
  Nuvio Clean's disk-cache rules (`blurSpans` with `joinMs = 15 s`).
- **Fallback to the screen** (the 3.0.50 loop) when: no cache this film (cache off/failed, HLS/DASH,
  live), the reader can't open the film, 15 cache misses in a row, or over 4 s per picture. The reason
  goes to the log. Pictures and scenes found either way are kept (switching keeps them).
- **Guards stay.** 20 dropped pictures in 30 s stops the reader (then the screen method), and again
  stops the AI for the film; the crash safety flag covers the reader's decoder too.
- **The file's index.** The reader opens once early (while the start of the file is surely cached) and
  stays open for the whole film, so a later trim of the start of the file by the cache doesn't matter.
  If it has to reopen and can't, it falls back to the screen.

## Left to the builder

Exact class split on the Kotlin side, log wording, how the "N s ahead" number is rounded.
