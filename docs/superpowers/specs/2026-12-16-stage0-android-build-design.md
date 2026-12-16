# Stage 0: building Nuvio Clean Legacy for the Google TV Streamer

Part of the plan agreed with the owner on 16 December 2026: bring Nuvio Clean's family features
(skip server, scene skipping, muting, profiles, rows, helping out) into this fork, so they work on
LG, Samsung and Android TV. Stages: 0 build, 1 skipping and muting from the skip server, 2 muting from
subtitles, 3 profiles, 4 Home, 5 helping out; the AI scene filter is left out.

## Why
The owner likes this app (faster, runs on LG and Samsung, rich settings) and has only a Google TV
Streamer to test on. The fork has no Android build in CI, so nothing can reach the TV yet.

## Goals
- A signed Android APK of this fork, built on GitHub, that the owner installs on the Streamer.
- It installs next to Nuvio Clean and next to the original legacy app: its own app id and name.
- Its in-app updates come only from this fork's Releases page, never from iqui27's.
- Every later stage is tried the same way: push, build, update on the TV.

## Non-goals
- LG (.ipk) and Samsung (.tpk / .wgt) builds for this fork (no test TV; the existing Build TPK
  workflow stays as it is).
- The P2P motor (an external folder that is not in the repository).
- Merging new upstream versions (later, on request).

## Approaches (the owner chose B)
- A. Build in the fork: the owner would have to find and enter every key. Hard from a phone.
- B. Build in Nuvio Clean's repository (`raad113/nuviotv-clean`), which already holds the keys,
  and publish the APK to this fork's Releases with a token the owner creates once. **Chosen.**
- C. Build and publish in Nuvio Clean's repository: Nuvio Clean's own updater could offer the wrong
  app to Nuvio Clean users. Rejected.

## Design
- **Branches.** Work happens on `nuvio-clean` in this fork; `master` stays a copy of upstream for later
  merges. Builds take `nuvio-clean`.
- **Workflow** `.github/workflows/build-legacy.yml` in `raad113/nuviotv-clean`, started by hand
  (`workflow_dispatch`, input: the fork's branch, default `nuvio-clean`). Claude starts it after each
  push to the fork. Steps: check out the fork; JDK 17; Android SDK with NDK 27.2.12479018, platform 35,
  build-tools 35.0.0, cmake 3.22.1; `tools/android/deps.sh` (curl + mbedTLS, libjpeg-turbo, libwebp),
  cached; the FFmpeg audio AAR (`tools/android/ffmpeg-android.sh`), cached; Rust for the mkv core
  (default on in `android.sh`; if it can't build in CI, `NUVIO_RUST_MKVCORE=0` uses the C core);
  `local.properties` from the same two secrets Nuvio Clean uses (`NUVIOTV_FAMILY_LOCAL_PROPERTIES`,
  `NUVIO_CLEAN_KEYS`; same key names: NUVIO_SUPABASE_URL, TMDB_API_KEY, TRAKT_CLIENT_ID, ...);
  signing with Nuvio Clean's keystore secrets (alias `nuviotvfamily`); then `tools/android.sh
  --release-only` without the P2P motor.
- **Publishing.** A release in this fork, tag `vX.Y.Z` from `deploy/app/appinfo.json`, with the APK
  named `Nuvio-X.Y.Z-android.apk` (the name the updater looks for), marked latest. Uses a
  fine-grained token with Contents: read and write on this fork only, saved in nuviotv-clean as
  secret `LEGACY_RELEASE_TOKEN` (the owner creates it once, guided step by step from the phone).
- **Versions (builder's call).** The workflow writes the version into `deploy/app/appinfo.json` and
  `tools/tizen-config.xml` during the build, from the workflow's run number n: `3.<n div 100>.<n mod 100>`
  (newer than upstream 2.0.8, always rising, and inside `versionCode = x*10000 + y*100 + z`). A re-run of
  the same run keeps its number and replaces that release's APK. The committed files keep upstream's
  version.
- **Identity.** applicationId `com.nuviotvclean.legacy`, app name "Nuvio Clean Legacy" (the launcher
  label and the name shown in the app where it names itself on Android).
- **Updates and fetched files (builder's call).** Everything the app downloads from iqui27's repository
  points to this fork instead: the updater (`src/atualizacao.c` `AT_URL`, `AT_PAGINA`), the announcements
  feed (`src/avisos.c` `AV_CANAL_URL`, reading `avisos.json` from the `nuvio-clean` branch, which starts
  with no announcements, so upstream's "new version" notes never show), and the Arabic subtitle fonts
  (`src/assrender.c`, from this fork at the release tag, where the same font files are). Plain links
  (Discord, guides, Patreon) stay: they are credits and help pages.
- **Keys check (builder's call).** The workflow adds `TV_LOGIN_WEB_BASE_URL=https://nuvio.tv/tv-login`
  when the secrets don't have it (Nuvio Clean's own fallback) and builds with `--require-core`, so a
  missing account key stops the build instead of making an APK that can't sign in.

## Done when
The owner installs the APK from this fork's Releases page on the Streamer, it opens next to Nuvio
Clean, signs in to the same Nuvio account, plays a film, and its update check looks at this fork.

## Left to the builder
Caching details, runner disk space, how long the first build takes (FFmpeg and the deps are slow
the first time), and fixing whatever `android.sh` assumes about a Mac (paths, `ANDROID_HOME`).
