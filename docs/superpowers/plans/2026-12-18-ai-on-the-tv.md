# AI on the TV (Legacy, Google TV) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Legacy's Android build finds kissing, nudity and sex on screen by itself (no skip server needed), covers them with cover C, remembers them per copy, and shares them with the server as AI hints.

**Architecture:** The AI lives on the Kotlin side next to the player (`android/.../nativelegacy/ai/`): a model downloader (GitHub release), TinyCLIP scoring with head v4, the NudeNet body check and the scene rules, ported from Nuvio Clean's pure Kotlin. A screen loop in `NvPlayer` copies the picture about once a second and publishes "AI scenes on this copy" to C over JNI; C covers them (Task 3 of the cover plan's `clean_coberta`) and sends them to the server with this copy's fingerprint. Legacy proves it is the genuine app the same way Nuvio Clean does, and the server learns Legacy's package and signing certificate.

**Tech Stack:** Kotlin + ONNX Runtime Android (Maven `com.microsoft.onnxruntime:onnxruntime-android`), PixelCopy (API 24+), C11 over JNI, Node (server).

**Spec:** `docs/superpowers/specs/2026-12-18-legacy-scene-cover-and-ai-design.md` ("AI on this TV", "Settled with the owner").

## Global Constraints

- Setting "Find scenes with AI on this TV" (`AJ_IA_TV`, Android only, off by default, append-only, local). Turning it on the first time downloads the models with a note "Downloading the AI (52 MB)".
- Models from release `ai-models-1` of `raad113/nuvio-native-legacy`: `scene_encoder.onnx` (TinyCLIP ViT-40M/32 int8, MIT), `scene_head_4.json` (head v4), `nudenet_320n.onnx` (AGPL-3.0), `TINYCLIP_LICENSE.txt`, `NUDENET_LICENSE.txt`. Each checked by exact size and SHA-256 built into the app; a web page, wrong size or wrong hash is refused and retried at the next film. Never from the skip server.
- Screen path only (no disk-cache reader, no second connection): a copy once a second, twice a second within 30 s of a flagged picture (when a check takes under 350 ms); pictures 224 px high; almost-black pictures (brightest < 30) not scored, dark ones brightened (at most 4×); wider than 1.9:1 scored in 3 squares, middle first. One low-priority thread; ONNX Runtime 2 threads.
- Rules exactly as Nuvio Clean's `CleanStreamSceneRules` (thresholds kissing 0.6, nudity 0.5, sex 0.45; kissing needs 3 pictures in a run, sex 2, a single picture never, nudity alone at 0.95; body check: nudity kept only with an exposed part ≥ 0.4, sex with one ≥ 0.25; cover lifts after two clean pictures over at least 3 s; newest flagged part stays up to 15 s until clean).
- On every profile that doesn't allow the kind: covered with cover C (from the screen nothing can be skipped ahead). Adults' card "Hidden · ✗ Not a scene · ✕" stops that AI scene for this playback.
- Stutter guard: 20 dropped pictures within 30 s stops the AI for this film, keeping what it found, with a note. Safety flag around model load/run: a crash during it (Android exit record) turns the setting off.
- Remembered per title, file name and size (newest 200 films) in the app's files; the next viewing covers on time.
- Shared: AI scenes of 2 or more pictures go to `POST /api/hints/<id>` `{hints:[{startMs,endMs,kind,notes:"AI scene filter, score N, M pictures"}], ref, source:"ai"}` with this copy's fingerprint (≥ 50 lines), once a minute and when the film stops. No picture ever leaves the TV.
- Genuine app: Legacy registers an Android Keystore attestation (`GET /api/device/challenge`, `POST /api/device/register`) and sends `X-CleanStream-Token` on skip-server requests; the server accepts `com.nuviotvclean.legacy` with Legacy's release signing certificate SHA-256 besides Nuvio Clean's. The owner deploys the server update.
- **AI status line in the player (the owner's request, 18/12/2026).** While the controls are on screen and the setting is on, a small line near the title says what the AI is doing: "AI: watching · N scenes found", "AI: downloading 34 %", "AI: starting", "AI: paused for this film (it was stuttering)", "AI: not available on this copy (the picture can't be read)", "AI: off for this film" (after a crash flag). Nothing shows with the setting off or on LG/Samsung.
- No link, server address or picture in logs or reports.

## Review Focus

