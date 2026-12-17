# Building Nuvio Clean Legacy (Android TV)

This fork's Android app is built by the workflow **Build Nuvio Clean Legacy (Android)**
(`.github/workflows/build-legacy.yml`) in `raad113/nuviotv-clean`, because that repository holds the
keys (account, TMDB, Simkl, Trakt id) and the signing key (the owner's choice, December 2026).

- Start it: `gh api -X POST repos/raad113/nuviotv-clean/actions/workflows/build-legacy.yml/dispatches -f ref=ccr-ec2cc868-lz49fa -f inputs[ref]=nuvio-clean`
  (input `ref`: the branch of this fork to build; work happens on `nuvio-clean`, `master` stays upstream's).
- Version: written during the build from the run number n as `3.<n div 100>.<n mod 100>` into
  `deploy/app/appinfo.json` and `tools/tizen-config.xml`; the committed files keep upstream's version.
- Result: a release `vX.Y.Z` on this fork with `Nuvio-X.Y.Z-android.apk`, marked latest (the in-app
  updater looks here), published with the token secret `LEGACY_RELEASE_TOKEN` (fine-grained, this fork
  only, Contents read/write, made by the owner in December 2026, expires after a year). Without the
  token the APK is only kept as the run's artifact.
- Each release also carries `NuvioCleanLegacy.apk` (the same APK under a fixed name, ignored by the
  updater), so `https://github.com/raad113/nuvio-native-legacy/releases/latest/download/NuvioCleanLegacy.apk`
  always gives the newest version. **Downloader code 8453195** (aftv.news, made by the owner) points there.
- About 12 minutes; the native libraries and FFmpeg are cached between runs.
- App id `com.nuviotvclean.legacy`, name "Nuvio Clean Legacy": installs next to Nuvio Clean and next to
  the original legacy app. No P2P motor. `TRAKT_CLIENT_SECRET` is not in the secrets yet.
- `tests/nuvio_clean_enderecos.sh` checks the identity and that nothing the app downloads comes from
  iqui27's repository.
