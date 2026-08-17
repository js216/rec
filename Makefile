# rec: plain-C Android audio recorder, no Gradle, no SDK, no NDK.
# `make run` builds, installs, launches. Adapted from stealo's Makefile.
CLANG   := /usr/lib/llvm-19/bin/clang
STRIP   := /usr/lib/llvm-19/bin/llvm-strip
TARGET  := aarch64-linux-android26
JNI_INC := -Isrc -I/usr/lib/jvm/default-java/include \
           -I/usr/lib/jvm/default-java/include/linux
# Every warning on, warnings are errors. Keep this list in sync with what the
# code actually satisfies -- the rule is to fix the cause, never to silence.
WARN    := -Werror -Wall -Wextra -Wshadow -Wpointer-arith -Wstrict-prototypes \
           -Wmissing-prototypes -Wwrite-strings -Wvla -Wformat=2 -Wundef \
           -Wdouble-promotion -Wcast-qual -Wswitch-enum -Wredundant-decls
# build/shim holds an empty stdio.h: the JDK's jni.h includes <stdio.h> but
# uses only va_list, and glibc's stdio cannot compile under the Android
# target. Generated at build time -- it is a build artifact, not source.
SHIM    := build/shim/stdio.h
CFLAGS  := -Os -ffreestanding -fno-stack-protector -fno-unwind-tables \
           -fno-asynchronous-unwind-tables -fvisibility=hidden \
           $(WARN) $(JNI_INC) -Ibuild/shim
FRAMEWORK := /usr/share/android-framework-res/framework-res.apk
# the package name is permanent once the app is published: Play keys the
# listing on it and it can never be changed. Keep it in sync with the
# `package` attribute of AndroidManifest.xml.
PKG  := com.jk.rec

APK  := build/rec.apk
LIB  := build/apk/lib/arm64-v8a/librec.so
# adaptive icon: solid red background layer + white-R foreground layer, so
# the launcher masks red edge to edge (a plain square PNG gets inscribed in
# a white shape by the launcher). minSdk 26 = adaptive icons everywhere.
ICON := build/res/drawable/icon.xml build/res/drawable/icon_bg.xml \
        build/res/drawable/icon_fg.png
# kept OUTSIDE build/ so `make clean` can't wipe it -- a regenerated key
# changes the APK signature and blocks in-place updates. This is the standard
# Android debug keystore, shared with adb/AS installs of the same app.
KEY  := $(HOME)/.android/debug.keystore

# stub .so's satisfy the linker; the phone's dynamic linker binds the real
# bionic libs at runtime (src/stub_*.c hold the symbol names we reference,
# with real signatures so they compile under the full warning set)
STUBS := build/stub/libc.so build/stub/libandroid.so build/stub/liblog.so \
         build/stub/libaaudio.so

