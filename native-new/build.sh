#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
SDK="${ANDROID_SDK_ROOT:-${ANDROID_HOME:?Android SDK required}}"
BT="$SDK/build-tools/35.0.0"
ANDROID="$SDK/platforms/android-35/android.jar"
NDK="${ANDROID_NDK_HOME:-}"
if [[ ! -d "$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin" ]]; then NDK="$(find "$SDK/ndk" -mindepth 1 -maxdepth 1 -type d |sort -V|tail -1)"; fi
TC="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin"
mkdir -p out/lib/{arm64-v8a,armeabi-v7a}
for abi in arm64-v8a armeabi-v7a; do
  case "$abi" in arm64-v8a) target=aarch64-linux-android30;; *) target=armv7a-linux-androideabi30;; esac
  "$TC/${target}-clang++" -std=c++17 -O2 -fPIC -shared -fvisibility=hidden -Wl,--no-undefined -Wl,-z,max-page-size=16384 -static-libstdc++ main.cpp -o "out/lib/$abi/libproton.so" -landroid -llog -lEGL -lGLESv2 -ljnigraphics -lOpenSLES -lz
  "$TC/llvm-readelf" --dyn-syms "out/lib/$abi/libproton.so" |grep ANativeActivity_onCreate
  "$TC/llvm-strip" --strip-unneeded "out/lib/$abi/libproton.so"
done
# CI receives compiled code only. Stand-in resources establish the exact
# mipmap resource names; the original artwork is inserted privately afterwards.
python3 - <<'ICON'
import struct,zlib
from pathlib import Path
def chunk(t,b):return struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b)&0xffffffff)
for density,sz in [('mdpi',48),('hdpi',72),('xhdpi',96),('xxhdpi',144),('xxxhdpi',192)]:
 p=Path('res/mipmap-'+density+'/ic_launcher.png')
 if not p.exists():
  p.parent.mkdir(parents=True,exist_ok=True)
  png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',sz,sz,8,6,0,0,0))+chunk(b'IDAT',zlib.compress((b'\0'+b'\x33\x33\x33\xff'*sz)*sz))+chunk(b'IEND',b'')
  p.write_bytes(png)
ICON
"$BT/aapt2" compile --dir res -o out/resources.zip
"$BT/aapt2" link -I "$ANDROID" --manifest AndroidManifest.xml -o out/base.apk out/resources.zip
python3 - <<'PY'
from pathlib import Path
from zipfile import ZipFile,ZIP_STORED
import shutil
shutil.copyfile('out/base.apk','out/unsigned.apk')
with ZipFile('out/unsigned.apk','a') as z:
    z.write('FONT-LICENSE.txt','assets/FONT-LICENSE.txt')
    for p in Path('out/lib').glob('*/*.so'):
        z.write(p,str(p.relative_to('out')),compress_type=ZIP_STORED)
PY
"$BT/zipalign" -P 16 -f 4 out/unsigned.apk out/aligned.apk
keytool -genkeypair -keystore out/preview.jks -storetype JKS -storepass android -keypass android -alias protonpreview -dname "CN=Proton Native Preview" -keyalg RSA -keysize 2048 -validity 10000
"$BT/apksigner" sign --ks out/preview.jks --ks-pass pass:android --key-pass pass:android --ks-key-alias protonpreview --out out/Proton-Cpp-Native-Preview28-Engine.apk out/aligned.apk
"$BT/apksigner" verify --verbose out/Proton-Cpp-Native-Preview28-Engine.apk
"$BT/aapt2" dump badging out/Proton-Cpp-Native-Preview28-Engine.apk
python3 - <<'PY'
import zipfile
with zipfile.ZipFile('out/Proton-Cpp-Native-Preview28-Engine.apk') as z:
 assert z.testzip() is None
 assert 'classes.dex' not in z.namelist()
 assert all('lib/'+a+'/libproton.so' in z.namelist() for a in ('arm64-v8a','armeabi-v7a'))
 print('Native-only APK structure OK')
PY
