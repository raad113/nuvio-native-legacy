#!/bin/bash
# Nuvio Clean Legacy: the app's own identity, and nothing the app downloads comes from
# iqui27's repository (updates, announcements, Arabic subtitle fonts come from this fork).
cd "$(dirname "$0")/.."
falha=0
if grep -rn 'raw.githubusercontent.com/iqui27\|api.github.com/repos/iqui27' src; then
  echo "FALHA: the app still downloads from iqui27's repository (above)"; falha=1
fi
grep -q 'applicationId = "com.nuviotvclean.legacy"' android/app/build.gradle.kts ||
  { echo "FALHA: applicationId is not com.nuviotvclean.legacy"; falha=1; }
grep -q '<string name="app_name">Nuvio Clean Legacy</string>' android/app/src/main/res/values/strings.xml ||
  { echo "FALHA: app_name is not Nuvio Clean Legacy"; falha=1; }
[ "$(tr -d '[:space:]' < avisos.json)" = "[]" ] ||
  { echo "FALHA: avisos.json is not an empty list"; falha=1; }
grep -q 'github.com/raad113/nuvio-native-legacy/releases"' src/atualizacao.c ||
  { echo "FALHA: the updater's page is not this fork's releases"; falha=1; }
[ "$falha" = 0 ] && echo "ok: nuvio clean enderecos"
exit "$falha"