SRC := src/rec.c
HDR := $(wildcard src/*.h)

all: $(APK)

$(SHIM):
	@mkdir -p $(@D)
	printf '/* empty: jni.h includes <stdio.h> but only uses va_list */\n' > $@

build/stub/lib%.so: src/stub_%.c src/droid.h $(SHIM)
	@mkdir -p $(@D)
	$(CLANG) --target=$(TARGET) -ffreestanding -fno-stack-protector \
	    $(WARN) $(JNI_INC) -Ibuild/shim -shared -nostdlib -fuse-ld=lld \
	    -Wl,-soname,lib$*.so -o $@ $<

# -z max-page-size=16384 keeps the ELF loadable on 16 KiB-page devices
$(LIB): $(SRC) $(HDR) $(STUBS) $(SHIM)
	@mkdir -p $(@D)
	$(CLANG) --target=$(TARGET) $(CFLAGS) -shared -nostdlib -fuse-ld=lld \
	    -Wl,-soname,librec.so -Wl,--no-undefined -Wl,-z,max-page-size=16384 \
	    -Lbuild/stub -lc -landroid -llog -laaudio -o $@ $(SRC)
	$(STRIP) $@

# host-side warning set for tools and tests. -O2 is REQUIRED, not a choice:
# gcc only runs -Wformat-truncation / -Wstringop-* / -Wmaybe-uninitialized
# under optimisation, and clang does not implement some of them at all.
TESTWARN := -Wall -Wextra -Werror -Wformat=2 -O2

build/gen_icon: src/gen_icon.c src/pngw.c src/pngw.h
	@mkdir -p $(@D)
	cc -std=c99 $(JNI_INC) $(TESTWARN) -o $@ src/gen_icon.c src/pngw.c

build/res/drawable/icon_fg.png: build/gen_icon
	@mkdir -p $(@D)
	build/gen_icon $@

build/res/drawable/icon.xml:
	@mkdir -p $(@D)
	printf '<?xml version="1.0" encoding="utf-8"?>\n<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n  <background android:drawable="@drawable/icon_bg"/>\n  <foreground android:drawable="@drawable/icon_fg"/>\n</adaptive-icon>\n' > $@

build/res/drawable/icon_bg.xml:
	@mkdir -p $(@D)
	printf '<?xml version="1.0" encoding="utf-8"?>\n<color xmlns:android="http://schemas.android.com/apk/res/android" android:color="#DC2828"/>\n' > $@

$(KEY):
	@mkdir -p $(@D)
	keytool -genkeypair -keystore $@ -alias androiddebugkey -keyalg RSA \
	    -keysize 2048 -validity 10000 -storepass android -keypass android \
	    -dname "CN=Android Debug,O=Android,C=US"

$(APK): AndroidManifest.xml $(LIB) $(ICON) $(KEY)
	aapt package -f -M AndroidManifest.xml -S build/res -I $(FRAMEWORK) \
	    -F build/rec.unaligned.apk
	cd build/apk && aapt add ../rec.unaligned.apk lib/arm64-v8a/librec.so
	zipalign -f -p 4 build/rec.unaligned.apk $@
	apksigner sign --ks $(KEY) --ks-pass pass:android --key-pass pass:android $@

install: $(APK)
	adb install -r $(APK)

run: install
	adb shell am start -n $(PKG)/android.app.NativeActivity

uninstall:
	adb uninstall $(PKG)

clean:
	rm -rf build

# Google Play release
# -------------------
# Play takes an .aab, never an .apk, and rejects anything signed with the
# Android debug key -- so the release path shares only the .so and the icons
# with `make all`. `make aab` builds the unsigned bundle; `make release`
# signs it with the upload key for the Play Console.
#
# aapt1 cannot emit the protobuf resources a bundle needs, so the resource
# step is aapt2 (--proto-format) and bundletool assembles the result. Both
# read the same framework resources as the debug path; no SDK is involved.
#
# VERSION_CODE must increase with every upload and is unique forever within
# the package -- Play rejects a reused one. Pass it on the command line
# (make release VERSION_CODE=2 VERSION_NAME=1.1) instead of editing the
# manifest; aapt2 stamps it into the bundle.
VERSION_CODE ?= 1
VERSION_NAME ?= 1.0
BUNDLETOOL   ?= tmp/bundletool.jar
# kept outside the tree and outside build/, like the debug key: an upload key
# that changes locks you out of your own listing. `make release-key` makes it
# once, and keytool/jarsigner prompt for the passwords -- no secret is ever
# stored in the repo.
UPLOAD_KEY   ?= $(HOME)/.android/rec-upload.jks
UPLOAD_ALIAS ?= upload
AAB          := build/rec.aab
BDIR         := build/bundle

# the version lives only in the aapt2 command line, so make cannot see it
# change; without this stamp `make release VERSION_CODE=2` would happily
# re-sign the bundle still carrying code 1, and Play would reject the upload
$(BDIR)/version.stamp: FORCE
	@mkdir -p $(@D)
	@printf '%s %s\n' '$(VERSION_CODE)' '$(VERSION_NAME)' > $@.new
	@cmp -s $@.new $@ || mv $@.new $@
	@rm -f $@.new

$(BDIR)/base.zip: AndroidManifest.xml $(LIB) $(ICON) $(BDIR)/version.stamp
	rm -rf $(BDIR)/base $(BDIR)/base.zip $(BDIR)/res.zip
	@mkdir -p $(BDIR)/base/manifest $(BDIR)/base/lib/arm64-v8a
	aapt2 compile --dir build/res -o $(BDIR)/res.zip
	aapt2 link --proto-format -o $(BDIR)/base-proto.apk -I $(FRAMEWORK) \
	    --manifest AndroidManifest.xml -R $(BDIR)/res.zip --auto-add-overlay \
	    --min-sdk-version 26 --target-sdk-version 36 \
	    --compile-sdk-version-code 36 --compile-sdk-version-name 16 \
	    --replace-version --version-code $(VERSION_CODE) \
	    --version-name $(VERSION_NAME)
	unzip -q $(BDIR)/base-proto.apk -d $(BDIR)/base
	mv $(BDIR)/base/AndroidManifest.xml $(BDIR)/base/manifest/
	cp $(LIB) $(BDIR)/base/lib/arm64-v8a/
	cd $(BDIR)/base && zip -q -r -X ../base.zip .

$(AAB): $(BDIR)/base.zip
	@test -f $(BUNDLETOOL) || { printf 'no bundletool at %s\n%s\n' \
	    '$(BUNDLETOOL)' \
	    'get it from github.com/google/bundletool/releases, or set BUNDLETOOL='; \
	    exit 1; }
	java -jar $(BUNDLETOOL) build-bundle --overwrite \
	    --modules=$(BDIR)/base.zip --output=$@
	java -jar $(BUNDLETOOL) validate --bundle $@ > /dev/null

aab: $(AAB)

# one-time, interactive: keytool asks for the passwords. 4096-bit RSA and a
# ~27-year validity clear Play's key requirements with room to spare.
release-key:
	@test ! -f $(UPLOAD_KEY) || { echo "$(UPLOAD_KEY) exists; refusing to overwrite"; exit 1; }
	@mkdir -p $(dir $(UPLOAD_KEY))
	keytool -genkeypair -v -keystore $(UPLOAD_KEY) -alias $(UPLOAD_ALIAS) \
	    -keyalg RSA -keysize 4096 -validity 10000
	@printf 'BACK UP %s AND ITS PASSWORD NOW.\n' '$(UPLOAD_KEY)'
	@printf 'Losing it means losing the ability to update this listing.\n'

# an .aab is JAR-signed (jarsigner), not APK-signed (apksigner)
release: $(AAB)
	@test -f $(UPLOAD_KEY) || { echo "no upload key: run 'make release-key' first"; exit 1; }
	jarsigner -keystore $(UPLOAD_KEY) -sigalg SHA256withRSA \
	    -digestalg SHA-256 $(AAB) $(UPLOAD_ALIAS)
	@printf '\033[1;32m%s\033[0m is signed. Upload it in the Play Console.\n' '$(AAB)'

# install the bundle the way Play would build it, to test the real artifact
# rather than the debug APK: bundletool splits it and pushes the right split.
# The debug APK and the bundle carry different signatures, so Android refuses
# the in-place update -- drop the old install first (`-` so a missing package
# is not an error). Nothing can be lost: the app stores nothing.
install-aab: $(AAB)
	-adb uninstall $(PKG)
	java -jar $(BUNDLETOOL) build-apks --bundle=$(AAB) \
	    --output=build/rec.apks --overwrite --local-testing \
	    --ks=$(UPLOAD_KEY) --ks-key-alias=$(UPLOAD_ALIAS)
	java -jar $(BUNDLETOOL) install-apks --apks=build/rec.apks

# Play Console listing artwork
# ----------------------------
# `make store` regenerates everything the listing needs into build/store:
#   icon-512.png    512x512 store icon (the launcher glyph, flattened)
#   feature.png     1024x500 feature graphic
#   0*-*.png        four 1080x1920 phone screenshots, min 2 required
# The screenshots are the shipping render(), not mock-ups, so the listing
# cannot drift from the app. optipng is not cosmetic: pngw writes
# uncompressed 32-bit RGBA and Play rejects transparency in the icon and the
# feature graphic; -o2 strips the all-opaque alpha channel and deflates.
STORE := build/store

store: build/preview build/gen_icon
	@command -v optipng > /dev/null || \
	    { echo "optipng not found: apt install optipng"; exit 1; }
	@mkdir -p $(STORE)
	./build/preview --store $(STORE)
	./build/gen_icon --store $(STORE)/icon-512.png
	optipng -quiet -strip all -o2 $(STORE)/*.png
	@printf '\033[1;32m%s\033[0m holds the listing artwork.\n' '$(STORE)'

# Static code analysis + behavioural gate
# ---------------------------------------
# `make check` runs the whole gate offline: no CRLF, ASCII-only, clang-format
# clean, clang-tidy clean (rules in .clang-tidy, warnings-as-errors), the
# Android library actually compiles under the full -Werror set, and the
# offline render harness (uitest) passes its pixel and time assertions.
# clang-tidy needs no compilation database -- each TU gets its exact compile
# flags after `--`. Android TUs and host TUs are tidied with their own flags;
# test/preview.c is included (it is a first-class TU, not an exception).
FMT_SRC    := $(wildcard src/*.c src/*.h test/*.c)
TIDY_DROID := --target=$(TARGET) -std=c99 -ffreestanding $(JNI_INC) -Ibuild/shim
TIDY_HOST  := -std=c99 $(JNI_INC)

check: format tidy $(LIB) uitest done

format:
	grep -rlP '\r' src test Makefile AndroidManifest.xml \
	    && { echo "CRLF line endings found (see above)"; exit 1; } || true
	grep -rlP '[^\x00-\x7F]' $(FMT_SRC) \
	    && { echo "Non-ASCII characters found (see above)"; exit 1; } || true
	clang-format --dry-run -Werror $(FMT_SRC)

format-fix:
	clang-format -i $(FMT_SRC)

tidy: $(SHIM)
	clang-tidy src/rec.c src/stub_c.c src/stub_android.c src/stub_log.c \
	    src/stub_aaudio.c -- $(TIDY_DROID)
	clang-tidy src/gen_icon.c src/pngw.c test/preview.c -- $(TIDY_HOST)

build/preview: test/preview.c src/rec.c src/pngw.c $(HDR) src/pngw.h
	@mkdir -p $(@D)
	cc -std=c99 $(JNI_INC) $(TESTWARN) test/preview.c src/rec.c src/pngw.c \
	    -o $@

uitest: build/preview
	@mkdir -p build/ui
	./build/preview build/ui

done:
	@printf '\033[1;32mSUCCESS\033[0m: all checks passed.\n'

.PHONY: all install run uninstall clean check format format-fix tidy uitest \
        done aab release release-key install-aab store FORCE

FORCE:
