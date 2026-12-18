# Nuvio Clean Legacy: scene cover, shared AI scenes and AI on the TV

Date: 18 December 2026. Status: approved by the owner, 18/12/2026.

## Why

The owner wants kissing, nudity and sex hidden without heavy work on the TV, and wants this app's
own AI to find such scenes without depending on the skip server. What the AI finds is also sent to
the server, so other TVs benefit.

## What the viewer sees (decided by the owner)

**Cover C, "poster glow".** While a hidden scene plays, the picture is covered by the film's own
background picture (already loaded for the detail page), softly blurred by sampling a small level of
its mipmap pyramid, and dimmed. A short line names the scene and the time left ("A kissing scene ·
back in 12 s"), and the subtitle line is drawn on top as usual. The film keeps playing underneath.
Without a background picture, the poster is used; without either, a plain dark cover.

**Sound during a cover (decided by the owner).** Kissing: unchanged. Nudity and sex: lowered (to
25 %, the builder's call within "lowered"). Word mutes still apply.

**Adults' profiles** get the small card "Hidden · ✗ Not a scene · ✕" while a cover shows, as in
Nuvio Clean. "Not a scene" removes that cover for this playback and reports it (see below).
Children's profiles get no card.

## Where hidden scenes come from

1. **Skip data scenes** whose kind is set to "Hide" on the profile. (Kinds stay Skip / Ask / Allow
   as now; Hide is a new choice for kissing, nudity and sex. The builder decides whether Hide
   replaces Ask on children's profiles' defaults; proposal: no change to defaults.)
2. **Shared AI scenes** (`aiScenes` in the skip list, each with the `refId` of the copy it was seen
   on): placed on this copy the same way stage 2a places scenes (same copy as is, another copy by
   subtitle timing, else frame rate, else as is when the lengths are within 1.5 s; unplaced ones are
   left out). Known ahead, so covered from their first second. Adults: every kind not allowed is
   covered. Children: kissing and sex skipped, nudity covered.
3. **This TV's AI** (Google TV only, below). It reacts to what is on screen, so it is about a second
   late; the cover lifts after two clean pictures in a row.

## AI on this TV (Google TV / Android only)

Port of Nuvio Clean's screen path, not its disk-cache reader (that path caused the stutter and sound
drift seen on Troy and I Play Rocky; the owner's rule: no second connection, no heavy work).

- Setting "Find scenes with AI on this TV", Android only, off by default.
- About once a second the picture on screen is copied small (PixelCopy of the player's SurfaceView,
  224 px high), brightened when dark, and scored on one low-priority background thread.
- Models (downloaded once, see Settled 1): TinyCLIP ViT-40M/32 int8 (MIT, 40 MB) with head v4 for kissing / nudity /
  sex scores, and NudeNet 320n (AGPL-3.0, compatible with this GPL-3.0 app, 12 MB) as the body
  check. ONNX Runtime 1.28 on Android.
- Rules copied from `CleanStreamSceneRules` / `CleanStreamAiHintRules` with their tests: thresholds
  kissing 0.6, nudity 0.5, sex 0.45; kissing needs 3 pictures in one run, sex 2, one picture is never
  enough (nudity alone at 0.95); nudity stays only with an exposed part >= 0.4, sex with one >= 0.25;
  wide films scored in 3 squares, middle first; almost-black pictures are not scored.
- Stutter guard: 20 dropped pictures within 30 s stops the AI for that film, with a note.
- Safety flag around model load and run; a crash during it turns the setting off.
- **Remembered on the TV** per title, file name and size (newest 200 films): the next viewing or a
  resume covers on time.
- **Sent to the server** as AI hints (`POST /api/hints/:id`, `source: "ai"`, scenes of 2 or more
  pictures, this copy's `refId`), the same format Nuvio Clean sends, so they come back to every TV as
  shared AI scenes. "Not a scene" reports `POST /api/ai-scenes/:id/wrong`. No picture leaves the TV.

LG and Samsung builds: no on-TV AI; they use the skip data and the shared AI scenes.

## Not in this work

Reading the film ahead (disk-cache reader), the big NudeNet model, the NudeNet editor hint cards,
teaching the AI, trained heads from the server, validation mode.

## Settled with the owner (18/12/2026)

1. **Model files are downloaded once from this repository's GitHub releases** (release
   `ai-models-1`: TinyCLIP encoder int8 40 MB, NudeNet 320n 12 MB, head v4, licences), the first
   time "Find scenes with AI on this TV" is turned on, with a short "Downloading the AI (52 MB)"
   note. Each file is checked by size and SHA-256 (values built into the app) before use; a web page,
   a wrong size or a wrong hash is refused and retried later. Not from the skip server, so the AI
   works when the server is down. The APK does not grow.
2. **Private:** the server's code and the trained heads it serves stay server-only. The on-TV AI
   code is public in this GPL-3.0 repository (the licence requires it, NudeNet's AGPL too); the
   models are public models (TinyCLIP by Microsoft, MIT; NudeNet), and head v4 is already public.
3. **The server trusts Legacy too.** Legacy gets the same device proof as Nuvio Clean (Android key
   attestation, `POST /api/device/register`, pass sent as `X-CleanStream-Token`). The server
   accepts package `com.nuviotvclean.legacy` with Legacy's release signing certificate, besides
   `com.nuviotvclean.tv`. The owner deploys the server update.

## Order

After stage 2b (three steps left): cover C and shared AI scenes first (all platforms, no AI), then
the on-TV AI (Android).
