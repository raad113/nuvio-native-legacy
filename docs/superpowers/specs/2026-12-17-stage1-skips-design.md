# Stage 1: skipping and muting from the skip server

Part of the plan agreed with the owner on 16 December 2026 (stages: 0 build, done; 1 this; 2 muting from
subtitles and lining scenes up with the copy; 3 profiles and "What to skip"; 4 Home; 5 helping out).
Tested on the owner's Google TV Streamer through the Android build (`docs/nuvio-clean/BUILD.md`).

## Why
This is the heart of Nuvio Clean: films play without the flagged scenes and swear words, the same skip
data Nuvio Clean uses (the owner's skip server, "CleanStream", repository `raad113/stremio-cleanstream`).

## What the viewer gets
- **Children's profiles** (the legacy app's own "children's profile" mark, `perfil_infantil_ativo()`):
  every flagged scene is skipped by itself, with a short "Skipped a scene" note. No card, no going back.
- **Other profiles:** while a flagged scene plays, a card at the bottom right: **Skip · Don't skip · ✕**.
  Skip jumps past it; Don't skip and ✕ close the card and let it play. (Right/Wrong answers come in
  stage 5.)
- **Swear words** listed in the skip data are muted on every profile.
- **Settings:** one row "Nuvio Clean" (on by default) turns all of it off and on for the whole TV.
- When the skip list can't be loaded: the last list saved on this TV for that title and filter setting
  is used ("Offline · using the skips saved on this TV"); with none, a note says scenes won't be skipped,
  the app keeps trying for about 9 minutes, and a children's profile is paused once until someone presses
  Play (Nuvio Clean's agreed behaviour).

## Rules (the same as Nuvio Clean's, `CleanStreamRules.kt`)
- Request: `GET <server>/api/skips/<id>?pending=1&config=<levels JSON>`; id `tt1234567` for a film,
  `tt1234567:<season>:<episode>` for an episode (other ids: no request). Levels sent until stage 3 makes
  them a choice: nudity high, sex high, violence medium, language high, drugs off, fear off (Nuvio
  Clean's defaults). A 404 means "no scenes"; any other failure is a failure.
- Answer: `skips` (confirmed) and `pending` (unconfirmed), each item `startMs`, `endMs`, `channel`
  (`audio` = a word to mute; `both`/`video` = a scene to skip), `category`, `severity`, `disputed`,
  `forChildren` (default true), `durationMs` (length of the copy it was marked on).
- Children's profiles: confirmed and unconfirmed scenes, disputed ones too; an unconfirmed scene with
  `forChildren: false` (one viewer's own mark) is not skipped, its word mutes still are.
- Other profiles: the card for confirmed and unconfirmed scenes, not for disputed ones.
- Mutes: confirmed and unconfirmed `audio` items, on every profile.
- Safety margin, exactly as Nuvio Clean (`CleanStreamRules.activeScene/activeMute/skipTarget`, margin 1 s,
  `CLEAN_END_MARGIN_MS` 0.3 s): a scene or mute is active from start − 1 s until end + 1 s − 0.3 s; a skip
  lands at end + 1 s + 50 ms.
- Scenes close together: skipping lands past every scene that overlaps or touches the landing point.
- Timing (the owner's choice A): times as the server gives them. When the copy's length and
  `durationMs` differ by a frame-rate ratio (23.976/25, 25/23.976, 24/25, 25/24, within 0.3 %), times
  are scaled by it. Lining scenes up with the copy's subtitles is stage 2.

## Approaches (decided)
- Timing: A, server times now plus frame-rate scaling; full subtitle lining-up in stage 2 (owner's choice).
- Where it lives (builder's call): a new module next to the intro skipping (`src/intro.c` is the model:
  fetch on title start, `*_ativo(pos)` checks on each frame), rules kept free of player state so they
  are unit-tested in `tests/` like the rest of the app; the card drawn like the app's other player cards.

## Constraints
- The server's address is never in this public fork's code, docs or commits: the build passes it in as
  a key (`NUVIO_CLEANSTREAM_URL` -> `-DNV_CLEANSTREAM_URL`), and the workflow takes it from Nuvio Clean's
  own `DEFAULT_SERVER_URL`. Without it, Nuvio Clean is off and says so in Settings.
- Every new text goes into the app's language table (English and Arabic filled; the other languages
  follow the table's own rule for missing text).
- Works on LG and Samsung too (same C code); only Android is tested now. Muting uses the player's volume
  (`video_volume`), which the old Samsung web build (`.wgt`, `video_tizen.c`) doesn't support: there,
  scenes are skipped but words are not muted (builder's call; noted in that build's Settings row). The
  mute restores the volume that was set before it (the Dolby Vision loading screen also sets it to 0).
- No "genuine app" proof: reading skips doesn't need it.

## Non-goals (later stages)
Lining up with subtitles, subtitle muting (2); per-kind Skip/Ask/Allow, parent PIN for Nuvio Clean
settings (3); progress-bar marks, rows, shields (4); marking, Right/Wrong, sync report (5); AI.

## Done when
On the Streamer, a film with confirmed scenes in the skip data: a children's profile skips them by
itself with the note; an adult profile gets the card and Skip jumps past the scene; marked swear words
go silent; with "Nuvio Clean" off, nothing is skipped or muted.
