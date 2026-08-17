# rec

A two-button audio recorder for Android. The screen is split in half: tap the
top to record, tap the bottom to play back what you just recorded. That is the
whole app.

**Nothing is stored.** The take lives in the process's memory and nowhere else
— no files, no database, no cache, no export, no cloud. Close the app and the
recording is gone. That is the point, not a missing feature: `rec` is for
playing a phrase, hearing yourself back, and trying it again. A practice
mirror for your ears, with no library to curate and no clips to delete later.

## The app

- Top half: record dot. Bright red while recording, with the elapsed time
  under it. Tap again to stop.
- Bottom half: play triangle. Green once a take exists, gray when there is
  nothing to play. During playback the half splits — pause on the left, stop
  on the right — and shows position / length.
- Tapping play *while recording* commits the take and replays it immediately.
- Three dots, top right: settings. Two switches, `STAY AWAKE` and
  `FULLSCREEN`, and nothing else. They are not persisted either.
- Up to 10 minutes at the microphone's native rate, mono, 16-bit, held in a
  static buffer.

## The build

No Java, no DEX, no Gradle, no Android SDK, no NDK. `src/rec.c` is the entire
app: a `NativeActivity` cross-compiled with stock Debian clang against
hand-written ABI declarations (`src/droid.h`) and stub `.so`s, linked so the
phone's own bionic libraries resolve the symbols at runtime. JNI appears only
to ask for the microphone permission and to read the system-bar insets.

On Debian/Ubuntu:

    sudo apt install make clang-19 lld-19 default-jdk-headless \
                     aapt zipalign apksigner adb android-framework-res \
                     zip unzip optipng

`clang-format` and `clang-tidy` must also be on `PATH` for `make check`
(Debian ships them as `clang-format-19` / `clang-tidy-19`).

    make          # build build/rec.apk (debug-signed)
    make run      # build, install over adb, launch
    make check    # format + clang-tidy + compile + offline render tests
    make clean

`make check` is the gate: it rejects CRLF and non-ASCII source, runs
clang-format and clang-tidy as errors, compiles the Android library under the
full `-Werror` set, and then links the real `rec.c` into a host harness
(`test/preview.c`) that drives `render()` through every state and asserts on
the resulting pixels. PNGs of each screen land in `build/ui/` for eyeballing.

## Releasing to Google Play

Play takes an `.aab`, never an `.apk`, and rejects anything signed with the
Android debug key, so the release path is separate from `make`.

### bundletool

The bundle is assembled by Google's `bundletool`, a single jar that is not
packaged by Debian. Download it once from the releases page and drop it in
`tmp/`:

    mkdir -p tmp
    curl -L -o tmp/bundletool.jar \
      https://github.com/google/bundletool/releases/download/1.18.3/bundletool-all-1.18.3.jar
    java -jar tmp/bundletool.jar version   # prints 1.18.3

Any recent version works; check
[github.com/google/bundletool/releases](https://github.com/google/bundletool/releases)
for the current one and adjust the URL. Keep it elsewhere if you prefer and
pass `BUNDLETOOL=/path/to/bundletool.jar` to make. `tmp/` is git-ignored.

### One-time setup

    make release-key    # generates ~/.android/rec-upload.jks, asks for a password

Back that keystore and its password up somewhere safe **now**. It is the
upload key for the listing; losing it means losing the ability to ship updates
under this package name.

### Every release

    make release VERSION_CODE=2 VERSION_NAME=1.1

`VERSION_CODE` must increase with every upload and is burned forever — Play
rejects a code it has already seen. It lives on the command line, not in the
manifest; a stamp file forces a rebuild when it changes. The result is
`build/rec.aab`, signed with the upload key and ready for the Play Console.

To try the real artifact on a device before uploading:

    make install-aab    # bundletool splits the .aab and installs the right split

That drops any existing install first, because the debug APK and the bundle
carry different signatures. Nothing is lost — the app stores nothing.

### Listing artwork

    make store

regenerates everything the store listing needs into `build/store/`: a 512×512
icon, a 1024×500 feature graphic, and four 1080×1920 phone screenshots. The
screenshots are the shipping `render()` output driven by the test harness, not
mock-ups, so the listing cannot drift from the app.

`PLAY.md` has the rest: the store listing copy, the content-rating answers,
the Data safety declaration, and the account steps that cannot be automated.
`PRIVACY.md` is the privacy policy Play requires a URL for.

## License

GPL-3.0-or-later. See `LICENSE`.
