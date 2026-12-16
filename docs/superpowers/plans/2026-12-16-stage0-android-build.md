# Stage 0: Android build of Nuvio Clean Legacy, Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A signed APK of this fork, built on GitHub from Nuvio Clean's repository, published on this fork's Releases, that installs on the Google TV Streamer as its own app.

**Architecture:** Small source changes in this fork (app id, name, every iqui27 address the app downloads from), plus one workflow in `raad113/nuviotv-clean` that checks out this fork, writes the version and keys, runs `tools/android.sh --release-only` and publishes a release here with a token.

**Tech Stack:** C/SDL2 core, Android host (Gradle 8, AGP, NDK 27.2.12479018, CMake 3.22.1, Media3 + FFmpeg AAR), Rust (mkv core), GitHub Actions (ubuntu-latest).

**Spec:** `docs/superpowers/specs/2026-12-16-stage0-android-build-design.md`

## Global Constraints

- Work on branch `nuvio-clean` of `raad113/nuvio-native-legacy`; `master` stays upstream's.
- applicationId `com.nuviotvclean.legacy`; app name "Nuvio Clean Legacy"; Kotlin namespace stays `space.nuvio.nativelegacy`.
- Version written by the workflow only: `3.<n div 100>.<n mod 100>` from `github.run_number`, into `deploy/app/appinfo.json` and `tools/tizen-config.xml` (both, or `env.sh` stops).
- Keys from secrets `NUVIOTV_FAMILY_LOCAL_PROPERTIES` + `NUVIO_CLEAN_KEYS`; add `TV_LOGIN_WEB_BASE_URL=https://nuvio.tv/tv-login` when missing; build with `NUVIO_REQUIRE_CORE=1`.
- Signing: secrets `NUVIOTV_FAMILY_KEYSTORE_BASE64` / `NUVIOTV_FAMILY_KEYSTORE_PASSWORD`, alias `nuviotvfamily`, one password for store and key.
- No P2P motor: `NUVIO_P2P_MOTOR=none`.
- Release asset name `Nuvio-X.Y.Z-android.apk`, tag `vX.Y.Z`, marked latest, in `raad113/nuvio-native-legacy`, token secret `LEGACY_RELEASE_TOKEN`.
- Never put a key value in a log, commit or chat (`::add-mask::` any value echoed).

## Review Focus

