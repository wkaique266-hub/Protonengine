#!/usr/bin/env bash
set -euo pipefail
ROOT="$(pwd)"
SDK="${ANDROID_SDK_ROOT:-${ANDROID_HOME:?Android SDK required}}"
BT="$SDK/build-tools/35.0.0"
ANDROID="$SDK/platforms/android-35/android.jar"
OUT="$ROOT/out"
mkdir -p "$OUT"/{gen,classes,dex}
cd "$ROOT/native-preview28/prengine"
# Separate experimental install: do not overwrite a user's existing engine.
python3 - <<'PY'
from pathlib import Path
p=Path('AndroidManifest.xml')
s=p.read_text().replace('com.playgames.prengine.filamentplay','com.playgames.prengine.filamentplay.nativepreview28').replace('android:label="Proton Filament"','android:label="Proton Native 28 (Teste)"')
p.write_text(s)
PY
# Export signing key is intentionally not published. Generate a disposable
# development key matching the original export implementation's test format.
keytool -genkeypair -keystore assets/apk-tools/test.jks -storetype JKS -storepass android -keypass android -alias androiddebugkey -dname "CN=Proton Export Test" -keyalg RSA -keysize 2048 -validity 10000
"$BT/aapt2" compile --dir res -o "$OUT/resources.zip"
"$BT/aapt2" link -I "$ANDROID" --manifest AndroidManifest.xml -A assets --java "$OUT/gen" -o "$OUT/resources.apk" "$OUT/resources.zip"
find src "$OUT/gen" -name '*.java' -print > "$OUT/java-files.txt"
javac -encoding UTF-8 -source 8 -target 8 -bootclasspath "$ANDROID" -classpath 'libs/*' -d "$OUT/classes" @"$OUT/java-files.txt"
jar cf "$OUT/engine.jar" -C "$OUT/classes" .
"$BT/d8" --release --min-api 17 --lib "$ANDROID" --output "$OUT/dex" "$OUT/engine.jar" libs/*.jar
python3 - "$OUT" <<'PY'
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED
import shutil,sys
out=Path(sys.argv[1])
unsigned=out/'unsigned.apk'
shutil.copyfile(out/'resources.apk',unsigned)
with ZipFile(unsigned,'a',compression=ZIP_DEFLATED) as z:
    for p in sorted((out/'dex').glob('classes*.dex')):
        z.write(p,p.name)
    for abi in ('arm64-v8a','armeabi-v7a'):
        for p in sorted(Path('libs',abi).glob('*.so')):
            z.write(p,f'lib/{abi}/{p.name}',compress_type=ZIP_STORED)
PY
"$BT/zipalign" -P 16 -f 4 "$OUT/unsigned.apk" "$OUT/aligned.apk"
keytool -genkeypair -keystore "$OUT/build-test.jks" -storetype JKS -storepass android -keypass android -alias androiddebugkey -dname "CN=Proton Native Preview Test" -keyalg RSA -keysize 2048 -validity 10000
APK="$OUT/Proton-Preview28-Native-Test.apk"
"$BT/apksigner" sign --ks "$OUT/build-test.jks" --ks-key-alias androiddebugkey --ks-pass pass:android --key-pass pass:android --out "$APK" "$OUT/aligned.apk"
"$BT/apksigner" verify --verbose "$APK"
"$BT/aapt2" dump badging "$APK"
python3 - "$APK" <<'PY'
from zipfile import ZipFile
import sys
with ZipFile(sys.argv[1]) as z:
    assert z.testzip() is None
    for name in ['AndroidManifest.xml','classes.dex','lib/arm64-v8a/libprotonactivity.so','lib/armeabi-v7a/libprotonactivity.so']:
        assert name in z.namelist(), name
PY