1. A film where every picture is dark or black (night scenes, credits): no cover, no CPU spin, the report says "black (not checked)".
2. The setting turned off in the middle of a covered scene: the cover and the lowered sound go away at once.
3. The model download interrupted or replaced by a captive-portal page: refused by size/hash, no crash, retried later.
4. A 4K Dolby Vision copy where PixelCopy fails or returns a green/purple picture: the AI pauses for that film with a log line, the film plays smoothly.
5. Returning to a film already watched with the AI: covered from the start using the remembered scenes, before the first new picture.

---

### Task 1: Models on the Legacy release

- [ ] Create release `ai-models-1` (pre-release, not "latest") on `raad113/nuvio-native-legacy` with the five files: the encoder and `scene_head.json`→`scene_head_4.json` come from Nuvio Clean (`app/src/main/assets/scenes/scene_head_4.json`; encoder from the skip server project's `models/scene_encoder.onnx`), NudeNet 320n from `app/src/main/assets/nudenet/320n.onnx`, the two licences.
- [ ] Record each file's size and SHA-256 in `android/.../ai/ModelosIa.kt` (constants) and in this plan's ledger.

### Task 2: Rules and models in Kotlin (pure parts tested)

**Files:** Create `android/app/src/main/java/space/nuvio/nativelegacy/ai/` — `RegrasCena.kt` (port of `CleanStreamSceneRules` screen-path functions and `bodyCheck`), `ModelosIa.kt` (download + checks), `ModeloCena.kt` (TinyCLIP + head), `NudeNet.kt` (320n only); test project `tools/ai-test/` (standalone Gradle, Kotlin JVM 2.0.21 offline) running the ported rules tests.

- [ ] Port Nuvio Clean's rules tests for the screen path (kissing needs 3, sex 2, single picture never, nudity 0.95 alone, body check, two clean pictures over 3 s lift, 15 s tail) into `tools/ai-test`; watch them fail; port the code; pass.
- [ ] Add `onnxruntime-android` (1.20.0) to `android/app/build.gradle.kts`, ProGuard keep `ai.onnxruntime.**`.

### Task 3: The screen loop (NvPlayer)

- [ ] `IaTela.kt`: PixelCopy of the player's SurfaceView at the rates above, brighten, squares, score on one background-priority thread, rules → scenes; dropped-frames guard from the existing frame counters; safety flag; remembered scenes file; a status line for the log (`[ia] N pictures, M black, ms each, scenes K`).
- [ ] JNI: `NvPlayer.iaCenas(): String` (JSON `[{"ini":ms,"fim":ms,"tipo":"nudity"}]`, open-ended scenes with `fim = -1`) polled by C; `NvPlayer.ia(ligar: Boolean)`; `NvPlayer.iaNaoCena(ini: Long)`.

### Task 4: C side — setting, cover and sharing

**Files:** `src/video_android.c`, `src/video.h`, `src/cleanstream.c/.h`, `src/player.c`, `src/ajustes.c` + inc files + language files; Test `tests/cleanstream.c`.

- [ ] `AJ_IA_TV` setting (Android only, off).
- [ ] `int clean_ia_tela_extrair(const char *json, long agora_ms, CleanItem *out, int max)` (cleanregras, tested): open-ended → `fim = agora + 1000`; items `ia = 1`, no refId (this copy).
- [ ] `cleanQuadro` merges them with the shared AI scenes before `clean_coberta`; on every profile the kinds are covered (children too, from the screen).
- [ ] The AI status line: `NvPlayer.iaEstado(): String` (state + numbers) read by C once a second; drawn by `player.c` under the title row while `visivel`; texts in Portuguese, English and Arabic.
- [ ] `cleanstream_ia_dicas(const CleanItem *v, int n)` (tested): builds and sends the hints body with this copy's fingerprint, once a minute and at stop, only scenes of 2+ pictures.

### Task 5: Genuine app for Legacy (+ server)

- [ ] Read Legacy's release signing certificate SHA-256 from the published APK (v2 signing block).
- [ ] `ProvaAparelho.kt`: port of `CleanStreamDeviceProof` (AndroidKeyStore EC key with the challenge, attestation chain to `/api/device/register`, pass kept 30 days, renewed at 7, `X-CleanStream-Token` given to C via JNI for every skip-server request).
- [ ] Server (`stremio-cleanstream`, private): `attestation.js` accepts a list of `{package, signatureSha256}` (Nuvio Clean and Legacy); tests; push; the owner deploys with the usual command.

### Task 6: Build, final review, hand-over

- [ ] Push, build, final whole-branch review (opus) and one fix pass; tell the owner how to turn it on and what to check (the five Review Focus lines on the TV).