- The token secret is missing (owner hasn't made it yet): the build still runs and uploads the APK as a workflow artifact instead of failing.
- A key is missing from the secrets: the build stops with a message naming the missing key, not with an APK that can't sign in.
- A re-run of the same run number: the release's APK is replaced, not duplicated.
- Arabic subtitle font fetch: the tag `vX.Y.Z` exists in the fork after publishing, so `src/assrender.c`'s font URL resolves.
- The APK installs next to Nuvio Clean (`com.nuviotvclean.tv`) and the original (`space.nuvio.nativelegacy`): different applicationId, same FileProvider authority pattern `${applicationId}`.

---

### Task 1: Identity and addresses in the fork

**Files:**
- Modify: `android/app/build.gradle.kts` (applicationId), `android/app/src/main/res/values/strings.xml` (`app_name`)
- Modify: `src/atualizacao.c` (`AT_URL`, `AT_PAGINA`), `src/avisos.c` (`AV_CANAL_URL`), `src/assrender.c` (two font URLs)
- Modify: `avisos.json` (empty list `[]`)
- Create: `tests/nuvio_clean_enderecos.sh`

- [ ] **Step 1: Write the failing check** `tests/nuvio_clean_enderecos.sh`: exits 1 when `grep -rn 'raw.githubusercontent.com/iqui27\|api.github.com/repos/iqui27' src` finds anything, when `applicationId = "com.nuviotvclean.legacy"` is absent from the Gradle file, when `app_name` isn't `Nuvio Clean Legacy`, or when `avisos.json` isn't `[]`.
- [ ] **Step 2: Run it:** `bash tests/nuvio_clean_enderecos.sh` → FAIL.
- [ ] **Step 3: Make the changes:** every `iqui27/nuvio-native-legacy` above becomes `raad113/nuvio-native-legacy`; `AV_CANAL_URL` reads `.../raad113/nuvio-native-legacy/nuvio-clean/avisos.json`; `AT_PAGINA` `https://github.com/raad113/nuvio-native-legacy/releases`.
- [ ] **Step 4: Run it again** → PASS. Also `bash -n tests/nuvio_clean_enderecos.sh`.
- [ ] **Step 5: Commit and push** to `nuvio-clean`.

### Task 2: The build workflow in nuviotv-clean

**Files:**
- Create: `.github/workflows/build-legacy.yml` in `raad113/nuviotv-clean` (on its default branch `ccr-ec2cc868-lz49fa`, commit message ending `[skip ci]` so Nuvio Clean doesn't rebuild).

**Interfaces:**
- Consumes: Task 1's branch.
- Produces: `workflow_dispatch` with input `ref` (default `nuvio-clean`); outputs a release `vX.Y.Z` in the fork, or an artifact `nuvio-clean-legacy-apk` when the token is missing.

- [ ] **Step 1:** Steps in order: checkout `raad113/nuvio-native-legacy` at `inputs.ref` (public, no token needed); `actions/setup-java@v4` temurin 17; `android-actions/setup-android@v3` then `sdkmanager "ndk;27.2.12479018" "cmake;3.22.1" "platforms;android-35" "build-tools;35.0.0"`; `rustup target add aarch64-linux-android armv7-linux-androideabi`; `sudo apt-get install -y ffmpeg ninja-build`; `actions/cache` for `~/.cache/nuvio-android` keyed on the hashes of `tools/android/deps.sh` and `tools/android/ffmpeg-android.sh`; version write (Global Constraints); `local.properties` written at the fork's root from the two secrets plus the login fallback; keystore decoded to `$RUNNER_TEMP`; `bash tools/android/deps.sh`; `bash tools/android.sh --release-only` with `ANDROID_HOME`, `JAVA_HOME`, `RUSTUP_HOME=$HOME/.rustup`, `CARGO_HOME=$HOME/.cargo`, `NUVIO_P2P_MOTOR=none`, `NUVIO_REQUIRE_CORE=1`, `NUVIO_KEYSTORE`, `NUVIO_KEYSTORE_PASS`, `NUVIO_KEY_ALIAS=nuviotvfamily`, `NUVIO_KEY_PASS`; upload `build/android/Nuvio-*-android.apk` as artifact; when `LEGACY_RELEASE_TOKEN` is set: `gh release create vX.Y.Z --repo raad113/nuvio-native-legacy --target <built sha> --latest --title "Nuvio Clean Legacy X.Y.Z" --notes ...` with the APK (`gh release upload --clobber` when the release exists).
- [ ] **Step 2: Verify:** dispatch it (`gh api -X POST repos/raad113/nuviotv-clean/actions/workflows/build-legacy.yml/dispatches -f ref=ccr-ec2cc868-lz49fa -f inputs[ref]=nuvio-clean`), read failures from the job log, fix, repeat until the run succeeds and the artifact holds `Nuvio-3.x.y-android.apk`.
- [ ] **Step 3: Commit** each fix with `[skip ci]`.

### Task 3: Token, first release, install on the TV

- [ ] **Step 1:** Guide the owner, step by step from the phone, to create a fine-grained token (only `raad113/nuvio-native-legacy`, Contents: read and write) and save it as `LEGACY_RELEASE_TOKEN` in nuviotv-clean's Actions secrets.
- [ ] **Step 2:** Dispatch the workflow; check that the fork's latest release is `vX.Y.Z` with `Nuvio-X.Y.Z-android.apk`.
- [ ] **Step 3:** The owner installs it on the Streamer (Downloader with the release page address), opens it next to Nuvio Clean, signs in, plays a film; Settings shows version 3.x.y.
- [ ] **Step 4:** Record the build and release steps in the fork's `docs/nuvio-clean/BUILD.md`.
