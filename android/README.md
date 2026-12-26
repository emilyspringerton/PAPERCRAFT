# PAPERCRAFT on Android

The same native C client the desktop builds (`scripts/client-src.sh` is the one file list), compiled with the NDK. The recipe is
SHANKPIT_OG's (`SHANKPIT/android-og`): SDL2's own `SDLActivity` hosts it (the only Java, none of it ours) and gl4es turns the
fixed-function GL into GLES2. Package `industrial.einhorn.papercraft`, arm64, Android 8 and up.

```bash
android/scripts/fetch_deps.sh               # SDL2 + gl4es, pinned, into third_party/ (not committed)
cd android && gradle assembleRelease        # JDK 17 or 21, SDK 34, NDK 26.3.11579264, cmake 3.22.1, Gradle 8.7
```

- **CI** (`.github/workflows/ci.yml`, job `build_android`) builds it on every push; every release carries `papercraft-android-arm64.apk`.
- **Touch** is a PARENA mod: `PARENA/stdlib/papercraft/touch_mod.prn`. The left 40% of the glass is the stick, the rest looks, and
  FIRE / JUMP / DUCK / HIT / GUN are where the mod says. `apps/client/src/touch.c` is plumbing, and works on a desktop touch screen too.
- **Logs**: `adb logcat -s PAPERCRAFT`.
- **Signing**: with the repo secrets `PAPERCRAFT_ANDROID_KEYSTORE_BASE64`, `_KEYSTORE_PASSWORD`, `_KEY_ALIAS` and `_KEY_PASSWORD`
  it is signed with that key. Without them it gets a debug key made on the build machine: it installs by sideload, but Android
  refuses an update signed by another key, so the old one has to be uninstalled first.
- **Not in it**: SHANKPIT_OG's crash uploader and its no-Java (NativeActivity) build.

**Honest status:** compiles, packages and verifies in CI. Not yet run on a device.
